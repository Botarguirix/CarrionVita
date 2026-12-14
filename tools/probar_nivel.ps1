# Arranca Carrion con un autoexec.cgs de prueba, espera, muestrea y lo cierra. Restaura el autoexec original siempre.
# Uso: probar_nivel.ps1 -Script 'Load("nuclear");' [-Espera 60] [-Muestreo 30] [-Etiqueta x]
param([string]$Script = "LoadMenu();", [string]$GameArgs = "", [int]$Espera = 60, [int]$Muestreo = 30, [string]$Etiqueta = "prueba")
$g = 'C:\Program Files (x86)\Steam\steamapps\common\Carrion'
$ae = "$g\Content\General\autoexec.cgs"
$orig = 'D:\Proyectos\CarrionVita\work\respaldo_partidas\autoexec.cgs.orig'
$log = "$env:USERPROFILE\AppData\LocalLow\Phobia\Carrion\gamelog.txt"
$out = "D:\Proyectos\CarrionVita\work\medidas"; New-Item -ItemType Directory -Force $out | Out-Null
try {
    Set-Content -Path $ae -Value $Script -NoNewline -Encoding ASCII
    if ($GameArgs) { Start-Process "C:\Program Files (x86)\Steam\steam.exe" -ArgumentList (@("-applaunch", "953490") + ($GameArgs -split " ")) } else { Start-Process "steam://rungameid/953490" }
    $p = $null; for ($i = 0; $i -lt 60 -and -not $p; $i++) { Start-Sleep 2; $p = Get-Process Carrion -ErrorAction SilentlyContinue }
    if (-not $p) { "no arranco"; return }
    Start-Sleep $Espera
    if ($p.HasExited) { "el juego se cerro"; Get-Content $log -Tail 30; return }
    & D:\Proyectos\CarrionVita\work\captura.exe $p.Id "$out\cap_$Etiqueta.bmp"
    py -3.12 -I -c "import sys;from PIL import Image;Image.open(sys.argv[1]).save(sys.argv[2])" "$out\cap_$Etiqueta.bmp" "$out\cap_$Etiqueta.png"
    if ($Muestreo -gt 0) {
        & D:\Proyectos\CarrionVita\work\muestreo.exe $p.Id $Muestreo "$out\rips_$Etiqueta.txt" | Tee-Object "$out\muestreo_$Etiqueta.txt"
        & D:\Proyectos\CarrionVita\tools\medir_pc.ps1 -Seg 10 -Etiqueta $Etiqueta | Tee-Object -Append "$out\muestreo_$Etiqueta.txt"
    }
    $p.Refresh(); $p.CloseMainWindow() | Out-Null; Start-Sleep 6
    if (-not $p.HasExited) { Stop-Process -Id $p.Id }
} finally {
    Copy-Item $orig $ae -Force
}
Copy-Item $log "$out\gamelog_$Etiqueta.txt" -Force
Get-Content $log -Tail 25
