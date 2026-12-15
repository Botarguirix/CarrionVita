"""Lee un volcado de la Vita (psp2core-*.psp2dmp) y dice donde cayo. Uso: python -I tools/vita_core.py <volcado> <elf con simbolos>"""
import bisect, gzip, struct, subprocess, sys
u32 = lambda b, o: struct.unpack_from('<I', b, o)[0]
d = open(sys.argv[1], 'rb').read(); d = gzip.decompress(d) if d[:2] == b'\x1f\x8b' else d
ph, (pes, pn) = u32(d, 0x1C), struct.unpack_from('<HH', d, 0x2A); segs, notas = [], {}
for i in range(pn):
    t, off, va, _, fs, ms = struct.unpack_from('<6I', d, ph + i * pes)
    if t == 1: segs.append((va, d[off:off + fs]))
    if t == 4:
        p = off
        while p + 12 <= off + fs:
            a, b, ty = struct.unpack_from('<3I', d, p); q = p + 12 + (a + 3 & ~3); notas[ty] = d[q:q + b]; p = q + (b + 3 & ~3)
def lee(a):
    for va, b in segs:
        if va <= a and a + 4 <= va + len(b): return u32(b, a - va)
mods = []; b = notas[0x1005]; p = 8
for _ in range(u32(b, 4)):
    nom = b[p + 0x24:p + 0x44].split(b'\0')[0].decode('latin-1'); ns = u32(b, p + 0x4C); q = p + 0x50
    for s in range(ns): mods.append((u32(b, q + 8), u32(b, q + 12), nom, s)); q += 0x14
    p = q + 0x10
def donde(a):
    for va, n, nom, s in mods:
        if va <= a < va + n: return nom, s, a - va
e = open(sys.argv[2], 'rb').read(0x1000); base = next(u32(e, o + 8) for o in range(u32(e, 0x1C), 0x1000, 32) if u32(e, o) == 1)
sim = sorted((int(l.split()[0], 16) & ~1, l.split()[2]) for l in subprocess.run(['arm-vita-eabi-nm', sys.argv[2]], capture_output=True, text=True).stdout.split('\n') if len(l.split()) == 3 and l.split()[1] in 'tTwW' and l.split()[2][0] != '$')
dirs, noms = [x[0] for x in sim], [x[1] for x in sim]
def texto(a):
    w = donde(a)
    if not w: return '0x%08X' % a
    r = '%s seg%d+0x%X' % w
    if 'carrion' in w[0] and w[1] == 0:
        v = base + w[2] & ~1; k = bisect.bisect_right(dirs, v) - 1; r += ' %s+0x%X' % (noms[k], v - dirs[k])
    return r
hil = notas[0x1003]; p = 8; info = {}
for _ in range(u32(hil, 4)):
    n = u32(hil, p); info[u32(hil, p + 4)] = (hil[p + 8:p + 0x28].split(b'\0')[0].decode('latin-1'), u32(hil, p + 0x74), u32(hil, p + 0x9C)); p += n
reg = notas[0x1004]; p = 8
for _ in range(u32(reg, 4)):
    n, tid = u32(reg, p), u32(reg, p + 4); r = struct.unpack_from('<16I', reg, p + 8); nom, causa, pc = info.get(tid, ('?', 0, 0)); p += n
    print('%s hilo 0x%X "%s" causa 0x%X' % ('***' if causa else '   ', tid, nom, causa)); print('    pc', texto(r[15])); print('    lr', texto(r[14]))
    if causa:
        print('    ' + ' '.join('r%d=%08X' % (i, v) for i, v in enumerate(r[:14])))
        k = 0
        for a in range(r[13], r[13] + 0x2000, 4):
            v = lee(a); w = donde(v) if v and v & 1 else None
            if w and 'carrion' in w[0] and w[1] == 0: print('    [sp+0x%X] %s' % (a - r[13], texto(v))); k += 1
            if k == 25: break
