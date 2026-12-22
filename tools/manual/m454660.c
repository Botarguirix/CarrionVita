/* 454660 (MalleableDistanceJoint: la de DistanceJoint y despues acerca su longitud de reposo a la actual, entre dos topes),
   reescrita a mano. Usa m450530_calc (tools/manual/m450530.c va antes en el mismo .c). Sin llamadas: no hay GC.
   Con -DX64_COMPRUEBA_MANUAL se ejecutan las dos (deshaciendo lo que escribe la nativa) y se comparan bit a bit. */
uint64_t fa_454660_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx);
static inline void m454660_calc(uint64_t t) {
    if (MP(t + 0x18) && MP(t + 0x20)) m450530_calc(t);
    float s = MF32(t + 0x40), y = s * MF32(t + 0x48), a = MF32(t + 0x28), b = a + (MF32(t + 0x30) - a) * MF32(g_img + 0x150E870u), x = s * MF32(t + 0x44), m, r;
    if (x > b || x != x) m = x; else if (x != b) m = b; else m = ((int32_t)BITS32(x) < 0) ? b : x;     /* max(x, b) */
    if (m > y || y != y) r = y; else if (y != m) r = m; else r = ((int32_t)BITS32(y) < 0) ? y : m;     /* min(y, m) */
    MF32(t + 0x28) = r; MF32(t + 0x2C) = MF32(g_img + 0x150E874u) / r;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m454660_n, m454660_mal;
#endif
uint64_t fa_454660(GSP rsp, struct x64_hilo *H, uint64_t rcx) {
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 64 */
    if (&x64_sin_manual && (x64_sin_manual & 64)) return fa_454660_trad(rsp, H, rcx);
    uint64_t t = rcx;
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t D[13]; uint32_t a0[13], a1[13]; int n = 0, mal = 0;
    for (int k = 0x28; k <= 0x3C; k += 4) if (k != 0x34) D[n++] = t + k;
    if (MP(t + 0x18) && MP(t + 0x20)) for (int j = 0; j < 2; j++) for (int k = 0; k < 4; k++) D[n++] = MP(t + 0x18 + 8 * j) + 0x30 + 4 * (k & 1) + 0x10 * (k >> 1);
    for (int i = 0; i < n; i++) a0[i] = M32(D[i]);
    m454660_calc(t);
    for (int i = 0; i < n; i++) { a1[i] = M32(D[i]); M32(D[i]) = a0[i]; }
    uint64_t rr = fa_454660_trad(rsp, H, rcx); m454660_n++;
    for (int i = 0; i < n; i++) mal |= (M32(D[i]) != a1[i]) << i;
    if (mal && m454660_mal++ < 20) fprintf(stderr, "[manual] 454660 distinta (%u de %u): campos %X\n", m454660_mal, m454660_n, mal);
    if (!(m454660_n % 100000)) fprintf(stderr, "[manual] 454660: %u llamadas, %u distintas\n", m454660_n, m454660_mal);
    return rr;
#else
    X64_ENTRY(0x454660u, rsp, rcx);
    m454660_calc(t);
    return 0;
#endif
}
