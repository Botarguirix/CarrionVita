# Crea sce_sys (icono, pantalla de carga y LiveArea) con el arte de una carpeta privada. El arte no va en git ni en la VPK publica.
# uso: python tools/livearea.py [carpeta]   (por defecto work/livearea; escribe en <carpeta>/sce_sys)
import os, sys
from PIL import Image
D = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "work", "livearea")
S = os.path.join(D, "sce_sys"); L = os.path.join(S, "livearea", "contents"); os.makedirs(L, exist_ok=True)


def crea(origen, destino, tam, caja=None):
    im = Image.open(os.path.join(D, origen)).convert("RGB")
    if caja: im = im.crop(caja)
    if im.size != tam: im = im.resize(tam, Image.LANCZOS)
    # 8 bits con paleta completa: con otro formato la instalacion falla (0x8010113D)
    q = im.quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    p = q.getpalette()[:768]; q.putpalette(p + [0] * (768 - len(p))); q.save(destino, optimize=True, bits=8)
    r = Image.open(destino); b = open(destino, "rb").read(26)
    assert r.size == tam and r.mode == "P" and len(r.getpalette()) == 768 and b[24] == 8 and b[25] == 3, destino
    print("%-45s %dx%d %d KiB" % (os.path.relpath(destino, S), *tam, os.path.getsize(destino) // 1024))


crea("icono.png", os.path.join(S, "icon0.png"), (128, 128))
crea("portada_press_start.png", os.path.join(S, "pic0.png"), (960, 544))
# el titulo acaba antes de x=270 (a la derecha van los botones de la consola); la puerta tapa el centro
crea("fondo_laboratorio.png", os.path.join(L, "bg.png"), (840, 500), (0, 0, 914, 544))
# el boton Iniciar tapa y 121-153: la criatura va arriba
crea("fondo_criatura.png", os.path.join(L, "startup.png"), (280, 158), (160, 50, 820, 422))
with open(os.path.join(L, "template.xml"), "w", newline="\n") as f:
    f.write('<?xml version="1.0" encoding="utf-8"?>\n<livearea style="a1" format-ver="01.00" content-rev="1">\n  <livearea-background>\n    <image>bg.png</image>\n  </livearea-background>\n  <gate>\n    <startup-image>startup.png</startup-image>\n  </gate>\n</livearea>\n')
