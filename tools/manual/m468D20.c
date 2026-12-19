/* 468D20 (SinglePointBody: integra fuerza, gravedad, amortiguacion y posicion), reescrita a mano con ayuda de Ghidra y en
   el orden exacto del x86. El original llama a 0xE6970 (limitar la longitud de la velocidad) y no usa el resultado; esa
   funcion no escribe nada fuera de su pila, asi que aqui no se llama. Si la clase de la gravedad (base de estaticos
   0x19CC) no esta construida, va entera la traducida. Con -DX64_COMPRUEBA_MANUAL se comparan las dos bit a bit. */
uint64_t fa_468D20_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9);
static inline void m468D20_calc(uint64_t o) {
    float im = MF32(g_img + 0x150E610u) / MF32(o + 0x8), ax = im * MF32(o + 0x38), ay = im * MF32(o + 0x3C);
    uint64_t G = g_img + 0x1BAB950u; float m = MF32(o + 0x10), gx = m * MF32(G), gy = m * MF32(G + 4);
    float sx = ax + gx, sy = ay + gy;
    float vx = MF32(o + 0x40) + sx, vy = MF32(o + 0x44) + sy; MF32(o + 0x40) = vx; MF32(o + 0x44) = vy;
    float d = MF32(o + 0xC); vx = d * MF32(o + 0x40); vy = d * MF32(o + 0x44); MF32(o + 0x40) = vx; MF32(o + 0x44) = vy;
    float px = vx + MF32(o + 0x30), py = vy + MF32(o + 0x34); MF32(o + 0x30) = px; MF32(o + 0x34) = py;
    M32(o + 0x38) = 0; M32(o + 0x3C) = 0;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m468D20_n, m468D20_mal;
#endif
uint64_t fa_468D20(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9) {
    if (M32(g_img + 0x1BAB948u) != 1u) return fa_468D20_trad(rsp, H, rcx, rdx, r8, r9);
    uint64_t o = MP(rcx + 0x28);
#ifdef X64_COMPRUEBA_MANUAL
    uint32_t a0[6], a1[6];
    for (int i = 0; i < 6; i++) a0[i] = M32(o + 0x30 + 4 * i);
    m468D20_calc(o);
    for (int i = 0; i < 6; i++) { a1[i] = M32(o + 0x30 + 4 * i); M32(o + 0x30 + 4 * i) = a0[i]; }
    uint64_t rr = fa_468D20_trad(rsp, H, rcx, rdx, r8, r9); m468D20_n++; int mal = 0;
    for (int i = 0; i < 6; i++) mal |= M32(o + 0x30 + 4 * i) != a1[i];
    if (mal && m468D20_mal++ < 20) fprintf(stderr, "[manual] 468D20 distinta (%u de %u)\n", m468D20_mal, m468D20_n);
    if (!(m468D20_n % 1000000)) fprintf(stderr, "[manual] 468D20: %u llamadas, %u distintas\n", m468D20_n, m468D20_mal);
    return rr;
#else
    X64_ENTRY(0x468D20u, rsp, rcx);
    m468D20_calc(o);
    return 0;
#endif
}
