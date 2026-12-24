"""Resume cuanto cuesta el recolector en un perfil de pc/perfil.h. Uso: python -I tools/gc_resumen.py perfil.txt [...]"""
import sys
for f in sys.argv[1:]:
    tot = {}; gc = n = p1 = p2 = 0; main = None
    for l in open(f, errors="replace"):
        p = l.split()
        if p[0] == "frames": main = p[5]
        elif p[0] == "A":
            t, d, a, k, pr, ic = p[1], int(p[2], 16), int(p[3], 16), int(p[4]), int(p[5]), int(p[6])
            tot[t] = tot.get(t, 0) + pr
            if a == 0x5F5B0: gc += ic; n += k
            if d == 0x5F5B0 and a == 0x65370: p1 += ic
            if d == 0x5F5B0 and a == 0x67840: p2 += ic
    print("%s: %d recolecciones, %.0f M instr (marcado %.0f, mover %.0f); principal %.0f M, todos %.0f M; GC = %.0f %% del principal" % (f, n, gc / 1e6, p1 / 1e6, p2 / 1e6, tot[main] / 1e6, sum(tot.values()) / 1e6, 100 * gc / tot[main]))
