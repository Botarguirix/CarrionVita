/* CDD120 (Array.IndexOf de enteros: array, valor, inicio, cuantos) y su busqueda CE4E70, reescritas a mano: una busqueda
   lineal sin los dos marcos del invitado. Si hay que lanzar una excepcion (array nulo o limites fuera), va la traducida.
   Sin llamadas: no hay GC. Con -DX64_COMPRUEBA_MANUAL se ejecutan las dos y se compara el resultado. */
uint64_t fa_CDD120_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
static inline uint32_t mCDD120_calc(uint64_t a, uint32_t v, uint32_t ini, uint32_t n) {
    uint64_t p = a + 0x10 + (uint64_t)(int32_t)ini * 4;
    for (uint32_t i = 0; (int32_t)i < (int32_t)n; i++) if (M32(p + (uint64_t)i * 4) == v) return i + ini;
    return 0xFFFFFFFFu;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned mCDD120_n, mCDD120_mal;
#endif
uint64_t fa_CDD120(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 256 */
    if (&x64_sin_manual && (x64_sin_manual & 256)) return fa_CDD120_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    uint32_t ini = (uint32_t)r8, n = (uint32_t)r9, len;
    if (!rcx || (len = M32(rcx + 0x8)) < ini || len - ini < n) return fa_CDD120_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
#ifdef X64_COMPRUEBA_MANUAL
    uint32_t r = mCDD120_calc(rcx, (uint32_t)rdx, ini, n);
    uint64_t rr = fa_CDD120_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3); mCDD120_n++;
    if ((uint32_t)rr != r && mCDD120_mal++ < 20) fprintf(stderr, "[manual] CDD120 distinta (%u de %u): %X en vez de %X\n", mCDD120_mal, mCDD120_n, r, (uint32_t)rr);
    if (!(mCDD120_n % 100000)) fprintf(stderr, "[manual] CDD120: %u llamadas, %u distintas\n", mCDD120_n, mCDD120_mal);
    return rr;
#else
    X64_ENTRY(0xCDD120u, rsp, rcx);
    return mCDD120_calc(rcx, (uint32_t)rdx, ini, n);
#endif
}
