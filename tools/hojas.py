"""Pasada sobre el C traducido: las funciones hoja puras (no llaman a nada, no tocan los registros conservados g_cs ni las
entradas implicitas g_ain, cortas) se copian como static inline (fi_RVA) en cada archivo que las llama, y esas llamadas directas
pasan a la copia. La tabla de despacho sigue apuntando a f_RVA. Motivo: en la Vita cada llamada cuesta ~100-250 ns
(tools/perfil_ver.py) y Math.Max/Min, Vector2.Length y parecidas se llaman decenas de miles de veces por frame.
Uso: python -I tools/hojas.py work/full work/full_hojas [max_lineas]"""
import os, re, shutil, sys

src, dst = sys.argv[1], sys.argv[2]
maxl = int(sys.argv[3]) if len(sys.argv) > 3 else 40
INI = re.compile(r'^uint64_t fa?_([0-9A-F]+)\((.*)\) \{$')   # f_X(X64_P) o fa_X(solo lo que lee)
LLAMA = re.compile(r'\bfa?_[0-9A-F]+\(')
PROHIBIDO = ('DISPATCH', 'TAILJMP', 'g_cs', 'g_ain', 'x64_', 'setjmp', 'X64_CATCH', 'H->', 'g_teb')

archivos = []
for d, _, fs in os.walk(src):
    for f in fs:
        if f.endswith('.c') and f != 'dispatch_table.c': archivos.append(os.path.join(d, f))
archivos.sort()

hojas = {}   # rva -> cuerpo (lineas)
for a in archivos:
    ls = open(a, encoding='latin-1').read().split('\n'); i = 0
    while i < len(ls):
        m = INI.match(ls[i])
        if not m: i += 1; continue
        j = i + 1
        while j < len(ls) and ls[j] != '}': j += 1
        cuerpo = ls[i + 1:j]
        texto = '\n'.join(cuerpo)
        if len(cuerpo) <= maxl and not LLAMA.search(texto) and not any(p in texto for p in PROHIBIDO):
            hojas[m.group(1)] = (m.group(2), cuerpo, ls[i].startswith('uint64_t fa_'))
        i = j + 1
print('hojas puras:', len(hojas))

USO = re.compile(r'\b(=|return )(fa?)_([0-9A-F]+)\(')
n_sitios = 0
if os.path.exists(dst): shutil.rmtree(dst)
for a in archivos:
    t = open(a, encoding='latin-1').read(); usadas = []
    def cambia(m):
        global n_sitios
        r = m.group(3)
        if r in hojas and (m.group(2) == 'fa') == hojas[r][2]:
            n_sitios += 1
            if r not in usadas: usadas.append(r)
            return m.group(1) + 'fi_' + r + '('
        return m.group(0)
    t2 = USO.sub(cambia, t)
    if usadas:
        cop = ''.join('static inline __attribute__((always_inline)) uint64_t fi_%s(%s) {\n%s\n}\n' % (r, hojas[r][0], '\n'.join(hojas[r][1])) for r in usadas)
        k = min(x for x in (t2.find('\nuint64_t f_'), t2.find('\nuint64_t fa_')) if x >= 0)   # tras las cabeceras y antes de la primera funcion
        t2 = t2[:k + 1] + cop + t2[k + 1:]
    o = os.path.join(dst, os.path.relpath(a, src)); os.makedirs(os.path.dirname(o), exist_ok=True)
    open(o, 'w', encoding='latin-1').write(t2)
shutil.copy(os.path.join(src, 'dispatch_table.c'), os.path.join(dst, 'dispatch_table.c'))
for f in os.listdir(src):
    if f.endswith('.h'): shutil.copy(os.path.join(src, f), os.path.join(dst, f))
print('llamadas cambiadas:', n_sitios)
