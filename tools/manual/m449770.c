
/* 449770 (PhysicsSystem: cuerpos de un rectangulo de casillas que casan con una mascara; la usa cada humano en cada paso), reescrita a mano
   con ayuda de Ghidra. El juego vacia la lista, mete todos los cuerpos sin repetir (marca +0x5C), y despues quita los que no casan
   cambiandolos por el ultimo. Aqui se hace en un array local y solo se guardan en la lista los que quedan, en el mismo orden, con la misma
   barrera del GC (34FC0: apunta la tarjeta si la referencia es de las generaciones jovenes). Sin llamadas: no hay GC a mitad. Si la lista
   tendria que crecer o hay algo raro, se deshacen las marcas y va entera la traducida. Interruptor: bit 1024 de CARRION_SIN_MANUAL. */
uint64_t fa_449770_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
enum { M4497_MAX = 256 };
static inline void m4497_guarda(uint64_t d, uint64_t v) {   /* 34FC0 */
    M64(d) = v;
    if (v < M64(g_img + 0x1BB7CF8u) || v >= M64(g_img + 0x1BB7D00u)) return;
    uint64_t t = (d >> 11) + M64(g_img + 0x1BB9488u); if (M8(t) != 0xFF) M8(t) = 0xFF;
}
static int m4497_calc(uint64_t fis, uint64_t rec, uint64_t mask, uint64_t l) {
    uint64_t rej = MP(fis + 0xA8), cel = rej ? MP(rej + 0xB0) : 0, la = l ? MP(l + 0x8) : 0, v[M4497_MAX]; if (!cel || !la) return 0;
    int32_t x0 = (int32_t)M32(rec), nx = (int32_t)M32(rec + 0x4) - x0, y0 = (int32_t)M32(rec + 0x8), ny = (int32_t)M32(rec + 0xC) - y0, ancho = (int32_t)M32(rej + 0x120);
    uint32_t nc = M32(cel + 0x8), cap = M32(la + 0x8), c0 = M32(l + 0x10), n = 0, tope = cap < M4497_MAX ? cap : M4497_MAX, quitados = 0; int ok = 1;
    if (c0 > cap) return 0;
    for (int32_t y = 0; ok && y <= ny; y++) for (int32_t x = 0; ok && x <= nx; x++) {
        uint32_t id = (uint32_t)((y0 + y) * ancho + x0 + x); if (id >= nc) { ok = 0; break; }
        uint64_t c = MP(cel + 0x10 + (uint64_t)id * 8), cl = c ? MP(c + 0x10) : 0, ca = cl ? MP(cl + 0x8) : 0; if (!ca) { ok = 0; break; }
        uint32_t m = M32(cl + 0x10); if (m > M32(ca + 0x8)) { ok = 0; break; }
        for (uint32_t i = 0; i < m; i++) {
            uint64_t b = MP(ca + 0x10 + (uint64_t)i * 8); if (!b) { ok = 0; break; }
            if (M8(b + 0x5C)) continue;
            if (n >= tope) { ok = 0; break; }
            M8(b + 0x5C) = 1; v[n++] = b;
        }
    }
    for (uint32_t i = 0; i < n; i++) M8(v[i] + 0x5C) = 0;
    if (!ok) return 0;
    uint32_t q = n;
    for (uint32_t i = 0; i < q;) if (M64(v[i] + 0x30) & mask) i++; else { v[i] = v[--q]; quitados++; }
    for (uint32_t i = 0; i < q; i++) m4497_guarda(la + 0x10 + (uint64_t)i * 8, v[i]);
    for (uint32_t i = q; i < c0; i++) M64(la + 0x10 + (uint64_t)i * 8) = 0;
    M32(l + 0x10) = q; M32(l + 0x14) = M32(l + 0x14) + 1 + n + 3 * quitados;   /* vaciado, altas y, por cada quitado, dos cambios y la baja */
    return 1;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m4497_n, m4497_nat, m4497_mal; static unsigned long long m4497_c;
#endif
uint64_t fa_449770(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    extern int x64_sin_manual __attribute__((weak));
    if (&x64_sin_manual && (x64_sin_manual & 1024)) return fa_449770_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t l = r9, la = MP(l + 0x8), sal[M4497_MAX]; uint32_t v0 = M32(l + 0x14), rec[4] = { M32(rdx), M32(rdx + 4), M32(rdx + 8), M32(rdx + 12) }; (void)rec;
    int h = m4497_calc(rcx, rdx, r8, l); uint32_t c1 = M32(l + 0x10), v1 = M32(l + 0x14); int mal = 0;
    if (h) { for (uint32_t i = 0; i < c1; i++) sal[i] = M64(la + 0x10 + (uint64_t)i * 8); M32(l + 0x14) = v0; }
    uint64_t rr = fa_449770_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3); m4497_n++;
    if (h) { m4497_nat++; m4497_c += c1; mal |= (M32(l + 0x10) != c1) | (M32(l + 0x14) != v1) << 1;
        for (uint32_t i = 0; i < c1 && !(mal & 4); i++) if (M64(la + 0x10 + (uint64_t)i * 8) != sal[i]) mal |= 4;
        if (mal && m4497_mal++ < 20) fprintf(stderr, "[manual] 449770 distinta (%u de %u): %X, %u/%u cuerpos\n", m4497_mal, m4497_n, mal, c1, M32(l + 0x10)); }
    if (!(m4497_n % 20000)) fprintf(stderr, "[manual] 449770: %u llamadas, %u nativas, %.1f cuerpos por llamada, %u distintas\n", m4497_n, m4497_nat, (double)m4497_c / (m4497_nat ? m4497_nat : 1), m4497_mal);
    return rr;
#else
    if (m4497_calc(rcx, rdx, r8, r9)) { X64_ENTRY(0x449770u, rsp, rcx); return 0; }
    return fa_449770_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
#endif
}
