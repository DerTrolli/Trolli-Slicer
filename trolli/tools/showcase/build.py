# build.py <data.json> <out.html>: puts the numbers into the page
import sys,os
h=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'page.html')).read(); d=open(sys.argv[1]).read().replace('</','<\\/'); open(sys.argv[2],'w').write(h.replace('/*DATA*/',d)); print(len(h)//1024,'KB page,',len(d)//1024,'KB data')
