"""Resume work/arnes_perfil/perfil*.txt (pc/perfil.h) y estima el coste en la Vita.
Modelo calibrado con el banco en la Vita (333 MHz): 7,0 ns por instruccion x64 + 154 a 384 ns por llamada, escalado a 500 MHz.
No incluye los fallos de cache que el banco no tiene (datos del juego mucho mayores): tomar como minimo.
Uso: python -I perfil_ver.py perfil.txt [profundidad] [minimo_%]"""
import collections, sys
f = sys.argv[1]; prof = int(sys.argv[2]) if len(sys.argv) > 2 else 8; mn = float(sys.argv[3]) if len(sys.argv) > 3 else 3
# nombres de clase: lineas C del perfil (funcion -> EEType de su objeto) con work/nombres/tipos_eetype.txt
eet = {}; cls = {}
try: eet = {int(l.split()[0], 16): l.split()[1] for l in open("work/nombres/tipos_eetype.txt", encoding="utf-8") if len(l.split()) > 1}
except OSError: pass
fr = []; ar = collections.defaultdict(list); nat = []
for l in open(f, errors="replace"):
    p = l.split()
    if p[0] == "frames": nf = int(p[1]); seg = float(p[3]); main = p[5]
    elif p[0] == "F": fr.append(int(p[1]))
    elif p[0] == "A": ar[p[1]].append((int(p[2], 16), int(p[3], 16), int(p[4]), int(p[5]), int(p[6])))
    elif p[0] == "C": cls[int(p[1], 16)] = eet.get(int(p[2], 16), "?" + p[2]).replace("Monster.", "")
    elif p[0] == "N": nat.append((int(p[1]), " ".join(p[2:])))
def vita(i, c): return (i * 7.0e-6 / 1.5 + c * 154e-6 / 1.5, i * 7.0e-6 / 1.5 + c * 384e-6 / 1.5)
print("%d frames, %.1f s, %.1f fps" % (nf, seg, nf / seg))
for t, es in sorted(ar.items(), key=lambda x: -sum(e[3] for e in x[1])):
    i = sum(e[3] for e in es) / nf; c = sum(e[2] for e in es) / nf
    print("hilo %s%s: %8.0f instr/frame %7.0f llamadas/frame  -> Vita 500 MHz %.1f-%.1f ms" % ((t, "*" if t == main else " ", i, c) + vita(i, c)))
s = sorted(fr); print("instr/frame principal: mediana %d  p95 %d  p99 %d  max %d" % tuple(s[min(len(s) - 1, int(q * len(s)))] for q in (.5, .95, .99, 1)))
for t in [main] + [x for x in ar if x != main and sum(e[3] for e in ar[x]) > 0.1 * sum(e[3] for e in ar[main])]:
    es = ar[t]; tot = sum(e[3] for e in es); ch = collections.defaultdict(list); ex = collections.Counter(); ca = collections.Counter(); inc = collections.Counter()
    for d, a, n, pr, ic in es: ch[d].append((ic, a, n)); ex[a] += pr; ca[a] += n; inc[a] += ic
    hijos = {a for _, a, _, _, _ in es}; raices = [d for d in ch if d not in hijos]
    print("\n== hilo %s: propias" % t)
    for a, x in ex.most_common(25): print("  f_%-7X %5.1f%%  %8.1f llamadas/frame  %6.0f instr/llamada  %s" % (a, 100 * x / tot, ca[a] / nf, x / ca[a], cls.get(a, "")))
    print("== arbol (%% del hilo, incluidas; minimo %.1f %%)" % mn)
    def ver(d, niv, cam):
        for ic, a, n in sorted(ch[d], reverse=True):
            if 100 * ic / tot < mn: break
            print("%s f_%X %.1f%% x%.2f/frame (propio %.1f%%) %s" % ("  " * niv, a, 100 * ic / tot, n / nf, 100 * ex[a] / tot, cls.get(a, "")))
            if niv < prof and a not in cam: ver(a, niv + 1, cam | {a})
    for r in raices: print("raiz f_%X" % r); ver(r, 1, {r})
print("\n== nativas por frame"); print("  total %.0f" % (sum(n for n, _ in nat) / nf))
for n, m in sorted(nat, reverse=True)[:30]: print("  %8.1f %s" % (n / nf, m))
