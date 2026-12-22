"""Anade contadores de instrucciones x64 (X64_BB) al C traducido, para el arnes de perfil (fase 3b).
Cada linea del cuerpo es una instruccion x64; se cuenta al entrar en cada bloque basico.
Uso: python -I tools/perfil_c.py work/full work/full_perfil"""
import multiprocessing, os, re, sys

# funciones que se pueden saltar con CARRION_SALTA=rva[,rva...] para identificar que dibuja o simula cada una y lo que ahorra
SALTA = set("""559230 405470 3F0D70 443530 62C290 535FA0 55C4A0 53F340 4058F0 62C600 3F1C00 3F1790 3E2C30 3F2290 4D2480 3F2710
66ED10 66EEF0 4BD920 3E47E0""".split())
CORTA = re.compile(r"\bgoto L_|\breturn\b|\bswitch\b")

def convierte(par):
    src, dst = par
    out = []; dentro = False; blo = []
    def cierra():
        if blo:
            out.append("  X64_BB(%d);\n" % len(blo)); out.extend(blo); blo.clear()
    for l in open(src, encoding="latin-1", newline="\n"):
        # solo la entrada de la funcion (sangria de 2): en las reescrituras a mano X64_ENTRY puede ir dentro de un bloque
        if "X64_ENTRY(0x" in l and not l.startswith("    "):
            dentro = True
            m = re.search(r"X64_ENTRY\(0x([0-9A-F]+)u", l)
            out.append(l.rstrip("\n") + (" if (x64_salta(0x%su)) return 0;\n" % m.group(1) if m.group(1) in SALTA else "\n")); continue
        if not dentro: out.append(l); continue
        if l.startswith("}"):
            cierra(); dentro = False; out.append(l)
        elif l.startswith("L_"):
            cierra(); out.append(l)
        elif re.match(r"  (X128|float|double) x\d+[=,;]", l): out.append(l)
        else:
            blo.append(l)
            if CORTA.search(l): cierra()
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    open(dst, "w", encoding="latin-1", newline="\n").writelines(out)

if __name__ == "__main__":
    a, b = sys.argv[1:3]; t = []
    for r, _, fs in os.walk(a):
        for f in fs:
            if f.endswith(".c"): s = os.path.join(r, f); t.append((s, os.path.join(b, os.path.relpath(s, a))))
    with multiprocessing.Pool(8) as p: p.map(convierte, t, 4)
    print("[perfil_c] %d archivos" % len(t))
