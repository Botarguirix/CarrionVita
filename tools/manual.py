"""Sustituye funciones traducidas por las escritas a mano en tools/manual/m<RVA>.c. La traducida se queda con el nombre
fa_<RVA>_trad (la manual la usa para lo raro) y el texto manual se anade al final de su mismo .c.
Un manual puede ademas insertar lineas en la traducida, con lineas "@parche antes|ancla|texto" o "@parche despues|ancla|texto"
(ancla = inicio de una linea de fa_<RVA>_trad que solo sale una vez). Se quitan y se vuelven a poner en cada pasada.
Uso: python3 -I tools/manual.py <dir del C traducido>   (X64C_SIN_MANUAL=1: no hace nada)"""
import os, re, sys
d = sys.argv[1]
if os.environ.get("X64C_SIN_MANUAL"): sys.exit(0)
man = os.path.join(os.path.dirname(os.path.abspath(__file__)), "manual")
pend = {}
for n in sorted(os.listdir(man)):
    m = re.fullmatch(r"m([0-9A-F]+)\.c", n)
    if m: pend[m.group(1)] = open(os.path.join(man, n), encoding="utf-8").read()
MP = " /*@parche %s*/"
def parchea(s, rva, txt):
    m = MP % rva; s = "".join(l for l in s.splitlines(True) if not l.rstrip("\n").endswith(m))
    ps = re.findall(r"^@parche (antes|despues)\|([^|]+)\|(.*)$", txt, re.M)
    if not ps: return s
    i = s.index(re.search(r"^uint64_t fa_%s_trad\(.*\) \{$" % rva, s, re.M).group(0)); j = s.index("\n}", i) + 3
    ls = s[i:j].split("\n")
    for donde, ancla, t in ps:
        k = [n for n, l in enumerate(ls) if l.startswith(ancla)]
        if len(k) != 1: sys.exit("manual: %s: el ancla %r sale %d veces" % (rva, ancla, len(k)))
        ls.insert(k[0] + (donde == "despues"), t + m)
    return s[:i] + "\n".join(ls) + s[j:]
for raiz, _, fs in os.walk(d):
    for f in fs:
        if not f.endswith(".c") or not pend: continue
        p = os.path.join(raiz, f); s = None
        for rva in list(pend):
            pat = re.compile(r"^(uint64_t fa_%s)(\(.*\) \{)$" % rva, re.M)
            if s is None:
                t = open(p, encoding="utf-8").read()
                if not any(("uint64_t fa_%s(" % r) in t or ("uint64_t fa_%s_trad(" % r) in t for r in pend): break
                s = t
            if re.search(r"^uint64_t fa_%s_trad\(.*\) \{$" % rva, s, re.M):   # ya estaba: se pone al dia el texto manual
                marca = "\n/* ---- manual: tools/manual/m%s.c ---- */\n" % rva; i = s.index(marca) + len(marca); j = s.find("\n/* ---- manual: ", i); j = len(s) if j < 0 else j
                txt = pend.pop(rva); print("manual: fa_%s ya estaba en %s%s" % (rva, os.path.relpath(p, d), "" if s[i:j] == txt else " (actualizada)")); s = parchea(s[:i] + txt + s[j:], rva, txt); continue
            if pat.search(s):
                txt = pend.pop(rva); s = pat.sub(lambda m: m.group(1) + m.group(2)[:-2] + ";\n" + m.group(1) + "_trad" + m.group(2), s, count=1) + "\n/* ---- manual: tools/manual/m%s.c ---- */\n" % rva + txt
                s = parchea(s, rva, txt)
                print("manual: fa_%s en %s" % (rva, os.path.relpath(p, d)))
        if s is not None and s != t:
            open(p, "w", encoding="utf-8", newline="").write(s); o = p[:-2] + ".o"
            if os.path.exists(o): os.remove(o)   # hay que recompilarlo
for rva in pend: print("manual: fa_%s no encontrada" % rva); sys.exit(1)
