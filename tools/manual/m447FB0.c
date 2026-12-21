/* 447FB0 (aristas del escenario en las casillas de un cuerpo que chocan con su mascara, copiadas a una lista), reescrita a
   mano. Las aristas (0x38 bytes) no llevan referencias. Si la lista tiene que crecer, o algo se sale de rango, se deja como
   estaba y va la traducida entera: aqui no se llega nunca al GC.
   Con -DX64_COMPRUEBA_MANUAL se ejecuta la traducida y se compara la lista. */
uint64_t fa_447FB0_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
#include <string.h>
static unsigned m447FB0_n, m447FB0_mal, m447FB0_crece; static unsigned long long m447FB0_miradas, m447FB0_dadas;
#endif
static int m447FB0_nat(uint64_t rcx, uint64_t rdx, uint64_t lst, uint64_t mas) {
    uint64_t g = MP(rcx + 0xA8), arr = MP(g + 0xB0), dst = MP(lst + 0x8); uint32_t ncel = M32(arr + 0x8), cap = M32(dst + 0x8), w = M32(g + 0x120);
    int32_t x0 = (int32_t)M32(rdx), dx = (int32_t)M32(rdx + 4) - x0, y0 = (int32_t)M32(rdx + 8), dy = (int32_t)M32(rdx + 12) - y0;
    uint32_t fila = (uint32_t)x0 + (uint32_t)y0 * w, n = 0; uint32_t mlo = (uint32_t)mas, mhi = (uint32_t)(mas >> 32);
    for (int32_t j = 0; j <= dy; j++, fila += w) for (int32_t i = 0; i <= dx; i++) {
        uint32_t idx = fila + (uint32_t)i; if (idx >= ncel) return 0;
        uint64_t l = MP(MP(arr + (uint64_t)idx * 8 + 0x10) + 0x8); uint32_t c = M32(l + 0x10); if ((int32_t)c <= 0) continue;
        uint64_t it = MP(l + 0x8); if (c > M32(it + 0x8)) return 0;
        uint64_t e = it + 0x10;
#ifdef X64_COMPRUEBA_MANUAL
        m447FB0_miradas += c;
#endif
        for (uint32_t k = 0; k < c; k++, e += 0x38) {
            if (!((M32(e) & mlo) | (M32(e + 4) & mhi))) continue;
            if (n >= cap) return 0;
            uint64_t d = dst + 0x10 + (uint64_t)n * 0x38; n++;
            for (int q = 0; q < 0x38; q += 8) M64(d + q) = M64(e + q);
        }
    }
    M32(lst + 0x10) = n; M32(lst + 0x14) = M32(lst + 0x14) + 1 + n;
    return 1;
}
uint64_t fa_447FB0(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
#ifdef X64_COMPRUEBA_MANUAL
    static __thread uint8_t cop[0x38 * 4096]; uint32_t v0 = M32(r8 + 0x14); int ok = m447FB0_nat(rcx, rdx, r8, r9); uint32_t n = M32(r8 + 0x10), v = M32(r8 + 0x14);
    if (ok && n <= 4096) for (uint32_t k = 0; k < n * 0x38; k += 8) *(uint64_t *)(cop + k) = M64(MP(r8 + 8) + 0x10 + k);
    if (ok) M32(r8 + 0x14) = v0; else m447FB0_crece++;
    uint64_t rr = fa_447FB0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3); m447FB0_n++; m447FB0_dadas += M32(r8 + 0x10);
    if (ok) { int mal = n != M32(r8 + 0x10) || v != M32(r8 + 0x14); if (!mal && n <= 4096) for (uint32_t k = 0; k < n * 0x38; k += 8) mal |= *(uint64_t *)(cop + k) != M64(MP(r8 + 8) + 0x10 + k);
        if (mal && m447FB0_mal++ < 20) fprintf(stderr, "[manual] 447FB0 distinta (%u de %u): cuenta %u/%u\n", m447FB0_mal, m447FB0_n, n, M32(r8 + 0x10)); }
    if (!(m447FB0_n % 500000)) fprintf(stderr, "[manual] 447FB0: %u llamadas, %u distintas, %u por la traducida; por llamada %.1f miradas, %.1f dadas\n", m447FB0_n, m447FB0_mal, m447FB0_crece, (double)m447FB0_miradas / m447FB0_n, (double)m447FB0_dadas / m447FB0_n);
    return rr;
#else
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 2 */
    if (&x64_sin_manual && (x64_sin_manual & 2)) return fa_447FB0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    X64_ENTRY(0x447FB0u, rsp, rcx);
    if (!m447FB0_nat(rcx, rdx, r8, r9)) return fa_447FB0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    g_x[0].u64[0] = BITS64(xa0);
    return 0;
#endif
}
