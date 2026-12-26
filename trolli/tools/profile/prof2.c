// prof.so: LD_PRELOAD recorder for CPU time (per thread, weighted by the CPU time really used), waiting of the main
// thread, and sampled heap (allocation + free events, so the live heap can be rebuilt for every moment).
// PROF_OUT=dir PROF_CPU=ms-between-samples(0=off) PROF_HEAP=mean bytes between samples (0=off)
#define _GNU_SOURCE
#define UNW_LOCAL_ONLY
#include <libunwind.h>
#include <dlfcn.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <malloc.h>
#include <sys/stat.h>
#define MAXD 200
#define CAP (6ull<<30)
typedef uint64_t u64; typedef uint32_t u32;
// record: u32 kind,u32 n, u64 t_us, u64 a, u64 b, n * u64 frames. kind 1 cpu(a=tid,b=ns) 2 main-wait(a=tid,b=ns) 3 alloc(a=ptr,b=size | tid in 9) 4 free(a=ptr) 5 mmap(a,b) 6 munmap(a,b) 7 rss(a=rss pages,b=nthreads|shared) 8 thread name(a=tid)
static char *buf; static atomic_ullong pos; static int on_cpu, on_heap, inited; static double mean; static u64 t0; static pid_t mainpid; static char outdir[512];
static __thread int busy; static __thread double left; static __thread int left_ok; static __thread u32 rng;
static void *(*r_malloc)(size_t); static void (*r_free)(void*); static void *(*r_calloc)(size_t,size_t); static void *(*r_realloc)(void*,size_t);
static int (*r_pm)(void**,size_t,size_t); static void *(*r_aa)(size_t,size_t); static void *(*r_ma)(size_t,size_t); static void *(*r_mmap)(void*,size_t,int,int,int,off_t); static int (*r_munmap)(void*,size_t);
static u64 now(clockid_t c){ struct timespec t; clock_gettime(c,&t); return (u64)t.tv_sec*1000000000ull+t.tv_nsec; }
static void put(u32 kind,u64 a,u64 b,void **f,int n){ if(!buf) return; size_t sz=32+8*(size_t)n; u64 p=atomic_fetch_add(&pos,sz); if(p+sz+64>CAP) return; char *q=buf+p; memcpy(q+4,&n,4); u64 t=(now(CLOCK_MONOTONIC)-t0)/1000; memcpy(q+8,&t,8); memcpy(q+16,&a,8); memcpy(q+24,&b,8); if(n) memcpy(q+32,f,8*(size_t)n); atomic_thread_fence(memory_order_release); memcpy(q,&kind,4); }
static void on_sig(int s,siginfo_t *si,void *uc){ if(si->si_code!=SI_QUEUE) return; int e=errno; if(!busy){ busy=1; void *st[MAXD]; int n=0; unw_cursor_t c; if(unw_init_local2(&c,(unw_context_t*)uc,UNW_INIT_SIGNAL_FRAME)==0) do{ unw_word_t ip; if(unw_get_reg(&c,UNW_REG_IP,&ip)<0||!ip) break; st[n++]=(void*)ip; }while(n<MAXD&&unw_step(&c)>0); u64 v=(u64)si->si_value.sival_ptr; put(v&1?2:1,(u64)syscall(SYS_gettid),v>>1,st,n); busy=0; } errno=e; }
static u32 rnd(void){ if(!rng) rng=(u32)syscall(SYS_gettid)*2654435761u|1; rng^=rng<<13; rng^=rng>>17; rng^=rng<<5; return rng; }
static double next_gap(void){ return -log(((double)rnd()+1)/4294967297.0)*mean; }
// table of sampled pointers, open addressing with a small lock per area
#define TB 22
static u64 *tab; static atomic_flag lk[1024];
static inline u32 hs(u64 p){ p>>=4; p*=0x9E3779B97F4A7C15ull; return p>>(64-TB); }
static void lock(u32 h){ while(atomic_flag_test_and_set_explicit(&lk[h>>12],memory_order_acquire)) __builtin_ia32_pause(); }
static void unlock(u32 h){ atomic_flag_clear_explicit(&lk[h>>12],memory_order_release); }
#define BK 4096
static void t_add(u64 p){ u32 h=hs(p), b=h&~(BK-1); lock(h); for(u32 i=0;i<BK;i++){ u32 k=b|((h+i)&(BK-1)); if(tab[k]<=1){ tab[k]=p; break; } } unlock(h); }
static int t_del(u64 p){ u32 h=hs(p), b=h&~(BK-1); if(__atomic_load_n(&tab[h],__ATOMIC_RELAXED)==0) return 0; int r=0; lock(h); for(u32 i=0;i<BK;i++){ u32 k=b|((h+i)&(BK-1)); if(tab[k]==0) break; if(tab[k]==p){ tab[k]=1; r=1; break; } } unlock(h); return r; }
static void rec_alloc(void *p,size_t sz,u32 kind){ busy=1; void *st[MAXD]; sigset_t a,o; sigemptyset(&a); sigaddset(&a,SIGPROF); pthread_sigmask(SIG_BLOCK,&a,&o); int n=unw_backtrace(st,MAXD); if(kind==3) t_add((u64)p); put(kind,(u64)p,sz,st+1,n>1?n-1:0); pthread_sigmask(SIG_SETMASK,&o,0); busy=0; }
static inline void al(void *p,size_t sz){ if(!on_heap||busy||!p) return; if(!left_ok){ left_ok=1; left=next_gap(); } left-=(double)sz; if(left<0){ do left=next_gap(); while(0); rec_alloc(p,sz,3); } }
static inline void fr(void *p){ if(!on_heap||!p||!tab) return; if(t_del((u64)p)){ int b=busy; busy=1; put(4,(u64)p,0,0,0); busy=b; } }
// early allocations while dlsym runs
static char eb[65536]; static atomic_size_t ep;
static void *early(size_t n){ size_t p=atomic_fetch_add(&ep,(n+31)&~15ull); return p+n<sizeof eb-16?eb+((p+15)&~15ull):0; }
static int is_early(void*p){ return (char*)p>=eb&&(char*)p<eb+sizeof eb; }
static __thread int res;
static void resolve(void){ if(r_free||res) return; res=1; 
#define R(v,n) v=dlsym(RTLD_NEXT,n)
 R(r_calloc,"calloc");R(r_realloc,"realloc");R(r_pm,"posix_memalign");R(r_aa,"aligned_alloc");R(r_ma,"memalign");R(r_mmap,"mmap");R(r_munmap,"munmap");R(r_malloc,"malloc");R(r_free,"free"); res=0; }
void *malloc(size_t n){ if(!r_malloc){ resolve(); if(!r_malloc) return early(n);} void*p=r_malloc(n); al(p,n); return p; }
void free(void*p){ if(!p||is_early(p)) return; if(!r_free) resolve(); fr(p); r_free(p); }
void *calloc(size_t a,size_t b){ if(!r_calloc){ resolve(); if(!r_calloc) return early(a*b);} void*p=r_calloc(a,b); al(p,a*b); return p; }
void *realloc(void*o,size_t n){ if(!r_realloc) resolve(); if(is_early(o)){ void*p=malloc(n); if(p) memcpy(p,o,n<(size_t)(eb+sizeof eb-(char*)o)?n:(size_t)(eb+sizeof eb-(char*)o)); return p; } fr(o); void*p=r_realloc(o,n); al(p,n); return p; }
int posix_memalign(void**p,size_t a,size_t n){ if(!r_pm) resolve(); int r=r_pm(p,a,n); if(!r) al(*p,n); return r; }
void *aligned_alloc(size_t a,size_t n){ if(!r_aa) resolve(); void*p=r_aa(a,n); al(p,n); return p; }
void *memalign(size_t a,size_t n){ if(!r_ma) resolve(); void*p=r_ma(a,n); al(p,n); return p; }
void *mmap(void*a,size_t n,int pr,int fl,int fd,off_t o){ if(!r_mmap){ resolve(); if(!r_mmap) return (void*)syscall(SYS_mmap,a,n,pr,fl,fd,o);} void*p=r_mmap(a,n,pr,fl,fd,o); if(on_heap&&!busy&&p!=MAP_FAILED&&(fl&MAP_ANONYMOUS)&&(pr&PROT_WRITE)) rec_alloc(p,n,5); return p; }
void *mmap64(void*a,size_t n,int pr,int fl,int fd,off_t o){ return mmap(a,n,pr,fl,fd,o); }
int munmap(void*p,size_t n){ if(!r_munmap) resolve(); if(on_heap&&!busy){ busy=1; put(6,(u64)p,n,0,0); busy=0; } return r_munmap?r_munmap(p,n):(int)syscall(SYS_munmap,p,n); }
static void copy_file(const char*from,const char*nm){ char b[600],x[65536]; snprintf(b,600,"%s/%s",outdir,nm); int i=open(from,O_RDONLY),o=open(b,O_WRONLY|O_CREAT|O_TRUNC,0644); ssize_t k; while((k=read(i,x,sizeof x))>0) if(write(o,x,k)<0) break; close(i); close(o); }
static void save_maps(void){ char b[600]; snprintf(b,600,"%s/maps",outdir); int i=open("/proc/self/maps",O_RDONLY),o=open(b,O_WRONLY|O_CREAT|O_TRUNC,0644); char x[65536]; ssize_t k; while((k=read(i,x,sizeof x))>0) if(write(o,x,k)<0) break; close(i); close(o); u64 p=atomic_load(&pos); snprintf(b,600,"%s/len",outdir); o=open(b,O_WRONLY|O_CREAT|O_TRUNC,0644); int l=snprintf(x,99,"%llu %llu\n",(unsigned long long)p,(unsigned long long)(t0/1000)); if(write(o,x,l)<0){} close(o); }
#define MT 4096
static struct { int tid; u64 last; } th[MT];
static void *sampler(void*_){ busy=1; sigset_t s; sigfillset(&s); pthread_sigmask(SIG_BLOCK,&s,0); int me=syscall(SYS_gettid); long step=(on_cpu?on_cpu:20)*1000000l; u64 nt=now(CLOCK_MONOTONIC), lr=0, lm=0, lw=nt; char x[4096];
 for(;;){ nt+=step; struct timespec ts={nt/1000000000ull,nt%1000000000ull}; clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&ts,0); u64 t=now(CLOCK_MONOTONIC); if(t>nt+200000000ull) nt=t; int nth=0;
  if(on_cpu){ int d=open("/proc/self/task",O_RDONLY|O_DIRECTORY); long k; while((k=syscall(SYS_getdents64,d,x,sizeof x))>0) for(long i=0;i<k;){ struct dirent64*e=(void*)(x+i); i+=e->d_reclen; int tid=atoi(e->d_name); if(!tid||tid==me) continue; nth++; u32 h=(u32)tid%MT; while(th[h].tid&&th[h].tid!=tid) h=(h+1)%MT; clockid_t c=((~(clockid_t)tid)<<3)|6; u64 v=now(c); if(!th[h].tid){ th[h].tid=tid; th[h].last=0; char b[64],nm[32]={0}; snprintf(b,64,"/proc/self/task/%d/comm",tid); int f=open(b,O_RDONLY); if(f>=0){ if(read(f,nm,24)<0){} close(f); put(8,tid,0,(void**)nm,4);} }
     u64 dt=v>th[h].last?v-th[h].last:0; siginfo_t si; memset(&si,0,sizeof si); si.si_code=SI_QUEUE; si.si_pid=getpid(); si.si_uid=getuid();
     if(dt>100000){ si.si_value.sival_ptr=(void*)(dt<<1); if(!syscall(SYS_rt_tgsigqueueinfo,mainpid,tid,SIGPROF,&si)) th[h].last=v; }
     else if(tid==mainpid){ si.si_value.sival_ptr=(void*)((t-lw)<<1|1); syscall(SYS_rt_tgsigqueueinfo,mainpid,tid,SIGPROF,&si); }
    } close(d); }
  lw=t;
  if(t-lr>40000000ull){ lr=t; int f=open("/proc/self/statm",O_RDONLY); long k=read(f,x,200); close(f); if(k>0){ x[k]=0; u64 a=0,r=0,sh=0; sscanf(x,"%lu %lu %lu",&a,&r,&sh); put(7,r,(sh<<16)|nth,0,0); static u64 mx; if(r>mx+mx/20){ mx=r; copy_file("/proc/self/smaps","smaps.max"); } } }
  if(t-lm>1500000000ull){ lm=t; save_maps(); } }
 return 0; }
static void fini(void){ if(buf&&getpid()==mainpid){ on_heap=0; save_maps(); } }
__attribute__((constructor)) static void init(void){ if(inited) return; inited=1; resolve(); char*o=getenv("PROF_OUT"); if(!o) return; char c[64]={0}; int f=open("/proc/self/comm",O_RDONLY); if(read(f,c,40)<0){} close(f); c[strcspn(c,"\n")]=0; char*w=getenv("PROF_ONLY"); if(w&&!strstr(w,c)) return;
 mainpid=getpid(); snprintf(outdir,512,"%s/%s.%d",o,c,mainpid); for(char*q=outdir+strlen(o)+1;*q;q++) if(*q=='/'||*q==' ') *q='_'; if(mkdirat(AT_FDCWD,outdir,0755)&&errno!=EEXIST) return; char b[600]; snprintf(b,600,"%s/data",outdir); int d=open(b,O_RDWR|O_CREAT|O_TRUNC,0644); if(ftruncate(d,CAP)) return; busy=1; buf=r_mmap(0,CAP,PROT_READ|PROT_WRITE,MAP_SHARED,d,0); close(d); if(buf==MAP_FAILED){ buf=0; return; } tab=r_mmap(0,8ull<<TB,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
 t0=now(CLOCK_MONOTONIC); char*e=getenv("PROF_CPU"); on_cpu=e?atoi(e):0; e=getenv("PROF_HEAP"); mean=e?atof(e):0; unw_set_caching_policy(unw_local_addr_space,UNW_CACHE_PER_THREAD); void*z[8]; unw_backtrace(z,8);
 struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_sigaction=on_sig; sa.sa_flags=SA_SIGINFO|SA_RESTART; sigaction(SIGPROF,&sa,0); pthread_t t; pthread_attr_t at; pthread_attr_init(&at); pthread_create(&t,&at,sampler,0); pthread_detach(t); atexit(fini); on_heap=mean>0; busy=0; }
