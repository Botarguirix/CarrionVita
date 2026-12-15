#!/usr/bin/env bash
# Baja el volcado de caida mas reciente de la consola (dentro de WSL). Uso: volcado.sh <salida>
A="${LANZADOR:-$HOME/wsl-agent-61.sh}"
N=$("$A" fs list ux0:data | python3 -c "
import json,sys
e=[x for x in json.load(sys.stdin)['result']['entries'] if x['name'].startswith('psp2core') and x['name'].endswith('eboot.bin.psp2dmp')]
print(max(e,key=lambda x:x['modified'])['name'])")
rm -f "$1"; "$A" fs download "ux0:data/$N" "$1" >/dev/null 2>&1; echo "volcado $N"
