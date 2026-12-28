# mouse and keyboard for the virtual screen: xt.py click X Y | dbl X Y | move X Y | drag X1 Y1 X2 Y2 | wheel X Y N | key NAME.. | type TEXT | wins
import ctypes as C, sys, time, os
X=C.CDLL('libX11.so.6'); T=C.CDLL('libXtst.so.6'); X.XOpenDisplay.restype=C.c_void_p; X.XStringToKeysym.restype=C.c_ulong; X.XDefaultRootWindow.restype=C.c_ulong
d=C.c_void_p(X.XOpenDisplay(None)); assert d.value
f=lambda: (X.XFlush(d), X.XSync(d,0))
def mv(x,y): T.XTestFakeMotionEvent(d,-1,int(x),int(y),C.c_ulong(0)); f(); time.sleep(.25)
def b(n,p): T.XTestFakeButtonEvent(d,n,p,C.c_ulong(0)); f(); time.sleep(.08)
def k(sym,p): T.XTestFakeKeyEvent(d,X.XKeysymToKeycode(d,C.c_ulong(sym)),p,C.c_ulong(0)); f(); time.sleep(.02)
def ks(n):
    s=X.XStringToKeysym(n.encode()); return s if s else ord(n)
def key(c):
    ps=c.split('+'); m={'ctrl':'Control_L','shift':'Shift_L','alt':'Alt_L'}; l=[ks(m.get(p,p)) for p in ps]
    for s in l: k(s,1)
    for s in reversed(l): k(s,0)
a=sys.argv[1:]; c=a[0]
if c=='click': mv(a[1],a[2]); time.sleep(.3); b(1,1); b(1,0)
elif c=='slow': w=float(a[3]) if len(a)>3 else 1.5; mv(a[1],a[2]); time.sleep(w); b(1,1); time.sleep(w); b(1,0); time.sleep(w)
elif c=='sdrag':
    x1,y1,x2,y2=map(int,a[1:5]); mv(x1,y1); time.sleep(1.5); b(1,1); time.sleep(1.5)
    for i in range(1,5): mv(x1+(x2-x1)*i/4,y1+(y2-y1)*i/4); time.sleep(1)
    b(1,0); time.sleep(1.5)
elif c=='rclick': mv(a[1],a[2]); time.sleep(.3); b(3,1); b(3,0)
elif c=='dbl': mv(a[1],a[2]); [ (b(1,1),b(1,0)) for _ in 'ab' ]
elif c=='move': mv(a[1],a[2])
elif c=='drag':
    x1,y1,x2,y2=map(int,a[1:5]); mv(x1,y1); b(1,1)
    for i in range(1,13): mv(x1+(x2-x1)*i/12,y1+(y2-y1)*i/12)
    b(1,0)
elif c=='wheel':
    mv(a[1],a[2]); n=int(a[3]); [ (b(4 if n>0 else 5,1),b(4 if n>0 else 5,0)) for _ in range(abs(n)) ]
elif c=='key': [key(q) for q in a[1:]]
elif c=='type':
    for ch in a[1]:
        up=ch.isupper() or ch in '!"#$%&()*+:<>?@^_{|}~'
        sym=ord(ch)
        if up: k(ks('Shift_L'),1)
        k(sym,1); k(sym,0)
        if up: k(ks('Shift_L'),0)
elif c=='place':
    X.XMoveResizeWindow(d,C.c_ulong(int(a[1],16)),*map(int,a[2:6])); f()
elif c=='focus':
    X.XRaiseWindow(d,C.c_ulong(int(a[1],16))); X.XSetInputFocus(d,C.c_ulong(int(a[1],16)),1,C.c_ulong(0)); f()
elif c=='wins':
    root=X.XDefaultRootWindow(d)
    class A(C.Structure): _fields_=[('x',C.c_int),('y',C.c_int),('w',C.c_int),('h',C.c_int),('bw',C.c_int),('depth',C.c_int),('visual',C.c_void_p),('root',C.c_ulong),('cls',C.c_int),('bg',C.c_int),('wg',C.c_int),('bs',C.c_int),('bp',C.c_ulong),('bpx',C.c_ulong),('su',C.c_int),('cm',C.c_ulong),('mi',C.c_int),('map',C.c_int),('e1',C.c_long),('e2',C.c_long),('e3',C.c_long),('ov',C.c_int),('scr',C.c_void_p)]
    r=C.c_ulong();p=C.c_ulong();ch=C.POINTER(C.c_ulong)();n=C.c_uint()
    X.XQueryTree(d,C.c_ulong(root),C.byref(r),C.byref(p),C.byref(ch),C.byref(n))
    for i in range(n.value):
        at=A(); X.XGetWindowAttributes(d,C.c_ulong(ch[i]),C.byref(at)); nm=C.c_char_p(); X.XFetchName(d,C.c_ulong(ch[i]),C.byref(nm))
        if at.map==2: print(hex(ch[i]),at.x,at.y,at.w,at.h,nm.value)
