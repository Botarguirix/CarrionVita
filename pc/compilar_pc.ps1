# Compila el C traducido para x64 (arnes de PC) y enlaza pc\arnes.exe en work\arnes. Reanuda: salta .o hechos.
param([string]$Src = "D:\Proyectos\CarrionVita\work\full", [string]$Out = "D:\Proyectos\CarrionVita\work\arnes", [int]$Hilos = 8, [switch]$Limpiar, [switch]$Perfil)
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
if ($Limpiar) { Remove-Item -Recurse -Force $Out -ErrorAction SilentlyContinue }
New-Item -ItemType Directory -Force $Out | Out-Null
$flags = @("-O1", "-DX64_PTR64", "-DX64_THREADS", "-DX64_TRAZA", "-fno-strict-aliasing", "-ffp-contract=off", "-w", "-I", "D:\Proyectos\CarrionVita\tools", "-I", "D:\Proyectos\CarrionVita\tools\manual")
if ($env:X64_COMPRUEBA_PUNTEROS) { $flags += "-DX64_COMPRUEBA_PUNTEROS" }   # MP() avisa de cargas estrechadas que no son punteros
if ($env:X64_COMPRUEBA_MANUAL) { $flags += "-DX64_COMPRUEBA_MANUAL" }   # funciones de tools/manual: compara con la traducida
if ($Perfil) { $flags += "-DX64_PERFIL" }   # usar con -Src work\full_perfil (tools/perfil_c.py) y -Out work\arnes_perfil
$t0 = Get-Date
# objetos huerfanos (su .c ya no existe tras retraducir): fuera
$validos = @{}; Get-ChildItem $Src -Recurse -Filter *.c | ForEach-Object { $validos[(($_.Directory.Name) + "_" + $_.BaseName + ".o")] = 1 }
Get-ChildItem $Out -Filter *.o | Where-Object { -not $validos.ContainsKey($_.Name) } | ForEach-Object { "[pc] huerfano: $($_.Name)"; Remove-Item $_.FullName }
$fuentes = Get-ChildItem $Src -Recurse -Filter *.c | ForEach-Object {
    $o = Join-Path $Out (($_.Directory.Name) + "_" + $_.BaseName + ".o"); if (-not (Test-Path $o)) { [pscustomobject]@{ c = $_.FullName; o = $o } } }
"[pc] $(@($fuentes).Count) archivos pendientes"
$fuentes | ForEach-Object -Parallel {
    $err = & gcc @using:flags -c $_.c -o $_.o 2>&1
    if ($LASTEXITCODE -ne 0) { "[error] $($_.c): $($err | Select-Object -First 2)" }
} -ThrottleLimit $Hilos
"[pc] traducido compilado en {0:N1} min" -f ((Get-Date) - $t0).TotalMinutes
$P = "D:\Proyectos\CarrionVita"
& gcc @flags -O2 -c "$P\banco\x64rt.c" -o "$Out\x64rt.obj"
& gcc @flags -O2 -c "$P\pc\arnes.c" -o "$Out\arnes.obj"
& gcc @flags -O2 -c "$P\runtime\win32mini.c" -o "$Out\win32mini.obj"
& gcc @flags -O2 -c "$P\runtime\os_windows.c" -o "$Out\os_windows.obj"; & gcc @flags -O2 -c "$P\runtime\prueba_hilos.c" -o "$Out\prueba_hilos.obj"
& gcc -c "$P\pc\tramp.S" -o "$Out\tramp.obj"
$objs = (Get-ChildItem $Out -Filter *.o).FullName + @("$Out\x64rt.obj", "$Out\arnes.obj", "$Out\tramp.obj")
$objs | ForEach-Object { '"' + ($_ -replace '\\', '/') + '"' } | Set-Content "$Out\objs.rsp"
& gcc -municode "@$Out\objs.rsp" "$Out\win32mini.obj" "$Out\os_windows.obj" "$Out\prueba_hilos.obj" -lole32 -lshell32 -luuid -o "$Out\arnes.exe" "-Wl,--stack,268435456" "-Wl,-Map=$Out\arnes.map" 2>&1 | Select-Object -First 20
if (Test-Path "$Out\arnes.exe") { "[pc] enlazado: $((Get-Item "$Out\arnes.exe").Length) bytes" }
