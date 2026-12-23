/* os.h sobre la PS Vita (fase 4f). El juego ve "C:\..." y aqui es ux0:data/carrion/... */
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/rng.h>
#include <psp2/kernel/clib.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/rtc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "os.h"
#define RAIZ "ux0:data/carrion"
void bench_log(const char *fmt, ...);

static int env_num(const char *n, int d) { char b[32]; return os_entorno(n, b, sizeof b) > 0 ? atoi(b) : d; }
uint32_t os_vita_libre(void) { SceKernelFreeMemorySizeInfo i; memset(&i, 0, sizeof i); i.size = sizeof i; return sceKernelGetFreeMemorySize(&i) < 0 ? 0 : (uint32_t)i.size_user; }

/* ---------------- memoria ---------------- */
void *os_bloque(size_t n) {
    void *p = NULL; n = (n + 0xFFF) & ~(size_t)0xFFF;
    SceUID id = sceKernelAllocMemBlock("carrion", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, n, NULL);
    if (id < 0) { bench_log("[vita] sceKernelAllocMemBlock(%u KiB): 0x%08X\n", (unsigned)(n >> 10), id); return NULL; }
    sceKernelGetMemBlockBase(id, &p); return p;
}
void *os_zona_muerta(size_t n) { (void)n; return (void *)0xF0000000u; }       /* zona del nucleo: ningun puntero del juego cae ahi */
/* lo que quede menos CARRION_RESERVA (MiB): pilas de hilos y, mas adelante, graficos y sonido */
static size_t g_bloque;
size_t os_bloque_tam(void) {
    int pide = env_num("CARRION_BLOQUE", 0), libre = (int)(os_vita_libre() >> 20) - env_num("CARRION_RESERVA", 40);
    if (!pide || pide > libre) pide = libre;
    return g_bloque = (size_t)(pide < 16 ? 16 : pide) << 20;
}
void os_ejecutable(void *p, size_t n) { (void)p; (void)n; }                   /* los thunks los interpreta el anfitrion */
void os_bloque_declara(size_t n) { g_bloque = n; }   /* RAM declarada al juego cuando el bloque lleva la imagen dentro */
uint64_t os_ram_total(void) { return (uint64_t)env_num("CARRION_RAM", (int)(g_bloque >> 20)) << 20; }
int os_nucleos(void) { return env_num("CARRION_NUCLEOS", 3); }   /* hilos con los que el juego genera las capas al cargar: 3 probado en 5 niveles; con 4 jungle se atasca */

/* ---------------- hilos ---------------- */
void os_cerrojo_ini(os_cerrojo *c) { _Static_assert(sizeof(SceKernelLwMutexWork) <= sizeof(os_cerrojo), "cerrojo"); sceKernelCreateLwMutex((SceKernelLwMutexWork *)c, "carrion", 0, 0, NULL); }
void os_cerrar(os_cerrojo *c) { sceKernelLockLwMutex((SceKernelLwMutexWork *)c, 1, NULL); }
void os_abrir(os_cerrojo *c) { sceKernelUnlockLwMutex((SceKernelLwMutexWork *)c, 1); }
os_sem *os_sem_crea(void) { SceUID s = sceKernelCreateSema("carrion", 0, 0, 0x7FFFFFFF, NULL); if (s < 0) { bench_log("[error] semaforo: 0x%08X\n", s); return NULL; } return (os_sem *)(uintptr_t)s; }
void os_sem_borra(os_sem *s) { sceKernelDeleteSema((SceUID)(uintptr_t)s); }
void os_sem_sube(os_sem *s) { sceKernelSignalSema((SceUID)(uintptr_t)s, 1); }
int os_sem_baja(os_sem *s, uint32_t ms) {
    SceUID u = (SceUID)(uintptr_t)s;
    if (ms == 0xFFFFFFFFu) return sceKernelWaitSema(u, 1, NULL) >= 0;
    if (!ms) return sceKernelPollSema(u, 1) >= 0;
    while (ms > 4000000u) { SceUInt t = 4000000000u; if (sceKernelWaitSema(u, 1, &t) >= 0) return 1; ms -= 4000000u; }
    SceUInt t = ms * 1000u; return sceKernelWaitSema(u, 1, &t) >= 0;
}
/* Todos los hilos del juego en el mismo nucleo: el codigo x64 cuenta con un orden de memoria que ARM no da entre nucleos. */
static int afinidad(void) { int m = env_num("CARRION_AFINIDAD", 15); return m << 16; }   /* nucleos 0-3 (el 3 lo abre CapUnlocker; 20-12: jungle 21,1->21,4, weapons 24,2->25,0); 7 = 0-2. Antes: con todo en el 0, el hilo principal esperaba al de fisica en su propio nucleo */
static int prioridad(int p) { return p >= 15 ? 150 : p <= -15 ? 170 : 160 - p * 2; }
struct arr { void (*fn)(void *); void *arg; };
void os_vita_fpu(void) { __asm__ volatile("vmsr fpscr, %0" :: "r"(0)); }       /* sin redondear a cero los numeros muy pequenos, como el x64 */
static int arranca(SceSize n, void *p) { (void)n; struct arr a = *(struct arr *)p; os_vita_fpu(); a.fn(a.arg); return sceKernelExitDeleteThread(0); }
void *os_hilo_crea_pila(void (*fn)(void *), void *arg, size_t pila) {
    struct arr a = { fn, arg };
    SceUID h = sceKernelCreateThread("carrion", arranca, 160, pila, 0, afinidad(), NULL);
    if (h < 0 && afinidad() & (8 << 16)) {   /* sin CapUnlocker el nucleo 3 no se puede pedir: nucleos 0-2 */
        static int avisado; if (!avisado) { avisado = 1; bench_log("[vita] el nucleo 3 no esta disponible (0x%08X): hilos en los nucleos 0-2\n", h); }
        h = sceKernelCreateThread("carrion", arranca, 160, pila, 0, afinidad() & ~(8 << 16), NULL);
    }
    if (h < 0) { bench_log("[error] crear hilo (%u KiB): 0x%08X\n", (unsigned)(pila >> 10), h); return NULL; }
    int r = sceKernelStartThread(h, sizeof a, &a); if (r < 0) { bench_log("[error] arrancar hilo: 0x%08X\n", r); sceKernelDeleteThread(h); return NULL; }
    return (void *)(uintptr_t)h;
}
void *os_hilo_crea(void (*fn)(void *), void *arg) { return os_hilo_crea_pila(fn, arg, (size_t)env_num("CARRION_PILA", 1024) << 10); }
void os_hilo_prioridad(void *h, int p) { sceKernelChangeThreadPriority(h ? (SceUID)(uintptr_t)h : sceKernelGetThreadId(), prioridad(p)); }
uint32_t os_hilo_id(void) { return (uint32_t)sceKernelGetThreadId(); }
void os_cede(void) { sceKernelDelayThread(20); }                              /* tambien deja correr a hilos de menor prioridad */
void os_duerme(uint32_t ms) { if (ms == 0xFFFFFFFFu) for (;;) sceKernelDelayThread(1000000000u); while (ms > 4000000u) { sceKernelDelayThread(4000000000u); ms -= 4000000u; } sceKernelDelayThread(ms * 1000u); }
void os_barrera_global(void) { __sync_synchronize(); }                        /* un solo nucleo: basta */

/* ---------------- tiempo ---------------- */
#define FT_AJUSTE 504911232000000000ull                                        /* de 0001 (RTC) a 1601 (FILETIME), en 100 ns */
uint64_t os_reloj(void) { return (uint64_t)sceKernelGetSystemTimeWide() * 10; }
uint64_t os_fecha(void) { SceRtcTick t; sceRtcGetCurrentTick(&t); return t.tick * 10 - FT_AJUSTE; }
int os_desfase_min(void) { SceRtcTick u, l; sceRtcGetCurrentTick(&u); if (sceRtcConvertUtcToLocalTime(&u, &l) < 0) return 0; return (int)(((int64_t)u.tick - (int64_t)l.tick) / 60000000); }

/* ---------------- archivos ---------------- */
static char g_dir[512] = "C:";
const char *os_vita_ruta(const char *r, char *b, size_t n) {
    char t[1024]; if (r[0] && r[1] == ':') r += 2; else if (r[0] != '\\' && r[0] != '/') { snprintf(t, sizeof t, "%s\\%s", g_dir + 2, r); r = t; }
    size_t k = (size_t)snprintf(b, n, RAIZ "%s%s", *r == '\\' || *r == '/' || !*r ? "" : "/", r); if (k >= n) k = n - 1;
    for (char *p = b; *p; p++) if (*p == '\\') *p = '/';
    while (k > sizeof RAIZ && b[k - 1] == '/') b[--k] = 0;
    return b;
}
static int falta_padre(const char *v) { char p[1024]; SceIoStat s; snprintf(p, sizeof p, "%s", v); char *q = strrchr(p, '/'); if (!q) return 0; *q = 0; return sceIoGetstat(p, &s) < 0; }
static int error(int e, const char *v) {                                       /* errno de SceIo -> error de Windows */
    switch (e & 0xFF) {
    case 2: return falta_padre(v) ? 3 : 2;
    case 13: case 30: case 1: case 21: return 5;
    case 17: return 183; case 20: return 3; case 28: return 112; case 24: return 4; case 90: return 145;
    default: bench_log("[vita] error de archivo 0x%08X\n", e); return 31;
    }
}
void *os_abre(const char *ruta, int m, int *err) {
    char v[1024]; os_vita_ruta(ruta, v, sizeof v);
    int f = (m & OS_ESCRIBIR) ? ((m & OS_LEER) ? SCE_O_RDWR : SCE_O_WRONLY) : SCE_O_RDONLY; SceIoStat s;
    int esta = sceIoGetstat(v, &s) >= 0;
    if (esta && SCE_S_ISDIR(s.st_mode)) { *err = 5; return NULL; }
    if (esta && (m & OS_EXCLUSIVO)) { *err = 80; return NULL; }
    if (m & OS_CREAR) f |= SCE_O_CREAT;
    if (m & OS_VACIAR) f |= SCE_O_TRUNC;
    if (m & OS_ANADIR) f |= SCE_O_APPEND;
    SceUID h = sceIoOpen(v, f, 0666); if (h < 0) { *err = error(h, v); return NULL; }
    *err = esta && (m & OS_CREAR) ? 183 : 0; return (void *)(uintptr_t)h;
}
#define FD(f) ((SceUID)(uintptr_t)(f))
int64_t os_lee(void *f, void *b, uint32_t n) { int r = sceIoRead(FD(f), b, n); return r < 0 ? -1 : r; }
int64_t os_escribe(void *f, const void *b, uint32_t n) { int r = sceIoWrite(FD(f), b, n); return r < 0 ? -1 : r; }
int64_t os_mueve(void *f, int64_t d, int desde) { SceOff r = sceIoLseek(FD(f), d, desde == 0 ? SCE_SEEK_SET : desde == 1 ? SCE_SEEK_CUR : SCE_SEEK_END); return r < 0 ? -1 : (int64_t)r; }
void os_vuelca(void *f) { sceIoSyncByFd(FD(f), 0); }
void os_cierra(void *f) { sceIoClose(FD(f)); }
static uint64_t fecha(const SceDateTime *d) { SceRtcTick t; return sceRtcGetTick(d, &t) < 0 || t.tick * 10 < FT_AJUSTE ? 0 : t.tick * 10 - FT_AJUSTE; }
static void rellena(struct os_info *i, const SceIoStat *s) { i->tam = (uint64_t)s->st_size; i->creado = fecha(&s->st_ctime); i->usado = fecha(&s->st_atime); i->escrito = fecha(&s->st_mtime); i->carpeta = !!SCE_S_ISDIR(s->st_mode); if (i->carpeta) i->tam = 0; }
int os_info_ruta(const char *ruta, struct os_info *i) { char v[1024]; SceIoStat s; int r = sceIoGetstat(os_vita_ruta(ruta, v, sizeof v), &s); if (r < 0) return error(r, v); rellena(i, &s); return 0; }
int os_info_abierto(void *f, struct os_info *i) { SceIoStat s; int r = sceIoGetstatByFd(FD(f), &s); if (r < 0) return 31; rellena(i, &s); return 0; }
int os_borra(const char *ruta, int c) { char v[1024]; os_vita_ruta(ruta, v, sizeof v); int r = c ? sceIoRmdir(v) : sceIoRemove(v); return r < 0 ? error(r, v) : 0; }
int os_crea_carpeta(const char *ruta) { char v[1024]; SceIoStat s; os_vita_ruta(ruta, v, sizeof v); if (sceIoGetstat(v, &s) >= 0) return 183; int r = sceIoMkdir(v, 0777); return r < 0 ? error(r, v) : 0; }
int os_renombra(const char *de, const char *a, int reemplaza) {
    char v[1024], w[1024], viejo[1032]; SceIoStat s; os_vita_ruta(de, v, sizeof v); os_vita_ruta(a, w, sizeof w);
    int r = sceIoGetstat(v, &s); if (r < 0) return error(r, v);
    int hay = sceIoGetstat(w, &s) >= 0; if (hay && !reemplaza) return 183;
    if (hay) { snprintf(viejo, sizeof viejo, "%s.viejo", w); sceIoRemove(viejo); if ((r = sceIoRename(w, viejo)) < 0) return error(r, w); }   /* el destino no se pierde si falla */
    r = sceIoRename(v, w); if (r < 0) { if (hay) sceIoRename(viejo, w); return error(r, w); }
    if (hay) sceIoRemove(viejo);
    return 0;
}
int os_recorta(void *f) { SceIoStat s; memset(&s, 0, sizeof s); s.st_size = sceIoLseek(FD(f), 0, SCE_SEEK_CUR); return sceIoChstatByFd(FD(f), &s, 4) < 0 ? 31 : 0; }   /* 4: SCE_CST_SIZE */
int os_cambia_dir(const char *ruta) {
    struct os_info i; int e = os_info_ruta(ruta, &i); if (e) return e; if (!i.carpeta) return 267;
    snprintf(g_dir, sizeof g_dir, "%s", ruta); size_t k = strlen(g_dir); while (k > 2 && g_dir[k - 1] == '\\') g_dir[--k] = 0; return 0;
}
void os_dir_actual(char *b, size_t n) { snprintf(b, n, "%s%s", g_dir, g_dir[2] ? "" : "\\"); }
int os_carpeta(const uint8_t guid[16], char *b, size_t n) { (void)guid; sceIoMkdir(RAIZ "/usuario", 0777); snprintf(b, n, "C:\\usuario"); return 0; }

/* ---------------- varios ---------------- */
void os_consola(const void *b, uint32_t n) { bench_log("[juego] %.*s%s", (int)n, (const char *)b, n && ((const char *)b)[n - 1] == '\n' ? "" : "\n"); }
/* variables: ux0:data/carrion/entorno.txt, una NOMBRE=valor por linea */
int os_entorno(const char *nombre, char *b, size_t n) {
    static char txt[2048]; static int leido;
    if (!leido) { leido = 1; SceUID f = sceIoOpen(RAIZ "/entorno.txt", SCE_O_RDONLY, 0); if (f >= 0) { int r = sceIoRead(f, txt, sizeof txt - 1); txt[r > 0 ? r : 0] = 0; sceIoClose(f); } }
    size_t l = strlen(nombre);
    for (const char *p = txt; *p;) {
        size_t k = strcspn(p, "\r\n");
        if (k > l && !strncmp(p, nombre, l) && p[l] == '=') { k -= l + 1; if (k >= n) return -1; memcpy(b, p + l + 1, k); b[k] = 0; return (int)k; }
        p += k; p += strspn(p, "\r\n");
    }
    return -1;
}
void os_azar(void *b, uint32_t n) { for (uint8_t *p = b; n;) { uint32_t k = n > 64 ? 64 : n; sceKernelGetRandomNumber(p, k); p += k; n -= k; } }
static int g_relanza;
void os_relanza(void) { g_relanza = 1; }
void os_fin(int codigo) { if (g_relanza) bench_log("[vita] el juego pidio reiniciarse (Mod Loader): se cierra\n"); sceKernelExitProcess(codigo); for (;;) sceKernelDelayThread(1000000); }
