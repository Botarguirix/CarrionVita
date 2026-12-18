"""Grafo de llamadas del C traducido y nombre de cada funcion caliente por sus vecinos con nombre.
Uso: python -I tools/llamadas.py <dir C> <nombres.txt> <tipos.txt> rva [rva...]"""
import os, re, sys, collections, io
sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")
DEF = re.compile(r"^uint64_t f_([0-9A-F]+)\(X64_P\)\s*\{"); CALL = re.compile(r"\bf_([0-9A-F]+)\(")
llama = collections.defaultdict(set); quien = collections.defaultdict(set)
for raiz, _, fs in os.walk(sys.argv[1]):
    for f in fs:
        if not f.endswith(".c") or f == "dispatch_table.c": continue
        cur = None
        for l in open(os.path.join(raiz, f), encoding="latin-1"):
            m = DEF.match(l)
            if m: cur = m.group(1); continue
            if cur and "f_" in l:
                for c in CALL.findall(l):
                    if c != cur: llama[cur].add(c); quien[c].add(cur)
nom = {}
for ruta in sys.argv[2:4]:
    for l in open(ruta, encoding="utf-8"):
        a, _, n = l.rstrip("\n").partition(" ")
        if a and n and "?" not in n[:3]: nom.setdefault(a, n.split(" ")[0])
def n(r): return nom.get(r, "f_" + r)
for r in sys.argv[4:]:
    print("== %s %s" % (r, n(r)))
    print("   la llaman:", ", ".join(n(x) for x in sorted(quien[r])[:8]) or "-")
    print("   llama a:  ", ", ".join(n(x) for x in sorted(llama[r])[:10]) or "-")
