/* 450530 (DistanceJoint: corrige posicion y velocidad de los dos cuerpos), reescrita a mano con ayuda de Ghidra y en el
   orden exacto de las operaciones float del original (cada suma y producto como en el x86, sin fusionar). Sin llamadas:
   Vector2.Length (46D9A0) va en linea como en el original (sqrt en double). Con -DX64_COMPRUEBA_MANUAL se ejecutan las
   dos (deshaciendo lo que escribe la nativa) y se comparan bit a bit. */
uint64_t fa_450530_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx);
static inline void m450530_calc(uint64_t t) {
    uint64_t A = MP(t + 0x18), B = MP(t + 0x20);
    float dx = MF32(B + 0x30) - MF32(A + 0x30), dy = MF32(B + 0x34) - MF32(A + 0x34);
    MF32(t + 0x30) = (float)sqrt((double)(dx * dx + dy * dy));
    float inv = MF32(g_img + 0x150E7D8u) / MF32(t + 0x30);
    if ((BITS32(inv) & 0x7F800000u) == 0x7F800000u) { M32(t + 0x38) = 0; M32(t + 0x3C) = M32(g_img + 0x150E7DCu); return; }
    MF32(t + 0x38) = inv * dx; MF32(t + 0x3C) = inv * dy;
    float e = MF32(t + 0x30) - MF32(t + 0x28), n1 = MF32(t + 0x38), n2 = MF32(t + 0x3C), k = MF32(t + 0x14);
    float ma = MF32(A + 0x8), mb = MF32(B + 0x8), s = MF32(g_img + 0x150E7E0u) / (ma + mb), wa = ma * s, wb = mb * s;
    float vx = e * n1, vy = e * n2, fx = k * vx, fy = k * vy;
    { float px = MF32(A + 0x30), py = MF32(A + 0x34); MF32(A + 0x30) = px + wb * fx; MF32(A + 0x34) = py + wb * fy; }
    { float px = MF32(B + 0x30), py = MF32(B + 0x34); MF32(B + 0x30) = px - wa * fx; MF32(B + 0x34) = py - wa * fy; }
    float tt = (MF32(A + 0x8) * MF32(B + 0x8)) * s; fx = tt * fx; fy = tt * fy;
    float ia = MF32(g_img + 0x150E7E4u) / MF32(A + 0x8), dax = ia * fx, day = ia * fy;
    float gx = FB32(BITS32(fx) ^ M32(g_img + 0x150E7E8u)), gy = FB32(BITS32(fy) ^ M32(g_img + 0x150E7E8u));
    float ib = MF32(g_img + 0x150E7ECu) / MF32(B + 0x8), dbx = ib * gx, dby = ib * gy;
    float ax = MF32(A + 0x40), ay = MF32(A + 0x44), pa = ax * n1 + ay * n2;
    float pb = MF32(B + 0x40) * n1 + MF32(B + 0x44) * n2;
    float c = wa * pa + wb * pb;
    { float q = c - pa, rx = q * n1 + dax, ry = q * n2 + day; float x5 = MF32(A + 0x40); MF32(A + 0x40) = x5 + rx; MF32(A + 0x44) = ay + ry; }
    { float bx = MF32(B + 0x40), by = MF32(B + 0x44), q = c - pb, rx = q * n1 + dbx, ry = q * n2 + dby; MF32(B + 0x40) = bx + rx; MF32(B + 0x44) = by + ry; }
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m450530_n, m450530_mal;
#endif
uint64_t fa_450530(GSP rsp, struct x64_hilo *H, uint64_t rcx) {
    uint64_t t = rcx;
    if (!MP(t + 0x18) || !MP(t + 0x20)) return 0;
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t A = MP(t + 0x18), B = MP(t + 0x20);
    static const int of[] = { 0x30, 0x34, 0x40, 0x44 };
    uint32_t a0[4], b0[4], t0[3], a1[4], b1[4], t1[3];
    for (int i = 0; i < 4; i++) { a0[i] = M32(A + of[i]); b0[i] = M32(B + of[i]); }
    t0[0] = M32(t + 0x30); t0[1] = M32(t + 0x38); t0[2] = M32(t + 0x3C);
    m450530_calc(t);
    for (int i = 0; i < 4; i++) { a1[i] = M32(A + of[i]); b1[i] = M32(B + of[i]); }
    t1[0] = M32(t + 0x30); t1[1] = M32(t + 0x38); t1[2] = M32(t + 0x3C);
    for (int i = 0; i < 4; i++) { M32(A + of[i]) = a0[i]; M32(B + of[i]) = b0[i]; }
    M32(t + 0x30) = t0[0]; M32(t + 0x38) = t0[1]; M32(t + 0x3C) = t0[2];
    uint64_t rr = fa_450530_trad(rsp, H, rcx); m450530_n++;
    int mal = M32(t + 0x30) != t1[0] || M32(t + 0x38) != t1[1] || M32(t + 0x3C) != t1[2];
    for (int i = 0; i < 4; i++) mal |= M32(A + of[i]) != a1[i] || M32(B + of[i]) != b1[i];
    if (mal && m450530_mal++ < 20) fprintf(stderr, "[manual] 450530 distinta (%u de %u)\n", m450530_mal, m450530_n);
    if (!(m450530_n % 1000000)) fprintf(stderr, "[manual] 450530: %u llamadas, %u distintas\n", m450530_n, m450530_mal);
    return rr;
#else
    X64_ENTRY(0x450530u, rsp, rcx);
    m450530_calc(t);
    return 0;
#endif
}
