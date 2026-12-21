/* 403890 (vertices de una luz al lote: posicion, color por intensidad y textura), reescrita a mano. Si el lote (0x600
   vertices) se llena por el camino o un indice no cabe, la traducida entera.
   Con -DX64_COMPRUEBA_MANUAL se ejecuta la traducida y se comparan los vertices. */
uint64_t fa_403890_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa2);
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m403890_n, m403890_mal, m403890_trad; static unsigned long long m403890_v;
#endif
uint64_t fa_403890(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa2) {
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 16 */
    int32_t n = (int32_t)M32(rdx + 0x44); uint64_t org = MP(rdx + 0x20), dst = MP(rcx + 0x68); uint32_t c = M32(rcx + 0x88), tope = M32(dst + 0x8);
    if ((&x64_sin_manual && (x64_sin_manual & 16)) || n <= 0 || n > 0x600 || c > 0x600 || c + n > 0x600 || c + n > tope || (uint32_t)n > M32(org + 0x8) || M32(g_img + 0x1BAB9E0u) != 1u) {
#ifdef X64_COMPRUEBA_MANUAL
        m403890_trad++;
#endif
        return fa_403890_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa2);
    }
    float z = XF_A(xa2), it = MF32(rdx + 0x40) * MF32(g_img + 0x150F468u), r, g, b, u = 0; uint32_t col = M32(rdx + 0x60);
    r = (float)(int32_t)(col & 0xFF) * it; g = (float)(int32_t)((col >> 8) & 0xFF) * it; b = it * (float)(int32_t)((col >> 16) & 0xFF);
    uint64_t s = org + 0x10, d = dst + 0x10 + (uint64_t)c * 0x20;
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t rr = fa_403890_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa2); int mal = M32(rcx + 0x88) != c + (uint32_t)n; m403890_n++; m403890_v += n;
    for (int32_t k = 0; k < n; k++, s += 0x14, d += 0x20) { u = MF32(s + 0x10); mal |= M64(d) != M64(s) || M32(d + 8) != BITS32(z) || M32(d + 0xC) != BITS32(u * r) || M32(d + 0x10) != BITS32(u * g) || M32(d + 0x14) != BITS32(u * b) || M64(d + 0x18) != M64(s + 8); }
    if (mal && m403890_mal++ < 20) fprintf(stderr, "[manual] 403890 distinta (%u de %u)\n", m403890_mal, m403890_n);
    if (!(m403890_n % 5000)) fprintf(stderr, "[manual] 403890: %u llamadas, %u distintas, %u por la traducida, %.1f vertices\n", m403890_n, m403890_mal, m403890_trad, (double)m403890_v / m403890_n);
    return rr;
#else
    X64_ENTRY(0x403890u, rsp, rcx);
    for (int32_t k = 0; k < n; k++, s += 0x14, d += 0x20) {
        u = MF32(s + 0x10); M32(d) = M32(s); M32(d + 4) = M32(s + 4); MF32(d + 8) = z; MF32(d + 0xC) = u * r; MF32(d + 0x10) = u * g; MF32(d + 0x14) = u * b; M32(d + 0x18) = M32(s + 8); M32(d + 0x1C) = M32(s + 0xC);
    }
    M32(rcx + 0x88) = c + (uint32_t)n; g_x[0].f[0] = u * b;
    return 0;
#endif
}
