# Mide CPU por hilo y memoria de Carrion en el PC durante N segundos (fase 0).
# Uso: powershell -File medir_pc.ps1 [-Seg 20] [-Etiqueta titulo]
param([int]$Seg = 20, [string]$Etiqueta = "muestra")
$p = Get-Process Carrion -ErrorAction Stop
function Snap($p) { $h = @{}; foreach ($t in $p.Threads) { try { $h[$t.Id] = $t.TotalProcessorTime.TotalMilliseconds } catch {} }; $h }
$p.Refresh(); $a = Snap $p; $tot0 = $p.TotalProcessorTime.TotalMilliseconds; $t0 = Get-Date
$peakPriv = 0
for ($i = 0; $i -lt $Seg; $i++) { Start-Sleep 1; $p.Refresh(); if ($p.PrivateMemorySize64 -gt $peakPriv) { $peakPriv = $p.PrivateMemorySize64 } }
$p.Refresh(); $b = Snap $p; $tot1 = $p.TotalProcessorTime.TotalMilliseconds
$el = ((Get-Date) - $t0).TotalMilliseconds
$frames = $el / (1000.0 / 60)
"[$Etiqueta] {0:N1} s; proceso: {1:N1} ms de CPU por frame de 60 fps ({2:N0} % de un nucleo)" -f ($el / 1000), (($tot1 - $tot0) / $frames), (100 * ($tot1 - $tot0) / $el)
"Memoria privada pico {0:N0} MB, working set {1:N0} MB" -f ($peakPriv / 1MB), ($p.WorkingSet64 / 1MB)
$rows = foreach ($k in $b.Keys) { if ($a.ContainsKey($k)) { [pscustomobject]@{ Hilo = $k; MsPorFrame = [math]::Round(($b[$k] - $a[$k]) / $frames, 3); PctNucleo = [math]::Round(100 * ($b[$k] - $a[$k]) / $el, 1) } } }
$rows | Sort-Object MsPorFrame -Descending | Select-Object -First 8 | Format-Table -AutoSize | Out-String
