# Ejecuta el arnes de PC con un limite de tiempo y muestra el final del registro. Solo detiene el proceso que lanza.
param([int]$Segundos = 60, [string]$Juego = "C:\Program Files (x86)\Steam\steamapps\common\Carrion\Carrion.exe", [string[]]$ArgsJuego = @("-disablemods"), [int]$Lineas = 40)
$D = "D:\Proyectos\CarrionVita\work\arnes"
$p = Start-Process -FilePath "$D\arnes.exe" -ArgumentList (@("`"$Juego`"") + $ArgsJuego) -WorkingDirectory $D -PassThru -RedirectStandardError "$D\stderr.txt" -WindowStyle Hidden
$fin = $p.WaitForExit($Segundos * 1000)
if (-not $fin) { Stop-Process -Id $p.Id -Force; "[probar] cortado a los $Segundos s (pid $($p.Id))" } else { "[probar] salio con codigo $($p.ExitCode)" }
"[probar] registro: $((Get-Content "$D\arnes.log").Count) lineas"
Get-Content "$D\arnes.log" | Select-Object -Last $Lineas
