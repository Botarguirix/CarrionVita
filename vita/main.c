/* Anfitrion de la Vita (fase 4f): carga Carrion.exe del usuario, prepara el hilo principal y entra en el codigo traducido.
 * Carpeta: ux0:data/carrion/ (juego/Carrion.exe y juego/Content, entorno.txt y argumentos.txt opcionales).
 * Registro: ux0:data/carrion/registro.txt. SDL, OpenGL, FMOD y Steam: nativas.c; lo que falta se anota y devuelve 0. */
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/power.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <malloc.h>
#include "x64rt.h"
#include "../runtime/win32mini.h"
#include "../runtime/os.h"
#define RAIZ "ux0:data/carrion"
unsigned int _newlib_heap_size_user = 24u << 20;
unsigned int sceUserMainThreadStackSize = 256u << 10;
int sceAppMgrGrowMemory(unsigned int size, int killMiniApps);   /* lo habilita el plugin DMR */
uint32_t os_vita_libre(void); void os_vita_fpu(void);
void *os_hilo_crea_pila(void (*fn)(void *), void *arg, size_t pila);
uint32_t x64_reubica(uint8_t *img, uint32_t size_img, uint64_t base, uint32_t rel_rva, uint32_t rel_sz);
int prueba_hilos(int vueltas); void prueba_graficos(int segundos); void pr_diag_main(const char *);

/* ---------------- registro ---------------- */
static os_cerrojo g_logl; static int g_loglisto;
void bench_log(const char *fmt, ...) {      /* abre y cierra cada vez: si el proceso cae, no se pierde nada */
    char b[1024]; va_list ap; va_start(ap, fmt); int n = vsnprintf(b, sizeof b, fmt, ap); va_end(ap); if (n >= (int)sizeof b) n = sizeof b - 1;
    if (g_loglisto) os_cerrar(&g_logl);
    SceUID f = sceIoOpen(RAIZ "/registro.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666); if (f >= 0) { sceIoWrite(f, b, n); sceIoClose(f); }
    if (g_loglisto) os_abrir(&g_logl);
}
void bench_fatal(void) { w32_informe(); bench_log("[error] fin anticipado (hilo 0x%X)\n[fin]\n", os_hilo_id()); os_fin(3); }

/* ---------------- estado por hilo ---------------- */
struct hilo { struct x64_hilo h; uint8_t *pila; uint32_t npila; GSP gsp; };
#define HUECO_TLS 0x90
#define YO (*(struct hilo **)sceKernelGetTLSAddr(HUECO_TLS))
static uint8_t *tls_tmpl; static size_t tls_raw, tls_zero; static uint64_t tls_cbs;
static struct { uint32_t id; struct hilo *t; } g_hilos[64]; static volatile int g_nhilos;
static void run_tls_callbacks(struct hilo *t, uint32_t motivo) {
    for (uint64_t p = tls_cbs; p && M64(p); p += 8) { GSP rsp = (((GSP)(uintptr_t)t->pila + t->npila - 0x200) & ~15u) - 8; x64_dispatch(M64(p))(rsp, &t->h, g_img, motivo, 0, 0, 0, 0, 0, 0); }
}
static struct hilo *hilo_mio(int principal) {
    struct hilo *t = YO; if (t) return t;
    t = calloc(1, sizeof *t); uint8_t *teb = calloc(1, 0x2000); uint64_t *arr = calloc(4, 8);
    uint32_t n = principal ? 2u << 20 : 512u << 10;
    if (t) t->pila = calloc(1, n);
    if (!t || !teb || !arr || !t->pila) { bench_log("[error] [RAM-bound] sin memoria para el estado de un hilo\n"); bench_fatal(); }
    t->npila = n; YO = t;
    if (tls_tmpl) { uint8_t *b = calloc(1, tls_raw + tls_zero + 16); memcpy(b, tls_tmpl, tls_raw); arr[0] = (uintptr_t)b; }
    uint64_t T = (uintptr_t)teb;
    M64(T + 0x08) = (uintptr_t)t->pila + n; M64(T + 0x10) = (uintptr_t)t->pila; M64(T + 0x30) = T; M64(T + 0x40) = 1000; M64(T + 0x48) = os_hilo_id(); M64(T + 0x58) = (uintptr_t)arr;
    M64(T + 0x60) = w32_peb();
    t->h.teb = (GADDR)T;
    int k = __atomic_fetch_add(&g_nhilos, 1, __ATOMIC_SEQ_CST); if (k < 64) { g_hilos[k].id = os_hilo_id(); g_hilos[k].t = t; }
    if (!principal) run_tls_callbacks(t, 2);
    return t;
}
struct x64_hilo *anfitrion_hilo(void) { return &hilo_mio(0)->h; }
uint64_t anfitrion_ejecuta(uint64_t fn, uint64_t arg) {
    struct hilo *t = hilo_mio(0); GSP antes = t->gsp, top = antes ? antes - 0x400 : (GSP)(uintptr_t)t->pila + t->npila - 0x100, rsp = (top & ~15u) - 0x100 - 8;
    M64(rsp) = 0; t->gsp = rsp; uint64_t r = x64_dispatch(fn)(rsp, &t->h, arg, 0, 0, 0, 0, 0, 0, 0); t->gsp = antes; return r;
}

void x64_cede(void) { os_cede(); }

/* ---------------- division por cero en el codigo traducido ---------------- */
static void div0(void) { struct hilo *t = YO; if (t) x64_fallo(&t->h, 0xC0000094u); bench_log("[error] division por cero fuera del juego\n"); bench_fatal(); }
int __aeabi_idiv0(int r) { div0(); return r; }
long long __aeabi_ldiv0(long long r) { div0(); return r; }

/* ---------------- bibliotecas nativas del juego: modulos y direcciones ficticios que llevan a nativas.c ---------------- */
#define MOD0 0xF1000000u
#define FUN0 0xF2000000u
#define NFUN 2048
xfn nativa(const char *nombre);      /* nativas.c */
void fmod_prepara(void); void fmod_informe(void);   /* fmod.c */
static char *g_mod[16], *g_fun[NFUN]; static xfn g_fn[NFUN]; static uint32_t g_veces[NFUN]; static int g_nmod, g_nfun;
void *os_dl_abre(const char *nombre) {
    const char *q = strrchr(nombre, '\\'); if (q) nombre = q + 1;
    /* la copia es la de GOG (15-12): en su carpeta no hay steam_api64.dll, asi que aqui tampoco existe */
    if (!strcasecmp(nombre, "steam_api64.dll") || !strcasecmp(nombre, "steam_api64")) return NULL;
    for (int i = 0; i < g_nmod; i++) if (!strcmp(g_mod[i], nombre)) return (void *)(uintptr_t)(MOD0 + i * 16);
    if (g_nmod == 16) return NULL;
    g_mod[g_nmod] = strdup(nombre); return (void *)(uintptr_t)(MOD0 + g_nmod++ * 16);
}
void *os_dl_busca(void *m, const char *nombre) {
    uint32_t k = ((uint32_t)(uintptr_t)m - MOD0) / 16; if (k >= (uint32_t)g_nmod || g_nfun == NFUN) return NULL;
    char b[200]; snprintf(b, sizeof b, "%s!%s", g_mod[k], nombre);
    for (int i = 0; i < g_nfun; i++) if (!strcmp(g_fun[i], b)) return (void *)(uintptr_t)(FUN0 + i * 16);
    g_fn[g_nfun] = nativa(nombre); g_fun[g_nfun] = strdup(b); return (void *)(uintptr_t)(FUN0 + g_nfun++ * 16);
}
static uint64_t b_nada(X64_P) { g_x[0].u64[0] = g_x[0].u64[1] = 0; return 0; }
static xfn dispatch_nativa(uint64_t a) {
    uint32_t d = (uint32_t)a;
    if (d >= FUN0 && d < FUN0 + (uint32_t)g_nfun * 16 && !(a >> 32)) {
        uint32_t k = (d - FUN0) / 16; if (g_fn[k]) return g_fn[k];
        if (!g_veces[k]++) bench_log("[falta] %s\n", g_fun[k]);
        return b_nada;
    }
    xfn f = w32_resuelve(a); if (f) return f;
    if (a >> 32) goto mal;
    /* thunks que genera el runtime (RVA 0x3DDA0): mov r10, datos; jmp [r10 + desplazamiento] */
    if (d >= 0x81000000u && d < 0xE0000000u && M16(d) == 0xBA49 && (M32(d + 10) & 0xFFFFFF) == 0xA2FF41) {
        uint64_t r10 = M64(d + 2); YO->h.ain[1] = r10; return x64_dispatch(M64(r10 + (int64_t)(int32_t)M32(d + 13)));
    }
mal:
    bench_log("[error] salto a direccion desconocida 0x%llX\n", (unsigned long long)a); bench_fatal(); return 0;
}

/* CARRION_TIEMPOS: tiempo del hilo principal dentro de cada nativa (inclusivo), informe del vigia cada 10 s */
static int g_med = -1; static SceUID g_med_tid; static xfn g_med_f; static uint64_t g_med_t0;
static struct { xfn f; const char *n; uint32_t veces; uint64_t us; } g_mt[512]; static int g_nmt;
static uint64_t medir(X64_P) {
    xfn f = g_med_f; uint64_t t0 = sceKernelGetProcessTimeWide(), r = f(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3), dt = sceKernelGetProcessTimeWide() - t0;
    int i = 0; while (i < g_nmt && g_mt[i].f != f) i++;
    if (i == g_nmt && g_nmt < 512) { g_mt[i].f = f; g_mt[i].n = NULL; for (int k = 0; k < g_nfun; k++) if (g_fn[k] == f) g_mt[i].n = g_fun[k]; g_nmt++; }
    if (i < 512) { g_mt[i].veces++; g_mt[i].us += dt; }
    return r;
}
static void tiempos_informe(void) {
    if (g_med <= 0) return; uint64_t ahora_ = sceKernelGetProcessTimeWide(), tot = ahora_ - g_med_t0, nat = 0; g_med_t0 = ahora_;
    for (int i = 0; i < g_nmt; i++) nat += g_mt[i].us;
    bench_log("[tiempos] hilo principal %llu ms: nativas %llu ms (%u %%), resto (codigo del juego) %llu ms\n", (unsigned long long)(tot / 1000), (unsigned long long)(nat / 1000), (unsigned)(nat * 100 / (tot ? tot : 1)), (unsigned long long)((tot - nat) / 1000));
    for (int k = 0; k < 14; k++) { int m = -1; for (int i = 0; i < g_nmt; i++) if (g_mt[i].us && (m < 0 || g_mt[i].us > g_mt[m].us)) m = i; if (m < 0) break;
        bench_log("    %6llu ms %7u veces  %s%s0x%08X\n", (unsigned long long)(g_mt[m].us / 1000), g_mt[m].veces, g_mt[m].n ? g_mt[m].n : "", g_mt[m].n ? " " : "", (unsigned)(uintptr_t)g_mt[m].f); g_mt[m].us = 0; g_mt[m].veces = 0; }
    for (int i = 0; i < g_nmt; i++) g_mt[i].us = g_mt[i].veces = 0;
}
xfn x64_dispatch_native(uint64_t a) {
    xfn f = dispatch_nativa(a);
    if (g_med > 0 && sceKernelGetThreadId() == g_med_tid) { g_med_f = f; return medir; }
    return f;
}

/* CARRION_MUESTRA (con el C traducido compilado con -DX64_MUESTRA): un hilo en el nucleo 2 mira ~1000 veces/s en que funcion
   traducida entro por ultima vez el hilo principal; informe cada 30 s de las mas vistas */
struct x64_hilo *volatile x64_muestra_h; volatile uint32_t x64_rva_actual, x64_mu_pila[256]; volatile int x64_mu_prof;
int x64_sin_manual;   /* CARRION_SIN_MANUAL: bits de tools/manual que van por la traducida (para comparar en la Vita) */
static uint32_t g_mu_foco; static uint32_t g_mu_en_foco;   /* CARRION_FOCO=rva hex: reparte las muestras dentro de esa funcion por su hija directa */
#define NMU 65536
static uint32_t g_mu_rva[NMU], g_mu_n[NMU], g_mu_tot;
static int g_mu_fijo = -1, g_mu_espera;   /* CARRION_MUESTRA=h:s -> solo el hilo h, empezando a los s segundos */
static int muestreador(SceSize n_, void *a_) {
    (void)n_; (void)a_;
    int obj = 0;   /* hilo vigilado: rota por los hilos del juego cada 20 s (el 0 es el principal), salvo hilo fijo */
    if (g_mu_espera > 0) { sceKernelDelayThread((SceUInt)g_mu_espera * 1000000u); g_mu_tot = 0; memset(g_mu_n, 0, sizeof g_mu_n); memset(g_mu_rva, 0, sizeof g_mu_rva); }
    if (g_mu_fijo >= 0 && g_mu_fijo < g_nhilos) { obj = g_mu_fijo; x64_rva_actual = 0; x64_mu_prof = 0; x64_muestra_h = &g_hilos[obj].t->h; }
    for (uint64_t k = 1;; k++) {
        sceKernelDelayThread(1000); uint32_t r = x64_rva_actual; g_mu_tot++;
        if (g_mu_foco) { int d = x64_mu_prof; if (d > 256) d = 256; int i = 0; while (i < d && x64_mu_pila[i] != g_mu_foco) i++;
            if (i < d) { g_mu_en_foco++; r = i + 1 < d ? x64_mu_pila[i + 1] : g_mu_foco; } else r = 1; }
        uint32_t h = (r * 2654435761u) >> 16; while (g_mu_rva[h] && g_mu_rva[h] != r) h = (h + 1) & (NMU - 1);
        g_mu_rva[h] = r; g_mu_n[h]++;
        if (!(k % 20000)) {
            bench_log("[muestra] %u muestras del hilo %d (0x%X); funciones mas vistas (rva, %%):\n", g_mu_tot, obj, (unsigned)g_hilos[obj].id);
            if (g_mu_foco) { bench_log("[muestra] foco %X: %.1f %% de las muestras; dentro, por hija directa (el propio foco = el y sus nativas; 1 = fuera):\n", g_mu_foco, g_mu_en_foco * 100.0 / g_mu_tot); g_mu_en_foco = 0; } char b[600]; int l = 0;
            for (int j = 0; j < 40; j++) { int m = -1; for (int i = 0; i < NMU; i++) if (g_mu_n[i] && (m < 0 || g_mu_n[i] > g_mu_n[m])) m = i; if (m < 0) break;
                l += snprintf(b + l, sizeof b - l, " %X:%.1f", g_mu_rva[m], g_mu_n[m] * 100.0 / g_mu_tot); g_mu_n[m] = 0; if (j % 10 == 9) { bench_log("   %s\n", b); l = 0; } }
            if (l) bench_log("   %s\n", b);
            memset(g_mu_rva, 0, sizeof g_mu_rva); memset(g_mu_n, 0, sizeof g_mu_n); g_mu_tot = 0;
            if (g_mu_fijo < 0) { int nh = g_nhilos < 64 ? g_nhilos : 64; obj = nh ? (obj + 1) % nh : 0; x64_rva_actual = 0; x64_muestra_h = &g_hilos[obj].t->h; }
        }
    }
    return 0;
}

/* ---------------- carga del .exe: cada seccion directa a su sitio ---------------- */
static uint32_t ENTRADA; static uint32_t g_dd;
static int carga_exe(const char *ruta) {
    static uint8_t cab[0x1000]; SceUID f = sceIoOpen(ruta, SCE_O_RDONLY, 0); if (f < 0) { bench_log("[error] no puedo abrir %s: 0x%08X\n", ruta, f); return -1; }
    sceIoRead(f, cab, sizeof cab);
    uint32_t pe = *(uint32_t *)(cab + 0x3C); if (pe > 0x400 || *(uint16_t *)cab != 0x5A4D || *(uint16_t *)(cab + pe + 4) != 0x8664) { bench_log("[error] Carrion.exe no es el esperado (x64)\n"); return -1; }
    uint16_t nsec = *(uint16_t *)(cab + pe + 6), opt = *(uint16_t *)(cab + pe + 20); uint32_t o = pe + 24, tam = *(uint32_t *)(cab + o + 56); uint64_t base; memcpy(&base, cab + o + 24, 8);
    /* la imagen va al principio del bloque del GC: el codigo x64 (.managed) no se lee nunca (el traducido no lo necesita y el
       desenrollado va por .pdata/.xdata de .rdata), asi que no se carga y su sitio es memoria del GC. CARRION_IMAGEN_APARTE=1: como antes */
    char e[8]; int aparte = os_entorno("CARRION_IMAGEN_APARTE", e, sizeof e) > 0 && e[0] == '1';
    size_t tot = aparte ? 0 : os_bloque_tam(); uint32_t h0 = 0, h1 = 0;
    for (int i = 0; i < nsec && !aparte; i++) { const uint8_t *s = cab + o + opt + 40 * i; if (!memcmp(s, ".managed", 8)) { h0 = *(uint32_t *)(s + 12); h1 = h0 + *(uint32_t *)(s + 8); } }
    h0 = (h0 + 0xFFFF) & ~0xFFFFu; h1 &= ~0xFFFFu; if (aparte || h1 <= h0 || tot < tam + (16u << 20)) { aparte = 1; tot = 0; }
    uint8_t *m = os_bloque((aparte ? tam : tot) + 0x10000); if (!m) return -1;
    m = (uint8_t *)(((uintptr_t)m + 0xFFFF) & ~(uintptr_t)0xFFFF); memcpy(m, cab, sizeof cab);
    for (int i = 0; i < nsec; i++) {
        const uint8_t *s = cab + o + opt + 40 * i; uint32_t va = *(uint32_t *)(s + 12), rs = *(uint32_t *)(s + 16), ro = *(uint32_t *)(s + 20);
        if (va + rs > tam + 0x1000) return -1;
        if (!aparte && !memcmp(s, ".managed", 8)) continue;
        sceIoLseek32(f, ro, SCE_SEEK_SET); if (rs && sceIoRead(f, m + va, rs) != (int)rs) { bench_log("[error] lectura incompleta del .exe\n"); return -1; }
    }
    sceIoClose(f); g_dd = o + 112;
    uint32_t n = x64_reubica(m, tam, base, *(uint32_t *)(cab + g_dd + 40), *(uint32_t *)(cab + g_dd + 44));
    M64(g_img + o + 24) = g_img; ENTRADA = *(uint32_t *)(cab + o + 16);
    if (!aparte) {
        uint32_t fin = (tam + 0xFFFF) & ~0xFFFFu; extern void os_bloque_declara(size_t n);
        w32_bloque_previo(m + h0, tot - h0, h1 - h0, fin - h1); os_bloque_declara(tot - (fin - h1) - h0);
        bench_log("[vita] codigo x64 sin cargar: %u KiB del bloque del GC\n", (h1 - h0) >> 10);
    }
    bench_log("[vita] imagen en 0x%08X, %u KiB, %u reubicaciones\n", (unsigned)g_img, tam >> 10, n); return 0;
}
/* datos del juego en un .tar (ustar) que sube el usuario: se extrae en juego/ y se aparta. Mucho mas rapido que subir cientos de archivos */
static void desempaqueta(const char *nombre) {
    char r[128], q[400]; snprintf(r, sizeof r, RAIZ "/%s.tar", nombre); SceUID f = sceIoOpen(r, SCE_O_RDONLY, 0); if (f < 0) return;
    uint8_t h[512], *b = malloc(256 << 10); int n = 0, mal = 0; uint64_t t = sceKernelGetProcessTimeWide();
    while (b && sceIoRead(f, h, 512) == 512 && h[0]) {
        uint32_t tam = strtoul((char *)h + 124, NULL, 8), resto = tam; char nom[101] = {0}, pre[156] = {0}; memcpy(nom, h, 100); memcpy(pre, h + 345, 155);
        if (h[156] == '5') continue;                                  /* carpeta: se crean al escribir sus archivos */
        snprintf(q, sizeof q, RAIZ "/juego/%s%s%s", pre, pre[0] ? "/" : "", nom); if (strstr(q, "..") || strchr(q + 5, ':')) { mal++; sceIoLseek32(f, (tam + 511) & ~511u, SCE_SEEK_CUR); continue; }
        for (char *p = q + sizeof RAIZ "/juego/" - 1; (p = strchr(p, '/')); p++) { *p = 0; sceIoMkdir(q, 0777); *p = '/'; }
        SceUID g = sceIoOpen(q, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666); if (g < 0) mal++;
        while (resto) { uint32_t k = resto > (256u << 10) ? 256u << 10 : resto, l = (k + 511) & ~511u; if (sceIoRead(f, b, l) != (int)l) { mal++; break; } if (g >= 0 && sceIoWrite(g, b, k) != (int)k) mal++; resto -= k; }
        if (g >= 0) sceIoClose(g); n++; if (resto) break;
    }
    free(b); sceIoClose(f); snprintf(q, sizeof q, RAIZ "/viejo/%s_%llu.tar", nombre, (unsigned long long)t); sceIoMkdir(RAIZ "/viejo", 0777); if (!mal) sceIoRename(r, q);
    bench_log("[datos] %s.tar: %d archivos, %d fallos, %u ms\n", nombre, n, mal, (unsigned)((sceKernelGetProcessTimeWide() - t) / 1000));
}
static uint16_t g_cmdw[1024];
static void linea_comandos(void) {
    char b[900] = "-disablemods"; SceUID f = sceIoOpen(RAIZ "/argumentos.txt", SCE_O_RDONLY, 0); if (f >= 0) { int r = sceIoRead(f, b, sizeof b - 1); b[r > 0 ? r : 0] = 0; b[strcspn(b, "\r\n")] = 0; sceIoClose(f); }
    const char *e = "\"C:\\juego\\Carrion.exe\" "; int k = 0; for (; *e; e++) g_cmdw[k++] = (uint8_t)*e; for (char *p = b; *p; p++) g_cmdw[k++] = (uint8_t)*p; g_cmdw[k] = 0;
    bench_log("[vita] argumentos: %s\n", b);
}
/* direcciones de vuelta que hay en la parte usada de la pila del juego, de la mas reciente a la mas antigua (algunas, restos) */
static void pila_juego(int i) {
    struct hilo *t = g_hilos[i].t; GSP a = (GSP)(uintptr_t)t->pila, z = a + t->npila; char b[400]; int k = 0, n = 0; while (a < z && !M64(a)) a += 8;
    for (; a < z && n < 24; a += 8) { uint64_t v = M64(a) - g_img; if (v - 0x1000 < 0xE56000) { k += snprintf(b + k, sizeof b - k, " %X", (unsigned)v); n++; } }
    if (n) bench_log("    hilo 0x%X, pila usada %u KiB:%s\n", (unsigned)g_hilos[i].id, (unsigned)((z - a) >> 10), b);
}
static void vigia(void *p) {
    (void)p; sceKernelChangeThreadPriority(sceKernelGetThreadId(), 80); char b_p[8];
    for (int s = 10;; s += 10) {
        os_duerme(10000); int libre = 1 << 30; for (int i = 0; i < g_nhilos && i < 64; i++) { int r = sceKernelGetThreadStackFreeSize((SceUID)g_hilos[i].id); if (r > 0 && r < libre) libre = r; }
        struct mallinfo mi = mallinfo(); extern volatile uint32_t x64_n_catch;
        bench_log("[vigia] %d s, %d hilos del juego, %u excepciones capturadas, pila C menos libre %d KiB, newlib %u KiB, RAM libre %u MiB\n", s, g_nhilos, (unsigned)x64_n_catch, libre >> 10, (unsigned)mi.uordblks >> 10, (unsigned)(os_vita_libre() >> 20)); w32_informe(); fmod_informe();
        tiempos_informe();
        if (s <= 60 || s % 60 == 0 || os_entorno("CARRION_PILAS", b_p, sizeof b_p) > 0) for (int i = 0; i < g_nhilos && i < 64; i++) pila_juego(i);
    }
}
static void principal(void *p) {
    (void)p; char b[32]; g_med_tid = sceKernelGetThreadId(); g_med_t0 = sceKernelGetProcessTimeWide(); g_med = os_entorno("CARRION_TIEMPOS", b, sizeof b) > 0;
    if (os_entorno("CARRION_PRUEBA", b, sizeof b) > 0 && !strcmp(b, "hilos")) {
        static const uint16_t nada[1]; w32_inicia("C:\\juego\\Carrion.exe", nada); int v = os_entorno("CARRION_VUELTAS", b, sizeof b) > 0 ? atoi(b) : 2000;
        hilo_mio(1); bench_log("[prueba] hilos: %d vueltas\n", v); prueba_hilos(v); w32_informe(); bench_log("[fin]\n"); os_fin(0);
    }
    if (os_entorno("CARRION_PRUEBA", b, sizeof b) > 0 && !strcmp(b, "graficos")) {
        desempaqueta("glsl"); int v = os_entorno("CARRION_VUELTAS", b, sizeof b) > 0 ? atoi(b) : 40; prueba_graficos(v); bench_log("[fin]\n"); os_fin(0);
    }
    if (!x64_table_n) { bench_log("[vita] este ejecutable no lleva el juego\n[fin]\n"); os_fin(0); }
    desempaqueta("datos"); desempaqueta("audio"); fmod_prepara();        /* antes de la memoria del juego, que se lleva lo que quede */
    if (carga_exe(RAIZ "/juego/Carrion.exe")) { bench_log("[fin]\n"); os_fin(2); }
    linea_comandos(); w32_inicia("C:\\juego\\Carrion.exe", g_cmdw); os_cambia_dir("C:\\juego");
    int ni = 0, nf = 0;
    for (uint64_t id = g_img + M32(g_img + g_dd + 8); M32(id + 12); id += 20) {
        uint32_t oft = M32(id); uint64_t th = g_img + (oft ? oft : M32(id + 16)), iat = g_img + M32(id + 16);
        for (; M64(th); th += 8, iat += 8) { if (M64(th) >> 63) { nf++; continue; } const char *nm = (const char *)HP(g_img + M32(th) + 2); uint64_t a = w32_direccion(nm); ni++; if (!a) { nf++; a = w32_direccion_falta(nm); } M64(iat) = a; }
    }
    bench_log("[vita] %d importaciones, %d sin hacer; %u funciones traducidas\n", ni, nf, x64_table_n);
    M64(g_img + 0x1BBA838) = (uint64_t)(os_entorno("CARRION_GCSEG", b, sizeof b) > 0 ? atoi(b) : 8) << 20;      /* GCSegmentSize: 8 MiB deja sitio a FMOD */
    if (os_entorno("CARRION_GEN0", b, sizeof b) > 0) M64(g_img + 0x1BBA868) = (uint64_t)atoi(b) << 10;
    uint32_t td = M32(g_img + g_dd + 72);
    if (M32(g_img + g_dd + 76)) { uint64_t t = g_img + td; tls_tmpl = (uint8_t *)HP(M64(t)); tls_raw = (size_t)(M64(t + 8) - M64(t)); tls_zero = M32(t + 32); M32(M64(t + 16)) = 0; tls_cbs = M64(t + 24); }
    struct hilo *t = hilo_mio(1); run_tls_callbacks(t, 1);
    if (os_entorno("CARRION_SIN_MANUAL", b, sizeof b) > 0) x64_sin_manual = (int)strtoul(b, NULL, 0);
    if (os_entorno("CARRION_FOCO", b, sizeof b) > 0) g_mu_foco = strtoul(b, NULL, 16);
    if (os_entorno("CARRION_MUESTRA", b, sizeof b) > 0) { char *dp = strchr(b, ':'); if (dp) { g_mu_fijo = atoi(b); g_mu_espera = atoi(dp + 1); } x64_muestra_h = &t->h; SceUID m = sceKernelCreateThread("muestreo", muestreador, 64, 16 << 10, 0, 0x40000, NULL); if (m >= 0) sceKernelStartThread(m, 0, NULL); bench_log("[muestra] muestreador en el nucleo 2: 0x%X\n", m); }
    os_hilo_crea_pila(vigia, NULL, 64 << 10);
    bench_log("[vita] memoria libre %u MiB; entrando en rva 0x%X\n", (unsigned)(os_vita_libre() >> 20), ENTRADA);
    GSP rsp = (((GSP)(uintptr_t)t->pila + t->npila - 0x200) & ~15u) - 8; M64(rsp) = 0;
    uint64_t r = x64_dispatch(g_img + ENTRADA)(rsp, &t->h, 0, 0, 0, 0, 0, 0, 0, 0);
    bench_log("[vita] el punto de entrada volvio: %llu\n[fin]\n", (unsigned long long)r); os_fin((int)r);
}
int main(void) {
    sceIoMkdir(RAIZ, 0777); sceIoMkdir(RAIZ "/juego", 0777); sceIoRemove(RAIZ "/registro.txt"); os_cerrojo_ini(&g_logl); g_loglisto = 1;
    if (0) pr_diag_main("main antes de DMR");   /* diagnostico del compilador de shaders: ver docs/CHECKPOINT.md */
    uint32_t antes = os_vita_libre(); int mas = 0;
    for (int mb = 128; mb >= 16; mb /= 2) if (sceAppMgrGrowMemory((unsigned)mb << 20, 1) >= 0) { mas = mb; break; }
    {   /* relojes: por defecto 444 CPU / 222 bus / 222 GPU / 166 xbar, como el port de Alice (decision del usuario, 16-12).
           CARRION_RELOJ=cpu[:bus:gpu:xbar] los cambia; CARRION_RELOJ=0 deja los del sistema */
        char b[48] = "444:222:222:166"; int c = 0, bu = 0, g = 0, x = 0;
        os_entorno("CARRION_RELOJ", b, sizeof b);
        if (sscanf(b, "%d:%d:%d:%d", &c, &bu, &g, &x) >= 1 && c) {
            /* solo sube: si PSVshell u otro ya los tiene mas altos (500 MHz en la .61), se quedan */
            int r1 = c > scePowerGetArmClockFrequency() ? scePowerSetArmClockFrequency(c) : 0;
            int r2 = bu > scePowerGetBusClockFrequency() ? scePowerSetBusClockFrequency(bu) : 0;
            int r3 = g > scePowerGetGpuClockFrequency() ? scePowerSetGpuClockFrequency(g) : 0;
            int r4 = x > scePowerGetGpuXbarClockFrequency() ? scePowerSetGpuXbarClockFrequency(x) : 0;
            bench_log("[vita] relojes %s: CPU %d, bus %d, GPU %d, xbar %d MHz (0x%X 0x%X 0x%X 0x%X)\n", b,
                      scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency(), r1, r2, r3, r4);
        }
    }
    bench_log("[vita] CPU %d MHz; RAM libre %u MiB, DMR +%d -> %u MiB\n", scePowerGetArmClockFrequency(), (unsigned)(antes >> 20), mas, (unsigned)(os_vita_libre() >> 20));
    if (!os_hilo_crea_pila(principal, NULL, 4u << 20)) { bench_log("[fin]\n"); return 1; }
    for (;;) sceKernelDelayThread(1000000);
}
