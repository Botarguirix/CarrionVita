/* 469060 (choque de un SinglePointBody con las aristas dadas). La traducida recorre las aristas y a cada una le hace cuatro
   pruebas sin efectos: caja contra caja, velocidad contra normal (mascara 0x10) y distancia al segmento (665FA0). Aqui se
   hacen esas pruebas en nativo y la lista se queda solo con las que las pasan, en su orden; la traducida hace el resto.
   - La prueba de velocidad cambia si antes hubo un choque con mascara 0x80000 (toca la velocidad): desde ahi no se usa.
   - Sin ninguna arista y con la lista de contactos ya vacia no queda nada que hacer: devuelve 0.
   La lista de aristas es de usar y tirar (443DD0 la vuelve a llenar antes de cada llamada).
   Con -DX64_COMPRUEBA_MANUAL: se ejecuta filtrada y entera desde el mismo estado y se comparan cuerpo y contactos. */
uint64_t fa_469060_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa1, double xa2, double xa3);
static inline float m90_max(float x, float y) { float r; if (x > y || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? y : x; return r; }
static inline float m90_min(float x, float y) { float r; if (y > x || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? x : y; return r; }
static uint32_t m469060_filtra(uint64_t t, uint64_t l, uint32_t n) {
    uint64_t o = MP(t + 0x28), e = MP(l + 0x8) + 0x10, d = e; uint32_t q = 0; int vel = 1;
    float x0 = MF32(t + 0x68), y0 = MF32(t + 0x6C), x1 = MF32(t + 0x70), y1 = MF32(t + 0x74), px = MF32(o + 0x30), py = MF32(o + 0x34), vx = MF32(o + 0x40), vy = MF32(o + 0x44);
    float r = MF32(t + 0x90), r2 = r * r, corto = MF32(g_img + 0x1502400u), uno = MF32(g_img + 0x1502404u);
    for (uint32_t k = 0; k < n; k++, e += 0x38) {
        float ax = MF32(e + 0x18), ay = MF32(e + 0x1C), bx = MF32(e + 0x20), by = MF32(e + 0x24);
        if (!(x1 >= m90_min(ax, bx)) || !(m90_max(ax, bx) >= x0) || !(y1 >= m90_min(ay, by)) || !(m90_max(ay, by) >= y0)) continue;
        uint32_t m = M32(e);
        if ((m & 0x10) && vel) { float a = vx * MF32(e + 0x28), b = vy * MF32(e + 0x2C); if (!(0.0f > a + b)) continue; }
        float dx = bx - ax, dy = by - ay, a = dx * dx, b = dy * dy, len = (float)sqrt((double)(a + b));
        if (corto >= len) continue;
        float inv = uno / len, ux = inv * dx, uy = inv * dy, s = ux * (px - ax), s2 = uy * (py - ay), qx, qy; s = s + s2;
        if (s >= 0.0f && len >= s) { qx = ax + s * ux; qy = ay + s * uy; } else if (0.0f > s) { qx = ax; qy = ay; } else { qx = bx; qy = by; }
        float ex = qx - px, ey = qy - py; ex = ex * ex; ey = ey * ey;
        if (!(r2 > ex + ey)) continue;
        if (m & 0x80000) vel = 0;
        if (d != e) for (int z = 0; z < 0x38; z += 8) M64(d + z) = M64(e + z);
        d += 0x38; q++;
    }
    return q;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
#include <string.h>
static unsigned m469060_n, m469060_mal, m469060_cero, m469060_sin; static unsigned long long m469060_e, m469060_q;
static void m469060_lee(uint64_t l, uint32_t de, uint32_t n, uint64_t *s) { uint64_t p = MP(l + 8) + 0x10 + (uint64_t)de * 0x38; for (uint32_t k = 0; k < n * 7; k++) s[k] = M64(p + 8 * k); }
#endif
uint64_t fa_469060(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa1, double xa2, double xa3) {
    uint32_t n = M32(rdx + 0x10);
    if ((int32_t)n > 0 && n > M32(MP(rdx + 8) + 8)) return fa_469060_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2, xa3);
#ifdef X64_COMPRUEBA_MANUAL
    static __thread uint64_t ar[7 * 512], a3[7 * 512], a4[7 * 512], b3[7 * 512], b4[7 * 512]; uint64_t o = MP(rcx + 0x28); uint32_t f0[16], f1[16];
    uint32_t c3 = M32(r8 + 0x10), c4 = M32(r9 + 0x10); m469060_n++;
    if ((int32_t)n <= 0 || n > 512 || c3 + n > M32(MP(r8 + 8) + 8) || n > M32(MP(r9 + 8) + 8) || c3 > 0x7FFFFF) { m469060_sin++; return fa_469060_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2, xa3); }
    m469060_lee(rdx, 0, n, ar); for (int k = 0; k < 16; k++) f0[k] = M32(o + 0x20 + 4 * k);
    uint32_t q = m469060_filtra(rcx, rdx, n); m469060_e += n; m469060_q += q; m469060_cero += !q;
    M32(rdx + 0x10) = q; uint64_t ra = fa_469060_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2, xa3);
    uint32_t n3 = M32(r8 + 0x10) - c3, n4 = M32(r9 + 0x10); m469060_lee(r8, c3, n3, a3); m469060_lee(r9, 0, n4, a4); for (int k = 0; k < 16; k++) { f1[k] = M32(o + 0x20 + 4 * k); M32(o + 0x20 + 4 * k) = f0[k]; }
    uint64_t p = MP(rdx + 8) + 0x10; for (uint32_t k = 0; k < n * 7; k++) M64(p + 8 * k) = ar[k];
    M32(rdx + 0x10) = n; M32(r8 + 0x10) = c3;
    uint64_t rr = fa_469060_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2, xa3); uint32_t t3 = M32(r8 + 0x10) - c3, t4 = M32(r9 + 0x10);
    int mal = (uint8_t)ra != (uint8_t)rr || n3 != t3 || n4 != t4; if (!mal) { m469060_lee(r8, c3, t3, b3); m469060_lee(r9, 0, t4, b4); mal = memcmp(a3, b3, 56 * t3) || memcmp(a4, b4, 56 * t4); }
    for (int k = 0; k < 16; k++) mal |= f1[k] != M32(o + 0x20 + 4 * k);
    if (mal && m469060_mal++ < 20) fprintf(stderr, "[manual] 469060 distinta (%u de %u): aristas %u->%u, contactos %u/%u, %u/%u\n", m469060_mal, m469060_n, n, q, n3, t3, n4, t4);
    if (!(m469060_n % 500000)) fprintf(stderr, "[manual] 469060: %u llamadas, %u distintas, %u sin comparar; por llamada %.1f aristas, %.2f quedan; %.1f %% sin ninguna\n", m469060_n, m469060_mal, m469060_sin, (double)m469060_e / m469060_n, (double)m469060_q / m469060_n, 100.0 * m469060_cero / m469060_n);
    return rr;
#else
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 4 */
    if (&x64_sin_manual && (x64_sin_manual & 4)) return fa_469060_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2, xa3);
    uint32_t q = (int32_t)n > 0 ? m469060_filtra(rcx, rdx, n) : 0;
    if (!q && M32(r9 + 0x10) == 0) { M32(r9 + 0x14) = M32(r9 + 0x14) + 1; X64_ENTRY(0x469060u, rsp, rcx); g_x[0].u64[0] = 0; return 0; }
    M32(rdx + 0x10) = q;
    return fa_469060_trad(rsp, H, rcx, rdx, r8, r9, xa1, xa2, xa3);
#endif
}
