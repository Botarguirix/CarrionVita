"""Fase 4a: cruza el inventario estatico con los del arnes. Uso: inventario_tabla.py <estatico.txt> <etiqueta=inventario.txt>..."""
import collections, sys
WIN = {"kernel32.dll", "kernelbase.dll", "ntdll.dll", "advapi32.dll", "ole32.dll", "bcrypt.dll", "bcryptprimitives.dll", "user32.dll", "shell32.dll", "combase.dll", "ucrtbase.dll"}
est = {}
for l in open(sys.argv[1]):
    p = l.split(); est[p[2]] = p[3:]
runs = []; org = {}; tot = collections.defaultdict(dict); otras = collections.defaultdict(lambda: collections.defaultdict(int)); llam = collections.defaultdict(collections.Counter)
for a in sys.argv[2:]:
    et, fn = a.split("=", 1); runs.append(et); nom = {}
    L = [l.split() for l in open(fn, errors="replace")]
    for p in L:
        if p[0] == "S": nom.setdefault(p[4], (p[2].lower(), p[3], p[1]))
    for p in L:
        if p[0] == "S": org.setdefault(p[3], set()).add(p[1]); tot[p[3]].setdefault(et, 0); tot[p[3]].setdefault("dll", p[2].lower())
        if p[0] == "N":
            mod = p[3].split("!")[0].split("+")[0].lower()
            dll, n, _ = nom.get(p[2], (mod, p[3], "?"))
            if dll in WIN or mod in WIN: tot[n][et] = tot[n].get(et, 0) + int(p[1]); tot[n].setdefault("dll", dll); org.setdefault(n, set("?"))
            else: otras[mod][et] += int(p[1]); 
        if p[0] == "C" and p[2] in nom: llam[nom[p[2]][1]][p[3]] += int(p[1])
    for p in L:
        if p[0] == "F": print(et, "frames", p[1])
us = [(n, t) for n, t in tot.items() if t["dll"] in WIN or any(t.get(r) for r in runs) and t["dll"] in WIN]
usadas = [x for x in us if any(x[1].get(r) for r in runs)]
print("\nUSADAS", len(usadas))
for n, t in sorted(usadas, key=lambda x: -max(x[1].get(r, 0) for r in runs)):
    print("%-36s %-2s %-13s %s  <- %s" % (n, "".join(sorted(org[n])), t["dll"][:13], " ".join("%9d" % t.get(r, 0) for r in runs), " ".join("%s:%d" % c for c in llam[n].most_common(3))))
no = sorted(n for n, t in us if not any(t.get(r) for r in runs))
print("\nNUNCA LLAMADAS", len(no)); print(" ".join(no))
print("\nOTRAS DLL"); [print(m, dict(c)) for m, c in otras.items()]
