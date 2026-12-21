"""Genera la VPK de Carrion para la PS Vita y sus datos a partir de TU copia de GOG. No descarga nada, no instala nada y no
modifica la carpeta del juego. Todo queda en work/convertir/ y el resultado en work/para_la_vita/.
Uso: CONVERTIR.bat [carpeta del juego]   (o: python tools/convertir.py [carpeta] [--hilos N] [--solo-traducir])
La VPK que sale lleva codigo traducido del juego: es solo para ti, no se comparte."""
import argparse, glob, hashlib, os, re, shutil, subprocess, sys, tarfile, time
from concurrent.futures import ThreadPoolExecutor, as_completed

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T, W, SALIDA = os.path.join(RAIZ, "tools"), os.path.join(RAIZ, "work", "convertir"), os.path.join(RAIZ, "work", "para_la_vita")
SHA = "f905dce8c33a9bd9fa7dc944301c2c2f2ad04cdea25d263e4aebc9c34cbb4088"
GOG = "1785384169"
VERSION, APP_VER = "0.1.0-alpha", "00.10"
PARTES = 8                       # fijo: el reparto decide que hay en cada archivo C
LIBS = ("vitaGL vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub SceKernelDmacMgr_stub SceGxm_stub SceDisplay_stub "
        "SceCommonDialog_stub SceSysmodule_stub SceCtrl_stub SceAudio_stub SceTouch_stub SceAppMgr_stub SceVshBridge_stub ScePower_stub "
        "SceRtc_stub SceLibKernel_stub SceKernelThreadMgr_stub SceSysmem_stub SceIofilemgr_stub stdc++ m").split()
ARM = "-O2 -mthumb -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ffp-contract=off -fno-strict-aliasing".split()
FUENTES = ("vita/main.c vita/nativas.c vita/fmod.c vita/kubridge.S vita/shader.c runtime/os_vita.c runtime/win32mini.c "
           "runtime/prueba_hilos.c banco/x64rt.c").split()
EXE = ".exe" if os.name == "nt" else ""


def di(s): print(s, flush=True)
def fallo(s): di("\n[ERROR] " + s); sys.exit(1)
def paso(n, s): di("\n[%d/6] %s" % (n, s))

def corre(args, que, **k):
    r = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", **k)
    with open(os.path.join(W, "convertir.log"), "a", encoding="utf-8") as f: f.write("\n$ %s\n%s\n" % (" ".join(args), r.stdout))
    if r.returncode: fallo("%s (codigo %d)\n%s\nRegistro completo: %s" % (que, r.returncode, r.stdout[-1500:], os.path.join(W, "convertir.log")))
    return r.stdout

def resumen(rutas):
    h = hashlib.sha256()
    for p in rutas: h.update(open(p, "rb").read().replace(b"\r\n", b"\n"))
    return h.hexdigest()


def herramientas():
    sdk = os.environ.get("VITASDK") or next((d for d in ("C:/vitasdk", "/usr/local/vitasdk") if os.path.isdir(d)), "")
    gcc = os.path.join(sdk, "bin", "arm-vita-eabi-gcc" + EXE)
    if not os.path.exists(gcc): fallo("No encuentro VitaSDK. Instalalo (https://vitasdk.org) y define la variable VITASDK con su carpeta.")
    os.environ["VITASDK"] = sdk; os.environ["PATH"] = os.path.join(sdk, "bin") + os.pathsep + os.environ["PATH"]
    faltan = [l for l in LIBS if not os.path.exists(os.path.join(sdk, "arm-vita-eabi", "lib", "lib%s.a" % l))]
    if faltan: fallo("A VitaSDK le faltan librerias: %s\nSe instalan con vdpm (install-all.sh)." % ", ".join(faltan))
    for od in [shutil.which("objdump"), "C:/msys64/ucrt64/bin/objdump.exe", "C:/msys64/mingw64/bin/objdump.exe"]:
        if od and os.path.exists(od) and "pei-x86-64" in subprocess.run([od, "-i"], capture_output=True, text=True).stdout: break
    else: fallo("No encuentro un objdump que lea programas de Windows de 64 bits.\nEn Windows: MSYS2 (https://www.msys2.org) y, en su consola UCRT64: pacman -S mingw-w64-ucrt-x86_64-binutils")
    di("  VitaSDK: %s\n  objdump: %s" % (sdk, od)); return od


def copia_del_juego(dada):
    if dada: dada = dada.strip().strip('"')      # "D:\carpeta\" llega con la comilla pegada
    sitios = [dada] if dada else []
    if not dada and os.name == "nt":
        import winreg
        for r in (r"SOFTWARE\WOW6432Node\GOG.com\Games\\" + GOG, r"SOFTWARE\GOG.com\Games\\" + GOG):
            try:
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r.replace("\\\\", "\\")) as k: sitios.append(winreg.QueryValueEx(k, "path")[0])
            except OSError: pass
        sitios += [r"C:\Program Files\GOG Galaxy\Games\CARRION", r"C:\Program Files (x86)\GOG Galaxy\Games\CARRION", r"C:\GOG Games\CARRION"]
    j = next((s for s in sitios if os.path.exists(os.path.join(s, "Carrion.exe"))), None)
    if not j:
        if dada or not sys.stdin.isatty(): fallo("No encuentro Carrion.exe. Indica la carpeta de tu copia de GOG: CONVERTIR.bat \"D:\\Juegos\\CARRION\"")
        j = input("  Carpeta de tu copia de GOG de Carrion: ").strip().strip('"')
        if not os.path.exists(os.path.join(j, "Carrion.exe")): fallo("Ahi no esta Carrion.exe.")
    if os.path.exists(os.path.join(j, "steam_api64.dll")):
        fallo("Esa es la copia de Steam, que necesita el cliente de Steam para arrancar. Este proyecto no se salta esa comprobacion:\nhace falta la copia de GOG, que se vende sin DRM.")
    if not glob.glob(os.path.join(j, "goggame-%s.*" % GOG)): fallo("Esa carpeta no parece una instalacion de GOG (falta goggame-%s.*)." % GOG)
    h = hashlib.sha256(open(os.path.join(j, "Carrion.exe"), "rb").read()).hexdigest()
    if h != SHA: fallo("Carrion.exe no es la version admitida (1.0.5).\n  esperado: %s\n  el tuyo: %s\nLa traduccion depende de esa version exacta. Actualiza el juego en GOG." % (SHA, h))
    for d in ("Content", "DLC"):
        if not os.path.isdir(os.path.join(j, d)): fallo("A tu copia le falta la carpeta %s. Verifica o repara la instalacion en GOG Galaxy." % d)
    di("  %s\n  Carrion.exe 1.0.5: correcto" % j); return j


def traduce(juego, objdump):
    """Desensambla, traduce a C en PARTES procesos, copia las funciones hoja en sus llamadas y pone las escritas a mano."""
    c, marca = os.path.join(W, "c"), os.path.join(W, "c.hecho")
    x64c = os.path.join(T, "x64c.py")
    clave = resumen([os.path.join(T, x) for x in ("x64c.py", "hojas.py", "manual.py", "x64rt.h")] + sorted(glob.glob(os.path.join(T, "manual", "m*.c"))))
    if os.path.exists(marca) and open(marca).read() == clave: di("  ya estaba hecho"); return c
    for k in list(os.environ):
        if k.startswith("X64C_"): del os.environ[k]
    if os.path.exists(marca): os.remove(marca)
    exe, dis, bruto = os.path.join(W, "carrion.exe"), os.path.join(W, "dis_all.txt"), os.path.join(W, "c0")
    for d in (c, bruto): shutil.rmtree(d, ignore_errors=True)
    shutil.copyfile(os.path.join(juego, "Carrion.exe"), exe)
    di("  desensamblando...")
    with open(dis, "w") as f:
        if subprocess.run([objdump, "-d", "-M", "intel", "--no-show-raw-insn", exe], stdout=f).returncode: fallo("objdump no pudo leer Carrion.exe")
    py = [sys.executable, "-I", x64c]
    for m in ("extra", "conv", "catch", "args"):
        if os.path.exists(dis + "." + m): os.remove(dis + "." + m)
    for m, s in (("extra", "buscando funciones"), ("conv", "convenciones de llamada"), ("catch", "excepciones"), ("args", "argumentos")):
        di("  %s..." % s); corre(py + ["--" + m, exe, dis], "analisis --" + m)
    sys.path.insert(0, T); import x64c as X
    fs = sorted(b for b, e in X.all_funcs(X.PE(exe), dis)[0]); k = len(fs) // PARTES
    lim = ["%X-%X" % (fs[i * k], fs[(i + 1) * k] if i < PARTES - 1 else 0xFFFFFFFF) for i in range(PARTES)]
    di("  traduciendo %d funciones..." % len(fs)); os.makedirs(bruto)
    dirs = [os.path.join(bruto, "p%02d" % i) for i in range(PARTES)]
    with ThreadPoolExecutor(PARTES) as p: list(p.map(lambda a: corre(py + [exe, dis, a[0], "rva:" + a[1]], "traduccion"), zip(dirs, lim)))
    pro, ent = [], []
    for d in dirs:
        t = os.path.join(d, "dispatch_table.c")
        with open(t) as f:
            for l in f: (pro if l.startswith("uint64_t f_") else ent if l.startswith("  {0x") else []).append(l)
        os.remove(t)
    with open(os.path.join(bruto, "dispatch_table.c"), "w", newline="\n") as f:
        f.write('#include "x64rt.h"\n' + "".join(pro) + "const struct x64_ent x64_table[] = {\n" + "".join(ent) + "};\nconst unsigned x64_table_n = %d;\n" % len(ent))
    corre([sys.executable, "-I", os.path.join(T, "hojas.py"), bruto, c], "hojas"); corre([sys.executable, "-I", os.path.join(T, "manual.py"), c], "funciones manuales")
    shutil.copyfile(os.path.join(T, "x64rt.h"), os.path.join(c, "x64rt.h")); shutil.rmtree(bruto, ignore_errors=True)
    with open(marca, "w") as f: f.write(clave)
    di("  %d funciones traducidas" % len(ent)); return c


def compila(args, o):
    """A un nombre provisional: si se corta, no queda un .o a medias que parezca bueno."""
    r = subprocess.run(["arm-vita-eabi-gcc"] + args + ["-o", o + ".tmp"], capture_output=True, text=True, errors="replace")
    if r.returncode: return r.stderr[-1500:] or "codigo %d" % r.returncode
    os.replace(o + ".tmp", o); return None


def compila_juego(c, hilos):
    src = sorted(glob.glob(os.path.join(c, "**", "*.c"), recursive=True)); pend = [s for s in src if not os.path.exists(s[:-2] + ".o")]
    pend.sort(key=os.path.getsize, reverse=True); t0 = time.time()
    di("  %d archivos (%d ya hechos), %d a la vez. Es lo mas largo; si lo cortas, continua donde iba." % (len(src), len(src) - len(pend), hilos))
    with ThreadPoolExecutor(hilos) as p:
        fut = {p.submit(compila, ARM + ["-w", "-I", c, "-c", s], s[:-2] + ".o"): s for s in pend}
        for n, f in enumerate(as_completed(fut), 1):
            if f.result():
                for g in fut: g.cancel()
                fallo("No compila %s\n%s" % (fut[f], f.result()))
            if n % 10 == 0 or n == len(pend): di("  %d de %d, %d min" % (n, len(pend), (time.time() - t0) / 60))
    return [s[:-2] + ".o" for s in src]


def enlaza(objs):
    o = os.path.join(W, "vita"); os.makedirs(o, exist_ok=True); prop = []
    for f in FUENTES:
        d = os.path.join(o, os.path.splitext(os.path.basename(f))[0] + ".o"); prop.append(d)
        e = compila(ARM + ["-Wno-unused-function", "-w", "-I", os.path.join(RAIZ, "banco"), "-c", os.path.join(RAIZ, f)], d)
        if e: fallo("No compila %s\n%s" % (f, e))
    elf, velf, rsp = (os.path.join(o, "carrion." + x) for x in ("elf", "velf", "rsp"))
    # vita-elf-create falla (0xC0000374) con algunas disposiciones del ELF: se reintenta con otro relleno en .text
    for rel in (0, 4096, 8192, 12288, 20480, 36864):
        todo = prop + objs
        if rel:
            r = os.path.join(o, "relleno.c")
            with open(r, "w") as f: f.write('__attribute__((used)) void relleno_f(void) { __asm__(".space %d"); }\n' % rel)
            compila(ARM + ["-c", r], r[:-2] + ".o"); todo = todo + [r[:-2] + ".o"]
        with open(rsp, "w") as f: f.writelines('"%s"\n' % x.replace("\\", "/") for x in todo)
        corre(["arm-vita-eabi-gcc", "-Wl,-q", "-o", elf, "@" + rsp] + ["-l" + l for l in LIBS], "enlace")
        if os.path.exists(velf): os.remove(velf)
        if subprocess.run(["vita-elf-create", elf, velf], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0: break
        di("  vita-elf-create fallo con relleno %d; otro intento" % rel)
    else: fallo("vita-elf-create falla con todos los rellenos.")
    eb, sfo, vpk = os.path.join(o, "eboot.bin"), os.path.join(o, "param.sfo"), os.path.join(SALIDA, "carrion.vpk")
    corre(["vita-make-fself", "-c", "-a", "0x2808000000000000", velf, eb], "vita-make-fself")
    corre(["vita-mksfoex", "-s", "APP_VER=" + APP_VER, "-s", "TITLE_ID=CRRN00001", "-d", "ATTRIBUTE2=12", "Carrion", sfo], "vita-mksfoex")
    if os.path.exists(vpk): os.remove(vpk)
    corre(["vita-pack-vpk", "-s", sfo, "-b", eb, vpk], "vita-pack-vpk"); di("  carrion.vpk: %.1f MiB" % (os.path.getsize(vpk) / 1048576)); return vpk


def datos(juego):
    d = os.path.join(SALIDA, "carrion"); os.makedirs(d, exist_ok=True)
    def limpia(i): i.uid = i.gid = 0; i.uname = i.gname = ""; return i
    todo = [os.path.relpath(os.path.join(r, f), juego).replace("\\", "/") for raiz in ("Content", "DLC") for r, _, fs in os.walk(os.path.join(juego, raiz)) for f in fs]
    audio = [f for f in todo if f.startswith("Content/Audio/")]
    for nom, fs in (("datos", ["Carrion.exe"] + [f for f in todo if f not in set(audio)]), ("audio", audio)):
        with tarfile.open(os.path.join(d, nom + ".tar"), "w", format=tarfile.USTAR_FORMAT) as t:
            for f in sorted(fs): t.add(os.path.join(juego, f), f, filter=limpia)
        di("  %s.tar: %d archivos" % (nom, len(fs)))
    for n, s in (("entorno.txt", "CARRION_SINSONIDO=1\n"), ("argumentos.txt", "-disablemods\n")):
        with open(os.path.join(d, n), "w", newline="\n") as f: f.write(s)
    with open(os.path.join(SALIDA, "LEEME.txt"), "w", encoding="utf-8", newline="\r\n") as f:
        f.write("Carrion para PS Vita %s\n\n1. Instala carrion.vpk con VitaShell.\n2. Copia la carpeta carrion a ux0:data/ (queda ux0:data/carrion/datos.tar, etc.).\n"
                "3. Abre el juego. La primera vez desempaqueta los datos.\n\nHace falta libshacccg.suprx en ur0:data/.\n"
                "Lleva codigo y datos de tu copia de Carrion: es solo para ti. No lo compartas.\n" % VERSION)


def main():
    a = argparse.ArgumentParser(); a.add_argument("juego", nargs="?"); a.add_argument("--hilos", type=int, default=os.cpu_count() or 4)
    a.add_argument("--solo-traducir", action="store_true"); a = a.parse_args()
    if sys.version_info < (3, 10): fallo("Hace falta Python 3.10 o posterior.")
    os.makedirs(W, exist_ok=True); os.makedirs(SALIDA, exist_ok=True)
    di("Carrion para PS Vita %s. Solo para uso personal, con tu copia legal de GOG." % VERSION)
    paso(1, "Herramientas"); od = herramientas()
    paso(2, "Tu copia del juego"); juego = copia_del_juego(a.juego)
    if shutil.disk_usage(W).free < 3 << 30: fallo("Hacen falta 3 GB libres en el disco de esta carpeta.")
    paso(3, "Traducir el juego a C"); c = traduce(juego, od)
    if a.solo_traducir: return
    paso(4, "Compilar para la Vita"); objs = compila_juego(c, max(1, a.hilos))
    paso(5, "Crear la VPK"); enlaza(objs)
    paso(6, "Preparar los datos"); datos(juego)
    di("\nListo. Todo esta en: %s\nSigue los pasos de LEEME.txt. Es solo para ti: no compartas esos archivos." % SALIDA)


if __name__ == "__main__": main()
