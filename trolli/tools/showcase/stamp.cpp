// stamp.cpp: helper for peek.py (LD_PRELOAD). OrcaSlicer writes its log only into a file, buffered and without times.
// Every line that goes into a file called own.txt is also written to own-times.txt at once, with the seconds of the clock in front.
// g++ -O2 -shared -fPIC -o stamp.so stamp.cpp -ldl
#include <fstream>
#include <cstring>
#include <cstdio>
#include <string>
#include <time.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
typedef std::filebuf B;
static B *own; static int fd = -1;
extern "C" B *my_open(B *b, const char *n, std::ios_base::openmode m) asm("_ZNSt13basic_filebufIcSt11char_traitsIcEE4openEPKcSt13_Ios_Openmode");
extern "C" B *my_open(B *b, const char *n, std::ios_base::openmode m) {
    static auto f = (B *(*)(B *, const char *, std::ios_base::openmode)) dlsym(RTLD_NEXT, "_ZNSt13basic_filebufIcSt11char_traitsIcEE4openEPKcSt13_Ios_Openmode");
    size_t l = strlen(n);
    if (fd < 0 && l > 8 && !strcmp(n + l - 8, "/own.txt")) { own = b; fd = open((std::string(n, l - 4) + "-times.txt").c_str(), O_CREAT | O_WRONLY | O_APPEND, 0644); }
    return f(b, n, m);
}
extern "C" std::streamsize my_put(B *b, const char *s, std::streamsize n) asm("_ZNSt13basic_filebufIcSt11char_traitsIcEE6xsputnEPKcl");
extern "C" std::streamsize my_put(B *b, const char *s, std::streamsize n) {
    static auto f = (std::streamsize(*)(B *, const char *, std::streamsize)) dlsym(RTLD_NEXT, "_ZNSt13basic_filebufIcSt11char_traitsIcEE6xsputnEPKcl");
    if (b == own && fd >= 0) { timespec t; clock_gettime(CLOCK_REALTIME, &t); char h[40]; std::string q(h, snprintf(h, 40, "%ld.%06ld\t", (long) t.tv_sec, t.tv_nsec / 1000)); q.append(s, n); if (q.back() != '\n') q += '\n'; (void) !write(fd, q.data(), q.size()); }
    return f(b, s, n);
}
