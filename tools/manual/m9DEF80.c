/* 9DEF80 (muelle de las plantas: un paso), reescrita a mano: mismas cuentas float y en el mismo orden, sin pasar por la pila del invitado (escribir
   un float y releerlo como entero ahi atasca el A9). Con -DX64_COMPRUEBA_MANUAL se ejecuta la traducida y se compara. */
uint64_t fa_9DEF80_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9);
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m9DEF80_n, m9DEF80_mal;
static void m9DEF80_cuenta(int mal) { m9DEF80_n++; if (mal && m9DEF80_mal++ < 20) fprintf(stderr, "[manual] 9DEF80 distinta (%u de %u)\n", m9DEF80_mal, m9DEF80_n); if (!(m9DEF80_n % 1000000)) fprintf(stderr, "[manual] 9DEF80: %u llamadas, %u distintas\n", m9DEF80_n, m9DEF80_mal); }
#endif
uint64_t fa_9DEF80(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9) {
#ifndef X64_COMPRUEBA_MANUAL
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 16 */
    if (&x64_sin_manual && (x64_sin_manual & 16)) return fa_9DEF80_trad(rsp, H, rcx, rdx, r8, r9);
    X64_ENTRY(0x9DEF80u, rsp, rcx);
#endif
    /* rdx posicion, r8 posicion anterior, r9 velocidad: distintas entre si (campos de un mismo objeto) */
    if (rdx == r8 || r8 == r9 || rdx == r9) return fa_9DEF80_trad(rsp, H, rcx, rdx, r8, r9);
    float tx = FB32((uint32_t)rcx), ty = FB32((uint32_t)(rcx >> 32)), px = MF32(rdx), py = MF32(rdx + 4), v = MF32(r9), w = MF32(r9 + 4);
    float qx = v + px, qy = w + py, a = tx - qx, b = ty - qy; a = a * MF32(g_img + 0x150ACF0u); b = b * MF32(g_img + 0x150ACF8u);
    v = v + a; v = v * MF32(g_img + 0x150ACF4u); w = w + b; w = w * MF32(g_img + 0x150ACFCu);
#ifdef X64_COMPRUEBA_MANUAL
    uint32_t ox = BITS32(px), oy = BITS32(py); uint64_t rr = fa_9DEF80_trad(rsp, H, rcx, rdx, r8, r9);
    m9DEF80_cuenta(M32(r8) != ox || M32(r8 + 4) != oy || M32(rdx) != BITS32(qx) || M32(rdx + 4) != BITS32(qy) || M32(r9) != BITS32(v) || M32(r9 + 4) != BITS32(w));
    return rr;
#else
    MF32(r8) = px; MF32(r8 + 4) = py; MF32(rdx) = qx; MF32(rdx + 4) = qy; MF32(r9) = v; MF32(r9 + 4) = w;
    g_x[0].f[0] = w;
    return 0;
#endif
}
