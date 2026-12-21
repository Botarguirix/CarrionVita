/* 9DF0A0 (viento de las plantas), reescrita a mano: mismas cuentas float y en el mismo orden, sin pasar por la pila del invitado (escribir
   un float y releerlo como entero ahi atasca el A9). Las dos llamadas a la tabla de senos (6631F0) van en linea
   si su clase esta construida y el indice cabe; si no, la traducida. Con -DX64_COMPRUEBA_MANUAL se ejecuta la traducida y se compara. */
uint64_t fa_9DF0A0_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m9DF0A0_n, m9DF0A0_mal;
static void m9DF0A0_cuenta(int mal) { m9DF0A0_n++; if (mal && m9DF0A0_mal++ < 20) fprintf(stderr, "[manual] 9DF0A0 distinta (%u de %u)\n", m9DF0A0_mal, m9DF0A0_n); if (!(m9DF0A0_n % 1000000)) fprintf(stderr, "[manual] 9DF0A0: %u llamadas, %u distintas\n", m9DF0A0_n, m9DF0A0_mal); }
#endif
uint64_t fa_9DF0A0(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
#ifndef X64_COMPRUEBA_MANUAL
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 16 */
    if (&x64_sin_manual && (x64_sin_manual & 16)) return fa_9DF0A0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    X64_ENTRY(0x9DF0A0u, rsp, rcx);
#endif
    if (M32(g_img + 0x1BACD80u) != 1u) return fa_9DF0A0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    uint64_t p = MP(rsp + 0x28), q = MP(rsp + 0x30), tab = MP(MP(MP(g_img + 0x1BB35E8u)) + 0x8); uint32_t n = M32(tab + 0x8);
    double esc = MF64(g_img + 0x1502518u), sum = MF64(g_img + 0x1502520u); float a0 = XF_A(xa0), a1 = XF_A(xa1), a2 = XF_A(xa2), a3 = XF_A(xa3);
    float f = MF32(p) * MF32(g_img + 0x150AD18u); f = a1 + f; double d = (double)f * esc; d = d + sum; uint32_t i = (uint32_t)CVTT32(d) & 0xFF;
    float g = MF32(p) * MF32(g_img + 0x150AD24u); g = g + a0; float h = MF32(p + 4) * MF32(g_img + 0x150AD28u); g = g + h; d = (double)g * esc; d = d + sum; uint32_t j = (uint32_t)CVTT32(d) & 0xFF;
    if (i >= n || j >= n) return fa_9DF0A0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    float s = MF32(tab + 0x10 + 4 * i) * MF32(g_img + 0x150AD1Cu); s = s + MF32(g_img + 0x150AD20u); s = a2 * s;
    float t = MF32(tab + 0x10 + 4 * j) * MF32(g_img + 0x150AD2Cu); t = t + MF32(g_img + 0x150AD30u); t = t * s; t = t * a3; t = t * MF32(g_img + 0x150AD34u); t = t + MF32(q);
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t rr = fa_9DF0A0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3); m9DF0A0_cuenta(M32(q) != BITS32(t)); return rr;
#else
    MF32(q) = t; g_x[0].u64[0] = 0; g_x[0].u64[1] = 0; g_x[0].f[0] = t;
    return 0;
#endif
}
