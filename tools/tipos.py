"""Pone nombre de clase a las funciones de Carrion.exe por las tablas virtuales de CoreRT:
cada EEType guarda el hash de su nombre (ComputeNameHashCode); se casa con las TypeDefinition de los metadatos.
Uso: python -I tools/tipos.py <Carrion.exe> <salida.txt>"""
import struct, sys, io
sal_ruta = sys.argv[2]; sys.argv = sys.argv[:2]
COMO_MODULO = 1
exec(open(__file__.replace("tipos.py", "nombres.py"), encoding="utf-8").read())
M = 0xFFFFFFFF
def rotl(x, n): return ((x << n) | (x >> (32 - n))) & M
def hnombre(s):
    h1, h2 = 0x6DA3B944, 0
    for i in range(0, len(s), 2):
        h1 = ((h1 + rotl(h1, 5)) & M) ^ ord(s[i])
        if i + 1 < len(s): h2 = ((h2 + rotl(h2, 5)) & M) ^ ord(s[i + 1])
    h1 = (h1 + rotl(h1, 8)) & M; h2 = (h2 + rotl(h2, 8)) & M
    return h1 ^ h2
def hanidado(e, n): return ((e + rotl(e, 11)) & M) ^ n
a, b = SEC[313]; LMD = b - a
def str_ok(h):
    if not 0 < h < LMD: return None
    p = MD + h; n, p = u(p)
    if not 0 < n < 200: return None
    s = d[p:p + n]
    if not all(32 < c < 127 or c in b"`<>" for c in s): return None
    return s.decode()
# TypeDefinition: Flags, BaseType, NamespaceDefinition, Name, Size, PackingSize, EnclosingType, ...
tdefs = {}
for h in range(1, LMD - 8):
    try:
        p = MD + h; fl, p = u(p); bt, p = u(p); ns, p = u(p); nm, p = u(p)
    except Exception: continue
    if fl >> 24 or not 0 < ns < LMD: continue
    n = str_ok(nm)
    if not n: continue
    try:
        par, nsn = vals(ns, 2)
        if par & 0xFF not in (T_NSDEF, 0x3A) or (nsn and not str_ok(nsn)): continue   # padre: espacio o ambito
    except Exception: continue
    tdefs[h] = (n, ns)
def completo(h, prof=0):
    n, ns = tdefs[h]
    v = vals(h, 7); enc = v[6]
    if enc and enc & 0xFF == T_TDEF and enc >> 8 in tdefs and prof < 8:
        en, eh = completo(enc >> 8, prof + 1); return en + "+" + n, hanidado(eh, hnombre(n))
    e = espacio(ns); full = e + "." + n if e else n
    return full, hnombre(full)
porhash = {}
for h in tdefs:
    try: full, hs = completo(h)
    except Exception: continue
    porhash.setdefault(hs, full)
sys.stderr.write("%d TypeDefinition, %d hashes\n" % (len(tdefs), len(porhash)))
# EEType: u16 comp, u16 flags, u32 basesize, ptr related, u16 nvtable, u16 nif, u32 hash, vtable...
fun = {}; ntipos = 0; eetipos = []
for va, sz, ro in secs:
    for o in range(ro, ro + sz - 0x20, 8):
        hs = struct.unpack_from('<I', d, o + 0x14)[0]
        if hs not in porhash: continue
        nv = struct.unpack_from('<H', d, o + 0x10)[0]
        if not 0 < nv < 400: continue
        slots = struct.unpack_from('<%dQ' % nv, d, o + 0x20)
        if not all(BASE <= s < BASE + 0x1000000 for s in slots): continue
        ntipos += 1; t = porhash[hs]; eetipos.append((rva_de_off(o), t))
        for i, s in enumerate(slots): fun.setdefault(s - BASE, []).append("%s[%d]" % (t, i))
sys.stderr.write("%d EEType, %d funciones con clase\n" % (ntipos, len(fun)))
with io.open(sal_ruta, "w", encoding="utf-8") as f:
    for r in sorted(fun): f.write("%X %s\n" % (r, " ".join(fun[r][:4])))
with io.open(sal_ruta.replace(".txt", "_eetype.txt"), "w", encoding="utf-8") as f:
    for r, t in eetipos: f.write("%X %s\n" % (r, t))
