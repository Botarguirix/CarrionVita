"""Fase 4a: lista de importaciones estaticas y funciones del juego que las llaman.
Uso: python inventario_win32.py <Carrion.exe> <dis_all.txt> <salida.txt>
Salida: I <dll> <nombre> <rva de cada funcion llamadora...>  (las llamadas por thunk jmp se atribuyen al thunk y a sus llamadores)"""
import bisect, collections, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import x64c
B = x64c.IMGBASE


def main():
    pe = x64c.PE(sys.argv[1]); d = pe.d
    nt = struct.unpack_from("<I", d, 0x3C)[0]
    rva = struct.unpack_from("<I", d, nt + 24 + 112 + 8)[0]
    cstr = lambda r: d[pe.off(r):d.index(b"\0", pe.off(r))].decode()
    slots = {}
    o = pe.off(rva)
    while True:
        oft, _, _, name, ft = struct.unpack_from("<5I", d, o); o += 20
        if not name: break
        dll = cstr(name); i = 0
        while True:
            v = struct.unpack_from("<Q", d, pe.off((oft or ft) + 8 * i))[0]
            if not v: break
            slots[B + ft + 8 * i] = (dll, "#%d" % (v & 0xFFFF) if v >> 63 else cstr((v & 0x7FFFFFFF) + 2)); i += 1
    fs, _ = x64c.all_funcs(pe, sys.argv[2]); fs = sorted(fs); st = [b for b, e in fs]
    owner = lambda a: st[max(0, bisect.bisect_right(st, a) - 1)]
    uses = collections.defaultdict(set); thunk = {}; calls = collections.defaultdict(set)
    ri = re.compile(r"^\s+([0-9a-f]+):\s+(\S+)\s.*# 0x([0-9a-f]+)"); rc = re.compile(r"^\s+([0-9a-f]+):\s+(call|jmp)\s+0x([0-9a-f]+)\b")
    for l in open(sys.argv[2], errors="replace"):
        m = ri.match(l)
        if m and int(m[3], 16) in slots:
            s = int(m[3], 16); f = owner(int(m[1], 16) - B); uses[s].add(f)
            if m[2] in ("jmp", "rex.W") and int(m[1], 16) - B == f: thunk[f] = s
            continue
        m = rc.match(l)
        if m: calls[int(m[3], 16) - B].add(owner(int(m[1], 16) - B))
    for t, s in thunk.items(): uses[s] |= calls[t]
    with open(sys.argv[3], "w") as f:
        for s, (dll, n) in sorted(slots.items(), key=lambda x: x[1]):
            f.write("I %s %s %s\n" % (dll, n, " ".join("%X" % x for x in sorted(uses[s]))))
    print(len(slots), "importaciones;", sum(1 for s in slots if not uses[s]), "sin llamador directo")


main()
