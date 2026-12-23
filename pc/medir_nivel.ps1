# Mide un nivel con el arnes de perfil. Deja perfil_<etiqueta>.txt y la ultima captura en work\arnes_perfil.
param([string]$Nivel = "nuclear", [string]$Etiqueta = $Nivel, [int]$Fps = 60, [double]$Paseo = -1, [string]$Ventana = "30:50", [int]$Limite = 120, [string]$Teclas = "", [string]$Salta = "", [switch]$GlNulo, [string]$Dir = "D:\Proyectos\CarrionVita\work\arnes_perfil", [string]$Exe = "C:\Program Files\GOG Galaxy\Games\CARRION\Carrion.exe")
$D = $Dir
$env:CARRION_FPS = "$Fps"; $env:CARRION_PERFIL = $Ventana; $env:CARRION_TECLAS = $Teclas
$env:CARRION_SALTA = $Salta; $env:CARRION_CAPA = "1"; $env:CARRION_USUARIO = "$D\usuario"   # partidas y ajustes aparte: nunca los reales del usuario
$env:CARRION_GLNULO = $(if ($GlNulo) { "1" } else { $null })   # sin dibujar: vale con la pantalla apagada
$env:CARRION_PASEO = $(if ($Paseo -ge 0) { "$Paseo" } else { $null })
Remove-Item "$D\perfil.txt", "$D\captura_*.bmp" -ErrorAction SilentlyContinue
$a = @("`"$Exe`"", "-disablemods"); if ($Nivel) { $a += @("-level", $Nivel) }
$p = Start-Process "$D\arnes.exe" -ArgumentList $a -WorkingDirectory $D -PassThru -RedirectStandardError "$D\stderr.txt" -WindowStyle Hidden
if (-not $p.WaitForExit($Limite * 1000)) { Stop-Process -Id $p.Id -Force; "[medir] cortado a los $Limite s" }
if (Test-Path "$D\perfil.txt") { Move-Item -Force "$D\perfil.txt" "$D\perfil_$Etiqueta.txt" } else { "[medir] sin perfil"; Get-Content "$D\arnes.log" -Tail 25 }
$c = Get-ChildItem "$D\captura_*.bmp" | Sort-Object Name | Select-Object -Last 1
if ($c) { py -3.12 -I -c "import sys;from PIL import Image;Image.open(sys.argv[1]).convert('RGB').resize((960,540)).save(sys.argv[2])" $c.FullName "$D\cap_$Etiqueta.png" }
