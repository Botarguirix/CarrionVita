/* 452F60 (FuzzyAngleJoint: lleva el segundo cuerpo hacia un angulo respecto al primero), reescrita a mano con ayuda de Ghidra
   y en el orden exacto de las operaciones float del x86 (el C de Ghidra junta productos), sin los ~60 pasos por la pila del
   invitado. No se hacen dos cosas que el original calcula y no usa: el recorte 433130 y Vector2.Zero (468660); si la clase
   de esta ultima no esta construida, va entera la traducida. Sin llamadas: no hay GC.
   Con -DX64_COMPRUEBA_MANUAL se ejecutan las dos (deshaciendo lo que escribe la nativa) y se comparan bit a bit. */
uint64_t fa_452F60_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0);
static inline void m452_normal(float x, float y, float *nx, float *ny) {   /* 34F1E0 */
    float a = x * x, b = y * y, inv = MF32(g_img + 0x1501DF0u) / sqrtf(a + b);
    if (BITS32(inv) == 0x7F800000u) { *nx = MF32(g_img + 0x1501DF4u); *ny = 0.0f; } else { *nx = inv * x; *ny = inv * y; }
}
static inline void m452F60_calc(uint64_t t) {
    uint64_t A = MP(t + 0x20), B = MP(t + 0x28), C = MP(t + 0x18);
    float ma = MF32(A + 0x8), mb = MF32(B + 0x8), sm = ma + mb, wa = ma / sm, wb = mb / sm, ex, ey, cx, cy;
    float ax = MF32(A + 0x30), ay = MF32(A + 0x34), bx = MF32(B + 0x30), by = MF32(B + 0x34);
    m452_normal(bx - ax, by - ay, &ex, &ey); MF32(t + 0x50) = ex; MF32(t + 0x54) = ey;
    float l = MF32(t + 0x34), rx = MF32(t + 0x58), ry = MF32(t + 0x5C);
    if (C) {
        m452_normal(ax - MF32(C + 0x30), ay - MF32(C + 0x34), &cx, &cy); MF32(t + 0x48) = cx; MF32(t + 0x4C) = cy;
        float vx = cx * rx - cy * ry, vy = cx * ry + cy * rx; rx = vx; ry = vy;
    } else { cx = MF32(t + 0x48); cy = MF32(t + 0x4C); }
    float px = ax + l * rx, py = ay + l * ry;
    float dot = ex * cx + ey * cy, lim = MF32(g_img + 0x150E820u);
    if (M8(t + 0x40)) { if (dot > 0.0f) return; lim = MF32(g_img + 0x150E824u); }
    float qx = px - bx, qy = py - by, fx = qx, fy = qy, len = (float)sqrt((double)(qx * qx + qy * qy));   /* E6970: limita la longitud */
    if (len > lim) { float k = lim / len; fx = k * qx; fy = k * qy; }
    float s = MF32(t + 0x14), g = MF32(t + 0x30); fx = s * fx; fy = s * fy; fx = s * fx; fy = s * fy; fx = g * fx; fy = g * fy;
    float nx, ny; m452_normal(qx, qy, &nx, &ny);
    float ux = wb * MF32(B + 0x40) + wa * MF32(A + 0x40), uy = wb * MF32(B + 0x44) + wa * MF32(A + 0x44);
    { float x = MF32(B + 0x40), y = MF32(B + 0x44); MF32(B + 0x40) = x + (ux - x) * MF32(g_img + 0x150E834u); MF32(B + 0x44) = y + (uy - y) * MF32(g_img + 0x150E838u); }
    { float x = MF32(A + 0x40), y = MF32(A + 0x44); MF32(A + 0x40) = x + (ux - x) * MF32(g_img + 0x150E83Cu); MF32(A + 0x44) = y + (uy - y) * MF32(g_img + 0x150E840u); }
    float pb = (MF32(B + 0x40) - ux) * nx + (MF32(B + 0x44) - uy) * ny, pa = (MF32(A + 0x40) - ux) * nx + (MF32(A + 0x44) - uy) * ny;
    { float x = MF32(B + 0x40), y = MF32(B + 0x44); MF32(B + 0x40) = x - (pb * nx - wa * fx); MF32(B + 0x44) = y - (pb * ny - wa * fy); }
    { float x = MF32(A + 0x40), y = MF32(A + 0x44); MF32(A + 0x40) = x - (pa * nx + wb * fx); MF32(A + 0x44) = y - (pa * ny + wb * fy); }
    if (MF32(t + 0x38) > dot) M8(t + 0x40) = 1;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m452F60_n, m452F60_mal, m452F60_c;
#endif
uint64_t fa_452F60(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0) {
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 64 */
    if (&x64_sin_manual && (x64_sin_manual & 64)) return fa_452F60_trad(rsp, H, rcx, rdx, r8, r9, xa0);
    uint64_t t = rcx;
    if (!MP(t + 0x20) || !MP(t + 0x28)) return 0;
    if (M32(g_img + 0x1BABDE0u) != 1u) return fa_452F60_trad(rsp, H, rcx, rdx, r8, r9, xa0);
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t D[9] = { MP(t + 0x20) + 0x40, MP(t + 0x20) + 0x44, MP(t + 0x28) + 0x40, MP(t + 0x28) + 0x44, t + 0x40, t + 0x48, t + 0x4C, t + 0x50, t + 0x54 }; uint32_t a0[9], a1[9]; int mal = 0;
    for (int i = 0; i < 9; i++) a0[i] = M32(D[i]);
    m452F60_calc(t);
    for (int i = 0; i < 9; i++) { a1[i] = M32(D[i]); M32(D[i]) = a0[i]; }
    uint64_t rr = fa_452F60_trad(rsp, H, rcx, rdx, r8, r9, xa0); m452F60_n++; m452F60_c += MP(t + 0x18) != 0;
    for (int i = 0; i < 9; i++) mal |= (M32(D[i]) != a1[i]) << i;
    if (mal && m452F60_mal++ < 20) fprintf(stderr, "[manual] 452F60 distinta (%u de %u): campos %X\n", m452F60_mal, m452F60_n, mal);
    if (!(m452F60_n % 100000)) fprintf(stderr, "[manual] 452F60: %u llamadas (%u con tercer cuerpo), %u distintas\n", m452F60_n, m452F60_c, m452F60_mal);
    return rr;
#else
    X64_ENTRY(0x452F60u, rsp, rcx);
    m452F60_calc(t);
    return 0;
#endif
}
