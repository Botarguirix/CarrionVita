#!/usr/bin/env bash
# Instala y prueba en la Vita (dentro de WSL). Uso: probar.sh <vpk|-> <segundos> ["VAR=valor VAR=valor"] ["argumentos del juego"]
# Antes: vita_reserva.sh tomar <n> "Carrion Vita"; despues: soltar. Espera con la app abierta, la cierra y recoge el registro.
set -u
A="${LANZADOR:-$HOME/wsl-agent-seasalt.sh}"; VPK="$1"; SEG="$2"; ENT="${3:-}"; ARGS="${4:--disablemods}"   # por defecto la .62, la consola de Carrion
T=$(date +%H%M%S); OUT=/mnt/d/Proyectos/CarrionVita/work/medidas; mkdir -p "$OUT"; D=ux0:data/carrion; ID=CRRN00001; TMP=$(mktemp -d)
q() { "$A" "$@" 2>&1 | tail -c "${N:-160}"; echo; }
sube() { q fs upload --yes "$1" "$2.$T"; "$A" fs move "$2" "$D/viejo/$(basename "$2").$T" >/dev/null 2>&1; q fs move "$2.$T" "$2"; }   # subir encima no surte efecto
"$A" fs mkdir "$D" >/dev/null 2>&1; "$A" fs mkdir "$D/viejo" >/dev/null 2>&1
if [ "$VPK" != "-" ]; then echo "== instalar"; ok=0   # si la subida se corta, repetir la misma orden la continua; sin instalar no se mide (se mediria la version anterior)
  for i in 1 2 3 4; do r=$("$A" fs upload --yes "$VPK" "$D/viejo/app_$T.vpk" 2>&1) && { ok=1; break; }; echo "subida, intento $i: $(echo "$r" | tail -c 160)"; sleep 3; done
  [ $ok = 1 ] && { r=$("$A" app install --yes "$D/viejo/app_$T.vpk" --timeout 300 2>&1) || ok=0; echo "$r" | tail -c 160; echo; }
  case "$r" in *'"status":"error"'*) ok=0;; esac
  [ $ok = 1 ] || { echo "== PARO: el VPK no se ha instalado"; exit 1; }
fi
echo "== ajustes"; printf '%s\n' $ENT > "$TMP/entorno.txt"; echo "$ARGS" > "$TMP/argumentos.txt"; sube "$TMP/entorno.txt" "$D/entorno.txt"; sube "$TMP/argumentos.txt" "$D/argumentos.txt"
echo "== lanzar"; q app launch $ID; sleep "$SEG"
"$A" screen capture --output "$OUT/vita_$T.jpg" 2>&1 | tail -c 120; echo; echo "captura: vita_$T.jpg"
"$A" system snapshot 2>/dev/null | python3 -c "import json,sys; r=json.load(sys.stdin)['result']; print('primer plano:', r['foreground'])"
"$A" app close $ID >/dev/null 2>&1; sleep 3
q fs move "$D/registro.txt" "$D/viejo/registro_$T.txt"; q fs download "$D/viejo/registro_$T.txt" "$OUT/registro_$T.txt"
echo "== $OUT/registro_$T.txt"; cat "$OUT/registro_$T.txt"
