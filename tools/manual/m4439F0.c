/* 4439F0 (paso de la fisica en el hilo principal: vacia tres listas, llama a las restricciones y mueve los cuerpos), reescrita
   a mano con ayuda de Ghidra. Mismo marco del invitado, direcciones de retorno y registros en g_cs que el traducido en cada
   llamada (el GC y las excepciones ven lo mismo) y se releen despues.
   Lo que cambia es el bucle de cuerpos: el original hace cuatro llamadas virtuales a cada cuerpo activo. Si es un
   SinglePointBody (468AF0, 468D20, 468690 y 468B50) se hacen aqui seguidas, con las mismas cuentas float y en el mismo
   orden que m468D20.c y m468690.c; solo se llama a 45D620 si cambia de casillas. Los demas tipos, o un cuerpo raro, van por
   sus virtuales. Los cuerpos siguientes se piden a la cache por adelantado.
   Con -DX64_COMPRUEBA_MANUAL cada cuerpo rapido se calcula, se deshace, se hace por sus virtuales y se compara bit a bit. */
uint64_t fa_4439F0_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t r9, double xa1, double xa2, double xa3);
uint64_t f_36590(X64_P);
uint64_t fa_32F070(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_CE4140(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_69D430(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_45D620(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0);
uint64_t fa_450530(GSP rsp, struct x64_hilo *H, uint64_t rcx);
uint64_t fa_454660(GSP rsp, struct x64_hilo *H, uint64_t rcx);
uint64_t fa_452F60(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0);
uint64_t fa_556760(GSP rsp, struct x64_hilo *H, double xa0);
uint64_t fa_9DFB70(GSP rsp, struct x64_hilo *H, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
#define M4439_PIDE(a) __builtin_prefetch((const void *)HP(a))
static inline float m4439_max(float x, float y) { float r; if (x > y || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? y : x; return r; }
static inline float m4439_min(float x, float y) { float r; if (y > x || x != x) r = x; else if (x != y) r = y; else r = ((int32_t)BITS32(x) < 0) ? x : y; return r; }
/* las cuatro de un SinglePointBody menos 45D620 y la marca final de 468B50. Devuelve 1 si hay que llamar a 45D620.
   Antes: clase de la gravedad construida y marca o+0x14 a 0. c: casillas calculadas (c[4] = 1 si valen) */
static inline int m4439_cuerpo(uint64_t t, uint64_t o, int32_t *c) {
    M8(t + 0x8C) = 0; M32(t + 0x88) = M32(g_img + 0x150E600u);                                       /* 468AF0 */
    float bx = MF32(o + 0x30), by = MF32(o + 0x34); MF32(o + 0x48) = bx; MF32(o + 0x4C) = by;
    float im = MF32(g_img + 0x150E610u) / MF32(o + 0x8), fx = im * MF32(o + 0x38), fy = im * MF32(o + 0x3C);   /* 468D20 */
    uint64_t G = g_img + 0x1BAB950u; float m = MF32(o + 0x10), gx = m * MF32(G), gy = m * MF32(G + 4);
    float sx = fx + gx, sy = fy + gy, vx = MF32(o + 0x40) + sx, vy = MF32(o + 0x44) + sy, d = MF32(o + 0xC);
    vx = d * vx; vy = d * vy; MF32(o + 0x40) = vx; MF32(o + 0x44) = vy;
    float ax = vx + bx, ay = vy + by; MF32(o + 0x30) = ax; MF32(o + 0x34) = ay; M32(o + 0x38) = 0; M32(o + 0x3C) = 0;
    float s = MF32(t + 0x90), r = m4439_max(s, s * MF32(t + 0xA0));                                  /* 468690 */
    float c0 = m4439_min(ax, bx) - r, c2 = r + m4439_max(ax, bx), c1 = m4439_min(ay, by) - r, c3 = m4439_max(ay, by) + r;
    MF32(t + 0x68) = c0; MF32(t + 0x6C) = c1; MF32(t + 0x70) = c2; MF32(t + 0x74) = c3;
    c[4] = 0;
    if (!M8(t + 0x61)) return 0;
    if (M32(g_img + 0x1BAB320u) != 1u) return 1;
    uint64_t g = MP(MP(t + 0x8) + 0xA8); int32_t w = (int32_t)M32(g + 0x120) - 1, h = (int32_t)M32(g + 0x124) - 1, x0, x1, y0, y1;
    unsigned sh = M32(g_img + 0x1BAB328u + 8) & 31;
    x0 = (int32_t)CVTT32(c0) >> sh; if (x0 <= 0) x0 = 0;
    x1 = (int32_t)CVTT32(c2) >> sh; if (w <= x1) x1 = w;
    y0 = (int32_t)CVTT32(c1) >> sh; if (y0 <= 0) y0 = 0;
    y1 = (int32_t)CVTT32(c3) >> sh; if (h <= y1) y1 = h;
    c[0] = x0; c[1] = x1; c[2] = y0; c[3] = y1; c[4] = 1;
    return (int32_t)M32(t + 0x78) != x0 || (int32_t)M32(t + 0x7C) != x1 || (int32_t)M32(t + 0x80) != y0 || (int32_t)M32(t + 0x84) != y1;
}
/* las cuatro virtuales, como el original */
#define M4439_GUARDA() (g_cs[0] = i, g_cs[1] = t, g_cs[2] = w, g_cs[3] = n, g_ain[1] = 0, g_ain[2] = 0)
#define M4439_RELEE()  (i = (uint32_t)g_cs[0], t = g_cs[1], w = g_cs[2], n = (uint32_t)g_cs[3])
#define M4439_VIRTUAL(hueco, ret) do { uint64_t v_ = MP(t), d_ = M64(v_ + (hueco)); M64(sp - 8) = g_img + (ret); M4439_GUARDA(); \
    DISPATCH(d_)(sp - 8, H, t, 0, 0, r9, 0.0, xa1, xa2, xa3); M4439_RELEE(); } while (0)
#define M4439_CUATRO() do { M4439_VIRTUAL(0x40, 0x443B69u); M4439_VIRTUAL(0x58, 0x443B73u); M4439_VIRTUAL(0x60, 0x443B7Du); M4439_VIRTUAL(0x48, 0x443B87u); } while (0)
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m4439_llam, m4439_mal; static unsigned long long m4439_tot, m4439_act, m4439_rap, m4439_cas, m4439_res, m4439_dj;
#define M4439_CUENTA(x) ((x)++)
static struct { uint32_t rva; unsigned long long n; } m4439_h[32];   /* a que virtuales [4] van las restricciones y los cuerpos no rapidos */
static void m4439_ve(uint64_t d) { uint32_t r = (uint32_t)(d - g_img); for (int k = 0; k < 32; k++) { if (!m4439_h[k].n) m4439_h[k].rva = r; if (m4439_h[k].rva == r) { m4439_h[k].n++; return; } } }
#else
#define M4439_CUENTA(x) ((void)0)
#define m4439_ve(d) ((void)0)
#endif
uint64_t fa_4439F0(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t r9, double xa1, double xa2, double xa3) {
    extern int x64_sin_manual __attribute__((weak));   /* CARRION_SIN_MANUAL, bit 32 */
    if (&x64_sin_manual && (x64_sin_manual & 32)) return fa_4439F0_trad(rsp, H, rcx, r9, xa1, xa2, xa3);
    if (MP(rcx + 0x10) == 0) return 0;
    X64_ENTRY(0x4439F0u, rsp, rcx);
    static uint64_t vt_punto;   /* tabla de metodos de SinglePointBody, la primera vez que se ve (no se mueve) */
    uint64_t w = rcx, t = g_cs[1]; uint32_t i = 0, n = 0;
    M64(rsp - 8) = g_cs[3]; M64(rsp - 16) = g_cs[2]; M64(rsp - 24) = g_cs[1]; M64(rsp - 32) = g_cs[0];   /* push rdi, rsi, rbp, rbx */
    GSP sp = rsp - 32 - 0x28;
    M64(w + 0xD0) = M64(MP(MP(w + 0xB0) + 0x10) + 0x268);
    M8(w + 0xA) = 1;
    { uint64_t l = MP(w + 0x58); M32(l + 0x14) = M32(l + 0x14) + 1; M32(l + 0x10) = 0; }
    static const uint32_t lis[2] = { 0x50, 0x40 }, r1[2] = { 0x443A5Bu, 0x443A92u }, r2[2] = { 0x443A6Cu, 0x443AA3u };
    for (int k = 0; k < 2; k++) {   /* List<T>.Clear */
        uint64_t l = MP(w + lis[k]); M32(l + 0x14) = M32(l + 0x14) + 1; uint32_t cu = M32(l + 0x10); M32(l + 0x10) = 0;
        if ((int32_t)cu <= 0) continue;
        uint64_t arr = M64(l + 0x8);
        M64(sp - 8) = g_img + r1[k]; g_cs[0] = arr; g_cs[1] = t; g_cs[2] = w; g_cs[3] = cu; g_ain[1] = 0; g_ain[2] = 0;
        uint64_t r = f_36590(sp - 8, H, arr, 0, cu, r9, 0.0, xa1, xa2, xa3); arr = g_cs[0]; t = g_cs[1]; w = g_cs[2];
        if ((uint8_t)r) continue;
        M64(sp - 8) = g_img + r2[k]; g_cs[1] = t; g_cs[2] = w;
        fa_32F070(sp - 8, H, arr, 0, cu, r9, 0.0, xa1, xa2, xa3); t = g_cs[1]; w = g_cs[2];
    }
    M64(sp - 8) = g_img + 0x443AC0u; g_cs[2] = w; fa_CE4140(sp - 8, H, w, g_img + 0x14CED88u, M64(w + 0x98), M64(w + 0x88), 0.0, xa1, xa2, xa3); w = g_cs[2];
    M64(sp - 8) = g_img + 0x443ADDu; g_cs[2] = w; fa_CE4140(sp - 8, H, w, g_img + 0x14CEDB0u, M64(w + 0xA0), M64(w + 0x90), 0.0, xa1, xa2, xa3); w = g_cs[2];
    t = g_cs[1];
    n = M32(MP(w + 0x88) + 0x10);
    for (i = 0; (int32_t)i < (int32_t)n; i++) {   /* restricciones */
        uint64_t l = MP(w + 0x88); if (i >= M32(l + 0x10)) goto cuenta;
        uint64_t a = MP(l + 0x8); uint32_t na = M32(a + 0x8); if (i >= na) goto indice;
        if (i + 4 < na) { uint64_t p = MP(a + (uint64_t)i * 8 + 0x30); if (p) { M4439_PIDE(p + 0x10); M4439_PIDE(p + 0x30); } }
        uint64_t j = MP(a + (uint64_t)i * 8 + 0x10), d = M64(MP(j) + 0x40);
        M64(sp - 8) = g_img + 0x443B18u; g_cs[0] = i; g_cs[1] = t; g_cs[2] = w; g_cs[3] = n; M4439_CUENTA(m4439_res); m4439_ve(d);
        if (d == g_img + 0x450530u) { M4439_CUENTA(m4439_dj); fa_450530(sp - 8, H, j); continue; }   /* DistanceJoint: no llama a nada, no hay GC */
        if (d == g_img + 0x454660u) { fa_454660(sp - 8, H, j); continue; }   /* MalleableDistanceJoint: igual */
        if (d == g_img + 0x452F60u) { fa_452F60(sp - 8, H, j, 0, 0, r9, 0.0); M4439_RELEE(); continue; }
        g_ain[1] = 0; g_ain[2] = 0;
        DISPATCH(d)(sp - 8, H, j, 0, 0, r9, 0.0, xa1, xa2, xa3); M4439_RELEE();
    }
    n = M32(MP(w + 0x90) + 0x10);
    for (i = 0; (int32_t)i < (int32_t)n; i++) {   /* cuerpos */
        uint64_t l = MP(w + 0x90); if (i >= M32(l + 0x10)) goto cuenta;
        uint64_t a = MP(l + 0x8); uint32_t na = M32(a + 0x8); if (i >= na) goto indice;
        if (i + 6 < na) {   /* primero el cuerpo; dos vueltas antes de usarlo, su objeto de posicion */
            uint64_t p = MP(a + (uint64_t)i * 8 + 0x40); if (p) { M4439_PIDE(p + 0x28); M4439_PIDE(p + 0x60); M4439_PIDE(p + 0x80); }
            p = MP(a + (uint64_t)i * 8 + 0x20); if (p && (p = MP(p + 0x28))) { M4439_PIDE(p + 0x8); M4439_PIDE(p + 0x30); }
        }
        t = MP(a + (uint64_t)i * 8 + 0x10); M4439_CUENTA(m4439_tot);
        if (M8(t + 0x60) == 0 || M8(t + 0x63) != 0) continue;
        M4439_CUENTA(m4439_act);
        uint64_t v = MP(t);
        if (v != vt_punto && M64(v + 0x40) == g_img + 0x468AF0u && M64(v + 0x58) == g_img + 0x468D20u && M64(v + 0x60) == g_img + 0x468690u && M64(v + 0x48) == g_img + 0x468B50u) vt_punto = v;
        uint64_t o;
        if (v == vt_punto && M32(g_img + 0x1BAB948u) == 1u && (o = MP(t + 0x28)) && !M8(o + 0x14)) {
            int32_t c[5];
#ifdef X64_COMPRUEBA_MANUAL
            uint32_t t0[18], o0[20], t1[18], o1[20]; m4439_rap++;
            for (int k = 0; k < 18; k++) t0[k] = M32(t + 0x60 + 4 * k);
            for (int k = 0; k < 20; k++) o0[k] = M32(o + 0x8 + 4 * k);
            int pide = m4439_cuerpo(t, o, c); M8(o + 0x14) = 1; m4439_cas += pide;
            for (int k = 0; k < 18; k++) { t1[k] = M32(t + 0x60 + 4 * k); M32(t + 0x60 + 4 * k) = t0[k]; }
            for (int k = 0; k < 20; k++) { o1[k] = M32(o + 0x8 + 4 * k); M32(o + 0x8 + 4 * k) = o0[k]; }
            if (c[4]) for (int k = 0; k < 4; k++) t1[6 + k] = (uint32_t)c[k];   /* +0x78..0x84: las pone 45D620 si cambian */
            M4439_CUATRO();
            o = MP(t + 0x28); int mal = -1;
            for (int k = 0; k < 18; k++) if (M32(t + 0x60 + 4 * k) != t1[k] && !(pide && !c[4] && k >= 6 && k < 10)) mal = 0x60 + 4 * k;
            for (int k = 0; k < 20; k++) if (M32(o + 0x8 + 4 * k) != o1[k]) mal = 0x1008 + 4 * k;
            if (mal >= 0 && m4439_mal++ < 20) fprintf(stderr, "[manual] 4439F0 cuerpo distinto en %X (%u de %llu)\n", mal, m4439_mal, m4439_rap);
#else
            if (m4439_cuerpo(t, o, c)) {
                M64(sp - 8) = g_img + 0x443B7Du; M4439_GUARDA(); fa_45D620(sp - 8, H, t, 0, 0, 0, 0.0); M4439_RELEE(); o = MP(t + 0x28);
            }
            M8(o + 0x14) = 1;   /* 468B50 */
#endif
            continue;
        }
        m4439_ve(M64(v + 0x40)); M4439_CUATRO();
    }
    M8(w + 0xA) = 0; M8(w + 0xB) = 1;
#ifdef X64_COMPRUEBA_MANUAL
    if (!(++m4439_llam % 500)) fprintf(stderr, "[manual] 4439F0: %u llamadas; por llamada %.0f cuerpos, %.0f activos, %.0f rapidos, %.1f cambian de casilla, %.0f restricciones (%.0f DistanceJoint); %llu cuerpos comparados, %u distintos\n", m4439_llam,
        (double)m4439_tot / m4439_llam, (double)m4439_act / m4439_llam, (double)m4439_rap / m4439_llam, (double)m4439_cas / m4439_llam, (double)m4439_res / m4439_llam, (double)m4439_dj / m4439_llam, m4439_rap, m4439_mal);
    if (!(m4439_llam % 500)) { fprintf(stderr, "[manual] 4439F0 virtuales por llamada:"); for (int k = 0; k < 32 && m4439_h[k].n; k++) fprintf(stderr, " %X:%.1f", m4439_h[k].rva, (double)m4439_h[k].n / m4439_llam); fprintf(stderr, "\n"); }
#endif
    M64(sp - 8) = g_img + 0x443BA0u; g_cs[0] = i; g_cs[1] = t; g_cs[2] = w; g_cs[3] = n;
    fa_69D430(sp - 8, H, MP(w + 0x20), 0, 0, r9, 0.0, xa1, xa2, xa3);
    g_cs[0] = M64(rsp - 32); g_cs[1] = M64(rsp - 24); g_cs[2] = M64(rsp - 16); g_cs[3] = M64(rsp - 8);   /* pop (el GC puede haberlos tocado) */
    return 0;
cuenta:   /* la lista ha cambiado de tamano por el camino: excepcion, como el original */
    M64(sp - 8) = g_img + 0x443BAFu; g_cs[0] = i; g_cs[1] = t; g_cs[2] = w; g_cs[3] = n; fa_556760(sp - 8, H, 0.0); TRAP(0x140443BAF);
indice:
    M64(sp - 8) = g_img + 0x443BB5u; g_cs[0] = i; g_cs[1] = t; g_cs[2] = w; g_cs[3] = n; fa_9DFB70(sp - 8, H, 0, 0, r9, 0.0, xa1, xa2, xa3); TRAP(0x140443BB5);
    return 0;
}
