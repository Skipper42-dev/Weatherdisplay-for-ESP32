import re
from PIL import Image
import os
# the display's fonts, as C arrays in the project's include/ folder
INC = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "include") + os.sep
def load(px):
    t=open(INC+"NotoSansBold%d.h"%px).read(); body=t[t.index("{")+1:t.rindex("}")]
    b=bytes(int(x,16) for x in re.findall(r"0x([0-9A-Fa-f]{2})",body))
    be=lambda o: int.from_bytes(b[o:o+4],'big',signed=True)
    n=be(0); asc=be(16); desc=be(20); g={}; off=24+n*28
    for i in range(n):
        o=24+i*28; cp,h,w,adv,dy,dx=[be(o+4*k) for k in range(6)]
        g[cp]=(h,w,adv,dy,dx,b[off:off+w*h]); off+=w*h
    return asc,desc,g
class Font:
    def __init__(s,px): s.asc,s.desc,s.g=load(px)
    def width(s,t): return sum(s.g.get(ord(c),s.g[32])[2] for c in t)
    def draw(s,img,t,x,y,col):
        px=img.load(); W,H=img.size
        for ch in t:
            h,gw,adv,dy,dx,bm=s.g.get(ord(ch),s.g[32])
            for r in range(h):
                for c in range(gw):
                    a=bm[r*gw+c]
                    if a:
                        X,Y=x+dx+c,y+s.asc-dy+r
                        if 0<=X<W and 0<=Y<H:
                            o=px[X,Y][:3]; px[X,Y]=tuple((o[k]*(255-a)+col[k]*a)//255 for k in range(3))
            x+=adv
def c565(c): return (((c>>11)&31)*255//31, ((c>>5)&63)*255//63, (c&31)*255//31)
