# Recompila solo el arnes (arnes.c, x64rt.c, tramp.S) y reenlaza.
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"; $O = "D:\Proyectos\CarrionVita\work\arnes"; $P = "D:\Proyectos\CarrionVita"
$f = @("-O2", "-DX64_PTR64", "-DX64_THREADS", "-DX64_TRAZA", "-w", "-I", "$P\tools")
& gcc @f -c "$P\pc\arnes.c" -o "$O\arnes.obj"; & gcc @f -c "$P\banco\x64rt.c" -o "$O\x64rt.obj"; & gcc @f -c "$P\runtime\win32mini.c" -o "$O\win32mini.obj"; & gcc @f -c "$P\runtime\os_windows.c" -o "$O\os_windows.obj"; & gcc @f -c "$P\runtime\prueba_hilos.c" -o "$O\prueba_hilos.obj"; & gcc -c "$P\pc\tramp.S" -o "$O\tramp.obj"
& gcc -municode "@$O\objs.rsp" "$O\win32mini.obj" "$O\os_windows.obj" "$O\prueba_hilos.obj" -lole32 -lshell32 -luuid -o "$O\arnes.exe" "-Wl,--stack,268435456" "-Wl,-Map=$O\arnes.map" 2>&1 | Select-Object -First 10
