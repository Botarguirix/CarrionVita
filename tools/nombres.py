"""Lee los nombres de metodos que CoreRT guarda en Carrion.exe (metadatos de pila) y saca rva -> nombre.
Uso: python -I tools/nombres.py <Carrion.exe> [salida.txt]"""
import struct, sys
d = open(sys.argv[1], "rb").read()
pe = struct.unpack_from('<I', d, 0x3c)[0]; nsec = struct.unpack_from('<H', d, pe + 6)[0]; opt = struct.unpack_from('<H', d, pe + 20)[0]
BASE = struct.unpack_from('<Q', d, pe + 24 + 24)[0]
secs = []
for i in range(nsec):
    nm, vs, va, rs, ro = struct.unpack_from('<8sIIII', d, pe + 24 + opt + 40 * i); secs.append((va, max(vs, rs), ro))
def off(rva):
    for va, sz, ro in secs:
        if va <= rva < va + sz: return rva - va + ro
    raise ValueError(hex(rva))
def rva_de_off(o):
    for va, sz, ro in secs:
        if ro <= o < ro + sz: return o - ro + va
h = d.find(b'RTR\0\x04\x00')
n, es = struct.unpack_from('<HB', d, h + 12)
SEC = {}
for i in range(n):
    sid, fl, a, b = struct.unpack_from('<IIQQ', d, h + 16 + es * i)
    SEC[sid] = (a - BASE, b - BASE)
def mapa_rva():
    a, b = SEC[327]; o = off(a); m = {}
    for i in range(0, b - a - 7, 8):
        r, t = struct.unpack_from('<iI', d, o + i); m[r] = t
    return m
MD = off(SEC[313][0])
def u(p):
    b = d[p]
    if not b & 1: return b >> 1, p + 1
    if not b & 2: return (b >> 2) | (d[p + 1] << 6), p + 2
    if not b & 4: return (b >> 3) | (d[p + 1] << 5) | (d[p + 2] << 13), p + 3
    if not b & 8: return (b >> 4) | (d[p + 1] << 4) | (d[p + 2] << 12) | (d[p + 3] << 20), p + 4
    return struct.unpack_from('<I', d, p + 1)[0], p + 5
def cadena(h):
    if not h: return ""
    p = MD + h; n, p = u(p); return d[p:p + n].decode('utf-8', 'replace')
def metodo(h):
    p = MD + h; fl, p = u(p); ifl, p = u(p); nm, p = u(p); return cadena(nm)

# asas polimorficas: (desplazamiento << 8) | tipo. Tipos de esta version (CoreRT 2020)
T_MEMREF, T_MINST, T_NSDEF, T_QMETH, T_TDEF, T_TINST, T_TSPEC = 40, 43, 49, 56, 60, 62, 64
def vals(h, n):
    p = MD + h; v = []
    for k in range(n): x, p = u(p); v.append(x)
    return v
def espacio(h):
    partes = []
    while h:
        par, nm = vals(h, 2); n = cadena(nm)
        if n: partes.append(n)
        h = par >> 8 if par & 0xFF == T_NSDEF else 0
    return ".".join(reversed(partes))
def tipo(asa):
    h, t = asa >> 8, asa & 0xFF
    try:
        if t == T_TDEF:
            v = vals(h, 7); n = cadena(v[3])
            if v[6]: return tipo(v[6]) + "+" + n
            e = espacio(v[2]); return e + "." + n if e else n
        if t == T_TSPEC: return tipo(vals(h, 1)[0])
        if t == T_TINST: return tipo(vals(h, 1)[0]) + "<>"
    except Exception: pass
    return "?%d" % t
def nombre(tok):
    t, h = tok >> 24, tok & 0xFFFFFF
    if t == T_MEMREF: par, nm = vals(h, 2); return tipo(par) + "." + cadena(nm)
    if t == T_QMETH: m, en = vals(h, 2); return tipo(en << 8 | T_TDEF) + "." + metodo(m)
    if t == T_MINST: m = vals(h, 1)[0]; return nombre((m & 0xFF) << 24 | m >> 8) + "<>"
    return "?"
if __name__ == "__main__" and not globals().get("COMO_MODULO"):
    import io; sal = io.open(sys.argv[2], "w", encoding="utf-8") if len(sys.argv) > 2 else io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")
    a, b = SEC[327]; o = off(a); fallos = 0
    for i in range(0, b - a - 7, 8):
        r, t = struct.unpack_from('<iI', d, o + i)
        try: n = nombre(t)
        except Exception: n = "?"; fallos += 1
        sal.write("%X %s\n" % (rva_de_off(o + i) + r, n))
    sys.stderr.write("%d metodos, %d sin nombre\n" % ((b - a) // 8, fallos))
