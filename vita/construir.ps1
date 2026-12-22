# Enlaza el anfitrion de la Vita y hace la VPK (uso privado: lleva codigo del juego). -Capa: sin el juego, solo para probar la capa.
param([switch]$Capa, [string]$Dir = "D:\Proyectos\CarrionVita\work\full")
$P = "D:\Proyectos\CarrionVita"; $O = "$P\work\vita"; New-Item -ItemType Directory -Force $O | Out-Null
$env:VITASDK = "C:/vitasdk"; $env:PATH = "C:\vitasdk\bin;$env:PATH"
$f = @("-O2", "-mthumb", "-mcpu=cortex-a9", "-mfpu=neon", "-mfloat-abi=hard", "-ffp-contract=off", "-fno-strict-aliasing", "-Wall", "-Wno-unused-function", "-I", "$P\banco")
$obj = @()
foreach ($c in "vita\main.c", "vita\nativas.c", "vita\fmod.c", "vita\kubridge.S", "vita\shader.c", "runtime\os_vita.c", "runtime\win32mini.c", "runtime\prueba_hilos.c", "banco\x64rt.c") {
    $s = "$O\$([IO.Path]::GetFileNameWithoutExtension($c)).o"; & arm-vita-eabi-gcc @f -c "$P\$c" -o $s; if ($LASTEXITCODE) { "[error] $c"; exit 1 }; $obj += $s
}
if ($Capa) { $n = "capa"; "#include `"x64rt.h`"`nconst struct x64_ent x64_table[1]; const unsigned x64_table_n = 0;" | Set-Content "$O\vacia.c"; & arm-vita-eabi-gcc @f -c "$O\vacia.c" -o "$O\vacia.o"; $obj += "$O\vacia.o" }
else { $n = "carrion"; $obj += Get-ChildItem $Dir -Recurse -Filter *.o | Sort-Object FullName | ForEach-Object FullName }
$obj | ForEach-Object { '"' + ($_ -replace '\\', '/') + '"' } | Set-Content "$O\$n.rsp"
# vita-elf-create corrompe su memoria (0xC0000374) con algunas disposiciones del ELF: se reintenta con otro relleno en .text
$hecho = $false; $base = Get-Content "$O\$n.rsp"
foreach ($rel in 0, 4096, 8192, 12288, 20480, 36864) {
    $lin = $base; if ($rel) { "__attribute__((used)) void relleno_f(void) { __asm__(`".space $rel`"); }" | Set-Content "$O\relleno.c"; & arm-vita-eabi-gcc @f -c "$O\relleno.c" -o "$O\relleno.o"; $lin += '"' + ("$O\relleno.o" -replace '\\', '/') + '"' }
    $lin | Set-Content "$O\$n.rsp"
    & arm-vita-eabi-gcc "-Wl,-q" "-Wl,-Map=$O\$n.map" -o "$O\$n.elf" "@$O\$n.rsp" -lvitaGL -lvitashark -lSceShaccCgExt -lmathneon -ltaihen_stub -lSceShaccCg_stub -lSceKernelDmacMgr_stub -lSceGxm_stub -lSceDisplay_stub -lSceCommonDialog_stub -lSceSysmodule_stub -lSceCtrl_stub -lSceAudio_stub -lSceTouch_stub -lSceAppMgr_stub -lSceVshBridge_stub -lScePower_stub -lSceRtc_stub -lSceLibKernel_stub -lSceKernelThreadMgr_stub -lSceSysmem_stub -lSceIofilemgr_stub -lstdc++ -lm 2>&1 | Select-Object -First 20
    if ($LASTEXITCODE) { "[error] enlace"; exit 1 }
    & vita-elf-create "$O\$n.elf" "$O\$n.velf" | Out-File "$O\$n.velf.log"; if (-not $LASTEXITCODE) { $hecho = $true; break }
    "[construir] vita-elf-create fallo con relleno $rel; otro intento"
}
if (-not $hecho) { "[error] velf"; exit 1 }
& arm-vita-eabi-size "$O\$n.elf"
& vita-make-fself -c -a 0x2808000000000000 "$O\$n.velf" "$O\eboot.bin"; if ($LASTEXITCODE) { "[error] fself"; exit 1 }
& vita-mksfoex -s APP_VER=00.01 -s TITLE_ID=CRRN00001 -d ATTRIBUTE2=12 "Carrion (pruebas)" "$O\param.sfo"
# LiveArea: solo si existe el arte privado (tools/livearea.py lo crea en work\livearea\sce_sys)
$la = @(); $A = "$P\work\livearea\sce_sys"
if (-not $Capa -and (Test-Path "$A\icon0.png")) { foreach ($x in "icon0.png", "pic0.png", "livearea/contents/bg.png", "livearea/contents/startup.png", "livearea/contents/template.xml") { $la += "-a", "$A/$x=sce_sys/$x" } }
& vita-pack-vpk -s "$O\param.sfo" -b "$O\eboot.bin" @la "$O\$n.vpk"; if ($LASTEXITCODE) { "[error] vpk"; exit 1 }
"[construir] $n.vpk {0:N1} MiB" -f ((Get-Item "$O\$n.vpk").Length / 1MB)
