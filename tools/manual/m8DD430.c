/* 8DD430 (RhCollect: GC.Collect del juego): solo medida. CARRION_GCLOG=1 registra cada recoleccion pedida (generacion, modo,
   quien la pide y cuanto tarda); despues llama a la traducida tal cual. */
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
uint64_t fa_8DD430_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t os_reloj(void); void bench_log(const char *f, ...);
int os_entorno(const char *nombre, char *b, size_t n);
uint64_t fa_8DD430(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    static int log = -1, sala = 1; if (log < 0) { char b[8]; log = os_entorno("CARRION_GCLOG", b, sizeof b) > 0; if (os_entorno("CARRION_GC_SALA", b, sizeof b) > 0) sala = b[0] - '0'; }
    /* CARRION_GC_SALA (1 por defecto; 0 = como el juego): el juego pide una recoleccion completa y bloqueante en cada cambio de sala (2 s en la Vita con ~200 MiB vivos).
       1: se hace solo de la generacion 1 (lo recien creado: la basura de la sala que se deja); 2: no se hace (el GC sigue recogiendo
       cuando lo necesita). No cambia nada del juego salvo cuando se recoge la memoria. */
    if (sala && (int)rcx == -1 && M64(rsp) - g_img == 0x3F629Au) { if (sala == 2) return 0; rcx = 1; }
    /* CARRION_GC_CARGA (0 por defecto = como el juego): al terminar de cargar una zona el juego pide dos completas seguidas (3D9500, 3D9C56).
       Bit 1: la segunda no se hace; bit 2: la primera tampoco; bit 4: la completa del final de la carga del nivel (23E120) tampoco. */
    static int carga = -1; if (carga < 0) { char b[8]; carga = os_entorno("CARRION_GC_CARGA", b, sizeof b) > 0 ? atoi(b) : 0; }
    if (carga) { static X64_TLS int par; uint64_t v = M64(rsp) - g_img;
        if (v - 0x3D9500u < 0x900u && (int)rcx == -1) { int k = par++ & 1; if (carga & (k ? 1 : 2)) return 0; }
        else if (v - 0x23E120u < 0x200u && (carga & 4)) return 0; }
    static int censo = -1; if (censo < 0) { char b[8]; censo = os_entorno("CARRION_CENSO", b, sizeof b) > 0; }
    if (censo) {   /* CARRION_CENSO=1: bytes por clase tras recolectar (runtime/win32mini.c) */
        void w32_censo(const char *nota); char t[64]; snprintf(t, sizeof t, "Collect desde 0x%X", (unsigned)(M64(rsp) - g_img));
        uint64_t r = fa_8DD430_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3); w32_censo(t); return r;
    }
    if (!log) return fa_8DD430_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    uint64_t t = os_reloj(), v1 = M64(rsp), v2 = M64(rsp + 0x28);
    uint64_t r = fa_8DD430_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    bench_log("[gc] Collect(%d, %d) desde rva 0x%X (0x%X): %.1f ms\n", (int)rcx, (int)rdx, (unsigned)(v1 - g_img), (unsigned)(v2 - g_img), (os_reloj() - t) / 10000.0);
    return r;
}
