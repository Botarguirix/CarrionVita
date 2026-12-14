"""Descomprime un .xnb de MonoGame (LZ4, flag 0x40) y, si es un Effect (MGFX), extrae los shaders GLSL.
Uso: python -I xnb.py ARCHIVO.xnb CARPETA_SALIDA
Todo lo extraido deriva del juego: solo en work/.
"""
import os, struct, sys


def lz4_block(src, out_size):
    dst = bytearray(); i = 0; n = len(src)
    while i < n and len(dst) < out_size:
        tok = src[i]; i += 1
        lit = tok >> 4
        if lit == 15:
            while True:
                b = src[i]; i += 1; lit += b
                if b != 255: break
        dst += src[i:i + lit]; i += lit
        if i >= n or len(dst) >= out_size: break
        off = src[i] | (src[i + 1] << 8); i += 2
        ml = tok & 15
        if ml == 15:
            while True:
                b = src[i]; i += 1; ml += b
                if b != 255: break
        ml += 4
        st = len(dst) - off
        for k in range(ml): dst.append(dst[st + k])
    return bytes(dst)


def read_xnb(path):
    d = open(path, "rb").read()
    assert d[:3] == b"XNB", path
    flags = d[5]
    if flags & 0x40:
        usize = struct.unpack_from("<I", d, 10)[0]
        return lz4_block(d[14:], usize)
    if flags & 0x80: raise SystemExit("LZX no soportado")
    return d[10:]


def r7(b, p):
    v = s = 0
    while True:
        x = b[p]; p += 1; v |= (x & 0x7F) << s; s += 7
        if not x & 0x80: return v, p


def main():
    body = read_xnb(sys.argv[1])
    out = sys.argv[2]; os.makedirs(out, exist_ok=True)
    nread, p = r7(body, 0)
    readers = []
    for _ in range(nread):
        ln, p = r7(body, p); readers.append(body[p:p + ln].decode()); p += ln + 4
    print("readers:", readers)
    open(os.path.join(out, "body.bin"), "wb").write(body)
    i = body.find(b"MGFX")
    if i < 0: return
    ver = body[i + 4]
    print("MGFX version", ver)
    # Buscar fuentes GLSL dentro del efecto (texto con 'void main')
    k = 0; idx = 0
    while True:
        j = body.find(b"void main", k)
        if j < 0: break
        st = j
        while st > 0 and 9 <= body[st - 1] < 127 or (st > 0 and body[st - 1] in (10, 13)): st -= 1
        en = body.find(b"\0", j)
        if en < 0: en = len(body)
        # el final del texto: ultimo '}' antes de bytes no imprimibles
        e2 = j
        while e2 < len(body) and (32 <= body[e2] < 127 or body[e2] in (9, 10, 13)): e2 += 1
        src = body[st:e2].decode("latin1")
        kind = "ps" if "gl_FragColor" in src or "gl_FragData" in src or "ps_" in src[:200] else "vs"
        fn = os.path.join(out, "shader%02d_%s.glsl" % (idx, kind))
        open(fn, "w").write(src); print(fn, len(src)); idx += 1
        k = e2


if __name__ == "__main__":
    main()
