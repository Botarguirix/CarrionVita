/* Banco de pruebas de la fase 0: los mismos nucleos, nativos y traducidos desde x64.
   Comprueba que dan el mismo resultado y mide el tiempo. Compila para la Vita y para el PC (verificacion). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "x64rt.h"

typedef struct { float x, y, vx, vy; } Node;
typedef struct Obj Obj;
uint64_t k_springs(Node *n, int64_t count, int64_t steps);
void k_objs_init(Obj *o, int64_t count);
uint64_t k_objs(Obj *o, int64_t frames);
uint64_t k_hash(uint64_t *table, int64_t size_pow2, int64_t ops);
uint64_t k_fcalls(float *v, int64_t count, int64_t steps);
int x64_load_pe(const uint8_t *d, size_t n, void *(*alloc_low)(size_t));
#include "rvas.h" /* RVA_K_SPRINGS, RVA_K_OBJS_INIT, RVA_K_OBJS, RVA_K_HASH (generado de nm) */

#ifdef __vita__
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/io/stat.h>
#include <psp2/power.h>
#include <malloc.h>
#define LOGDIR "ux0:data/carrionbench"
#define EXE "app0:banco_pc.exe"
static uint64_t now_us(void) { return sceKernelGetProcessTimeWide(); }
static void *alloc_low(size_t n) { return memalign(4096, n); }
#else
#include <windows.h>
#define LOGDIR "."
#define EXE "banco_pc.exe"
static uint64_t now_us(void) { LARGE_INTEGER f, c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (uint64_t)(c.QuadPart * 1000000.0 / f.QuadPart); }
static uintptr_t g_low = 0x20000000;
static void *alloc_low(size_t n) { /* por debajo de 4 GB, como en la Vita */
    n = (n + 0xFFFF) & ~(size_t)0xFFFF;
    void *p = VirtualAlloc((void *)g_low, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    g_low += n + 0x10000; return p;
}
#endif

static FILE *g_log;
void bench_log(const char *fmt, ...) {
    va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a);
    if (g_log) { va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a); fflush(g_log); }
}
void bench_fatal(void) { bench_log("[error] fin anticipado\n"); if (g_log) fclose(g_log); exit(1); }

static uint32_t g_stack_top;
static uint64_t call4(uint32_t rva, uint64_t a, uint64_t b, uint64_t c) {
    uint32_t rsp = g_stack_top - 0x100 - 8;
    M64(rsp) = 0xDEAD0000ull; /* direccion de retorno ficticia */
    static struct x64_hilo hilo;
    return x64_dispatch(g_img + rva)(rsp, &hilo, a, b, c, 0, 0, 0, 0, 0);
}

int main(void) {
#ifdef __vita__
    sceIoMkdir(LOGDIR, 0777);
    { uint32_t f; __asm__ volatile("vmrs %0, fpscr" : "=r"(f)); f &= ~(1u << 24); __asm__ volatile("vmsr fpscr, %0" :: "r"(f)); } /* sin FZ */
#endif
    g_log = fopen(LOGDIR "/banco.log", "w");
#ifdef __vita__
    bench_log("[banco] Vita: CPU %d MHz, bus %d MHz, GPU %d MHz\n", scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency());
#else
    bench_log("[banco] PC (codigo traducido compilado para x64, verificacion)\n");
#endif
    FILE *f = fopen(EXE, "rb");
    if (!f) { bench_log("[error] no encuentro %s\n", EXE); bench_fatal(); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n); fread(d, 1, n, f); fclose(f);
    if (x64_load_pe(d, n, alloc_low)) bench_fatal();
    uint8_t *stk = alloc_low(1 << 20); g_stack_top = (uint32_t)(uintptr_t)stk + (1 << 20);

    enum { NN = 512, NO = 2048, NH = 8192, NF = 1024, PASADAS = 3 };
    Node *nd = alloc_low(NN * sizeof(Node)); uint8_t *ob = alloc_low(NO * 64); uint64_t *tb = alloc_low(NH * 8); float *fv = alloc_low(NF * 4);
    double best[2][4] = { { 1e30, 1e30, 1e30, 1e30 }, { 1e30, 1e30, 1e30, 1e30 } };
    uint64_t res[2][4] = { { 0 } };
    for (int r = 0; r < PASADAS; r++) {
        for (int modo = 0; modo < 2; modo++) { /* 0 = nativo, 1 = traducido */
            for (int i = 0; i < NN; i++) { nd[i].x = (float)i; nd[i].y = 0; nd[i].vx = nd[i].vy = 0; }
            uint64_t t0 = now_us();
            res[modo][0] = modo ? call4(RVA_K_SPRINGS, (uintptr_t)nd, NN, 2000) : k_springs(nd, NN, 2000);
            uint64_t t1 = now_us();
            if (modo) call4(RVA_K_OBJS_INIT, (uintptr_t)ob, NO, 0); else k_objs_init((Obj *)ob, NO);
            uint64_t t2 = now_us();
            res[modo][1] = modo ? call4(RVA_K_OBJS, (uintptr_t)ob, 500, 0) : k_objs((Obj *)ob, 500);
            uint64_t t3 = now_us();
            res[modo][2] = modo ? call4(RVA_K_HASH, (uintptr_t)tb, NH, 2000000) : k_hash(tb, NH, 2000000);
            uint64_t t4 = now_us();
            for (int i = 0; i < NF; i++) fv[i] = (float)(i % 37) - 18.0f;
            uint64_t t5 = now_us();
            res[modo][3] = modo ? call4(RVA_K_FCALLS, (uintptr_t)fv, NF, 300) : k_fcalls(fv, NF, 300);
            uint64_t t6 = now_us();
            double ms[4] = { (t1 - t0) / 1000.0, (t3 - t2) / 1000.0, (t4 - t3) / 1000.0, (t6 - t5) / 1000.0 };
            for (int k = 0; k < 4; k++) if (ms[k] < best[modo][k]) best[modo][k] = ms[k];
        }
    }
    const char *nom[4] = { "muelles (float)", "objetos (punteros, llamadas indirectas)", "hash (enteros 64 bits)", "llamadas con float/double" };
    for (int k = 0; k < 4; k++)
        bench_log("%-42s nativo %8.2f ms  traducido %8.2f ms  x%.2f  resultado %s (%016llx / %016llx)\n", nom[k], best[0][k], best[1][k],
                  best[1][k] / best[0][k], res[0][k] == res[1][k] ? "IGUAL" : "DISTINTO", (unsigned long long)res[0][k], (unsigned long long)res[1][k]);
    bench_log("[banco] fin\n");
    fclose(g_log);
#ifdef __vita__
    sceKernelExitProcess(0);
#endif
    return 0;
}
