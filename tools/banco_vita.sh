#!/usr/bin/env bash
# Instala y ejecuta el banco de la fase 0 en la Vita (dentro de WSL). Uso: banco_vita.sh [lanzador] [etiqueta]
# Antes: vita_reserva.sh tomar <ip> "Carrion Vita" "banco"; despues: soltar.
set -u
A="${1:-$HOME/wsl-agent-momodora41.sh}"; TAG="${2:-$(date +%H%M%S)}"
VPK="${VPK:-/mnt/d/Proyectos/CarrionVita/work/build_banco/carrionbench.vpk}"
OUT=/mnt/d/Proyectos/CarrionVita/work/medidas; mkdir -p "$OUT"
D=ux0:data/carrionbench
echo "== consola"; $A system snapshot | python3 -c "import json,sys; r=json.load(sys.stdin)['result']; print('ip', r['wifi']['ip_address'], '| modelo', r['model_identity']['name'], '| primer plano', r['foreground']['kind'], r['foreground']['title_id'], '| bateria', r['battery_percent']['value'])"
$A fs mkdir "$D" | tail -c 120; echo
echo "== subir";   $A fs upload --yes "$VPK" "$D/banco_$TAG.vpk" | tail -c 160; echo
echo "== instalar"; $A app install --yes "$D/banco_$TAG.vpk" --timeout 120 | tail -c 200; echo
echo "== lanzar";  $A app launch CRRB00001 | tail -c 160; echo
sleep 40
echo "== captura"; $A screen capture --output "$OUT/vita_banco_$TAG.jpg" | tail -c 120; echo
$A app close CRRB00001 >/dev/null 2>&1; sleep 3
$A fs move "$D/banco.log" "$D/banco_$TAG.log" | tail -c 100; echo
$A fs download "$D/banco_$TAG.log" "$OUT/vita_banco_$TAG.log" | tail -c 140; echo
echo "== log"; cat "$OUT/vita_banco_$TAG.log"
