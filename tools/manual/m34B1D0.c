/* 34B1D0 (OpenSimplexNoise.Evaluate de 2 dimensiones): mas de la mitad de lo que cuesta generar las capas de fondo al cargar.
   Las 64 listas de contribuciones y los 16 gradientes son estaticos y no cambian: se copian una vez a tablas de C (solo
   valores, ningun puntero al monticulo). Mismas operaciones en float y en el mismo orden. Sin llamadas: no hay GC.
   Interruptor: bit 4096 de CARRION_SIN_MANUAL. */
uint64_t fa_34B1D0_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa1, double xa2);
#include <string.h>
#define M34B_MAX 8
static struct { float dx, dy; int32_t i, j; } m34B_c[64][M34B_MAX];
static uint8_t m34B_n[64]; static float m34B_g[256]; static uint32_t m34B_ng; static volatile int m34B_listo;   /* 1 listo, -1 no vale */
static void m34B_prepara(void) {   /* si dos hilos coinciden escriben los mismos valores */
    uint64_t est = MP(MP(g_img + 0x1BB2980u)), tab = MP(est + 0x20), g = MP(est + 0x8); uint32_t n = M32(tab + 0x8), ng = M32(g + 0x8);
    if (n > 64 || ng > 256) { m34B_listo = -1; return; }
    for (uint32_t k = 0; k < n; k++) {
        uint32_t q = 0;
        for (uint64_t p = MP(tab + 0x10 + 8 * (uint64_t)k); p; p = MP(p + 0x8), q++) {
            if (q == M34B_MAX) { m34B_listo = -1; return; }
            m34B_c[k][q].dx = MF32(p + 0x10); m34B_c[k][q].dy = MF32(p + 0x14); m34B_c[k][q].i = (int32_t)M32(p + 0x18); m34B_c[k][q].j = (int32_t)M32(p + 0x1C);
        }
        m34B_n[k] = (uint8_t)q;
    }
    for (uint32_t k = n; k < 64; k++) m34B_n[k] = 255;
    for (uint32_t k = 0; k < ng; k++) m34B_g[k] = MF32(g + 0x10 + 4 * (uint64_t)k);
    m34B_ng = ng; __sync_synchronize(); m34B_listo = 1;
}
static inline int m34B_calc(uint64_t rcx, float x, float y, float *sal) {
    uint64_t pa = MP(rcx + 0x8), pb = MP(rcx + 0x10);
    if (M32(pa + 0x8) < 256 || M32(pb + 0x8) < 256) return 0;
    const uint8_t *a = (const uint8_t *)HP(pa + 0x10), *b = (const uint8_t *)HP(pb + 0x10);
    float e = x + y; e = e * MF32(g_img + 0x150F9A0u); float ys = y + e, xs = e + x;
    int32_t i = CVTT32(xs), j = CVTT32(ys); if ((float)i > xs) i = (int32_t)((uint32_t)i - 1u); if ((float)j > ys) j = (int32_t)((uint32_t)j - 1u);
    float r = (float)(int32_t)((uint32_t)i + (uint32_t)j); r = r * MF32(g_img + 0x150F9A4u); float fi = (float)i, fj = (float)j;
    float dx = x - (fi + r), dy = y - (r + fj);
    float u = xs - fi, v = ys - fj, s = u + v, w = u - v; w = w + MF32(g_img + 0x150F9A8u);
    uint32_t h = (uint32_t)CVTT32(w) | (uint32_t)CVTT32(s) << 1 | (uint32_t)CVTT32(v + s) << 2 | (uint32_t)CVTT32(u + s) << 4;
    if (h >= 64 || m34B_n[h] == 255) return 0;
    float t = 0, dos = MF32(g_img + 0x150F9ACu);
    for (uint32_t k = 0, n = m34B_n[h]; k < n; k++) {
        float px = dx + m34B_c[h][k].dx, py = dy + m34B_c[h][k].dy, q = px * px, at = dos - q; q = py * py; at = at - q;
        if (!(at > 0)) continue;
        uint32_t o = b[(a[((uint32_t)i + (uint32_t)m34B_c[h][k].i) & 0xFF] + (uint32_t)j + (uint32_t)m34B_c[h][k].j) & 0xFF];
        if (o + 1 >= m34B_ng) return 0;
        px = px * m34B_g[o]; py = py * m34B_g[o + 1]; px = px + py; at = at * at; at = at * at; px = px * at; t = t + px;
    }
    *sal = t * MF32(g_img + 0x150F9B0u); return 1;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m34B_llam, m34B_mal;
#endif
uint64_t fa_34B1D0(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa1, double xa2) {
    extern int x64_sin_manual __attribute__((weak)); float r;
    if (&x64_sin_manual && (x64_sin_manual & 4096)) return fa_34B1D0_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2);
    if (m34B_listo != 1) {   /* la traducida ejecuta antes el constructor estatico si hace falta */
        if (m34B_listo < 0 || M32(g_img + 0x1BAA658u) != 1u) return fa_34B1D0_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2);
        m34B_prepara(); if (m34B_listo != 1) return fa_34B1D0_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2);
    }
    if (!m34B_calc(rcx, XF_A(xa1), XF_A(xa2), &r)) return fa_34B1D0_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2);
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t rr = fa_34B1D0_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2); unsigned n = __sync_add_and_fetch(&m34B_llam, 1);
    if (g_x[0].u32[0] != BITS32(r) && __sync_add_and_fetch(&m34B_mal, 1) <= 20) fprintf(stderr, "[manual] 34B1D0 distinta (%u): %.9g en vez de %.9g\n", n, r, g_x[0].f[0]);
    if (!(n % 1000000)) fprintf(stderr, "[manual] 34B1D0: %u llamadas, %u distintas\n", n, m34B_mal);
    return rr;
#else
    X64_ENTRY(0x34B1D0u, rsp, rcx);
    g_x[0].f[0] = r; return 0;
#endif
}
