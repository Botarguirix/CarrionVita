/* 44B730 (rayo contra el mundo: segmentos fijos y, segun la mascara, cuerpos), reescrita a mano con ayuda de Ghidra y en el
   orden exacto de las operaciones float del C traducido. En nativo solo el bucle de los segmentos fijos, con sus dos funciones
   hoja (6645F0: el rayo toca la caja del segmento; 664B90: corte de dos segmentos). Va entera la traducida si toca el bucle de
   los cuerpos (llamada virtual) o si la lista de impactos podria tener que crecer (reserva: GC). Asi no hay llamadas: no hay GC.
   El impacto se guarda con la referencia a nulo: guardar nulo no marca tarjetas, asi que no hace falta la barrera (350C0).
   Con -DX64_COMPRUEBA_MANUAL se ejecutan las dos (deshaciendo lo que escribe la nativa) y se comparan bit a bit. */
uint64_t fa_44B730_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
/* 6645F0: s = inicio del rayo, e = fin, k = factores de pendiente; caja (A,B)-(C,D) */
static inline int m44B_caja(float sx, float sy, float ex, float ey, float k0, float k1, float A, float B, float C, float D) {
    float t;
    if (sy >= B && D >= sy && sx >= A && C >= sx) return 1;
    if (ey >= B && D >= ey && ex >= A && C >= ex) return 1;
    if (A > sx && ex > A) { t = (ey - sy) * (A - sx); t = t * k0; t = t + sy; if (t >= B && D >= t) return 1; }
    if (B > sy && ey > B) { t = (ex - sx) * (B - sy); t = t * k1; t = t + sx; if (t >= A && C >= t) return 1; }
    if (sx > C && C > ex) { t = (ey - sy) * (C - sx); t = t * k0; t = t + sy; if (t >= B && D >= t) return 1; }
    if (sy > D && D > ey) { t = (ex - sx) * (D - sy); t = t * k1; t = t + sx; if (t >= A && C >= t) return 1; }
    return 0;
}
/* 664B90: rayo r (sx,sy,ex,ey) contra el segmento g (ax,ay,bx,by); punto de corte en *hx,*hy */
static inline int m44B_corte(const float *r, const float *g, float *hx, float *hy) {
    float d1x = r[2] - r[0], d1y = r[3] - r[1], d2x = g[2] - g[0], d2y = g[3] - g[1];
    float den = d2x * d1y - d2y * d1x;
    float ab = FB32(BITS32(den) & BITS32(MF32(g_img + 0x1502558u)));
    if (MF32(g_img + 0x150255Cu) >= ab) return 0;
    float qx = g[0] - r[0], qy = g[1] - r[1];
    float u = qy * d1x - qx * d1y, v = qy * d2x - qx * d2y;
    float lo = den * MF32(g_img + 0x1502560u), hi = den - lo;
    if (!(u >= lo) || !(hi >= u) || !(v >= lo) || !(hi >= v)) return 0;
    float tx = v * d1x, ty = v * d1y, k = MF32(g_img + 0x1502564u) / den;
    *hx = r[0] + k * tx; *hy = r[1] + k * ty;
    return 1;
}
/* bucle de los segmentos fijos; devuelve cuantos impactos anadio a la lista l */
static inline unsigned m44B730_calc(uint64_t l, uint64_t mask, const float *ray, const float *dir, uint64_t p7, uint64_t k, uint64_t mundo) {
    uint64_t seg = MP(mundo + 0x8); int n = (int32_t)M32(seg + 0x10); uint64_t arr = MP(seg + 0x8); unsigned hechos = 0;
    float k0 = FB32((uint32_t)k), k1 = FB32((uint32_t)(k >> 32));
    for (int i = 0; i < n; i++) {
        uint64_t E = arr + 0x10 + (uint64_t)i * 0x38;
        if (!(M64(E) & mask)) continue;
        float nx = MF32(E + 0x28), ny = MF32(E + 0x2C), dot = dir[0] * nx; dot = dot + dir[1] * ny;
        if (!(0.0f > dot)) continue;
        if (!m44B_caja(ray[0], ray[1], ray[2], ray[3], k0, k1, MF32(E + 0x8), MF32(E + 0xC), MF32(E + 0x10), MF32(E + 0x14))) continue;
        float g[4] = { MF32(E + 0x18), MF32(E + 0x1C), MF32(E + 0x20), MF32(E + 0x24) }, hx, hy;
        if (!m44B_corte(ray, g, &hx, &hy)) continue;
        M8(p7) = 1;
        float dx = hx - ray[0], dy = hy - ray[1], d2 = dx * dx; d2 = d2 + dy * dy;
        M32(l + 0x14) = M32(l + 0x14) + 1;
        uint32_t c = M32(l + 0x10); uint64_t a = MP(l + 0x8); M32(l + 0x10) = c + 1;
        uint64_t o = a + 0x10 + (uint64_t)(int32_t)c * 0x20;
        MF32(o) = hx; MF32(o + 4) = hy; M64(o + 8) = M64(E + 0x28); MF32(o + 0x10) = d2; M32(o + 0x14) = 0; M64(o + 0x18) = 0;
        hechos++;
    }
    return hechos;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m44B730_n, m44B730_mal, m44B730_nat, m44B730_imp;
#endif
uint64_t fa_44B730(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 128 */
    if (&x64_sin_manual && (x64_sin_manual & 128)) return fa_44B730_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    uint64_t l = rdx, mask = r8, ray = MP(rsp + 0x28), dir = MP(rsp + 0x30), p7 = MP(rsp + 0x38), k = M64(rsp + 0x40), mundo = MP(rsp + 0x48);
    /* vía traducida: bucle de cuerpos, o la lista de impactos podria crecer, o listas raras */
    uint64_t seg = MP(mundo + 0x8), arr = seg ? MP(seg + 0x8) : 0, la = l ? MP(l + 0x8) : 0;
    if ((mask & 0xFFFFFFFFFFF7EFEEull) || !arr || !la || (int32_t)M32(seg + 0x10) < 0 || M32(seg + 0x10) > M32(arr + 0x8)
        || M32(la + 0x8) < M32(l + 0x10) || M32(la + 0x8) - M32(l + 0x10) < M32(seg + 0x10))
        return fa_44B730_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    float rv[4] = { MF32(ray), MF32(ray + 4), MF32(ray + 8), MF32(ray + 12) }, dv[2] = { MF32(dir), MF32(dir + 4) };
#ifdef X64_COMPRUEBA_MANUAL
    uint32_t c0 = M32(l + 0x10), v0 = M32(l + 0x14); uint8_t h0 = M8(p7); int mal = 0;
    unsigned nh = m44B730_calc(l, mask, rv, dv, p7, k, mundo);
    uint32_t c1 = M32(l + 0x10), v1 = M32(l + 0x14); uint8_t h1 = M8(p7); uint64_t sal[64][4]; unsigned ns = nh < 64 ? nh : 64;
    for (unsigned i = 0; i < ns; i++) for (int j = 0; j < 4; j++) sal[i][j] = M64(la + 0x10 + (uint64_t)(c0 + i) * 0x20 + j * 8);
    M32(l + 0x10) = c0; M32(l + 0x14) = v0; M8(p7) = h0;
    uint64_t rr = fa_44B730_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3); m44B730_n++; m44B730_nat++; m44B730_imp += nh;
    mal |= (M32(l + 0x10) != c1) | (M32(l + 0x14) != v1) << 1 | (M8(p7) != h1) << 2 | ((rr & 0xFF) != h1) << 3;
    for (unsigned i = 0; i < ns && !(mal & 16); i++) for (int j = 0; j < 4; j++) if (M64(la + 0x10 + (uint64_t)(c0 + i) * 0x20 + j * 8) != sal[i][j]) mal |= 16;
    if (mal && m44B730_mal++ < 20) fprintf(stderr, "[manual] 44B730 distinta (%u de %u): %X, impactos %u\n", m44B730_mal, m44B730_n, mal, nh);
    if (!(m44B730_n % 100000)) fprintf(stderr, "[manual] 44B730: %u llamadas nativas, %u impactos, %u distintas\n", m44B730_nat, m44B730_imp, m44B730_mal);
    return rr;
#else
    X64_ENTRY(0x44B730u, rsp, rcx);
    m44B730_calc(l, mask, rv, dv, p7, k, mundo);
    return M8(p7);
#endif
}
