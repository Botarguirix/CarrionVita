/* 468BD0 (SinglePointBody[6]: velocidad y posicion del paso a sus copias), reescrita a mano: mismas cuentas float y en el mismo orden, sin pasar por la pila del invitado (escribir
   un float y releerlo como entero ahi atasca el A9). Con -DX64_COMPRUEBA_MANUAL se ejecuta la traducida y se compara. */
uint64_t fa_468BD0_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx);
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m468BD0_n, m468BD0_mal;
static void m468BD0_cuenta(int mal) { m468BD0_n++; if (mal && m468BD0_mal++ < 20) fprintf(stderr, "[manual] 468BD0 distinta (%u de %u)\n", m468BD0_mal, m468BD0_n); if (!(m468BD0_n % 1000000)) fprintf(stderr, "[manual] 468BD0: %u llamadas, %u distintas\n", m468BD0_n, m468BD0_mal); }
#endif
uint64_t fa_468BD0(GSP rsp, struct x64_hilo *H, uint64_t rcx) {
    uint64_t o = MP(rcx + 0x28); float px = MF32(o + 0x30), py = MF32(o + 0x34), dx = MF32(o + 0x48) - px, dy = MF32(o + 0x4C) - py, a = dx * dx, b = dy * dy, x0 = a + b;
    uint32_t vx = M32(o + 0x40), vy = M32(o + 0x44), ax = M32(o + 0x18), ay = M32(o + 0x1C), nx, ny;
    if (MF32(g_img + 0x150E608u) > x0) { float x = px + dx, y = py + dy; nx = BITS32(x); ny = BITS32(y); x0 = y; } else { nx = M32(o + 0x30); ny = M32(o + 0x34); }
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t rr = fa_468BD0_trad(rsp, H, rcx);
    m468BD0_cuenta(M8(o + 0x14) || M32(o + 0x28) != ax || M32(o + 0x2C) != ay || M32(o + 0x18) != nx || M32(o + 0x1C) != ny || M32(o + 0x20) != vx || M32(o + 0x24) != vy || M32(o + 0x30) != BITS32(px));
    return rr;
#else
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 16 */
    if (&x64_sin_manual && (x64_sin_manual & 16)) return fa_468BD0_trad(rsp, H, rcx);
    X64_ENTRY(0x468BD0u, rsp, rcx);
    M8(o + 0x14) = 0; M32(o + 0x28) = ax; M32(o + 0x2C) = ay; M32(o + 0x18) = nx; M32(o + 0x1C) = ny; M32(o + 0x20) = vx; M32(o + 0x24) = vy;
    g_x[0].f[0] = x0;
    return 0;
#endif
}
