"""Para cada 'rva 0x...' de un texto (p. ej. las lineas [gc-malo] del arnes) dice en que funcion cae (.pdata)
y si es una direccion de vuelta valida (justo detras de un call).
Uso: python -I tools/rva_fun.py Carrion.exe fichero.txt"""
import bisect, re, struct, sys

d = open(sys.argv[1], "rb").read()
pe = struct.unpack_from("<I", d, 0x3C)[0]
nsec, optsz = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
secs = {}
s = pe + 24 + optsz
for _ in range(nsec):
    n = d[s:s + 8].rstrip(b"\0").decode(); vs, va, rs, ro = struct.unpack_from("<IIII", d, s + 8); secs[n] = (va, vs, ro); s += 40


def byte(rva):
    for va, vs, ro in secs.values():
        if va <= rva < va + vs:
            return d[ro + rva - va]
    return None


va, vs, ro = secs[".pdata"]
fs = []
for i in range(vs // 12):
    b, e, u = struct.unpack_from("<III", d, ro + 12 * i)
    if b == 0:
        break
    fs.append((b, e))
fs.sort(); starts = [b for b, e in fs]
mva, msz, _ = secs[".managed"]


def tras_call(r):
    """call rel32 (E8), call [rip+x] (FF 15), call reg/[reg] (FF /2 de 2, 3 o 6 bytes)"""
    if byte(r - 5) == 0xE8 or (byte(r - 6) == 0xFF and byte(r - 5) == 0x15):
        return True
    for n in (2, 3, 4, 6, 7):
        if byte(r - n) == 0xFF and byte(r - n + 1) is not None and (byte(r - n + 1) >> 3) & 7 == 2:
            return True
    return False


for line in open(sys.argv[2], errors="replace"):
    m = re.search(r"rva 0x([0-9A-Fa-f]+)", line)
    if not m:
        print(line.rstrip()); continue
    r = int(m.group(1), 16)
    j = bisect.bisect_right(starts, r) - 1
    f = "f_%X+0x%X" % (fs[j][0], r - fs[j][0]) if j >= 0 and r < fs[j][1] else "?"
    zona = "juego" if mva <= r < mva + msz else "runtime"
    print("%s   -> %s (%s)%s" % (line.rstrip(), f, zona, "  VUELTA" if tras_call(r) else ""))
