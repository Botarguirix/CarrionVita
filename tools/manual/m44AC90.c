
/* 44AC90 (PhysicsSystem: rayo por la rejilla de casillas de 32), reescrita a mano con ayuda de Ghidra y en el orden exacto de las
   operaciones float del C traducido. Recorre las casillas en nativo; en cada una, los segmentos fijos (como 44B730) y los cuerpos.
   Los cuerpos ya vistos se marcan en +0x5C y el juego los apunta en la lista +0x48, que vacia al acabar: aqui van a un array local,
   asi que no se guarda ninguna referencia ni hace falta la barrera del GC. Sin llamadas: no hay GC a mitad.
   Si el rayo toca la caja de un cuerpo (hay que llamar a su metodo virtual), una lista tendria que crecer o hay algo raro, se deshace
   todo y va entera la traducida. Interruptor: bit 512 de CARRION_SIN_MANUAL. */
uint64_t fa_44AC90_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
#include "rayo_hojas.h"
enum { M44A_MARCAS = 192 };
struct m44A { uint64_t l, la, mask, marca[M44A_MARCAS]; uint32_t cap; int nm, maxm, toca; float ray[4], dir[2], k0, k1; };
/* una casilla; 0 = hay que ir por la traducida */
static int m44A_casilla(struct m44A *S, uint64_t cel) {
    uint64_t seg = MP(cel + 0x8), arr = seg ? MP(seg + 0x8) : 0, l = S->l, mask = S->mask; if (!arr) return 0;
    uint32_t n = M32(seg + 0x10); if (n > M32(arr + 0x8)) return 0;
    const float *ray = S->ray;
    for (uint32_t i = 0; i < n; i++) {
        uint64_t E = arr + 0x10 + (uint64_t)i * 0x38;
        if (!(M64(E) & mask)) continue;
        float nx = MF32(E + 0x28), ny = MF32(E + 0x2C), dot = S->dir[0] * nx; dot = dot + S->dir[1] * ny;
        if (!(0.0f > dot)) continue;
        if (!m44B_caja(ray[0], ray[1], ray[2], ray[3], S->k0, S->k1, MF32(E + 0x8), MF32(E + 0xC), MF32(E + 0x10), MF32(E + 0x14))) continue;
        float g[4] = { MF32(E + 0x18), MF32(E + 0x1C), MF32(E + 0x20), MF32(E + 0x24) }, hx, hy;
        if (!m44B_corte(ray, g, &hx, &hy)) continue;
        uint32_t c = M32(l + 0x10); if (c >= S->cap) return 0;
        S->toca = 1;
        float dx = hx - ray[0], dy = hy - ray[1], d2 = dx * dx; d2 = d2 + dy * dy;
        M32(l + 0x14) = M32(l + 0x14) + 1; M32(l + 0x10) = c + 1;
        uint64_t o = S->la + 0x10 + (uint64_t)c * 0x20;
        MF32(o) = hx; MF32(o + 4) = hy; M64(o + 8) = M64(E + 0x28); MF32(o + 0x10) = d2; M32(o + 0x14) = 0; M64(o + 0x18) = 0;
    }
    if (mask & 0xFFFFFFFFFFF7EFEEull) {
        uint64_t cl = MP(cel + 0x10), ca = cl ? MP(cl + 0x8) : 0; if (!ca) return 0;
        uint32_t m = M32(cl + 0x10); if (m > M32(ca + 0x8)) return 0;
        for (uint32_t i = 0; i < m; i++) {
            uint64_t b = MP(ca + 0x10 + (uint64_t)i * 8); if (!b) return 0;
            if (!(M64(b + 0x30) & mask) || M8(b + 0x5C)) continue;
            if (S->nm >= S->maxm) return 0;
            if (m44B_caja(ray[0], ray[1], ray[2], ray[3], S->k0, S->k1, MF32(b + 0x68), MF32(b + 0x6C), MF32(b + 0x70), MF32(b + 0x74))) return 0;
            M8(b + 0x5C) = 1; S->marca[S->nm++] = b;
        }
    }
    return 1;
}
static inline void m44A_vacia(uint64_t l) {   /* List.Clear de una lista de impactos o de cuerpos: solo se borran los elementos usados */
    M32(l + 0x14) = M32(l + 0x14) + 1; M32(l + 0x10) = 0; }
/* 1 = hecha (*ret); 0 = nada tocado (salvo registros por encima del final de la lista de impactos), a la traducida */
static int m44A_calc(uint64_t fis, uint64_t pray, uint64_t mask, uint64_t l, uint32_t primero, uint32_t *ret) {
    if (M32(g_img + 0x1BAB320u) != 1u || M8(fis + 0xB) || !l) return 0;
    uint64_t rej = MP(MP(fis + 0x10) + 0xD0), lm = MP(fis + 0x48), celdas = rej ? MP(rej + 0xB0) : 0; if (!lm || !celdas) return 0;
    uint64_t lma = MP(lm + 0x8), la = MP(l + 0x8); uint32_t nc = M32(celdas + 0x8), c0 = M32(l + 0x10); if (!lma || !la || M32(lm + 0x10)) return 0;
    if (c0 > M32(la + 0x8)) return 0;
    float p0 = MF32(pray), p1 = MF32(pray + 4), p2 = MF32(pray + 8), p3 = MF32(pray + 12);
    unsigned sh = M32(g_img + 0x1BAB330u) & 31; int32_t ancho = (int32_t)M32(rej + 0x120), alto = (int32_t)M32(rej + 0x124);
    int32_t ix = (int32_t)CVTT32(p0) >> sh, iy = (int32_t)CVTT32(p1) >> sh, fx = (int32_t)CVTT32(p2) >> sh, fy = (int32_t)CVTT32(p3) >> sh;
    if (ix < 0 || ix >= ancho || iy < 0 || iy >= alto) { M32(fis + 0xE8) = M32(fis + 0xE8) + 1; *ret = 0; return 1; }
    uint32_t id = (uint32_t)iy * (uint32_t)ancho + (uint32_t)ix; if (id >= nc) return 0;
    uint64_t cel = MP(celdas + 0x10 + (uint64_t)id * 8);
    float dx = p2 - p0, dy = p3 - p1;
    if (!cel || (dx == 0.0f && dy == 0.0f) || dx != dx || dy != dy) { M32(fis + 0xE8) = M32(fis + 0xE8) + 1; *ret = 0; return 1; }
    struct m44A S; float x6 = MF32(g_img + 0x150EA18u) / dx, x7 = MF32(g_img + 0x150EA1Cu) / dy;
    float q = dx * dx; q = q + dy * dy; q = (float)sqrt((double)q); q = MF32(g_img + 0x1516528u) / q;
    S.dir[0] = dx * q; S.dir[1] = q * dy; if (S.dir[0] != S.dir[0] || S.dir[1] != S.dir[1]) return 0;
    S.l = l; S.la = la; S.cap = M32(la + 0x8); S.mask = mask; S.nm = 0; S.maxm = M32(lma + 0x8) < M44A_MARCAS ? (int)M32(lma + 0x8) : M44A_MARCAS; S.toca = 0;
    S.ray[0] = p0; S.ray[1] = p1; S.ray[2] = p2; S.ray[3] = p3; S.k0 = x6; S.k1 = x7;
    uint32_t v0 = M32(l + 0x14); int ok;
    for (uint32_t i = 0; i < c0; i++) if (M64(la + 0x10 + (uint64_t)i * 0x20 + 0x18)) { c0 |= 0x80000000u; break; }   /* habia referencias: las borra el vaciado */
    if (c0 & 0x80000000u) return 0;   /* con impactos de cuerpos de una pasada anterior sin limpiar: la traducida */
    /* a partir de aqui se escribe: si algo falla, se deshace */
    m44A_vacia(l);
    ok = m44A_casilla(&S, cel);
    if (ok && (ix != fx || iy != fy) && !(primero & (uint32_t)S.toca)) {
        int32_t gx = 0.0f > S.dir[0] ? -1 : S.dir[0] > 0.0f, gy = 0.0f > S.dir[1] ? -1 : S.dir[1] > 0.0f;
        float x8 = (float)(int32_t)M32(cel + (gx > 0 ? 0x40 : 0x38)), x9 = (float)(int32_t)M32(cel + (gy > 0 ? 0x44 : 0x3C));
        float x1 = x6 * dy; x1 = FB32(BITS32(x1) & BITS32(MF32(g_img + 0x150EA20u)));
        float x10 = p2, x11 = (float)(gx * 32), x12 = (float)(gy * 32), x13 = x11 / x1, x14 = (float)gx, y14 = (float)gy;
        float a = p1 - x9, b = p3 - x9; a = a * b;
        if (MF32(g_img + 0x150EA24u) >= a) { x10 = p2 - p0; b = x9 - p1; x10 = x10 * b; x10 = x10 * x7; x10 = x10 + p0; }
        for (;;) {
            float t = x8 - x10; t = t * x14; uint32_t sig; int32_t lim;
            if (t >= 0.0f) { x10 = x10 + x13; x9 = x9 + x12; lim = gy + (int32_t)M32(cel + 0x34); if (lim < 0 || lim >= alto) break; sig = (uint32_t)(gy * ancho) + M32(cel + 0x2C); }
            else { x8 = x8 + x11; lim = gx + (int32_t)M32(cel + 0x30); if (lim < 0 || lim >= ancho) break; sig = (uint32_t)gx + M32(cel + 0x2C); }
            if (sig >= nc) { ok = 0; break; }
            cel = MP(celdas + 0x10 + (uint64_t)sig * 8); if (!cel) break;
            if (!(ok = m44A_casilla(&S, cel))) break;
            t = x8 - p2; t = t * x14;
            if (t >= 0.0f) { t = x9 - p3; t = t * y14; if (t >= 0.0f) break; }
            if (primero & (uint32_t)S.toca) break;
        }
    }
    for (int i = 0; i < S.nm; i++) M8(S.marca[i] + 0x5C) = 0;
    uint32_t c1 = M32(l + 0x10);
    if (!ok) {   /* deshacer: la lista de impactos como estaba (sus elementos se iban a borrar igual) */
        for (uint32_t i = 0; i < c1; i++) { uint64_t o = la + 0x10 + (uint64_t)i * 0x20; M64(o) = 0; M64(o + 8) = 0; M64(o + 0x10) = 0; M64(o + 0x18) = 0; }
        M32(l + 0x10) = c0; M32(l + 0x14) = v0; return 0;
    }
    for (uint32_t i = c1; i < c0; i++) { uint64_t o = la + 0x10 + (uint64_t)i * 0x20; M64(o) = 0; M64(o + 8) = 0; M64(o + 0x10) = 0; M64(o + 0x18) = 0; }
    M32(lm + 0x14) = M32(lm + 0x14) + 2 + (uint32_t)S.nm;   /* dos vaciados y un alta por cuerpo marcado */
    M32(fis + 0xE8) = M32(fis + 0xE8) + 1;
    *ret = c1 > 0; return 1;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m44A_n, m44A_nat, m44A_imp, m44A_mal;
#endif
uint64_t fa_44AC90(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    extern int x64_sin_manual __attribute__((weak));
    uint32_t ret = 0;
    if (&x64_sin_manual && (x64_sin_manual & 512)) return fa_44AC90_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    uint64_t l = MP(rsp + 0x28); uint32_t pri = M8(rsp + 0x30);
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t fis = rcx, lm = MP(fis + 0x48), la = l ? MP(l + 0x8) : 0; uint32_t c0 = M32(l + 0x10), v0 = M32(l + 0x14), e0 = M32(fis + 0xE8), w0 = M32(lm + 0x14);
    int hecha = m44A_calc(rcx, rdx, r8, l, pri, &ret); m44A_n++;
    uint32_t c1 = M32(l + 0x10), v1 = M32(l + 0x14), e1 = M32(fis + 0xE8), w1 = M32(lm + 0x14); uint64_t sal[64][4]; unsigned ns = c1 < 64 ? c1 : 64; int mal = 0;
    if (hecha) for (unsigned i = 0; i < ns; i++) for (int j = 0; j < 4; j++) sal[i][j] = M64(la + 0x10 + (uint64_t)i * 0x20 + j * 8);
    if (hecha) { M32(l + 0x10) = c0; M32(l + 0x14) = v0; M32(fis + 0xE8) = e0; M32(lm + 0x14) = w0; }
    uint64_t rr = fa_44AC90_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    if (hecha) { m44A_nat++; m44A_imp += c1;
        mal |= (M32(l + 0x10) != c1) | (M32(l + 0x14) != v1) << 1 | (M32(fis + 0xE8) != e1) << 2 | ((rr & 0xFF) != ret) << 3 | (M32(lm + 0x14) != w1) << 4;
        if (MP(l + 0x8) == la) for (unsigned i = 0; i < ns && !(mal & 32); i++) for (int j = 0; j < 4; j++) if (M64(la + 0x10 + (uint64_t)i * 0x20 + j * 8) != sal[i][j]) mal |= 32;
        if (mal && m44A_mal++ < 20) fprintf(stderr, "[manual] 44AC90 distinta (%u de %u): %X, impactos %u/%u mascara %llX\n", m44A_mal, m44A_n, mal, c1, M32(l + 0x10), (unsigned long long)r8); }
    if (!(m44A_n % 20000)) fprintf(stderr, "[manual] 44AC90: %u llamadas, %u nativas, %u impactos, %u distintas\n", m44A_n, m44A_nat, m44A_imp, m44A_mal);
    return rr;
#else
    if (m44A_calc(rcx, rdx, r8, l, pri, &ret)) { X64_ENTRY(0x44AC90u, rsp, rcx); return ret; }
    return fa_44AC90_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
#endif
}
