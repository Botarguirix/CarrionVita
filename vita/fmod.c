#define _GNU_SOURCE
/* Sonido: el FMOD Studio 1.10 oficial para Android (ARMv7), cargado en la Vita.
 * Las bibliotecas (libfmod.so y libfmodstudio.so del "FMOD Studio API" para Android) las descarga el usuario de fmod.com
 * y se suben a ux0:data/carrion/fmod/; no van en el repositorio ni en la VPK. Si no estan, el juego sigue mudo (nativas.c).
 *
 * Tres piezas:
 *  - un cargador de .so: el codigo, en un bloque RX y los datos, a la distancia fija que esperan, en uno RW (los dos con
 *    kubridge, que deja elegir la direccion); reubicaciones REL de ARM y constructores;
 *  - las funciones de bionic que piden (unas 120), sobre newlib y el nucleo de la Vita. Android usa softfp: lo que pasa o
 *    devuelve float/double lleva pcs("aapcs");
 *  - la salida: un "output plugin" de FMOD que mezcla en estereo de 16 bits a 48 kHz y lo manda a sceAudioOut.
 * Las nativas del juego (ABI de Windows x64) llaman a la API C de FMOD; solo cambia la descripcion de un parametro, que lleva
 * un puntero y en x64 ocupa mas. */
#include <psp2/audioout.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <elf.h>
#include <errno.h>
#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "x64rt.h"
#include "../runtime/os.h"
#define RAIZ "ux0:data/carrion"
#define FP __attribute__((pcs("aapcs")))
void bench_log(const char *fmt, ...); const char *os_vita_ruta(const char *r, char *b, size_t n); uint32_t os_vita_libre(void);
static inline float fl(double d) { union { double d; float f[2]; } u = {d}; return u.f[0]; }
#define P(v) ((void *)(uintptr_t)(uint32_t)(v))
#define PILA(i) M64(rsp + 8 + 8 * (i))
static int g_reg;                                   /* CARRION_FMODREG: anota las llamadas del juego a FMOD */

/* ======================= kubridge ======================= */
typedef struct { SceSize size; SceUInt32 f4, attr, vbase; SceUInt32 resto[18]; } ku_opt;      /* SceKernelAllocMemBlockKernelOpt */
SceUID _vshKernelSearchModuleByName(const char *n, const void *b);
SceUID kuKernelAllocMemBlock(const char *name, SceKernelMemBlockType type, SceSize size, ku_opt *opt);
void kuKernelFlushCaches(const void *ptr, SceSize len);
int kuKernelCpuUnrestrictedMemcpy(void *dst, const void *src, SceSize len);
static SceUID bloque_en(const char *n, uint32_t tipo, uint32_t dir, uint32_t tam) {
    ku_opt o; memset(&o, 0, sizeof o); o.size = sizeof o; o.attr = 1; o.vbase = dir;            /* attr 1: direccion fija */
    return kuKernelAllocMemBlock(n, tipo, tam, &o);
}

/* ======================= cargador de .so ======================= */
struct so { const char *nombre; uint8_t *b; Elf32_Sym *sym; const char *str; uint32_t nsym; };
static struct so g_fmod, g_studio;
static void *busca_local(struct so *s, const char *n) {
    for (uint32_t i = 1; i < s->nsym; i++) if (s->sym[i].st_shndx && !strcmp(s->str + s->sym[i].st_name, n)) return s->b + s->sym[i].st_value;
    return NULL;
}
static void *shim(const char *n);
static const char *g_faltan[64]; static int g_nfaltan;
static int sin_hacer(void) { bench_log("[fmod] llamada a una funcion de Android sin hacer\n"); return 0; }
static void *resuelve(struct so *s, const char *n) {
    void *p = shim(n); if (p) return p;
    if (s != &g_fmod && g_fmod.b && (p = busca_local(&g_fmod, n))) return p;
    if (g_nfaltan < 64) g_faltan[g_nfaltan++] = n;
    return (void *)sin_hacer;
}
static int so_carga(struct so *s, const char *ruta) {
    SceUID f = sceIoOpen(ruta, SCE_O_RDONLY, 0); if (f < 0) return -1;
    int tam = (int)sceIoLseek(f, 0, SCE_SEEK_END); sceIoLseek(f, 0, SCE_SEEK_SET);
    uint8_t *e = malloc(tam); if (!e || sceIoRead(f, e, tam) != tam) { sceIoClose(f); free(e); return -2; } sceIoClose(f);
    Elf32_Ehdr *h = (Elf32_Ehdr *)e; Elf32_Phdr *ph = (Elf32_Phdr *)(e + h->e_phoff), *t = NULL, *d = NULL, *dyn = NULL;
    for (int i = 0; i < h->e_phnum; i++) { if (ph[i].p_type == PT_LOAD) { if (!t) t = &ph[i]; else d = &ph[i]; } if (ph[i].p_type == PT_DYNAMIC) dyn = &ph[i]; }
    if (!t || !d || !dyn || t->p_vaddr) { free(e); return -3; }
    uint32_t tt = (t->p_memsz + 0xFFF) & ~0xFFFu, d0 = d->p_vaddr & ~0xFFFu, dt = ((d->p_vaddr + d->p_memsz + 0xFFF) & ~0xFFFu) - d0;
    if (d0 < tt) { free(e); return -4; }
    /* una direccion libre: se pide un bloque del tamano de todo, se mira donde cae y se suelta */
    void *q; SceUID r = sceKernelAllocMemBlock("so_sitio", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, ((d0 + dt + 0xFFFFF) & ~0xFFFFFu) + 0x100000, NULL);
    if (r < 0) { free(e); return -5; }
    sceKernelGetMemBlockBase(r, &q); uint32_t base = ((uint32_t)q + 0xFFFFF) & ~0xFFFFFu; sceKernelFreeMemBlock(r);
    SceUID bt = bloque_en("so_rx", 0x0C20D050 /* USER_RX */, base, tt), bd = bloque_en("so_rw", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, base + d0, dt);
    if (bt < 0 || bd < 0) { bench_log("[fmod] %s: kubridge no da los bloques (0x%08X 0x%08X)\n", ruta, bt, bd); free(e); return -6; }
    s->b = (uint8_t *)base;
    uint8_t *tx = calloc(1, tt); memcpy(tx, e + t->p_offset, t->p_filesz);
    kuKernelCpuUnrestrictedMemcpy(s->b, tx, tt); kuKernelFlushCaches(s->b, tt); free(tx);
    memset(s->b + d0, 0, dt); memcpy(s->b + d->p_vaddr, e + d->p_offset, d->p_filesz); free(e);
    Elf32_Dyn *dy = (Elf32_Dyn *)(s->b + dyn->p_vaddr); uint32_t rel = 0, nrel = 0, jr = 0, njr = 0, ia = 0, nia = 0, ini = 0, *hash = NULL;
    for (; dy->d_tag; dy++) switch (dy->d_tag) {
        case DT_SYMTAB: s->sym = (Elf32_Sym *)(s->b + dy->d_un.d_ptr); break;
        case DT_STRTAB: s->str = (const char *)(s->b + dy->d_un.d_ptr); break;
        case DT_HASH: hash = (uint32_t *)(s->b + dy->d_un.d_ptr); break;
        case DT_REL: rel = dy->d_un.d_ptr; break; case DT_RELSZ: nrel = dy->d_un.d_val / 8; break;
        case DT_JMPREL: jr = dy->d_un.d_ptr; break; case DT_PLTRELSZ: njr = dy->d_un.d_val / 8; break;
        case DT_INIT_ARRAY: ia = dy->d_un.d_ptr; break; case DT_INIT_ARRAYSZ: nia = dy->d_un.d_val / 4; break;
        case DT_INIT: ini = dy->d_un.d_ptr; break;
    }
    s->nsym = hash ? hash[1] : 0; int raras = 0;
    for (int k = 0; k < 2; k++) {
        Elf32_Rel *R = (Elf32_Rel *)(s->b + (k ? jr : rel)); uint32_t n = k ? njr : nrel;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t *a = (uint32_t *)(s->b + R[i].r_offset), y = ELF32_R_SYM(R[i].r_info); Elf32_Sym *sy = &s->sym[y];
            uint32_t S = 0; if (y) S = sy->st_shndx ? (uint32_t)(s->b + sy->st_value) : (uint32_t)resuelve(s, s->str + sy->st_name);
            switch (ELF32_R_TYPE(R[i].r_info)) {
                case R_ARM_RELATIVE: *a += base; break;
                case R_ARM_ABS32: *a += S; break;
                case R_ARM_GLOB_DAT: case R_ARM_JUMP_SLOT: *a = S; break;
                default: raras++;
            }
        }
    }
    for (int i = 0; i < g_nfaltan; i++) bench_log("[fmod] %s: falta %s\n", s->nombre, g_faltan[i]);
    if (raras) bench_log("[fmod] %s: %d reubicaciones de tipo desconocido\n", s->nombre, raras);
    g_nfaltan = 0;
    if (ini) ((void (*)(void))(s->b + ini))();
    for (uint32_t i = 0; i < nia; i++) { void (*c)(void) = ((void (**)(void))(s->b + ia))[i]; if ((uint32_t)c > 1 && (uint32_t)c != 0xFFFFFFFFu) c(); }
    bench_log("[fmod] %s en 0x%08X: %u KiB de codigo, %u KiB de datos, %u simbolos\n", s->nombre, base, tt >> 10, dt >> 10, s->nsym);
    return 0;
}

/* ======================= bionic sobre newlib y la Vita ======================= */
static SceKernelLwMutexWork g_cg;                   /* para inicios perezosos (mutex estaticos, pthread_once, guardas de C++) */
static void cg(int c) { if (c) sceKernelLockLwMutex(&g_cg, 1, NULL); else sceKernelUnlockLwMutex(&g_cg, 1); }
/* pthread_mutex_t de bionic: 4 bytes. Guarda un puntero a un LwMutex (recursivo: tambien vale para los que no lo son) */
static SceKernelLwMutexWork *mx(int *m) {
    SceKernelLwMutexWork *w = (SceKernelLwMutexWork *)__atomic_load_n(m, __ATOMIC_ACQUIRE); if (w) return w;
    cg(1); if (!(w = (SceKernelLwMutexWork *)*m)) { w = memalign(8, sizeof *w); sceKernelCreateLwMutex(w, "fmod", 2, 0, NULL); __atomic_store_n(m, (int)w, __ATOMIC_RELEASE); } cg(0); return w;
}
static int b_mutex_init(int *m, const int *a) { (void)a; *m = 0; mx(m); return 0; }
static int b_mutex_destroy(int *m) { SceKernelLwMutexWork *w = (SceKernelLwMutexWork *)*m; if (w) { sceKernelDeleteLwMutex(w); free(w); } *m = 0; return 0; }
static int b_mutex_lock(int *m) { sceKernelLockLwMutex(mx(m), 1, NULL); return 0; }
static int b_mutex_trylock(int *m) { return sceKernelTryLockLwMutex(mx(m), 1) < 0 ? EBUSY : 0; }
static int b_mutex_unlock(int *m) { sceKernelUnlockLwMutex(mx(m), 1); return 0; }
static int b_cero(void) { return 0; }
static int b_menos1(void) { errno = ENOSYS; return -1; }
static int b_attr_init(uint32_t *a) { memset(a, 0, 24); return 0; }
static int b_attr_setstacksize(uint32_t *a, uint32_t n) { a[2] = n; return 0; }
static int b_attr_setdetach(uint32_t *a, int d) { a[0] = d; return 0; }
struct arr { void *(*fn)(void *); void *arg; };
/* Hilos de FMOD: subnormales a cero (FZ, bit 24), como el NEON. La VFP del Cortex-A9 los trata despacio y las colas de la
 * reverberacion estan llenas de ellos. Solo afecta al audio; los hilos del juego siguen sin FZ. CARRION_FMODFZ=0 lo quita. */
static uint32_t g_fpscr = 1u << 24;
static int g_fmod_af = 7;                             /* CARRION_FMOD_AFINIDAD: mascara de nucleos de los hilos de FMOD */
static int arranca(SceSize n, void *p) { (void)n; struct arr a = *(struct arr *)p; __asm__ volatile("vmsr fpscr, %0" :: "r"(g_fpscr)); a.fn(a.arg); return sceKernelExitDeleteThread(0); }
static int b_create(int *t, const uint32_t *a, void *(*fn)(void *), void *arg) {
    uint32_t pila = a && a[2] ? a[2] : 256u << 10; if (pila < 64u << 10) pila = 64u << 10;
    SceUID h = sceKernelCreateThread("fmod", arranca, 100, (pila + 0xFFF) & ~0xFFFu, 0, g_fmod_af << 16, NULL);
    if (h < 0) { bench_log("[fmod] no se pudo crear un hilo: 0x%08X\n", h); return EAGAIN; }
    struct arr x = { fn, arg }; *t = h; sceKernelStartThread(h, sizeof x, &x); return 0;
}
static int b_self(void) { return sceKernelGetThreadId(); }
static int b_once(int *o, void (*f)(void)) { if (__atomic_load_n(o, __ATOMIC_ACQUIRE)) return 0; cg(1); if (!*o) { f(); __atomic_store_n(o, 1, __ATOMIC_RELEASE); } cg(0); return 0; }
static int b_sem_init(int *s, int sh, unsigned v) { (void)sh; *s = sceKernelCreateSema("fmod", 0, (int)v, 0x7FFFFFFF, NULL); return *s < 0 ? -1 : 0; }
static int b_sem_destroy(int *s) { sceKernelDeleteSema(*s); return 0; }
static int b_sem_post(int *s) { sceKernelSignalSema(*s, 1); return 0; }
static int b_sem_wait(int *s) { return sceKernelWaitSema(*s, 1, NULL) < 0 ? -1 : 0; }
/* setpriority(PRIO_PROCESS, tid, nice): FMOD sube asi su hilo de mezcla. Nice -20..19 -> prioridad de la Vita */
static int b_setpriority(int w, int quien, int nice) { (void)w; int p = 128 + nice * 2; if (p < 64) p = 64; if (p > 190) p = 190; sceKernelChangeThreadPriority(quien ? quien : 0, p); return 0; }
static long b_syscall(long n, long a, long b) {
    if (n == 224) return sceKernelGetThreadId();             /* gettid */
    if (n == 241) return 0;                                   /* sched_setaffinity */
    static int v; if (v++ < 8) bench_log("[fmod] syscall %ld (%ld, %ld) sin hacer\n", n, a, b); errno = ENOSYS; return -1;
}
static int b_usleep(unsigned us) { sceKernelDelayThread(us ? us : 1); return 0; }
static int b_gettimeofday(int32_t *tv, void *tz) { (void)tz; uint64_t t = sceKernelGetProcessTimeWide(); tv[0] = (int32_t)(t / 1000000); tv[1] = (int32_t)(t % 1000000); return 0; }
static int b_select(int n, void *r, void *w, void *e, int32_t *to) { (void)n; (void)r; (void)w; (void)e; if (to) sceKernelDelayThread((SceUInt)(to[0] * 1000000 + to[1])); return 0; }
/* Archivos de Linux que lee la biblioteca cpufeatures de Android (dentro de FMOD): se dan con lo que tiene la Vita,
 * un Cortex-A9 con VFPv3 y NEON. Sin ellos FMOD no encuentra la unidad de coma flotante y no arranca. */
static const uint32_t AUXV[] = { 16, 2 | 4 | 16 | 64 | 128 | 4096 | 8192 | 32768 | 65536, 26, 0, 0, 0 };   /* AT_HWCAP: half thumb fastmult vfp edsp neon vfpv3 tls vfpd32 */
static const char CPUINFO[] = "Processor\t: ARMv7 Processor rev 0 (v7l)\nprocessor\t: 0\nprocessor\t: 1\nprocessor\t: 2\n"
    "Features\t: swp half thumb fastmult vfp edsp neon vfpv3 tls vfpd32\nCPU implementer\t: 0x41\nCPU architecture: 7\nCPU variant\t: 0x2\n"
    "CPU part\t: 0xc09\nCPU revision\t: 0\n\nHardware\t: PS Vita\n";
#define FALSO0 0x7F000000
static const struct { const char *ruta; const void *d; unsigned n; } FALSOS[] = {
    { "/proc/self/auxv", AUXV, sizeof AUXV }, { "/proc/cpuinfo", CPUINFO, sizeof CPUINFO - 1 },
    { "/sys/devices/system/cpu/present", "0-2\n", 4 }, { "/sys/devices/system/cpu/possible", "0-2\n", 4 },
};
static unsigned g_falso_pos[4];
static int b_open(const char *p, int fl, int m) {
    for (int i = 0; i < 4; i++) if (!strcmp(p, FALSOS[i].ruta)) { g_falso_pos[i] = 0; return FALSO0 + i; }
    (void)m; if (!strncmp(p, "/proc", 5) || !strncmp(p, "/sys", 4) || !strncmp(p, "/dev", 4)) { bench_log("[fmod] open(\"%s\"): no hay\n", p); errno = ENOENT; return -1; }
    int f = (fl & 3) == 2 ? SCE_O_RDWR : (fl & 3) == 1 ? SCE_O_WRONLY : SCE_O_RDONLY; if (fl & 0100) f |= SCE_O_CREAT; if (fl & 01000) f |= SCE_O_TRUNC; if (fl & 02000) f |= SCE_O_APPEND;
    int r = sceIoOpen(p, f, 0666); if (r < 0) { errno = ENOENT; return -1; } return r;
}
static int b_read(int f, void *b, unsigned n) {
    if ((unsigned)(f - FALSO0) < 4) { int i = f - FALSO0; unsigned q = FALSOS[i].n - g_falso_pos[i]; if (n > q) n = q; memcpy(b, (const char *)FALSOS[i].d + g_falso_pos[i], n); g_falso_pos[i] += n; return (int)n; }
    int r = sceIoRead(f, b, n); return r < 0 ? -1 : r;
}
static int b_close(int f) { if ((unsigned)(f - FALSO0) >= 4) sceIoClose(f); return 0; }
static void *b_dlopen(const char *n, int f) { (void)f; bench_log("[fmod] dlopen(\"%s\"): no hay\n", n ? n : "(nulo)"); return NULL; }
static const char *b_dlerror(void) { return "sin bibliotecas dinamicas"; }
static int *b_errno(void) { return &errno; }
/* FILE de bionic: los de __sF (stdin, stdout, stderr) van al registro; los demas son FILE de newlib, abiertos con fopen */
static uint8_t g_sF[3 * 84];
#define ES_SF(f) ((uint8_t *)(f) >= g_sF && (uint8_t *)(f) < g_sF + sizeof g_sF)
static int b_fprintf(FILE *f, const char *fmt, ...) { va_list v; va_start(v, fmt); int r; if (ES_SF(f)) { char b[512]; r = vsnprintf(b, sizeof b, fmt, v); bench_log("[fmod] %s", b); } else r = vfprintf(f, fmt, v); va_end(v); return r; }
static int b_fputs(const char *t, FILE *f) { if (ES_SF(f)) { bench_log("[fmod] %s", t); return 1; } return fputs(t, f); }
static const char *b_gai_strerror(int e) { (void)e; return "sin red"; }
static int b_fputc(int c, FILE *f) { return ES_SF(f) ? c : fputc(c, f); }
static int b_fflush(FILE *f) { return !f || ES_SF(f) ? 0 : fflush(f); }
static size_t b_fwrite(const void *p, size_t a, size_t n, FILE *f) { if (ES_SF(f)) { bench_log("[fmod] %.*s", (int)(a * n), (const char *)p); return n; } return fwrite(p, a, n, f); }
static FILE *b_fopen(const char *p, const char *m) { FILE *f = fopen(p, m); if (g_reg) bench_log("[fmod] fopen(\"%s\", \"%s\") -> %p\n", p, m, f); return f; }
static void b_aeabi_memset(void *d, size_t n, int c) { memset(d, c, n); }
static void b_aeabi_memclr(void *d, size_t n) { memset(d, 0, n); }
static void b_aeabi_memcpy(void *d, const void *s, size_t n) { memcpy(d, s, n); }
static void b_aeabi_memmove(void *d, const void *s, size_t n) { memmove(d, s, n); }
static int b_guard_acquire(int *g) { if (__atomic_load_n(g, __ATOMIC_ACQUIRE) & 1) return 0; cg(1); if (*g & 1) { cg(0); return 0; } return 1; }
static void b_guard_release(int *g) { __atomic_store_n(g, 1, __ATOMIC_RELEASE); cg(0); }
static void b_aborta(void) { bench_log("[fmod] abort\n"); abort(); }
static void b_assert2(const char *f, int l, const char *fn, const char *m) { bench_log("[fmod] assert %s:%d %s: %s\n", f, l, fn, m); abort(); }
static int b_raise(int s) { bench_log("[fmod] raise(%d)\n", s); return 0; }
static int b_log_write(int pr, const char *tag, const char *t) { bench_log("[fmod] %d %s: %s\n", pr, tag ? tag : "", t ? t : ""); return 1; }
static void *b_find_exidx(void *pc, int *n) { (void)pc; *n = 0; return NULL; }
static void b_delete(void *p) { free(p); }
/* matematicas: Android pasa y devuelve los float/double en registros de enteros */
#define M1(n, t) static FP t b_##n(t x) { return n(x); }
#define M2(n, t) static FP t b_##n(t x, t y) { return n(x, y); }
M1(acosf, float) M1(asinf, float) M1(cos, double) M1(cosf, float) M1(exp2f, float) M1(expf, float) M1(floor, double) M1(floorf, float) M1(log, double) M1(log10f, float)
M1(logf, float) M1(rintf, float) M1(sin, double) M1(sinf, float) M1(tanf, float) M2(atan2f, float) M2(pow, double) M2(powf, float)
static FP double b_frexp(double x, int *e) { return frexp(x, e); }
static FP double b_ldexp(double x, int e) { return ldexp(x, e); }
static FP float b_ldexpf(float x, int e) { return ldexpf(x, e); }
static FP double b_strtod(const char *s, char **e) { return strtod(s, e); }

static const struct { const char *n; void *f; } SH[] = {
#define D(n) {#n, (void *)n}
#define B(n) {#n, (void *)b_##n}
    {"pthread_mutex_init", b_mutex_init}, {"pthread_mutex_destroy", b_mutex_destroy}, {"pthread_mutex_lock", b_mutex_lock}, {"pthread_mutex_trylock", b_mutex_trylock},
    {"pthread_mutex_unlock", b_mutex_unlock}, {"pthread_mutexattr_init", b_cero}, {"pthread_mutexattr_destroy", b_cero}, {"pthread_mutexattr_settype", b_cero},
    {"pthread_attr_init", b_attr_init}, {"pthread_attr_destroy", b_cero}, {"pthread_attr_setstacksize", b_attr_setstacksize}, {"pthread_attr_setdetachstate", b_attr_setdetach},
    {"pthread_create", b_create}, {"pthread_self", b_self}, {"pthread_once", b_once}, {"sem_init", b_sem_init}, {"sem_destroy", b_sem_destroy}, {"sem_post", b_sem_post},
    {"sem_wait", b_sem_wait}, B(setpriority), B(syscall), B(usleep), B(gettimeofday), B(select), B(open), B(read), B(close), {"fcntl", b_cero}, B(dlopen),
    {"dlsym", b_cero}, {"dlclose", b_cero}, B(dlerror), {"__errno", b_errno}, {"__sF", g_sF}, B(fprintf), B(fputs), B(gai_strerror), B(fputc), B(fflush), B(fwrite), B(fopen),
    D(fclose), D(fread), D(fseek), D(ftell), D(feof), D(sprintf), D(vsnprintf), D(sscanf), D(atoi), D(strtol), B(strtod), D(qsort), D(memchr), D(memcmp), D(memcpy),
    D(memmem), D(strcmp), D(strlen), D(strncmp), D(strncpy), D(malloc), D(calloc), D(realloc), D(free), {"_ZdlPv", b_delete},
    {"__aeabi_memcpy", b_aeabi_memcpy}, {"__aeabi_memcpy4", b_aeabi_memcpy}, {"__aeabi_memcpy8", b_aeabi_memcpy}, {"__aeabi_memmove", b_aeabi_memmove},
    {"__aeabi_memmove4", b_aeabi_memmove}, {"__aeabi_memmove8", b_aeabi_memmove}, {"__aeabi_memset", b_aeabi_memset}, {"__aeabi_memset4", b_aeabi_memset},
    {"__aeabi_memset8", b_aeabi_memset}, {"__aeabi_memclr", b_aeabi_memclr}, {"__aeabi_memclr4", b_aeabi_memclr}, {"__aeabi_memclr8", b_aeabi_memclr},
    {"__cxa_atexit", b_cero}, {"__cxa_finalize", b_cero}, {"__cxa_guard_acquire", b_guard_acquire}, {"__cxa_guard_release", b_guard_release},
    {"__cxa_pure_virtual", b_aborta}, {"__cxa_begin_cleanup", b_aborta}, {"__cxa_type_match", b_aborta}, {"__cxa_call_unexpected", b_aborta},
    {"__gnu_Unwind_Find_exidx", b_find_exidx}, {"abort", b_aborta}, {"__assert2", b_assert2}, B(raise), {"__android_log_write", b_log_write},
    {"socket", b_menos1}, {"bind", b_menos1}, {"listen", b_menos1}, {"accept", b_menos1}, {"connect", b_menos1}, {"send", b_menos1}, {"recv", b_menos1},
    {"setsockopt", b_menos1}, {"getsockopt", b_menos1}, {"shutdown", b_menos1}, {"getaddrinfo", b_menos1}, {"freeaddrinfo", b_cero},
    B(acosf), B(asinf), B(atan2f), B(cos), B(cosf), B(exp2f), B(expf), B(floor), B(floorf), B(frexp), B(ldexp), B(ldexpf), B(log), B(log10f), B(logf),
    B(pow), B(powf), B(rintf), B(sin), B(sinf), B(tanf),
};
static void *shim(const char *n) { for (unsigned i = 0; i < sizeof SH / sizeof *SH; i++) if (!strcmp(SH[i].n, n)) return SH[i].f; return NULL; }

/* ======================= una JavaVM de mentira =======================
 * FMOD para Android pregunta a Java (org.fmod.FMOD) por la salida de audio y los recursos de la app. Aqui no hay Java:
 * todas las funciones de JNI responden 0 o "no hay", salvo las que devuelven referencias, que dan una de mentira para que
 * FMOD siga. CARRION_FMODREG anota lo que pide. Indices de JNINativeInterface. */
static int g_obj; static void *g_vm[1], *g_env[1];
static FP void *jni_comun(int i, void *e, void *a, void *b, void *c) {
    (void)e; static uint8_t visto[240]; if (i < 240 && !visto[i]++ && (g_reg || i == 6 || i == 113 || i == 33 || i == 144 || i == 94))
        bench_log("[fmod] JNI %d%s%s %s%s\n", i, i == 6 ? " FindClass " : "", i == 6 ? (char *)a : "", (i == 33 || i == 113 || i == 94 || i == 144) ? (char *)b : "", (i == 33 || i == 113 || i == 94 || i == 144) ? (char *)c : "");
    switch (i) {
    case 4: return (void *)0x00010006;                                                      /* GetVersion */
    case 6: case 21: case 25: case 31: case 33: case 94: case 113: case 144: case 167: case 226: return &g_obj;   /* clases, metodos, refs */
    case 169: return (void *)"";                                                            /* GetStringUTFChars */
    case 219: *(void **)a = g_vm; return 0;                                                 /* GetJavaVM */
    default: return 0;
    }
}
static FP void *jni_0(void *e, void *a, void *b, void *c) { return jni_comun(0, e, a, b, c); }
static FP void *jni_1(void *e, void *a, void *b, void *c) { return jni_comun(1, e, a, b, c); }
static FP void *jni_2(void *e, void *a, void *b, void *c) { return jni_comun(2, e, a, b, c); }
static FP void *jni_3(void *e, void *a, void *b, void *c) { return jni_comun(3, e, a, b, c); }
static FP void *jni_4(void *e, void *a, void *b, void *c) { return jni_comun(4, e, a, b, c); }
static FP void *jni_5(void *e, void *a, void *b, void *c) { return jni_comun(5, e, a, b, c); }
static FP void *jni_6(void *e, void *a, void *b, void *c) { return jni_comun(6, e, a, b, c); }
static FP void *jni_7(void *e, void *a, void *b, void *c) { return jni_comun(7, e, a, b, c); }
static FP void *jni_8(void *e, void *a, void *b, void *c) { return jni_comun(8, e, a, b, c); }
static FP void *jni_9(void *e, void *a, void *b, void *c) { return jni_comun(9, e, a, b, c); }
static FP void *jni_10(void *e, void *a, void *b, void *c) { return jni_comun(10, e, a, b, c); }
static FP void *jni_11(void *e, void *a, void *b, void *c) { return jni_comun(11, e, a, b, c); }
static FP void *jni_12(void *e, void *a, void *b, void *c) { return jni_comun(12, e, a, b, c); }
static FP void *jni_13(void *e, void *a, void *b, void *c) { return jni_comun(13, e, a, b, c); }
static FP void *jni_14(void *e, void *a, void *b, void *c) { return jni_comun(14, e, a, b, c); }
static FP void *jni_15(void *e, void *a, void *b, void *c) { return jni_comun(15, e, a, b, c); }
static FP void *jni_16(void *e, void *a, void *b, void *c) { return jni_comun(16, e, a, b, c); }
static FP void *jni_17(void *e, void *a, void *b, void *c) { return jni_comun(17, e, a, b, c); }
static FP void *jni_18(void *e, void *a, void *b, void *c) { return jni_comun(18, e, a, b, c); }
static FP void *jni_19(void *e, void *a, void *b, void *c) { return jni_comun(19, e, a, b, c); }
static FP void *jni_20(void *e, void *a, void *b, void *c) { return jni_comun(20, e, a, b, c); }
static FP void *jni_21(void *e, void *a, void *b, void *c) { return jni_comun(21, e, a, b, c); }
static FP void *jni_22(void *e, void *a, void *b, void *c) { return jni_comun(22, e, a, b, c); }
static FP void *jni_23(void *e, void *a, void *b, void *c) { return jni_comun(23, e, a, b, c); }
static FP void *jni_24(void *e, void *a, void *b, void *c) { return jni_comun(24, e, a, b, c); }
static FP void *jni_25(void *e, void *a, void *b, void *c) { return jni_comun(25, e, a, b, c); }
static FP void *jni_26(void *e, void *a, void *b, void *c) { return jni_comun(26, e, a, b, c); }
static FP void *jni_27(void *e, void *a, void *b, void *c) { return jni_comun(27, e, a, b, c); }
static FP void *jni_28(void *e, void *a, void *b, void *c) { return jni_comun(28, e, a, b, c); }
static FP void *jni_29(void *e, void *a, void *b, void *c) { return jni_comun(29, e, a, b, c); }
static FP void *jni_30(void *e, void *a, void *b, void *c) { return jni_comun(30, e, a, b, c); }
static FP void *jni_31(void *e, void *a, void *b, void *c) { return jni_comun(31, e, a, b, c); }
static FP void *jni_32(void *e, void *a, void *b, void *c) { return jni_comun(32, e, a, b, c); }
static FP void *jni_33(void *e, void *a, void *b, void *c) { return jni_comun(33, e, a, b, c); }
static FP void *jni_34(void *e, void *a, void *b, void *c) { return jni_comun(34, e, a, b, c); }
static FP void *jni_35(void *e, void *a, void *b, void *c) { return jni_comun(35, e, a, b, c); }
static FP void *jni_36(void *e, void *a, void *b, void *c) { return jni_comun(36, e, a, b, c); }
static FP void *jni_37(void *e, void *a, void *b, void *c) { return jni_comun(37, e, a, b, c); }
static FP void *jni_38(void *e, void *a, void *b, void *c) { return jni_comun(38, e, a, b, c); }
static FP void *jni_39(void *e, void *a, void *b, void *c) { return jni_comun(39, e, a, b, c); }
static FP void *jni_40(void *e, void *a, void *b, void *c) { return jni_comun(40, e, a, b, c); }
static FP void *jni_41(void *e, void *a, void *b, void *c) { return jni_comun(41, e, a, b, c); }
static FP void *jni_42(void *e, void *a, void *b, void *c) { return jni_comun(42, e, a, b, c); }
static FP void *jni_43(void *e, void *a, void *b, void *c) { return jni_comun(43, e, a, b, c); }
static FP void *jni_44(void *e, void *a, void *b, void *c) { return jni_comun(44, e, a, b, c); }
static FP void *jni_45(void *e, void *a, void *b, void *c) { return jni_comun(45, e, a, b, c); }
static FP void *jni_46(void *e, void *a, void *b, void *c) { return jni_comun(46, e, a, b, c); }
static FP void *jni_47(void *e, void *a, void *b, void *c) { return jni_comun(47, e, a, b, c); }
static FP void *jni_48(void *e, void *a, void *b, void *c) { return jni_comun(48, e, a, b, c); }
static FP void *jni_49(void *e, void *a, void *b, void *c) { return jni_comun(49, e, a, b, c); }
static FP void *jni_50(void *e, void *a, void *b, void *c) { return jni_comun(50, e, a, b, c); }
static FP void *jni_51(void *e, void *a, void *b, void *c) { return jni_comun(51, e, a, b, c); }
static FP void *jni_52(void *e, void *a, void *b, void *c) { return jni_comun(52, e, a, b, c); }
static FP void *jni_53(void *e, void *a, void *b, void *c) { return jni_comun(53, e, a, b, c); }
static FP void *jni_54(void *e, void *a, void *b, void *c) { return jni_comun(54, e, a, b, c); }
static FP void *jni_55(void *e, void *a, void *b, void *c) { return jni_comun(55, e, a, b, c); }
static FP void *jni_56(void *e, void *a, void *b, void *c) { return jni_comun(56, e, a, b, c); }
static FP void *jni_57(void *e, void *a, void *b, void *c) { return jni_comun(57, e, a, b, c); }
static FP void *jni_58(void *e, void *a, void *b, void *c) { return jni_comun(58, e, a, b, c); }
static FP void *jni_59(void *e, void *a, void *b, void *c) { return jni_comun(59, e, a, b, c); }
static FP void *jni_60(void *e, void *a, void *b, void *c) { return jni_comun(60, e, a, b, c); }
static FP void *jni_61(void *e, void *a, void *b, void *c) { return jni_comun(61, e, a, b, c); }
static FP void *jni_62(void *e, void *a, void *b, void *c) { return jni_comun(62, e, a, b, c); }
static FP void *jni_63(void *e, void *a, void *b, void *c) { return jni_comun(63, e, a, b, c); }
static FP void *jni_64(void *e, void *a, void *b, void *c) { return jni_comun(64, e, a, b, c); }
static FP void *jni_65(void *e, void *a, void *b, void *c) { return jni_comun(65, e, a, b, c); }
static FP void *jni_66(void *e, void *a, void *b, void *c) { return jni_comun(66, e, a, b, c); }
static FP void *jni_67(void *e, void *a, void *b, void *c) { return jni_comun(67, e, a, b, c); }
static FP void *jni_68(void *e, void *a, void *b, void *c) { return jni_comun(68, e, a, b, c); }
static FP void *jni_69(void *e, void *a, void *b, void *c) { return jni_comun(69, e, a, b, c); }
static FP void *jni_70(void *e, void *a, void *b, void *c) { return jni_comun(70, e, a, b, c); }
static FP void *jni_71(void *e, void *a, void *b, void *c) { return jni_comun(71, e, a, b, c); }
static FP void *jni_72(void *e, void *a, void *b, void *c) { return jni_comun(72, e, a, b, c); }
static FP void *jni_73(void *e, void *a, void *b, void *c) { return jni_comun(73, e, a, b, c); }
static FP void *jni_74(void *e, void *a, void *b, void *c) { return jni_comun(74, e, a, b, c); }
static FP void *jni_75(void *e, void *a, void *b, void *c) { return jni_comun(75, e, a, b, c); }
static FP void *jni_76(void *e, void *a, void *b, void *c) { return jni_comun(76, e, a, b, c); }
static FP void *jni_77(void *e, void *a, void *b, void *c) { return jni_comun(77, e, a, b, c); }
static FP void *jni_78(void *e, void *a, void *b, void *c) { return jni_comun(78, e, a, b, c); }
static FP void *jni_79(void *e, void *a, void *b, void *c) { return jni_comun(79, e, a, b, c); }
static FP void *jni_80(void *e, void *a, void *b, void *c) { return jni_comun(80, e, a, b, c); }
static FP void *jni_81(void *e, void *a, void *b, void *c) { return jni_comun(81, e, a, b, c); }
static FP void *jni_82(void *e, void *a, void *b, void *c) { return jni_comun(82, e, a, b, c); }
static FP void *jni_83(void *e, void *a, void *b, void *c) { return jni_comun(83, e, a, b, c); }
static FP void *jni_84(void *e, void *a, void *b, void *c) { return jni_comun(84, e, a, b, c); }
static FP void *jni_85(void *e, void *a, void *b, void *c) { return jni_comun(85, e, a, b, c); }
static FP void *jni_86(void *e, void *a, void *b, void *c) { return jni_comun(86, e, a, b, c); }
static FP void *jni_87(void *e, void *a, void *b, void *c) { return jni_comun(87, e, a, b, c); }
static FP void *jni_88(void *e, void *a, void *b, void *c) { return jni_comun(88, e, a, b, c); }
static FP void *jni_89(void *e, void *a, void *b, void *c) { return jni_comun(89, e, a, b, c); }
static FP void *jni_90(void *e, void *a, void *b, void *c) { return jni_comun(90, e, a, b, c); }
static FP void *jni_91(void *e, void *a, void *b, void *c) { return jni_comun(91, e, a, b, c); }
static FP void *jni_92(void *e, void *a, void *b, void *c) { return jni_comun(92, e, a, b, c); }
static FP void *jni_93(void *e, void *a, void *b, void *c) { return jni_comun(93, e, a, b, c); }
static FP void *jni_94(void *e, void *a, void *b, void *c) { return jni_comun(94, e, a, b, c); }
static FP void *jni_95(void *e, void *a, void *b, void *c) { return jni_comun(95, e, a, b, c); }
static FP void *jni_96(void *e, void *a, void *b, void *c) { return jni_comun(96, e, a, b, c); }
static FP void *jni_97(void *e, void *a, void *b, void *c) { return jni_comun(97, e, a, b, c); }
static FP void *jni_98(void *e, void *a, void *b, void *c) { return jni_comun(98, e, a, b, c); }
static FP void *jni_99(void *e, void *a, void *b, void *c) { return jni_comun(99, e, a, b, c); }
static FP void *jni_100(void *e, void *a, void *b, void *c) { return jni_comun(100, e, a, b, c); }
static FP void *jni_101(void *e, void *a, void *b, void *c) { return jni_comun(101, e, a, b, c); }
static FP void *jni_102(void *e, void *a, void *b, void *c) { return jni_comun(102, e, a, b, c); }
static FP void *jni_103(void *e, void *a, void *b, void *c) { return jni_comun(103, e, a, b, c); }
static FP void *jni_104(void *e, void *a, void *b, void *c) { return jni_comun(104, e, a, b, c); }
static FP void *jni_105(void *e, void *a, void *b, void *c) { return jni_comun(105, e, a, b, c); }
static FP void *jni_106(void *e, void *a, void *b, void *c) { return jni_comun(106, e, a, b, c); }
static FP void *jni_107(void *e, void *a, void *b, void *c) { return jni_comun(107, e, a, b, c); }
static FP void *jni_108(void *e, void *a, void *b, void *c) { return jni_comun(108, e, a, b, c); }
static FP void *jni_109(void *e, void *a, void *b, void *c) { return jni_comun(109, e, a, b, c); }
static FP void *jni_110(void *e, void *a, void *b, void *c) { return jni_comun(110, e, a, b, c); }
static FP void *jni_111(void *e, void *a, void *b, void *c) { return jni_comun(111, e, a, b, c); }
static FP void *jni_112(void *e, void *a, void *b, void *c) { return jni_comun(112, e, a, b, c); }
static FP void *jni_113(void *e, void *a, void *b, void *c) { return jni_comun(113, e, a, b, c); }
static FP void *jni_114(void *e, void *a, void *b, void *c) { return jni_comun(114, e, a, b, c); }
static FP void *jni_115(void *e, void *a, void *b, void *c) { return jni_comun(115, e, a, b, c); }
static FP void *jni_116(void *e, void *a, void *b, void *c) { return jni_comun(116, e, a, b, c); }
static FP void *jni_117(void *e, void *a, void *b, void *c) { return jni_comun(117, e, a, b, c); }
static FP void *jni_118(void *e, void *a, void *b, void *c) { return jni_comun(118, e, a, b, c); }
static FP void *jni_119(void *e, void *a, void *b, void *c) { return jni_comun(119, e, a, b, c); }
static FP void *jni_120(void *e, void *a, void *b, void *c) { return jni_comun(120, e, a, b, c); }
static FP void *jni_121(void *e, void *a, void *b, void *c) { return jni_comun(121, e, a, b, c); }
static FP void *jni_122(void *e, void *a, void *b, void *c) { return jni_comun(122, e, a, b, c); }
static FP void *jni_123(void *e, void *a, void *b, void *c) { return jni_comun(123, e, a, b, c); }
static FP void *jni_124(void *e, void *a, void *b, void *c) { return jni_comun(124, e, a, b, c); }
static FP void *jni_125(void *e, void *a, void *b, void *c) { return jni_comun(125, e, a, b, c); }
static FP void *jni_126(void *e, void *a, void *b, void *c) { return jni_comun(126, e, a, b, c); }
static FP void *jni_127(void *e, void *a, void *b, void *c) { return jni_comun(127, e, a, b, c); }
static FP void *jni_128(void *e, void *a, void *b, void *c) { return jni_comun(128, e, a, b, c); }
static FP void *jni_129(void *e, void *a, void *b, void *c) { return jni_comun(129, e, a, b, c); }
static FP void *jni_130(void *e, void *a, void *b, void *c) { return jni_comun(130, e, a, b, c); }
static FP void *jni_131(void *e, void *a, void *b, void *c) { return jni_comun(131, e, a, b, c); }
static FP void *jni_132(void *e, void *a, void *b, void *c) { return jni_comun(132, e, a, b, c); }
static FP void *jni_133(void *e, void *a, void *b, void *c) { return jni_comun(133, e, a, b, c); }
static FP void *jni_134(void *e, void *a, void *b, void *c) { return jni_comun(134, e, a, b, c); }
static FP void *jni_135(void *e, void *a, void *b, void *c) { return jni_comun(135, e, a, b, c); }
static FP void *jni_136(void *e, void *a, void *b, void *c) { return jni_comun(136, e, a, b, c); }
static FP void *jni_137(void *e, void *a, void *b, void *c) { return jni_comun(137, e, a, b, c); }
static FP void *jni_138(void *e, void *a, void *b, void *c) { return jni_comun(138, e, a, b, c); }
static FP void *jni_139(void *e, void *a, void *b, void *c) { return jni_comun(139, e, a, b, c); }
static FP void *jni_140(void *e, void *a, void *b, void *c) { return jni_comun(140, e, a, b, c); }
static FP void *jni_141(void *e, void *a, void *b, void *c) { return jni_comun(141, e, a, b, c); }
static FP void *jni_142(void *e, void *a, void *b, void *c) { return jni_comun(142, e, a, b, c); }
static FP void *jni_143(void *e, void *a, void *b, void *c) { return jni_comun(143, e, a, b, c); }
static FP void *jni_144(void *e, void *a, void *b, void *c) { return jni_comun(144, e, a, b, c); }
static FP void *jni_145(void *e, void *a, void *b, void *c) { return jni_comun(145, e, a, b, c); }
static FP void *jni_146(void *e, void *a, void *b, void *c) { return jni_comun(146, e, a, b, c); }
static FP void *jni_147(void *e, void *a, void *b, void *c) { return jni_comun(147, e, a, b, c); }
static FP void *jni_148(void *e, void *a, void *b, void *c) { return jni_comun(148, e, a, b, c); }
static FP void *jni_149(void *e, void *a, void *b, void *c) { return jni_comun(149, e, a, b, c); }
static FP void *jni_150(void *e, void *a, void *b, void *c) { return jni_comun(150, e, a, b, c); }
static FP void *jni_151(void *e, void *a, void *b, void *c) { return jni_comun(151, e, a, b, c); }
static FP void *jni_152(void *e, void *a, void *b, void *c) { return jni_comun(152, e, a, b, c); }
static FP void *jni_153(void *e, void *a, void *b, void *c) { return jni_comun(153, e, a, b, c); }
static FP void *jni_154(void *e, void *a, void *b, void *c) { return jni_comun(154, e, a, b, c); }
static FP void *jni_155(void *e, void *a, void *b, void *c) { return jni_comun(155, e, a, b, c); }
static FP void *jni_156(void *e, void *a, void *b, void *c) { return jni_comun(156, e, a, b, c); }
static FP void *jni_157(void *e, void *a, void *b, void *c) { return jni_comun(157, e, a, b, c); }
static FP void *jni_158(void *e, void *a, void *b, void *c) { return jni_comun(158, e, a, b, c); }
static FP void *jni_159(void *e, void *a, void *b, void *c) { return jni_comun(159, e, a, b, c); }
static FP void *jni_160(void *e, void *a, void *b, void *c) { return jni_comun(160, e, a, b, c); }
static FP void *jni_161(void *e, void *a, void *b, void *c) { return jni_comun(161, e, a, b, c); }
static FP void *jni_162(void *e, void *a, void *b, void *c) { return jni_comun(162, e, a, b, c); }
static FP void *jni_163(void *e, void *a, void *b, void *c) { return jni_comun(163, e, a, b, c); }
static FP void *jni_164(void *e, void *a, void *b, void *c) { return jni_comun(164, e, a, b, c); }
static FP void *jni_165(void *e, void *a, void *b, void *c) { return jni_comun(165, e, a, b, c); }
static FP void *jni_166(void *e, void *a, void *b, void *c) { return jni_comun(166, e, a, b, c); }
static FP void *jni_167(void *e, void *a, void *b, void *c) { return jni_comun(167, e, a, b, c); }
static FP void *jni_168(void *e, void *a, void *b, void *c) { return jni_comun(168, e, a, b, c); }
static FP void *jni_169(void *e, void *a, void *b, void *c) { return jni_comun(169, e, a, b, c); }
static FP void *jni_170(void *e, void *a, void *b, void *c) { return jni_comun(170, e, a, b, c); }
static FP void *jni_171(void *e, void *a, void *b, void *c) { return jni_comun(171, e, a, b, c); }
static FP void *jni_172(void *e, void *a, void *b, void *c) { return jni_comun(172, e, a, b, c); }
static FP void *jni_173(void *e, void *a, void *b, void *c) { return jni_comun(173, e, a, b, c); }
static FP void *jni_174(void *e, void *a, void *b, void *c) { return jni_comun(174, e, a, b, c); }
static FP void *jni_175(void *e, void *a, void *b, void *c) { return jni_comun(175, e, a, b, c); }
static FP void *jni_176(void *e, void *a, void *b, void *c) { return jni_comun(176, e, a, b, c); }
static FP void *jni_177(void *e, void *a, void *b, void *c) { return jni_comun(177, e, a, b, c); }
static FP void *jni_178(void *e, void *a, void *b, void *c) { return jni_comun(178, e, a, b, c); }
static FP void *jni_179(void *e, void *a, void *b, void *c) { return jni_comun(179, e, a, b, c); }
static FP void *jni_180(void *e, void *a, void *b, void *c) { return jni_comun(180, e, a, b, c); }
static FP void *jni_181(void *e, void *a, void *b, void *c) { return jni_comun(181, e, a, b, c); }
static FP void *jni_182(void *e, void *a, void *b, void *c) { return jni_comun(182, e, a, b, c); }
static FP void *jni_183(void *e, void *a, void *b, void *c) { return jni_comun(183, e, a, b, c); }
static FP void *jni_184(void *e, void *a, void *b, void *c) { return jni_comun(184, e, a, b, c); }
static FP void *jni_185(void *e, void *a, void *b, void *c) { return jni_comun(185, e, a, b, c); }
static FP void *jni_186(void *e, void *a, void *b, void *c) { return jni_comun(186, e, a, b, c); }
static FP void *jni_187(void *e, void *a, void *b, void *c) { return jni_comun(187, e, a, b, c); }
static FP void *jni_188(void *e, void *a, void *b, void *c) { return jni_comun(188, e, a, b, c); }
static FP void *jni_189(void *e, void *a, void *b, void *c) { return jni_comun(189, e, a, b, c); }
static FP void *jni_190(void *e, void *a, void *b, void *c) { return jni_comun(190, e, a, b, c); }
static FP void *jni_191(void *e, void *a, void *b, void *c) { return jni_comun(191, e, a, b, c); }
static FP void *jni_192(void *e, void *a, void *b, void *c) { return jni_comun(192, e, a, b, c); }
static FP void *jni_193(void *e, void *a, void *b, void *c) { return jni_comun(193, e, a, b, c); }
static FP void *jni_194(void *e, void *a, void *b, void *c) { return jni_comun(194, e, a, b, c); }
static FP void *jni_195(void *e, void *a, void *b, void *c) { return jni_comun(195, e, a, b, c); }
static FP void *jni_196(void *e, void *a, void *b, void *c) { return jni_comun(196, e, a, b, c); }
static FP void *jni_197(void *e, void *a, void *b, void *c) { return jni_comun(197, e, a, b, c); }
static FP void *jni_198(void *e, void *a, void *b, void *c) { return jni_comun(198, e, a, b, c); }
static FP void *jni_199(void *e, void *a, void *b, void *c) { return jni_comun(199, e, a, b, c); }
static FP void *jni_200(void *e, void *a, void *b, void *c) { return jni_comun(200, e, a, b, c); }
static FP void *jni_201(void *e, void *a, void *b, void *c) { return jni_comun(201, e, a, b, c); }
static FP void *jni_202(void *e, void *a, void *b, void *c) { return jni_comun(202, e, a, b, c); }
static FP void *jni_203(void *e, void *a, void *b, void *c) { return jni_comun(203, e, a, b, c); }
static FP void *jni_204(void *e, void *a, void *b, void *c) { return jni_comun(204, e, a, b, c); }
static FP void *jni_205(void *e, void *a, void *b, void *c) { return jni_comun(205, e, a, b, c); }
static FP void *jni_206(void *e, void *a, void *b, void *c) { return jni_comun(206, e, a, b, c); }
static FP void *jni_207(void *e, void *a, void *b, void *c) { return jni_comun(207, e, a, b, c); }
static FP void *jni_208(void *e, void *a, void *b, void *c) { return jni_comun(208, e, a, b, c); }
static FP void *jni_209(void *e, void *a, void *b, void *c) { return jni_comun(209, e, a, b, c); }
static FP void *jni_210(void *e, void *a, void *b, void *c) { return jni_comun(210, e, a, b, c); }
static FP void *jni_211(void *e, void *a, void *b, void *c) { return jni_comun(211, e, a, b, c); }
static FP void *jni_212(void *e, void *a, void *b, void *c) { return jni_comun(212, e, a, b, c); }
static FP void *jni_213(void *e, void *a, void *b, void *c) { return jni_comun(213, e, a, b, c); }
static FP void *jni_214(void *e, void *a, void *b, void *c) { return jni_comun(214, e, a, b, c); }
static FP void *jni_215(void *e, void *a, void *b, void *c) { return jni_comun(215, e, a, b, c); }
static FP void *jni_216(void *e, void *a, void *b, void *c) { return jni_comun(216, e, a, b, c); }
static FP void *jni_217(void *e, void *a, void *b, void *c) { return jni_comun(217, e, a, b, c); }
static FP void *jni_218(void *e, void *a, void *b, void *c) { return jni_comun(218, e, a, b, c); }
static FP void *jni_219(void *e, void *a, void *b, void *c) { return jni_comun(219, e, a, b, c); }
static FP void *jni_220(void *e, void *a, void *b, void *c) { return jni_comun(220, e, a, b, c); }
static FP void *jni_221(void *e, void *a, void *b, void *c) { return jni_comun(221, e, a, b, c); }
static FP void *jni_222(void *e, void *a, void *b, void *c) { return jni_comun(222, e, a, b, c); }
static FP void *jni_223(void *e, void *a, void *b, void *c) { return jni_comun(223, e, a, b, c); }
static FP void *jni_224(void *e, void *a, void *b, void *c) { return jni_comun(224, e, a, b, c); }
static FP void *jni_225(void *e, void *a, void *b, void *c) { return jni_comun(225, e, a, b, c); }
static FP void *jni_226(void *e, void *a, void *b, void *c) { return jni_comun(226, e, a, b, c); }
static FP void *jni_227(void *e, void *a, void *b, void *c) { return jni_comun(227, e, a, b, c); }
static FP void *jni_228(void *e, void *a, void *b, void *c) { return jni_comun(228, e, a, b, c); }
static FP void *jni_229(void *e, void *a, void *b, void *c) { return jni_comun(229, e, a, b, c); }
static FP void *jni_230(void *e, void *a, void *b, void *c) { return jni_comun(230, e, a, b, c); }
static FP void *jni_231(void *e, void *a, void *b, void *c) { return jni_comun(231, e, a, b, c); }
static FP void *jni_232(void *e, void *a, void *b, void *c) { return jni_comun(232, e, a, b, c); }
static void *const JNI_T[233] = { jni_0, jni_1, jni_2, jni_3, jni_4, jni_5, jni_6, jni_7, jni_8, jni_9, jni_10, jni_11, jni_12, jni_13, jni_14, jni_15, jni_16, jni_17, jni_18, jni_19, jni_20, jni_21, jni_22, jni_23, jni_24, jni_25, jni_26, jni_27, jni_28, jni_29, jni_30, jni_31, jni_32, jni_33, jni_34, jni_35, jni_36, jni_37, jni_38, jni_39, jni_40, jni_41, jni_42, jni_43, jni_44, jni_45, jni_46, jni_47, jni_48, jni_49, jni_50, jni_51, jni_52, jni_53, jni_54, jni_55, jni_56, jni_57, jni_58, jni_59, jni_60, jni_61, jni_62, jni_63, jni_64, jni_65, jni_66, jni_67, jni_68, jni_69, jni_70, jni_71, jni_72, jni_73, jni_74, jni_75, jni_76, jni_77, jni_78, jni_79, jni_80, jni_81, jni_82, jni_83, jni_84, jni_85, jni_86, jni_87, jni_88, jni_89, jni_90, jni_91, jni_92, jni_93, jni_94, jni_95, jni_96, jni_97, jni_98, jni_99, jni_100, jni_101, jni_102, jni_103, jni_104, jni_105, jni_106, jni_107, jni_108, jni_109, jni_110, jni_111, jni_112, jni_113, jni_114, jni_115, jni_116, jni_117, jni_118, jni_119, jni_120, jni_121, jni_122, jni_123, jni_124, jni_125, jni_126, jni_127, jni_128, jni_129, jni_130, jni_131, jni_132, jni_133, jni_134, jni_135, jni_136, jni_137, jni_138, jni_139, jni_140, jni_141, jni_142, jni_143, jni_144, jni_145, jni_146, jni_147, jni_148, jni_149, jni_150, jni_151, jni_152, jni_153, jni_154, jni_155, jni_156, jni_157, jni_158, jni_159, jni_160, jni_161, jni_162, jni_163, jni_164, jni_165, jni_166, jni_167, jni_168, jni_169, jni_170, jni_171, jni_172, jni_173, jni_174, jni_175, jni_176, jni_177, jni_178, jni_179, jni_180, jni_181, jni_182, jni_183, jni_184, jni_185, jni_186, jni_187, jni_188, jni_189, jni_190, jni_191, jni_192, jni_193, jni_194, jni_195, jni_196, jni_197, jni_198, jni_199, jni_200, jni_201, jni_202, jni_203, jni_204, jni_205, jni_206, jni_207, jni_208, jni_209, jni_210, jni_211, jni_212, jni_213, jni_214, jni_215, jni_216, jni_217, jni_218, jni_219, jni_220, jni_221, jni_222, jni_223, jni_224, jni_225, jni_226, jni_227, jni_228, jni_229, jni_230, jni_231, jni_232 };
static FP int vm_getenv(void *vm, void **env, int v) { (void)vm; (void)v; *env = g_env; return 0; }
static FP int vm_attach(void *vm, void **env, void *a) { (void)vm; (void)a; *env = g_env; return 0; }
static FP int vm_detach(void *vm) { (void)vm; return 0; }
static void *const VM_T[8] = { NULL, NULL, NULL, vm_detach, vm_attach, vm_detach, vm_getenv, vm_attach };
static void jvm_prepara(void) {
    g_vm[0] = (void *)VM_T; g_env[0] = (void *)JNI_T; int (FP *onload)(void *, void *) = busca_local(&g_fmod, "JNI_OnLoad");
    if (onload) bench_log("[fmod] JNI_OnLoad -> 0x%X\n", onload(g_vm, NULL));
}

/* ======================= salida de audio ======================= */
typedef struct FMOD_OUTPUT_STATE { void *plugindata; int (FP *readfrommixer)(struct FMOD_OUTPUT_STATE *, void *, unsigned); void *alloc, *free, *log, *copyport, *requestreset; } FMOD_OUTPUT_STATE;
static int g_pico;                                   /* pico de la mezcla desde el ultimo informe: 0 es silencio */
static int g_hz = 24000;                             /* CARRION_FMOD_HZ: 24 kHz, la mezcla a 48 no llega a tiempo real en jungle */
static int g_puerto = -1; static unsigned g_grano; static int16_t *g_mezcla; static uint64_t g_mezclas, g_t_mezcla;
static FP int o_ndrv(FMOD_OUTPUT_STATE *s, int *n) { (void)s; *n = 1; return 0; }
static FP int o_info(FMOD_OUTPUT_STATE *s, int id, char *nom, int nl, uint8_t *guid, int *hz, int *modo, int *can) {
    (void)s; (void)id; if (nom && nl > 0) snprintf(nom, nl, "PS Vita"); if (guid) memset(guid, 0, 16); if (hz) *hz = g_hz; if (modo) *modo = 3; if (can) *can = 2; return 0;
}
static FP int o_init(FMOD_OUTPUT_STATE *s, int drv, unsigned fl, int *hz, int *modo, int *can, int *fmt, int nbuf, int cuantos, void *x) {
    (void)s; (void)drv; (void)fl; (void)cuantos; (void)x; *hz = g_hz; *modo = 3; *can = 2; *fmt = 2;      /* estereo, PCM de 16 bits */
    g_grano = (unsigned)(nbuf + 63) & ~63u; if (g_grano < 256) g_grano = 256;
    g_mezcla = memalign(64, g_grano * 4); g_puerto = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, (int)g_grano, g_hz, SCE_AUDIO_OUT_MODE_STEREO);
    bench_log("[fmod] salida: puerto 0x%X, %u muestras por bloque (FMOD pide %d x %d)\n", g_puerto, g_grano, nbuf, cuantos);
    if (g_puerto < 0) return 51;                              /* FMOD_ERR_OUTPUT_INIT */
    int v[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB}; sceAudioOutSetVolume(g_puerto, SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH, v); return 0;
}
/* hilo de mezcla de FMOD: un bloque por llamada; sceAudioOutOutput espera a que se pueda entregar y marca el ritmo */
static FP int o_mixer(FMOD_OUTPUT_STATE *s) {
    uint64_t t = sceKernelGetProcessTimeWide(); s->readfrommixer(s, g_mezcla, g_grano); g_t_mezcla += sceKernelGetProcessTimeWide() - t; g_mezclas++;
    int pk = g_pico; for (unsigned i = 0; i < g_grano * 2; i += 7) { int v = g_mezcla[i] < 0 ? -g_mezcla[i] : g_mezcla[i]; if (v > pk) pk = v; } g_pico = pk;
    sceAudioOutOutput(g_puerto, g_mezcla); return 0;
}
static FP int o_close(FMOD_OUTPUT_STATE *s) { (void)s; if (g_puerto >= 0) { sceAudioOutOutput(g_puerto, NULL); sceAudioOutReleasePort(g_puerto); } g_puerto = -1; return 0; }
static struct { unsigned apiv; const char *nombre; unsigned ver; int polling; void *f[19]; } g_salida = { 3, "PS Vita", 1, 0, { o_ndrv, o_info, o_init, NULL, NULL, o_close, NULL, NULL, NULL, NULL, NULL, o_mixer } };

/* ======================= API de FMOD ======================= */
typedef int (FP *fm)(...);          /* enteros y punteros: igual que con prototipo. Los float, con los tipos de abajo */
typedef int (FP *fm_pf)(void *, float); typedef int (FP *fm_pif)(void *, int, float); typedef int (FP *fm_psf)(void *, const char *, float);
#define LLAMA_F(t, n, ...) fallo(#n, ((t)F_##n)(__VA_ARGS__))
#define API(x) X(System_GetChannelsPlaying) X(System_GetCPUUsage) X(System_SetSoftwareChannels) X(Memory_Initialize) X(Memory_GetStats) X(System_RegisterOutput) X(System_SetOutputByPlugin) X(System_SetSoftwareFormat) X(Studio_System_Create) \
    X(Studio_System_GetLowLevelSystem) X(Studio_System_Initialize) X(Studio_System_Update) X(Studio_System_LoadBankFile) X(Studio_System_LoadBankMemory) X(Studio_System_GetBank) \
    X(Studio_System_GetEvent) X(Studio_System_GetBus) X(Studio_System_GetVCA) X(Studio_System_SetListenerAttributes) X(Studio_EventDescription_CreateInstance) \
    X(Studio_EventDescription_GetLength) X(Studio_EventDescription_GetParameterCount) X(Studio_EventDescription_GetMinimumDistance) X(Studio_EventDescription_GetMaximumDistance) \
    X(Studio_EventInstance_GetParameter) X(Studio_EventInstance_GetParameterByIndex) X(Studio_EventInstance_GetPlaybackState) X(Studio_EventInstance_GetDescription) \
    X(Studio_EventInstance_Start) X(Studio_EventInstance_Stop) X(Studio_EventInstance_Release) X(Studio_EventInstance_SetVolume) X(Studio_EventInstance_SetPaused) \
    X(Studio_EventInstance_SetParameterValue) X(Studio_EventInstance_SetParameterValueByIndex) X(Studio_EventInstance_Set3DAttributes) X(Studio_EventInstance_IsValid) \
    X(Studio_EventInstance_SetProperty) X(Studio_EventInstance_GetTimelinePosition) X(Studio_EventInstance_SetTimelinePosition) X(Studio_ParameterInstance_SetValue) \
    X(Studio_ParameterInstance_GetDescription) X(Studio_Bank_LoadSampleData) X(Studio_Bank_GetSampleLoadingState) X(Studio_Bus_SetVolume)
#define X(n) static fm F_##n;
API(X)
#undef X
static int g_listo; static void *g_pool; static int g_pool_mb; static void *g_ll;
static int fallo(const char *n, int r) { static int v; if (r && v++ < 60) bench_log("[fmod] %s: error %d\n", n, r); return r; }
#define LLAMA(n, ...) fallo(#n, F_##n(__VA_ARGS__))
#define SALE(p, h) do { if (p) M64(p) = (uint32_t)(uintptr_t)(h); } while (0)
#define N(nombre) static uint64_t nombre(X64_P)
static void banco_cargado(void *b, const char *ruta); static unsigned flags_banco(const char *ruta, unsigned f);
#define REG(...) do { if (g_reg) bench_log("[fmod] " __VA_ARGS__); } while (0)

N(w_System_Create) {
    void *s = NULL, *ll = NULL; unsigned h = 0; int r = LLAMA(Studio_System_Create, &s, 0x00011020u); SALE(rcx, s); if (r) return r;
    LLAMA(Studio_System_GetLowLevelSystem, s, &ll); g_ll = ll;
    if (!LLAMA(System_RegisterOutput, ll, &g_salida, &h)) LLAMA(System_SetOutputByPlugin, ll, h);
    { char e[16]; int nv = os_entorno("CARRION_FMOD_CANALES", e, sizeof e) > 0 ? atoi(e) : 8; /* 8 voces reales: cada una decodifica Vorbis */
      bench_log("[fmod] %d voces reales -> %d\n", nv, LLAMA(System_SetSoftwareChannels, ll, nv)); }
    bench_log("[fmod] sistema 0x%08X creado (version de cabecera del juego 0x%llX), salida propia %u\n", (unsigned)s, (unsigned long long)rdx, h); return 0;
}
N(w_GetLowLevelSystem) { void *ll = NULL; int r = LLAMA(Studio_System_GetLowLevelSystem, P(rcx), &ll); SALE(rdx, ll); return r; }
N(w_SetSoftwareFormat) { bench_log("[fmod] el juego pide %d Hz, modo %d, %d altavoces: se mezcla a %d Hz en estereo\n", (int)rdx, (int)r8, (int)r9, g_hz); return LLAMA(System_SetSoftwareFormat, P(rcx), g_hz, 3, 0); }
N(w_Initialize) {
    unsigned sf = (unsigned)r8 & ~1u, f = (unsigned)r9 & ~0x10000u;      /* sin LIVEUPDATE ni PROFILE_ENABLE: piden red */
    int r = LLAMA(Studio_System_Initialize, P(rcx), (int)rdx, sf, f, NULL);
    bench_log("[fmod] Initialize(%d canales, studio 0x%X, 0x%X) -> %d\n", (int)rdx, (unsigned)r8, (unsigned)r9, r); return r;
}
N(w_Update) { return LLAMA(Studio_System_Update, P(rcx)); }
N(w_LoadBankFile) {
    char v[512]; os_vita_ruta(P(rdx), v, sizeof v); void *b = NULL; uint64_t t = sceKernelGetProcessTimeWide();
    int r = LLAMA(Studio_System_LoadBankFile, P(rcx), v, flags_banco(v, (unsigned)r8), &b); SALE(r9, b); if (!r) banco_cargado(b, v);
    bench_log("[fmod] banco %s (0x%X) -> %d en %u ms\n", v, (unsigned)r8, r, (unsigned)((sceKernelGetProcessTimeWide() - t) / 1000)); return r;
}
/* El juego lee cada banco entero y lo pasa en memoria; FMOD lo copia (52 + 44 MiB, y el juego guarda el suyo). Si hay en
 * Content/Audio un .bank del mismo tamano, se carga ese archivo: FMOD lee de el lo que necesita y la musica sale del disco. */
#include <psp2/io/dirent.h>
static int banco_por_tam(int n, char *ruta, size_t k) {
    SceUID d = sceIoDopen(RAIZ "/juego/Content/Audio"); if (d < 0) return 0; SceIoDirent e; int si = 0;
    while (!si && sceIoDread(d, &e) > 0) { size_t l = strlen(e.d_name); if (l > 5 && !strcmp(e.d_name + l - 5, ".bank") && e.d_stat.st_size == (SceOff)n) { snprintf(ruta, k, RAIZ "/juego/Content/Audio/%s", e.d_name); si = 1; } }
    sceIoDclose(d); return si;
}
/* CARRION_FMOD_DESCOMPRIME=Sounds,...: esos bancos se cargan con DECOMPRESS_SAMPLES (PCM en memoria en vez de Vorbis), que
 * quita la decodificacion de cada voz en la mezcla a cambio de memoria. */
static unsigned flags_banco(const char *ruta, unsigned f) {
    char l[128]; if (os_entorno("CARRION_FMOD_DESCOMPRIME", l, sizeof l) <= 0) return f;
    const char *n = strrchr(ruta, '/'); n = n ? n + 1 : ruta; char base[64]; snprintf(base, sizeof base, "%s", n); char *pt = strchr(base, '.'); if (pt) *pt = 0;
    for (char *t = strtok(l, ","); t; t = strtok(NULL, ",")) if (!strcmp(t, base)) { bench_log("[fmod] %s: muestras descomprimidas al cargarlas\n", base); return f | 2; }
    return f;
}
N(w_LoadBankMemory) {
    void *b = NULL; char v[256]; char e[8];
    if (os_entorno("CARRION_FMODMEM", e, sizeof e) <= 0 && banco_por_tam((int)r8, v, sizeof v)) {
        uint64_t t = sceKernelGetProcessTimeWide(); int r = LLAMA(Studio_System_LoadBankFile, P(rcx), v, flags_banco(v, (unsigned)PILA(4)), &b); SALE(PILA(5), b); if (!r) banco_cargado(b, v);
        bench_log("[fmod] banco de %d bytes en memoria -> archivo %s (0x%X): %d en %u ms\n", (int)r8, v, (unsigned)PILA(4), r, (unsigned)((sceKernelGetProcessTimeWide() - t) / 1000)); return r;
    }
    int r = LLAMA(Studio_System_LoadBankMemory, P(rcx), P(rdx), (int)r8, (int)r9, (unsigned)PILA(4), &b); SALE(PILA(5), b);
    bench_log("[fmod] banco en memoria (%d bytes, modo %d, 0x%X) -> %d\n", (int)r8, (int)r9, (unsigned)PILA(4), r); return r;
}
N(w_GetBank) { void *o = NULL; int r = LLAMA(Studio_System_GetBank, P(rcx), P(rdx), &o); SALE(r8, o); REG("GetBank %s -> %d\n", (char *)P(rdx), r); return r; }
N(w_GetEvent) { void *o = NULL; int r = F_Studio_System_GetEvent(P(rcx), P(rdx), &o); SALE(r8, o); if (r) bench_log("[fmod] GetEvent %s: error %d\n", (char *)P(rdx), r); REG("GetEvent %s\n", (char *)P(rdx)); return r; }
N(w_GetBus) { void *o = NULL; int r = LLAMA(Studio_System_GetBus, P(rcx), P(rdx), &o); SALE(r8, o); REG("GetBus %s -> %d\n", (char *)P(rdx), r); return r; }
N(w_GetVCA) { void *o = NULL; int r = LLAMA(Studio_System_GetVCA, P(rcx), P(rdx), &o); SALE(r8, o); REG("GetVCA %s -> %d\n", (char *)P(rdx), r); return r; }
N(w_SetListener) { return LLAMA(Studio_System_SetListenerAttributes, P(rcx), (int)rdx, P(r8)); }
N(w_CreateInstance) { void *o = NULL; int r = LLAMA(Studio_EventDescription_CreateInstance, P(rcx), &o); SALE(rdx, o); return r; }
N(w_GetLength) { return LLAMA(Studio_EventDescription_GetLength, P(rcx), P(rdx)); }
N(w_GetParameterCount) { return LLAMA(Studio_EventDescription_GetParameterCount, P(rcx), P(rdx)); }
N(w_GetMinimumDistance) { return LLAMA(Studio_EventDescription_GetMinimumDistance, P(rcx), P(rdx)); }
N(w_GetMaximumDistance) { return LLAMA(Studio_EventDescription_GetMaximumDistance, P(rcx), P(rdx)); }
N(w_GetParameter) { void *o = NULL; int r = LLAMA(Studio_EventInstance_GetParameter, P(rcx), P(rdx), &o); SALE(r8, o); return r; }
N(w_GetParameterByIndex) { void *o = NULL; int r = LLAMA(Studio_EventInstance_GetParameterByIndex, P(rcx), (int)rdx, &o); SALE(r8, o); return r; }
N(w_GetPlaybackState) { return LLAMA(Studio_EventInstance_GetPlaybackState, P(rcx), P(rdx)); }
N(w_GetDescription) { void *o = NULL; int r = LLAMA(Studio_EventInstance_GetDescription, P(rcx), &o); SALE(rdx, o); return r; }
N(w_Start) { return LLAMA(Studio_EventInstance_Start, P(rcx)); }
N(w_Stop) { return LLAMA(Studio_EventInstance_Stop, P(rcx), (int)rdx); }
N(w_Release) { return LLAMA(Studio_EventInstance_Release, P(rcx)); }
N(w_SetVolume) { return LLAMA_F(fm_pf, Studio_EventInstance_SetVolume, P(rcx), fl(xa1)); }
N(w_SetPaused) { return LLAMA(Studio_EventInstance_SetPaused, P(rcx), (int)rdx); }
N(w_SetParameterValue) { return LLAMA_F(fm_psf, Studio_EventInstance_SetParameterValue, P(rcx), P(rdx), fl(xa2)); }
N(w_SetParameterValueByIndex) { return LLAMA_F(fm_pif, Studio_EventInstance_SetParameterValueByIndex, P(rcx), (int)rdx, fl(xa2)); }
N(w_Set3DAttributes) { return LLAMA(Studio_EventInstance_Set3DAttributes, P(rcx), P(rdx)); }
N(w_IsValid) { return (uint32_t)F_Studio_EventInstance_IsValid(P(rcx)); }
N(w_SetProperty) { return LLAMA_F(fm_pif, Studio_EventInstance_SetProperty, P(rcx), (int)rdx, fl(xa2)); }
N(w_GetTimelinePosition) { return LLAMA(Studio_EventInstance_GetTimelinePosition, P(rcx), P(rdx)); }
N(w_SetTimelinePosition) { return LLAMA(Studio_EventInstance_SetTimelinePosition, P(rcx), (int)rdx); }
N(w_ParamSetValue) { return LLAMA_F(fm_pf, Studio_ParameterInstance_SetValue, P(rcx), fl(xa1)); }
/* FMOD_STUDIO_PARAMETER_DESCRIPTION: name (puntero), index, minimum, maximum, defaultvalue, type. En x64 el puntero ocupa 8 */
N(w_ParamGetDescription) {
    struct { const char *n; int i; float mn, mx, df; int t; } d; memset(&d, 0, sizeof d); int r = LLAMA(Studio_ParameterInstance_GetDescription, P(rcx), &d);
    if (rdx) { M64(rdx) = (uint32_t)(uintptr_t)d.n; memcpy(P(rdx + 8), &d.i, 20); } return r;
}
/* Memoria: el juego pide tener todas las muestras cargadas (LoadSampleData en cada banco). MasterBank lleva la musica sin
 * streaming (~45 MiB) y Sounds.bank los efectos: no caben con el juego en la Vita. Por defecto no se precarga ninguno: FMOD carga
 * las muestras de cada evento al crearlo y las suelta al acabar, como sin LoadSampleData. CARRION_FMOD_PRECARGA=Sounds,... (o
 * "todos") precarga esos bancos. */
static void *g_sin_precarga[8]; static int g_nsin;
static void banco_cargado(void *b, const char *ruta) {
    char pre[128]; if (os_entorno("CARRION_FMOD_PRECARGA", pre, sizeof pre) <= 0) pre[0] = 0;
    const char *n = strrchr(ruta, '/'); n = n ? n + 1 : ruta; char base[64]; snprintf(base, sizeof base, "%s", n); char *pt = strchr(base, '.'); if (pt) *pt = 0;
    int si = !strcmp(pre, "todos"); for (char *t = strtok(pre, ","); t && !si; t = strtok(NULL, ",")) si = !strcmp(t, base);
    if (!si && b && g_nsin < 8) { g_sin_precarga[g_nsin++] = b; bench_log("[fmod] %s: muestras bajo demanda\n", base); }
}
static int sin_precarga(uint64_t b) { for (int i = 0; i < g_nsin; i++) if ((uint32_t)(uintptr_t)g_sin_precarga[i] == (uint32_t)b) return 1; return 0; }
N(w_LoadSampleData) {
    if (sin_precarga(rcx)) return 0;
    int r = LLAMA(Studio_Bank_LoadSampleData, P(rcx)); bench_log("[fmod] LoadSampleData(0x%08X) -> %d\n", (unsigned)rcx, r); return r;
}
N(w_GetSampleLoadingState) { if (sin_precarga(rcx)) { if (rdx) M32(rdx) = 3; return 0; } return LLAMA(Studio_Bank_GetSampleLoadingState, P(rcx), P(rdx)); }   /* 3: LOADED */
N(w_BusSetVolume) { return LLAMA_F(fm_pf, Studio_Bus_SetVolume, P(rcx), fl(xa1)); }
N(w_MemoryGetStats) { return LLAMA(Memory_GetStats, P(rcx), P(rdx), (int)r8); }

static const struct { const char *n; xfn f; } W[] = {
    {"FMOD_Studio_System_Create", w_System_Create}, {"FMOD_Studio_System_GetLowLevelSystem", w_GetLowLevelSystem}, {"FMOD_System_SetSoftwareFormat", w_SetSoftwareFormat},
    {"FMOD_Studio_System_Initialize", w_Initialize}, {"FMOD_Studio_System_Update", w_Update}, {"FMOD_Studio_System_LoadBankFile", w_LoadBankFile},
    {"FMOD_Studio_System_LoadBankMemory", w_LoadBankMemory}, {"FMOD_Studio_System_GetBank", w_GetBank}, {"FMOD_Studio_System_GetEvent", w_GetEvent},
    {"FMOD_Studio_System_GetBus", w_GetBus}, {"FMOD_Studio_System_GetVCA", w_GetVCA}, {"FMOD_Studio_System_SetListenerAttributes", w_SetListener},
    {"FMOD_Studio_EventDescription_CreateInstance", w_CreateInstance}, {"FMOD_Studio_EventDescription_GetLength", w_GetLength},
    {"FMOD_Studio_EventDescription_GetParameterCount", w_GetParameterCount}, {"FMOD_Studio_EventDescription_GetMinimumDistance", w_GetMinimumDistance},
    {"FMOD_Studio_EventDescription_GetMaximumDistance", w_GetMaximumDistance}, {"FMOD_Studio_EventInstance_GetParameter", w_GetParameter},
    {"FMOD_Studio_EventInstance_GetParameterByIndex", w_GetParameterByIndex}, {"FMOD_Studio_EventInstance_GetPlaybackState", w_GetPlaybackState},
    {"FMOD_Studio_EventInstance_GetDescription", w_GetDescription}, {"FMOD_Studio_EventInstance_Start", w_Start}, {"FMOD_Studio_EventInstance_Stop", w_Stop},
    {"FMOD_Studio_EventInstance_Release", w_Release}, {"FMOD_Studio_EventInstance_SetVolume", w_SetVolume}, {"FMOD_Studio_EventInstance_SetPaused", w_SetPaused},
    {"FMOD_Studio_EventInstance_SetParameterValue", w_SetParameterValue}, {"FMOD_Studio_EventInstance_SetParameterValueByIndex", w_SetParameterValueByIndex},
    {"FMOD_Studio_EventInstance_Set3DAttributes", w_Set3DAttributes}, {"FMOD_Studio_EventInstance_IsValid", w_IsValid}, {"FMOD_Studio_EventInstance_SetProperty", w_SetProperty},
    {"FMOD_Studio_EventInstance_GetTimelinePosition", w_GetTimelinePosition}, {"FMOD_Studio_EventInstance_SetTimelinePosition", w_SetTimelinePosition},
    {"FMOD_Studio_ParameterInstance_SetValue", w_ParamSetValue}, {"FMOD_Studio_ParameterInstance_GetDescription", w_ParamGetDescription},
    {"FMOD_Studio_Bank_LoadSampleData", w_LoadSampleData}, {"FMOD_Studio_Bank_GetSampleLoadingState", w_GetSampleLoadingState}, {"FMOD_Studio_Bus_SetVolume", w_BusSetVolume},
    {"FMOD_Memory_GetStats", w_MemoryGetStats},
};
xfn fmod_nativa(const char *n) { if (!g_listo) return 0; for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (!strcmp(W[i].n, n)) return W[i].f; return 0; }

/* Al arrancar, antes de reservar la memoria del juego: carga las bibliotecas y aparta la memoria de FMOD.
 * CARRION_SINSONIDO=1 lo salta; CARRION_FMOD_MB fija esa memoria (por defecto 56 MiB); CARRION_FMODL=1 usa las bibliotecas con registro. */
void fmod_prepara(void) {
    char b[16]; if (os_entorno("CARRION_SINSONIDO", b, sizeof b) > 0) { bench_log("[fmod] sin sonido (CARRION_SINSONIDO)\n"); return; }
    g_reg = os_entorno("CARRION_FMODREG", b, sizeof b) > 0; if (os_entorno("CARRION_FMOD_HZ", b, sizeof b) > 0) g_hz = atoi(b); if (os_entorno("CARRION_FMOD_AFINIDAD", b, sizeof b) > 0) g_fmod_af = atoi(b); if (os_entorno("CARRION_FMODFZ", b, sizeof b) > 0 && b[0] == '0') g_fpscr = 0; int L = os_entorno("CARRION_FMODL", b, sizeof b) > 0;
    { int kb[2]; SceUID k = _vshKernelSearchModuleByName("kubridge", kb);
      if (k < 0) { bench_log("[fmod] kubridge no esta cargado (0x%08X): el juego ira mudo\n", k); return; } }
    SceIoStat st; if (sceIoGetstat(RAIZ "/fmod/libfmod.so", &st) < 0) { bench_log("[fmod] no esta " RAIZ "/fmod/libfmod.so: el juego ira mudo\n"); return; }
    sceKernelCreateLwMutex(&g_cg, "fmod_ini", 2, 0, NULL);
    g_fmod.nombre = L ? "libfmodL.so" : "libfmod.so"; g_studio.nombre = L ? "libfmodstudioL.so" : "libfmodstudio.so";
    char r1[128], r2[128]; snprintf(r1, sizeof r1, RAIZ "/fmod/%s", g_fmod.nombre); snprintf(r2, sizeof r2, RAIZ "/fmod/%s", g_studio.nombre);
    int e1 = so_carga(&g_fmod, r1), e2 = e1 ? -1 : so_carga(&g_studio, r2);
    if (e1 || e2) { bench_log("[fmod] no se pudieron cargar las bibliotecas (%d, %d): el juego ira mudo\n", e1, e2); return; }
    jvm_prepara();
    int falta = 0;
#define X(n) if (!(F_##n = (fm)busca_local(strncmp(#n, "Studio_", 7) ? &g_fmod : &g_studio, "FMOD_" #n))) { bench_log("[fmod] falta FMOD_%s\n", #n); falta++; }
    API(X)
#undef X
    if (falta) return;
    g_pool_mb = os_entorno("CARRION_FMOD_MB", b, sizeof b) > 0 ? atoi(b) : 48;
    SceUID id = sceKernelAllocMemBlock("fmod", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, (unsigned)g_pool_mb << 20, NULL);
    if (id < 0 || sceKernelGetMemBlockBase(id, &g_pool) < 0) { bench_log("[fmod] sin %d MiB para FMOD (0x%08X)\n", g_pool_mb, id); return; }
    int r = F_Memory_Initialize(g_pool, g_pool_mb << 20, NULL, NULL, NULL, 0xFFFFFFFFu);
    if (r) { bench_log("[fmod] Memory_Initialize: error %d\n", r); return; }
    g_listo = 1; bench_log("[fmod] listo: %d MiB para FMOD; RAM libre %u MiB\n", g_pool_mb, (unsigned)(os_vita_libre() >> 20));
}
void fmod_informe(void) {
    if (!g_listo) return;
    int a = 0, m = 0; F_Memory_GetStats(&a, &m, 0);
    static uint64_t m0, t0, w0; uint64_t w = sceKernelGetProcessTimeWide(), dm = g_mezclas - m0, dt = g_t_mezcla - t0; double seg = w0 ? (w - w0) / 1e6 : 0;
    bench_log("[fmod] memoria %d KiB (max %d KiB de %d MiB); %.0f mezclas/s de %.0f, %.2f ms cada una (%.0f %% de un nucleo); pico %d de 32767\n", a >> 10, m >> 10, g_pool_mb,
              seg > 0 ? dm / seg : 0.0, (double)g_hz / (g_grano ? g_grano : 512), dm ? dt / 1000.0 / dm : 0.0, seg > 0 ? dt / 1e4 / seg : 0.0, g_pico);
    g_pico = 0; m0 = g_mezclas; t0 = g_t_mezcla; w0 = w;
    int vc = 0, vr = 0; float c[5] = {0}; if (g_ll) { F_System_GetChannelsPlaying(g_ll, &vc, &vr); F_System_GetCPUUsage(g_ll, &c[0], &c[1], &c[2], &c[3], &c[4]); }
    bench_log("[fmod] %d voces (%d reales); CPU segun FMOD: mezcla %.1f %%, streams %.1f %%, actualizacion %.1f %%, total %.1f %%\n", vc, vr, c[0], c[1], c[3], c[4]);
}
