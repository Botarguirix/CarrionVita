/* Runtime minimo del codigo traducido x64 -> C: estado de registros, despacho y cargador PE. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "x64rt.h"

GADDR g_img;
uint32_t g_img_size;
/* el estado de cada hilo (struct x64_hilo) lo crea quien arranca el hilo: banco o arnes */
void bench_log(const char *fmt, ...);
void bench_fatal(void);
/* el arnes de PC define su propia version (llamadas a DLL reales) */
__attribute__((weak)) xfn x64_dispatch_native(uint64_t a) { bench_log("[error] salto a codigo nativo 0x%llX\n", (unsigned long long)a); bench_fatal(); return 0; }

const struct x64_ent *x64_hc[1 << 16];
xfn x64_dispatch_slow(uint32_t rva) {
    unsigned lo = 0, hi = x64_table_n;
    while (lo < hi) {
        unsigned m = (lo + hi) / 2;
        if (x64_table[m].rva == rva) { x64_hc[(rva >> 1) & 0xFFFF] = &x64_table[m]; return x64_table[m].fn; }
        if (x64_table[m].rva < rva) lo = m + 1; else hi = m;
    }
    bench_log("[error] despacho sin destino: rva 0x%X\n", rva);
    bench_fatal();
    return 0;
}
xfn x64_dispatch(uint64_t a) { return x64_dispatch_fast(a); }

/* ver x64rt.h. Tras el salto, un nuevo catch en la misma funcion vuelve a entrar por el mismo punto. */
volatile uint32_t x64_n_catch;
#ifdef X64_TRAZA
volatile uint32_t x64_n_marcos;    /* entradas en funciones con catch, para medir su coste (arnes) */
#endif
__attribute__((noinline)) uint64_t x64_con_catch(const struct x64_marco *m, X64_P) {
    struct x64_catch c; struct x64_hilo *volatile h = H; uint64_t r;
#ifdef X64_TRAZA
    __atomic_add_fetch(&x64_n_marcos, 1, __ATOMIC_RELAXED);
#endif
    c.prev = H->cat; c.m = m; c.sp = rsp; memcpy(c.cs, H->cs, sizeof c.cs); H->cat = &c;
    if (__builtin_setjmp(c.jb) == 0) r = m->cuerpo(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    else { struct x64_hilo *k = h; r = x64_dispatch(k->cat_pc)(k->cat_sp, k, 0, 0, 0, 0, 0, 0, 0, 0); }
    h->cat = c.prev;
    return r;
}
__attribute__((noinline)) static void x64_salta_a(struct x64_catch *c) { __builtin_longjmp(c->jb, 1); }
void x64_reanudar(struct x64_hilo *H, GSP sp, uint64_t pc) {
    struct x64_catch *c = H->cat; uint32_t rva = (uint32_t)(pc - g_img);
    while (c && c->sp <= sp) c = c->prev;          /* marcos por debajo: abandonados por la excepcion */
    if (!c || rva < c->m->lo || rva >= c->m->hi) {
        bench_log("[error] catch sin marco: rva 0x%X, marco 0x%X\n", rva, c ? c->m->lo : 0); bench_fatal();
    }
    __atomic_add_fetch(&x64_n_catch, 1, __ATOMIC_RELAXED);
    H->cat = c; H->cat_pc = pc; H->cat_sp = sp;
    x64_salta_a(c); __builtin_unreachable();
}
/* Un fallo del procesador en codigo del juego (referencia nula, division por cero) pasa a ser una excepcion de .NET. El
   codigo C no sabe en que instruccion x64 estaba, asi que se lanza desde la funcion con catch mas cercana, en su ultima
   llamada: M64(rsp-8) de su marco, que sigue en la pila. RhpThrowHwEx hace el resto, como con un fallo real.
   Limites: no se ejecutan los finally de funciones intermedias sin catch, y un fallo dentro de un bloque catch es fatal. */
#define RHP_THROW_HW 0x35380u
/* codigo: 0 referencia nula (asi lo espera .NET), 0xC0000094 division por cero */
__attribute__((noinline)) void x64_fallo(struct x64_hilo *H, uint32_t codigo) {
    struct x64_catch *c = H->cat; uint64_t pc = 0; GSP sp = 0;
    if (c && c->m->pila) { sp = c->sp - c->m->pila; pc = M64(sp - 8) - 1 - g_img; }
    if (pc < (c ? c->m->lo : 1) || pc >= (c ? c->m->hi : 0)) { bench_log("[error] fallo 0x%X sin catch utilizable (marco 0x%X)\n", codigo, c ? c->m->lo : 0); bench_fatal(); }
    bench_log("[aviso] fallo 0x%X convertido en excepcion de .NET: marco 0x%X, rva 0x%X\n", codigo, c->m->lo, (uint32_t)pc);
    memcpy(H->cs, c->cs, sizeof c->cs); H->cs[1] = sp + c->m->rbp;
    x64_dispatch((uint64_t)g_img + RHP_THROW_HW)(sp, H, codigo, g_img + pc, 0, 0, 0, 0, 0, 0);
    bench_fatal(); __builtin_unreachable();
}
__attribute__((weak)) void x64_unimpl(uint32_t a) { bench_log("[error] instruccion sin traducir en 0x%X\n", a); bench_fatal(); }
__attribute__((weak)) void x64_trap(uint32_t a) { bench_log("[error] int3 en 0x%X\n", a); bench_fatal(); }

uint64_t x64_mulu(uint64_t a, uint64_t b, uint64_t *hi) {
    uint64_t al = (uint32_t)a, ah = a >> 32, bl = (uint32_t)b, bh = b >> 32;
    uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    uint64_t mid = (ll >> 32) + (uint32_t)lh + (uint32_t)hl;
    *hi = hh + (lh >> 32) + (hl >> 32) + (mid >> 32);
    return (mid << 32) | (uint32_t)ll;
}
uint64_t x64_muls(uint64_t a, uint64_t b, uint64_t *hi) {
    uint64_t h, l = x64_mulu(a, b, &h);
    if ((int64_t)a < 0) h -= b;
    if ((int64_t)b < 0) h -= a;
    *hi = h; return l;
}
uint64_t x64_divu(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *rem) {
    if (hi == 0) { *rem = lo % d; return lo / d; }
    uint64_t q = 0, r = hi;               /* division larga bit a bit (rara en el juego) */
    for (int i = 63; i >= 0; i--) {
        int top = (int)(r >> 63);
        r = (r << 1) | ((lo >> i) & 1);
        if (top || r >= d) { r -= d; q |= 1ull << i; }
    }
    *rem = r; return q;
}
uint64_t x64_divs(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *rem) {
    int neg_n = (int64_t)hi < 0, neg_d = (int64_t)d < 0;
    if (neg_n) { lo = ~lo + 1; hi = ~hi + (lo == 0); }
    uint64_t ad = neg_d ? (uint64_t)0 - d : d, r, q = x64_divu(hi, lo, ad, &r);
    if (neg_n != neg_d) q = (uint64_t)0 - q;
    if (neg_n) r = (uint64_t)0 - r;
    *rem = r; return q;
}

/* Carga las secciones del PE en memoria por debajo de 4 GB y aplica las reubicaciones DIR64. */
/* img: secciones ya en su sitio. Devuelve cuantas direcciones ajusto. */
uint32_t x64_reubica(uint8_t *img, uint32_t size_img, uint64_t base, uint32_t rel_rva, uint32_t rel_sz) {
    g_img = (GADDR)(uintptr_t)img; g_img_size = size_img;
    uint64_t delta = (uint64_t)g_img - base;
    uint32_t p = 0, nrel = 0;
    while (p + 8 <= rel_sz) {
        uint32_t page = *(uint32_t *)(img + rel_rva + p), sz = *(uint32_t *)(img + rel_rva + p + 4);
        if (sz < 8) break;
        for (uint32_t k = 0; k < (sz - 8) / 2; k++) {
            uint16_t e = *(uint16_t *)(img + rel_rva + p + 8 + 2 * k);
            if (e >> 12 == 10) { uint64_t v; memcpy(&v, img + page + (e & 0xFFF), 8); v += delta; memcpy(img + page + (e & 0xFFF), &v, 8); nrel++; }
        }
        p += sz;
    }
    return nrel;
}
int x64_load_pe(const uint8_t *d, size_t n, void *(*alloc_low)(size_t)) {
    uint32_t pe = *(uint32_t *)(d + 0x3C);
    uint16_t nsec = *(uint16_t *)(d + pe + 6), optsz = *(uint16_t *)(d + pe + 20);
    const uint8_t *opt = d + pe + 24;
    uint64_t base; memcpy(&base, opt + 24, 8);
    uint32_t size_img = *(uint32_t *)(opt + 56);
    uint32_t rel_rva = *(uint32_t *)(opt + 112 + 5 * 8), rel_sz = *(uint32_t *)(opt + 112 + 5 * 8 + 4);
    uint8_t *img = alloc_low(size_img);
    if (!img) return -1;
    memset(img, 0, size_img);
    const uint8_t *sh = opt + optsz;
    for (int i = 0; i < nsec; i++, sh += 40) {
        uint32_t va = *(uint32_t *)(sh + 12), rs = *(uint32_t *)(sh + 16), ro = *(uint32_t *)(sh + 20);
        if (rs && ro + rs <= n) memcpy(img + va, d + ro, rs);
    }
    uint32_t nrel = x64_reubica(img, size_img, base, rel_rva, rel_sz);
    bench_log("imagen cargada en 0x%llX (%u bytes, %u reubicaciones)\n", (unsigned long long)g_img, size_img, nrel);
    return 0;
}

/* CPU que ve el codigo traducido: x86-64 basico con SSE2 y nada mas (sin SSE3/SSSE3/SSE4/POPCNT/AVX/OSXSAVE),
   para que la CRT y el runtime de .NET elijan siempre las rutas sin AVX. */
uint32_t x64_mxcsr = 0x1F80;
void x64_cpuid(uint64_t *a, uint64_t *b, uint64_t *c, uint64_t *d) {
    uint32_t leaf = (uint32_t)*a;
    uint32_t ra = 0, rb = 0, rc = 0, rd = 0;
    if (leaf == 0) { ra = 1; rb = 0x756E6547; rd = 0x49656E69; rc = 0x6C65746E; } /* "GenuineIntel": rutas mas probadas */
    else if (leaf == 1) { ra = 0x000306C3; rb = 0x00010800; rc = 0; rd = (1u << 0) | (1u << 4) | (1u << 8) | (1u << 15) | (1u << 23) | (1u << 24) | (1u << 25) | (1u << 26); }
    else if (leaf == 0x80000000u) { ra = 0x80000001u; }
    *a = ra; *b = rb; *c = rc; *d = rd;
}

volatile uint8_t x64_locks[64];
__attribute__((weak)) void x64_cede(void) { }
#if !defined(__x86_64__)
/* la mitad baja se escribe la ultima: los punteros (mitad alta a cero) nunca se leen a medias */
uint64_t x64_atom64_suelto(uint64_t a, int op, uint64_t e, uint64_t v) {
    uint32_t l = x64_lock(a); uint64_t x = M64(a), n = op == 0 ? v : op == 1 ? x + v : op == 2 ? x | v : op == 3 ? x & v : x == e ? v : x;
    if (n != x) { M32(a + 4) = (uint32_t)(n >> 32); __sync_synchronize(); M32(a) = (uint32_t)n; }
    x64_unlock(l); return x;
}
#endif
