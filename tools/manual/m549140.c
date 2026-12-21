/* 549140 (teclado: compara las 512 teclas de SDL con la lista de pulsadas, dos veces por tecla). Atajo: si no hay ninguna
   tecla bajada ni en la lista no hay nada que hacer; si hay alguna (o la clase no esta construida), la traducida entera. */
uint64_t fa_549140_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0);
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m549140_n, m549140_rap, m549140_mal;
#endif
uint64_t fa_549140(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0) {
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 16 */
    if ((&x64_sin_manual && (x64_sin_manual & 16)) || M32(g_img + 0x1BAC358u) != 1u) return fa_549140_trad(rsp, H, rcx, rdx, r8, r9, xa0);
    uint64_t lst = MP(MP(MP(g_img + 0x1BB3290u)) + 0x30); uint32_t n = M32(rdx + 0x8), o = M32(lst + 0x10), k = 0;
    if ((int32_t)n < 0) n = 0;
    for (; k + 4 <= n; k += 4) o |= M32(rdx + 0x10 + k);
    for (; k < n; k++) o |= M8(rdx + 0x10 + k);
    if (o) return fa_549140_trad(rsp, H, rcx, rdx, r8, r9, xa0);
#ifdef X64_COMPRUEBA_MANUAL
    uint32_t v = M32(lst + 0x14); m549140_rap++; uint64_t rr = fa_549140_trad(rsp, H, rcx, rdx, r8, r9, xa0); if (M32(lst + 0x10) || M32(lst + 0x14) != v) fprintf(stderr, "[manual] 549140 distinta (%u)\n", ++m549140_mal);
    if (!(m549140_rap % 500)) fprintf(stderr, "[manual] 549140: %u por la rapida, %u distintas\n", m549140_rap, m549140_mal);
    return rr;
#else
    X64_ENTRY(0x549140u, rsp, rcx);
    g_x[0].u64[0] = BITS64(xa0);
    return 0;
#endif
}
