#!/usr/bin/env bash
# Traduce Carrion.exe entero (todas las funciones de .pdata) en N procesos. En WSL: ~/carr. Salida: ~/carr/full/pNN + dispatch_table.c
set -eu
N="${1:-8}"; T=/mnt/d/Proyectos/CarrionVita/tools
cd ~/carr; rm -rf full; mkdir -p full
rm -f dis_all.txt.extra; python3 -I $T/x64c.py --extra carrion.exe dis_all.txt
rm -f dis_all.txt.conv; python3 -I $T/x64c.py --conv carrion.exe dis_all.txt
python3 -I $T/x64c.py --catch carrion.exe dis_all.txt
rm -f dis_all.txt.args; [ -n "${X64C_SIN_ARGS:-}" ] || python3 -I $T/x64c.py --args carrion.exe dis_all.txt
BOUNDS=$(python3 -I - "$N" <<'PY'
import sys; sys.path.insert(0, "/mnt/d/Proyectos/CarrionVita/tools")
import x64c
n = int(sys.argv[1]); f = sorted(b for b, e in x64c.all_funcs(x64c.PE("carrion.exe"), "dis_all.txt")[0])
k = len(f) // n
print(" ".join("%X-%X" % (f[i * k], f[(i + 1) * k] if i < n - 1 else 0xFFFFFFFF) for i in range(n)))
PY
)
i=0
for r in $BOUNDS; do
  d=$(printf "full/p%02d" $i)
  ( python3 -I $T/x64c.py carrion.exe dis_all.txt $d rva:$r > $d.log 2>&1; echo "fin $d" ) &
  i=$((i+1))
done
wait
cat full/p*.log
# tabla de despacho unica (los rangos van en orden)
{ echo '#include "x64rt.h"'
  cat full/p*/dispatch_table.c | grep -h '^uint64_t f_'
  echo 'const struct x64_ent x64_table[] = {'
  cat full/p*/dispatch_table.c | grep -h '^  {0x'
  echo '};'
  echo "const unsigned x64_table_n = $(cat full/p*/dispatch_table.c | grep -c '^  {0x');"
} > full/dispatch_table.c
rm full/p*/dispatch_table.c
ls full/p*/*.c | wc -l; du -sh full
