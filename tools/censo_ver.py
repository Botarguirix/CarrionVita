import re,sys
eet={int(l.split()[0],16):l.split(None,1)[1].strip() for l in open("work/nombres/tipos_eetype.txt",encoding="utf-8") if len(l.split())>1}
pre=sys.argv[1]
for n in sys.argv[2:]:
    sec=[]
    for l in open(f"work/comprueba/{pre}_{n}/arnes.log",encoding="utf-8",errors="replace"):
        m=re.search(r"\[censo\] (Coll.*)",l)
        if m: sec.append([m[1],[]])
        m=re.search(r"\[censo\]   (\w+) (\d+) (\d+)",l)
        if m: sec[-1][1].append((int(m[1],16),int(m[2]),int(m[3])))
    print("=====",n); [print("  ",s[0]) for s in sec]
    for r,c,b in sec[-1][1][:34 if n=="bunker" else 14]: print("%8.2f MiB %8d x %7.0f B  %X %s"%(b/2**20,c,b/c,r,eet.get(r,"?")[:90]))
