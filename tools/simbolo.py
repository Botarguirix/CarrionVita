"""Traduce un desplazamiento dentro de arnes.exe (arnes+0x...) a la funcion traducida f_RVA y su direccion en el juego.
Uso: python simbolo.py <arnes.map> 0xDESPLAZAMIENTO [...]"""
import re, sys, bisect
syms = []
base = None
for l in open(sys.argv[1], errors="replace"):
    m = re.match(r"^\s+0x([0-9a-f]{16})\s+(\S+)\s*$", l)
    if m:
        syms.append((int(m.group(1), 16), m.group(2)))
syms.sort()
addrs = [a for a, n in syms]
IMAGEBASE = 0x140000000
for x in sys.argv[2:]:
    a = IMAGEBASE + int(x, 16)
    k = bisect.bisect_right(addrs, a) - 1
    print("%s -> %s + 0x%X" % (x, syms[k][1], a - syms[k][0]))
