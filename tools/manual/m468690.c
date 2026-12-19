/* 468690 (SinglePointBody: caja y casillas de la rejilla), reescrita a mano con ayuda de Ghidra. Se anade al .c que
   tiene la traducida (renombrada fa_468690_trad, ver tools/manual.py). Lo raro va por el codigo traducido, para que el GC
   y las excepciones vean lo mismo que en el original:
   - bandera +0x14 del objeto de posicion puesta (el original lanza): fa_468690_trad entera;
   - el cuerpo cambia de casillas o la clase de la rejilla no esta construida: fa_45D620 (la que el original llama al final).
   Con -DX64_COMPRUEBA_MANUAL (arnes de PC) se ejecuta la traducida y se compara bit a bit con lo calculado aqui. */
static inline float m_max(float x, float y) { float r; if (x > y || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? y : x; return r; }
static inline float m_min(float x, float y) { float r; if (y > x || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? x : y; return r; }
uint64_t fa_468690_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx);
uint64_t fa_45D620(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0);
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m468690_n, m468690_mal;
#endif
uint64_t fa_468690(GSP rsp, struct x64_hilo *H, uint64_t rcx) {
    uint64_t t = rcx, o = MP(t + 0x28);
    if (M8(o + 0x14)) return fa_468690_trad(rsp, H, rcx);
    float s = MF32(t + 0x90), r = m_max(s, s * MF32(t + 0xA0));
    float ax = MF32(o + 0x30), ay = MF32(o + 0x34), bx = MF32(o + 0x48), by = MF32(o + 0x4C);
    float c0 = m_min(ax, bx) - r, c2 = r + m_max(ax, bx), c1 = m_min(ay, by) - r, c3 = m_max(ay, by) + r;
    int celdas = M8(t + 0x61) != 0, ok = 1; int32_t x0 = 0, x1 = 0, y0 = 0, y1 = 0;
    if (celdas) {
        if (M32(g_img + 0x1BAB320u) != 1u) ok = 0;
        else {
            uint64_t g = MP(MP(t + 0x8) + 0xA8); int32_t w = (int32_t)M32(g + 0x120) - 1, h = (int32_t)M32(g + 0x124) - 1;
            unsigned sh = M32(g_img + 0x1BAB328u + 8) & 31;
            x0 = (int32_t)CVTT32(c0) >> sh; if (x0 <= 0) x0 = 0;
            x1 = (int32_t)CVTT32(c2) >> sh; if (w <= x1) x1 = w;
            y0 = (int32_t)CVTT32(c1) >> sh; if (y0 <= 0) y0 = 0;
            y1 = (int32_t)CVTT32(c3) >> sh; if (h <= y1) y1 = h;
        }
    }
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t rr = fa_468690_trad(rsp, H, rcx); m468690_n++;
    int mal = BITS32(c0) != M32(t + 0x68) || BITS32(c1) != M32(t + 0x6C) || BITS32(c2) != M32(t + 0x70) || BITS32(c3) != M32(t + 0x74)
        || (celdas && ok && ((int32_t)M32(t + 0x78) != x0 || (int32_t)M32(t + 0x7C) != x1 || (int32_t)M32(t + 0x80) != y0 || (int32_t)M32(t + 0x84) != y1));
    if (mal && m468690_mal++ < 20) fprintf(stderr, "[manual] 468690 distinta (%u de %u)\n", m468690_mal, m468690_n);
    if (!(m468690_n % 1000000)) fprintf(stderr, "[manual] 468690: %u llamadas, %u distintas\n", m468690_n, m468690_mal);
    return rr;
#else
    X64_ENTRY(0x468690u, rsp, rcx);
    MF32(t + 0x68) = c0; MF32(t + 0x6C) = c1; MF32(t + 0x70) = c2; MF32(t + 0x74) = c3;
    g_x[0].f[0] = c3;
    if (!celdas) return 0;
    if (ok && (int32_t)M32(t + 0x78) == x0 && (int32_t)M32(t + 0x7C) == x1 && (int32_t)M32(t + 0x80) == y0 && (int32_t)M32(t + 0x84) == y1) return 0;
    return fa_45D620(rsp, H, rcx, 0, 0, 0, 0.0);
#endif
}
