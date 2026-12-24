"""Arbol de llamadas de un perfil (pc/perfil.h), con lo que se lleva el recolector dentro de cada rama.
Uso: python -I tools/perfil_arbol.py perfil.txt <rva raiz> [min M instr] [prof]"""
import sys, collections
f, raiz = sys.argv[1], int(sys.argv[2], 16); mn = float(sys.argv[3]) * 1e6 if len(sys.argv) > 3 else 2e7; pm = int(sys.argv[4]) if len(sys.argv) > 4 else 6
main = None; hij = collections.defaultdict(list); ent = collections.Counter(); prop = collections.Counter(); n = collections.Counter()
for l in open(f, errors="replace"):
    p = l.split()
    if p[0] == "frames": main = p[5]
    elif p[0] == "A" and p[1] == main:
        d, a, k, pr, ic = int(p[2], 16), int(p[3], 16), int(p[4]), int(p[5]), int(p[6])
        hij[d].append((ic, a, k)); ent[a] += ic; prop[a] += pr; n[a] += k
def ar(a, ic, k, pr, vis):
    print("  " * pr + "%X x%d %.0fM (propio %.0fM)" % (a, k, ic / 1e6, prop[a] * (ic / ent[a] if ent[a] else 0) / 1e6))
    if pr >= pm or a in vis or a in (0x4F090, 0x5EE10): return
    for i, h, c in sorted(hij[a], reverse=True):
        i2 = i * (ic / ent[a]) if ent[a] else 0
        if i2 >= mn: ar(h, i2, c, pr + 1, vis | {a})
ar(raiz, ent[raiz], n[raiz], 0, frozenset())
