"""Que funciones traducidas mencionan una direccion (p. ej. un EEType: los new de esa clase) y su clase.
Uso: python -I tools/quien_usa.py <dir C> <nombres.txt> <tipos.txt> RVA [...]"""
import os, re, sys, io, collections
sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")
DEF = re.compile(r"^uint64_t f_([0-9A-F]+)\(X64_P\)\s*\{"); CALL = re.compile(r"\bf_([0-9A-F]+)\(")
objs = {r: re.compile(r"\b0x%su\b" % r) for r in sys.argv[4:]}
usa = collections.defaultdict(set); quien = collections.defaultdict(set)
for raiz, _, fs in os.walk(sys.argv[1]):
    for f in fs:
        if not f.endswith(".c") or f == "dispatch_table.c": continue
        cur = None
        for l in open(os.path.join(raiz, f), encoding="latin-1"):
            m = DEF.match(l)
            if m: cur = m.group(1); continue
            if not cur: continue
            for c in CALL.findall(l): quien[c].add(cur)
            for r, rx in objs.items():
                if rx.search(l): usa[r].add(cur)
nom = {}
for ruta in sys.argv[2:4]:
    for l in open(ruta, encoding="utf-8"):
        a, _, n = l.rstrip("\n").partition(" ")
        if a and n and not n.startswith("?"): nom.setdefault(a, n.split(" ")[0])
def clase(r, prof=0, vis=None):
    vis = vis or set()
    if r in nom: return [nom[r]]
    if prof >= 3 or r in vis: return []
    vis.add(r); out = []
    for q in sorted(quien[r])[:12]: out += clase(q, prof + 1, vis)
    return out
for r in sys.argv[4:]:
    print("== %s: %d funciones" % (r, len(usa[r])))
    for f in sorted(usa[r]):
        c = sorted(set(clase(f)))
        print("   f_%s  %s" % (f, ", ".join(c[:5]) or "?"))
