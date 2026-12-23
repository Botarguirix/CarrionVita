/* 664B90 (corte del rayo rcx contra el segmento rdx; en r8 deja el punto de corte, o el inicio del rayo si no lo hay). La llaman
   cientos de veces por paso los choques de los cuerpos (4605D0 y otros). Usa la misma hoja nativa que los rayos (rayo_hojas.h).
   Interruptor: bit 2048 de CARRION_SIN_MANUAL. */
uint64_t fa_664B90_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8);
#include "rayo_hojas.h"
static inline uint64_t m664B90_calc(uint64_t rcx, uint64_t rdx, uint64_t r8) {
    M64(r8) = M64(rcx);
    float r[4] = { MF32(rcx), MF32(rcx + 0x4), MF32(rcx + 0x8), MF32(rcx + 0xC) }, g[4] = { MF32(rdx), MF32(rdx + 0x4), MF32(rdx + 0x8), MF32(rdx + 0xC) }, hx, hy;
    if (!m44B_corte(r, g, &hx, &hy)) return 0;
    MF32(r8) = hx; MF32(r8 + 0x4) = hy;
    return 1;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m664B90_n, m664B90_si, m664B90_mal;
#endif
uint64_t fa_664B90(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8) {
    extern int x64_sin_manual __attribute__((weak));
    if (&x64_sin_manual && (x64_sin_manual & 2048)) return fa_664B90_trad(rsp, H, rcx, rdx, r8);
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t antes = M64(r8), h = m664B90_calc(rcx, rdx, r8), sal = M64(r8); M64(r8) = antes;
    uint64_t rr = fa_664B90_trad(rsp, H, rcx, rdx, r8); m664B90_n++; m664B90_si += (uint32_t)h;
    if (((uint8_t)rr != (uint8_t)h || M64(r8) != sal) && m664B90_mal++ < 20) fprintf(stderr, "[manual] 664B90 distinta (%u de %u): %u/%u\n", m664B90_mal, m664B90_n, (unsigned)h, (unsigned)(uint8_t)rr);
    if (!(m664B90_n % 200000)) fprintf(stderr, "[manual] 664B90: %u llamadas, %u cortes, %u distintas\n", m664B90_n, m664B90_si, m664B90_mal);
    return rr;
#else
    X64_ENTRY(0x664B90u, rsp, rcx);
    return m664B90_calc(rcx, rdx, r8);
#endif
}
