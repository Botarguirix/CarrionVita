# Prueba un nivel con la capa propia (runtime/win32mini.c) y resume el registro. Uso: probar_capa.ps1 -Nivel jungle [-Segundos 100] [-SinCapa]
param([string]$Nivel = "", [int]$Segundos = 100, [int]$Fps = 60, [switch]$SinCapa, [switch]$SinPaseo)
$R = "D:\Proyectos\CarrionVita"; $n = if ($Nivel) { $Nivel } else { "menu" }; $s = if ($SinCapa) { "win" } else { "capa" }
Remove-Item "$R\work\arnes\captura_*.bmp" -ErrorAction SilentlyContinue
$env:CARRION_FPS = "$Fps"; if (-not $SinCapa) { $env:CARRION_CAPA = "1" }; if ($Nivel -and -not $SinPaseo) { $env:CARRION_PASEO = "12" }
$a = @("-disablemods"); if ($Nivel) { $a += @("-level", $Nivel) }
& "$R\pc\probar_arnes.ps1" -Segundos $Segundos -ArgsJuego $a -Lineas 1 | Select-Object -First 1
$env:CARRION_FPS = $null; $env:CARRION_CAPA = $null; $env:CARRION_PASEO = $null
Copy-Item "$R\work\arnes\arnes.log" "$R\work\log_${n}_$s.txt"
Get-Content "$R\work\log_${n}_$s.txt" | Where-Object { $_ -match "FALTA|NO CABE|no abre|invalido|excepcion\]|error\]|NO CREADO|reserva " } | Select-Object -First 25
Get-Content "$R\work\log_${n}_$s.txt" | Where-Object { $_ -match "capturadas|paradas|^\[vigia|memoria:" } | Select-Object -Last 4
py -3.12 -I "$R\pc\mosaico.py" "$R\work\arnes" "$R\work\mont_${n}_$s.png"
