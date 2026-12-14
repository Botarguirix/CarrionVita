# Recompila solo el arnes (arnes.c, x64rt.c, tramp.S) y reenlaza.
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"; $O = "D:\Proyectos\CarrionVita\work\arnes"; $P = "D:\Proyectos\CarrionVita"
$f = @("-O2", "-DX64_PTR64", "-DX64_THREADS", "-DX64_TRAZA", "-w", "-I", "$P\tools")
& gcc @f -c "$P\pc\arnes.c" -o "$O\arnes.obj"; & gcc @f -c "$P\banco\x64rt.c" -o "$O\x64rt.obj"; & gcc -c "$P\pc\tramp.S" -o "$O\tramp.obj"
& gcc -municode "@$O\objs.rsp" -o "$O\arnes.exe" "-Wl,--stack,268435456" "-Wl,-Map=$O\arnes.map" 2>&1 | Select-Object -First 10
