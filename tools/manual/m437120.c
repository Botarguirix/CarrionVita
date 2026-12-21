/* 437120 (caja que envuelve una lista de puntos), reescrita a mano: mismas cuentas float y en el mismo orden, sin pasar por la pila del invitado (escribir
   un float y releerlo como entero ahi atasca el A9). Un punto con la bandera +0x14 (el original lanza) manda a la
   traducida entera. Con -DX64_COMPRUEBA_MANUAL se ejecuta la traducida y se compara. */
uint64_t fa_437120_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r9, double xa1, double xa2, double xa3);
static inline float m43_max(float x, float y) { float r; if (x > y || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? y : x; return r; }
static inline float m43_min(float x, float y) { float r; if (y > x || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? x : y; return r; }
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m437120_n, m437120_mal;
static void m437120_cuenta(int mal) { m437120_n++; if (mal && m437120_mal++ < 20) fprintf(stderr, "[manual] 437120 distinta (%u de %u)\n", m437120_mal, m437120_n); if (!(m437120_n % 1000000)) fprintf(stderr, "[manual] 437120: %u llamadas, %u distintas\n", m437120_n, m437120_mal); }
#endif
uint64_t fa_437120(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r9, double xa1, double xa2, double xa3) {
#ifndef X64_COMPRUEBA_MANUAL
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 16 */
    if (&x64_sin_manual && (x64_sin_manual & 16)) return fa_437120_trad(rsp, H, rcx, rdx, r9, xa1, xa2, xa3);
    X64_ENTRY(0x437120u, rsp, rcx);
#endif
    float c0 = MF32(g_img + 0x150E058u), c1 = c0, c2 = MF32(g_img + 0x150E05Cu), c3 = c2, m = XF_A(xa2), h3 = c2; int32_t n = (int32_t)M32(rdx + 0x8);
    for (int32_t k = 0; k < n; k++) {
        uint64_t o = MP(rdx + 0x10 + (uint64_t)k * 8); if (M8(o + 0x14)) return fa_437120_trad(rsp, H, rcx, rdx, r9, xa1, xa2, xa3);
        float ax = MF32(o + 0x30), ay = MF32(o + 0x34), bx = MF32(o + 0x48), by = MF32(o + 0x4C);
        float a = m43_min(ax, bx) - m, b = m43_max(ax, bx) + m, c = m43_min(ay, by) - m, d = m43_max(ay, by) + m;
        if (c0 > a) c0 = a; if (b > c2) c2 = b; if (c1 > c) c1 = c; if (d > c3) c3 = d; h3 = d;
    }
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t rr = fa_437120_trad(rsp, H, rcx, rdx, r9, xa1, xa2, xa3);
    m437120_cuenta(M32(rcx) != BITS32(c0) || M32(rcx + 4) != BITS32(c1) || M32(rcx + 8) != BITS32(c2) || M32(rcx + 12) != BITS32(c3)); return rr;
#else
    MF32(rcx) = c0; MF32(rcx + 4) = c1; MF32(rcx + 8) = c2; MF32(rcx + 12) = c3; g_x[0].f[0] = h3;
    return 0;
#endif
}
