# Compila para la Vita (ARM) todo el C traducido de Carrion. Uso: compilar_todo.ps1 [-Dir work\full] [-Hilos 8]
# Copia ~/carr/full de WSL a work\full, compila cada .c a .o (reanuda: salta los .o ya hechos) y suma tamaños.
param([string]$Dir = "D:\Proyectos\CarrionVita\work\full", [int]$Hilos = 8, [switch]$Copiar)
$ErrorActionPreference = "Continue"
if ($Copiar -or -not (Test-Path $Dir)) {
    wsl.exe -d Ubuntu --cd ~ -e bash -c "rm -rf /mnt/d/Proyectos/CarrionVita/work/full && cp -r ~/carr/full /mnt/d/Proyectos/CarrionVita/work/full"
}
Copy-Item D:\Proyectos\CarrionVita\tools\x64rt.h $Dir -Force
$env:PATH = "C:\vitasdk\bin;$env:PATH"
$t0 = Get-Date
$fuentes = Get-ChildItem $Dir -Recurse -Filter *.c | Where-Object { -not (Test-Path ($_.FullName -replace '\.c$', '.o')) }
"[compilar] $($fuentes.Count) archivos pendientes"
$fuentes | ForEach-Object -Parallel {
    $o = $_.FullName -replace '\.c$', '.o'
    $err = & arm-vita-eabi-gcc -O2 -mthumb -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ffp-contract=off -fno-strict-aliasing -w -I $using:Dir -c $_.FullName -o $o 2>&1
    if ($LASTEXITCODE -ne 0) { "[error] $($_.Name): $($err | Select-Object -First 3)" }
} -ThrottleLimit $Hilos
$objs = Get-ChildItem $Dir -Recurse -Filter *.o
$min = ((Get-Date) - $t0).TotalMinutes
"[compilar] objetos: $($objs.Count) de $((Get-ChildItem $Dir -Recurse -Filter *.c).Count) .c, {0:N1} min" -f $min
& arm-vita-eabi-size -t $objs.FullName | Select-Object -Last 1
