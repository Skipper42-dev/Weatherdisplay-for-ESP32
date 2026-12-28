import sys
import pymupdf as fitz
def dump(fn, pn, y0, y1):
    d=fitz.open(fn); p=d[pn-1]
    out=[]
    for b in p.get_text("dict")["blocks"]:
        if b["type"]==1:
            if y0<=b["bbox"][1]<=y1: out.append((b["bbox"][1],b["bbox"][0],"[IMG %s]"%[round(v,1) for v in b["bbox"]]))
            continue
        for l in b["lines"]:
            if not (y0<=l["bbox"][1]<=y1): continue
            t=""
            for s in l["spans"]:
                x=s["text"]
                if "Bold" in s["font"]: x="<b>"+x+"</b>"
                if "Italic" in s["font"]: x="<i>"+x+"</i>"
                t+=x
            out.append((round(l["bbox"][1],1),round(l["bbox"][0],1),t))
    for y,x,t in sorted(out): print(f"{y:6.1f} {x:6.1f} {t}")
if __name__=="__main__":
    dump(sys.argv[1],int(sys.argv[2]),float(sys.argv[3]),float(sys.argv[4]))
