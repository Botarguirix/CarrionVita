# Retraduce el juego entero en WSL, copia solo los .c que cambiaron (borrando su .o del arnes) y recompila el arnes.
$ErrorActionPreference = "Continue"
$j = Start-Job { wsl.exe -d Ubuntu --cd ~ -e bash -c 'bash /mnt/d/Proyectos/CarrionVita/tools/traducir_todo.sh 8 > /tmp/trad.log 2>&1; grep -h "unimpl" /tmp/trad.log | head -0; W=/mnt/d/Proyectos/CarrionVita/work/full; A=/mnt/d/Proyectos/CarrionVita/work/arnes; n=0; for f in $(cd $W && find . -name "*.c"); do [ -f ~/carr/full/$f ] || rm -f $W/$f; done; for f in $(cd ~/carr/full && find . -name "*.c"); do if ! cmp -s ~/carr/full/$f $W/$f; then mkdir -p $(dirname $W/$f); cp ~/carr/full/$f $W/$f; d=$(basename $(dirname $f)); [ "$d" = "." ] && d=full; rm -f $A/${d}_$(basename ${f%.c}).o; n=$((n+1)); fi; done; echo "[retraducir] archivos cambiados: $n"' }
Wait-Job $j -Timeout 600 | Out-Null; Receive-Job $j
& D:\Proyectos\CarrionVita\pc\compilar_pc.ps1 2>&1 | ForEach-Object { if ($_.Length -gt 300) { $_.Substring(0, 300) } else { $_ } }
