"""Agrupa las muestras de muestreo.exe por funcion (.pdata) y por hilo.
Uso: python -I calientes.py Carrion.exe rips.txt [n]"""
import bisect, collections, struct, sys

exe, rips = sys.argv[1], sys.argv[2]
top = int(sys.argv[3]) if len(sys.argv) > 3 else 25
d = open(exe, "rb").read()
pe = struct.unpack_from("<I", d, 0x3C)[0]
nsec, optsz = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
secs = {}
s = pe + 24 + optsz
for _ in range(nsec):
    n = d[s:s + 8].rstrip(b"\0").decode(); vs, va, rs, ro = struct.unpack_from("<IIII", d, s + 8); secs[n] = (va, vs, ro); s += 40
va, vs, ro = secs[".pdata"]
fs = []
for i in range(vs // 12):
    b, e, u = struct.unpack_from("<III", d, ro + 12 * i)
    if b == 0: break
    fs.append((b, e))
fs.sort(); starts = [b for b, e in fs]
mva, msz, _ = secs[".managed"]
per = collections.defaultdict(collections.Counter); tot = collections.Counter(); sec = collections.Counter()
for line in open(rips):
    t, r = line.split(); r = int(r, 16)
    j = bisect.bisect_right(starts, r) - 1
    f = fs[j][0] if j >= 0 and r < fs[j][1] else None
    per[t][f] += 1; tot[t] += 1
    sec[(t, "juego" if mva <= r < mva + msz else "runtime .NET")] += 1
for t in sorted(tot, key=lambda x: -tot[x]):
    print("hilo %s: %d muestras en Carrion.exe  (%s)" % (t, tot[t], ", ".join("%s %d%%" % (k[1], 100 * v // tot[t]) for k, v in sec.items() if k[0] == t)))
    acc = 0
    for f, c in per[t].most_common(top):
        acc += c
        print("   f_%-8s %5.1f %%  (acumulado %5.1f %%)  %s" % ("%X" % f if f else "?", 100 * c / tot[t], 100 * acc / tot[t], "runtime" if f and not (mva <= f < mva + msz) else ""))
    nf = len(per[t])
    print("   funciones distintas: %d" % nf)
