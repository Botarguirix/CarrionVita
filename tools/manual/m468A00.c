/* 468A00 (SinglePointBody[10]: solo la caja del cuerpo, sin casillas), reescrita a mano. No llama a nada ni puede llegar al
   GC. Con -DX64_COMPRUEBA_MANUAL se ejecuta la traducida y se compara bit a bit. */
static inline float m8A_max(float x, float y) { float r; if (x > y || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? y : x; return r; }
static inline float m8A_min(float x, float y) { float r; if (y > x || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? x : y; return r; }
uint64_t fa_468A00_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx);
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m468A00_n, m468A00_mal;
#endif
uint64_t fa_468A00(GSP rsp, struct x64_hilo *H, uint64_t rcx) {
    uint64_t t = rcx, o = MP(t + 0x28);
    float s = MF32(t + 0x90), r = m8A_max(s, s * MF32(t + 0xA0));
    float ax = MF32(o + 0x30), ay = MF32(o + 0x34), bx = MF32(o + 0x48), by = MF32(o + 0x4C);
    float c0 = m8A_min(ax, bx) - r, c2 = r + m8A_max(ax, bx), c1 = m8A_min(ay, by) - r, c3 = m8A_max(ay, by) + r;
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t rr = fa_468A00_trad(rsp, H, rcx); m468A00_n++;
    if ((BITS32(c0) != M32(t + 0x68) || BITS32(c1) != M32(t + 0x6C) || BITS32(c2) != M32(t + 0x70) || BITS32(c3) != M32(t + 0x74)) && m468A00_mal++ < 20)
        fprintf(stderr, "[manual] 468A00 distinta (%u de %u)\n", m468A00_mal, m468A00_n);
    if (!(m468A00_n % 1000000)) fprintf(stderr, "[manual] 468A00: %u llamadas, %u distintas\n", m468A00_n, m468A00_mal);
    return rr;
#else
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 8 */
    if (&x64_sin_manual && (x64_sin_manual & 8)) return fa_468A00_trad(rsp, H, rcx);
    X64_ENTRY(0x468A00u, rsp, rcx);
    MF32(t + 0x68) = c0; MF32(t + 0x6C) = c1; MF32(t + 0x70) = c2; MF32(t + 0x74) = c3;
    g_x[0].f[0] = c3;
    return 0;
#endif
}
