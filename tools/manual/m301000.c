/* 301000 (Lz4DecoderStream.Read de MonoGame): descomprime todo lo que el juego lee de Content. Cada 128 bytes de entrada llama
   al flujo de debajo (codigo .NET: puede haber GC), asi que la traducida conserva su marco y sus llamadas, y manual.py le
   inserta ganchos que hacen en nativo todo el tramo que tiene la entrada ya en el bufer. Los ganchos no llaman a nada.
   Estado del objeto: +18 flujo, +20 ventana (64 KiB) seguida de la entrada, +30 posicion en la ventana, +34/+38 entrada
   (posicion/final), +3C fase, +40 literales, +44 copia, +48 distancia. Interruptor: bit 8192 de CARRION_SIN_MANUAL.
@parche antes|uint64_t fa_301000_trad(|int m301000_avanza(uint64_t, uint64_t, uint64_t, uint32_t, int, uint32_t *, uint32_t *); int m301000_fin(uint64_t, uint64_t, uint64_t, uint32_t, uint32_t);
@parche despues|  r12=(uint64_t)((uint64_t)MP((uint64_t)(rsi+0x20ull)));|{ uint32_t o_=(uint32_t)rdi, q_=(uint32_t)r15; int f_=m301000_avanza(rsi,rbx,r12,(uint32_t)rbp,1,&o_,&q_); rdi=o_; r15=q_; if(f_) goto L_1403013AA; }
@parche despues|L_140301078:;|{ uint32_t o_=(uint32_t)rdi, q_=(uint32_t)r15; int f_=m301000_avanza(rsi,rbx,r12,(uint32_t)rbp,0,&o_,&q_); rdi=o_; r15=q_; if(f_) goto L_1403013AA; switch(M32(rsi+0x3Cull)){case 1: goto L_1403010F2; case 2: goto L_140301142; case 3: goto L_1403011F5; case 4: goto L_140301267; case 5: goto L_1403012B7;} }
@parche despues|L_1403013AA:;|if(m301000_fin(rsi,rbx,r12,(uint32_t)rdi,(uint32_t)rbp-(uint32_t)r15)){ r13=(uint32_t)rbp-(uint32_t)r15; goto L_140301446; }
*/
#include <string.h>
struct m301_e { uint32_t vp, ip, ifin, fase, lit, cop, dist; };
static inline int m301_activo(void) { extern int x64_sin_manual __attribute__((weak)); return !(&x64_sin_manual && (x64_sin_manual & 8192)); }
/* sal: inicio de los datos del array de salida; v: de la ventana. 1 si se ha hecho todo lo pedido, 0 si falta entrada. */
static int m301_tramo(struct m301_e *e, uint8_t *sal, const uint8_t *v, uint32_t ped, uint32_t *po, uint32_t *pq) {
    uint32_t o = *po, q = *pq, ip = e->ip, fin = e->ifin; int r = 0;
    switch (e->fase) { case 0: break; case 1: goto f1; case 2: goto f2; case 3: goto f3; case 4: goto f4; case 5: goto f5; default: return 0; }
    for (;;) {
        if (ip >= fin) goto sale;
        { uint32_t t = v[ip++]; e->lit = t >> 4; e->cop = (t & 15) + 4; }
        if (!e->lit) { e->fase = 3; goto f3; }
        if (e->lit != 15) { e->fase = 2; goto f2; }
        e->fase = 1;
f1:     for (;;) { if (ip >= fin) goto sale; uint32_t b = v[ip++]; e->lit += b; if (b != 255) break; }
        e->fase = 2;
f2:     { uint32_t n = (int32_t)e->lit < (int32_t)q ? e->lit : q;
          if (n) { if ((int32_t)n < 0 || n > fin - ip) goto sale; memcpy(sal + o, v + ip, n); ip += n; o += n; q -= n; e->lit -= n; } }
        if (!q) { r = 1; goto sale; }
        e->fase = 3;
f3:     if (fin - ip < 2) goto sale;
        e->dist = v[ip] | (uint32_t)v[ip + 1] << 8; ip += 2;
        if (e->cop != 19) { e->fase = 5; goto f5; }
        e->fase = 4;
f4:     for (;;) { if (ip >= fin) goto sale; uint32_t b = v[ip++]; e->cop += b; if (b != 255) break; }
        e->fase = 5;
f5:     { uint32_t n = (int32_t)e->cop < (int32_t)q ? e->cop : q;
          if ((int32_t)n < 0) goto sale;
          if (n) {
            uint32_t d = e->dist, hecho = ped - q, k = 0;
            if ((int32_t)(d - hecho) > 0) {   /* empieza en la ventana (lo de lecturas anteriores) */
                uint32_t a = d - hecho, p = (e->vp - a) & 0xFFFF; k = a < n ? a : n;
                uint32_t c = 0x10000 - p; if (c > k) c = k;
                memcpy(sal + o, v + p, c); if (k > c) memcpy(sal + o + c, v, k - c);
            }
            uint8_t *w = sal + o;
            if (d >= n) { if (n > k) memcpy(w + k, w + k - d, n - k); }
            else for (; k < n; k++) w[k] = w[(int32_t)(k - d)];
            o += n; q -= n; e->cop -= n;
          } }
        if (!q) { r = 1; goto sale; }
        e->fase = 0;
    }
sale:
    e->ip = ip; *po = o; *pq = q; return r;
}
static void m301_ventana(uint8_t *v, uint32_t p, const uint8_t *d, uint32_t n) {   /* n < 64 KiB */
    uint32_t c = 0x10000 - p; if (c > n) c = n;
    memcpy(v + p, d, c); if (n > c) memcpy(v, d + c, n - c);
}
static inline struct m301_e m301_lee(uint64_t t) { struct m301_e e = { M32(t + 0x30), M32(t + 0x34), M32(t + 0x38), M32(t + 0x3C), M32(t + 0x40), M32(t + 0x44), M32(t + 0x48) }; return e; }
static inline int m301_vale(const struct m301_e *e, uint64_t v) { return (int32_t)e->ip >= 0 && (int32_t)e->ip <= (int32_t)e->ifin && e->ifin <= M32(v + 0x8) && M32(v + 0x8) >= 0x10000 && e->vp < 0x10000; }
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
#include <stdlib.h>
/* Hace el primer tramo de cada lectura sobre copias; al terminar la traducida compara salida, estado y ventana. */
static __thread struct { int hay, todo; uint32_t o0, hecho; struct m301_e e; uint8_t *sal, *v; uint32_t cap; } m301_s;
static unsigned m301_n, m301_todas, m301_mal; static unsigned long long m301_bytes, m301_total;
int m301000_avanza(uint64_t t, uint64_t b, uint64_t v, uint32_t ped, int primera, uint32_t *po, uint32_t *pq) {
    if (!primera) return 0;
    struct m301_e e = m301_lee(t); m301_s.hay = 0; if (!m301_activo() || !m301_vale(&e, v)) return 0;
    if (m301_s.cap < ped) { free(m301_s.sal); m301_s.sal = malloc(ped); m301_s.cap = ped; } if (!m301_s.v) m301_s.v = malloc(0x10000);
    uint32_t o = 0, q = ped; memset(m301_s.sal, 0xA5, ped);
    m301_s.todo = m301_tramo(&e, m301_s.sal, (uint8_t *)HP(v + 0x10), ped, &o, &q); m301_s.e = e; m301_s.o0 = *po; m301_s.hecho = o; m301_s.hay = 1;
    memcpy(m301_s.v, (uint8_t *)HP(v + 0x10), 0x10000); return 0;
}
int m301000_fin(uint64_t t, uint64_t b, uint64_t v, uint32_t o, uint32_t prod) {
    if (!m301_s.hay) return 0; m301_s.hay = 0;
    uint8_t *sal = (uint8_t *)HP(b + 0x10) + m301_s.o0; int mal = 0; struct m301_e e = m301_lee(t);
    if (memcmp(sal, m301_s.sal, m301_s.hecho)) mal |= 1;
    if (m301_s.todo && (e.ip != m301_s.e.ip || e.fase != m301_s.e.fase || e.lit != m301_s.e.lit || e.cop != m301_s.e.cop || (e.fase == 5 && e.dist != m301_s.e.dist))) mal |= 2;
    if (o - prod != m301_s.o0) mal |= 4;
    if (prod < 0x10000) {   /* la ventana, contra lo que va a escribir la traducida justo despues */
        uint8_t *w = malloc(0x10000); memcpy(w, m301_s.v, 0x10000); m301_ventana(w, e.vp, sal, prod);
        for (uint32_t k = 0; k < prod; k++) m301_s.v[(e.vp + k) & 0xFFFF] = sal[k];
        if (memcmp(w, m301_s.v, 0x10000)) mal |= 8; free(w);
    }
    unsigned n = __sync_add_and_fetch(&m301_n, 1); if (m301_s.todo) __sync_add_and_fetch(&m301_todas, 1);
    __sync_add_and_fetch(&m301_bytes, m301_s.hecho); __sync_add_and_fetch(&m301_total, prod);
    if (mal && __sync_add_and_fetch(&m301_mal, 1) <= 20) fprintf(stderr, "[manual] 301000 distinta (%u): motivo %d, %u bytes de %u\n", n, mal, m301_s.hecho, prod);
    if (!(n % 100000)) fprintf(stderr, "[manual] 301000: %u lecturas (%u enteras), %llu de %llu bytes comparados, %u distintas\n", n, m301_todas, m301_bytes, m301_total, m301_mal);
    return 0;
}
#else
int m301000_avanza(uint64_t t, uint64_t b, uint64_t v, uint32_t ped, int primera, uint32_t *po, uint32_t *pq) {
    if (!m301_activo()) return 0;
    struct m301_e e = m301_lee(t); if (!m301_vale(&e, v)) return 0;
    int r = m301_tramo(&e, (uint8_t *)HP(b + 0x10), (uint8_t *)HP(v + 0x10), ped, po, pq);
    M32(t + 0x34) = e.ip; M32(t + 0x3C) = e.fase; M32(t + 0x40) = e.lit; M32(t + 0x44) = e.cop; M32(t + 0x48) = e.dist; return r;
}
#ifdef X64_LZ4_HUELLA   /* prueba: huella de cada lectura grande y suma de las pequenas, para comparar con y sin el bit 8192 */
#include <stdio.h>
static void m301_huella(const uint8_t *p, uint32_t n) {
    static unsigned long long suma, bytes; static unsigned lect; uint64_t h = 14695981039346656037ull ^ n; for (uint32_t k = 0; k < n; k++) h = (h ^ p[k]) * 1099511628211ull;
    if (n >= 256) { fprintf(stderr, "[huella] %u %016llx\n", n, (unsigned long long)h); return; }
    __sync_add_and_fetch(&suma, h); __sync_add_and_fetch(&bytes, n); unsigned l = __sync_add_and_fetch(&lect, 1); if (!(l % 50000)) fprintf(stderr, "[pequenas] %u %llu %016llx\n", l, bytes, suma);
}
#else
#define m301_huella(p, n) ((void)0)
#endif
int m301000_fin(uint64_t t, uint64_t b, uint64_t v, uint32_t o, uint32_t prod) {
    m301_huella((uint8_t *)HP(b + 0x10) + (o - prod), prod);
    if (!m301_activo() || prod >= 0x10000 || M32(v + 0x8) < 0x10000 || M32(t + 0x30) >= 0x10000) return 0;   /* 64 KiB o mas: la traducida */
    uint32_t p = M32(t + 0x30); m301_ventana((uint8_t *)HP(v + 0x10), p, (uint8_t *)HP(b + 0x10) + (o - prod), prod);
    M32(t + 0x30) = (p + prod) & 0xFFFF; return 1;
}
#endif
uint64_t fa_301000(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    return fa_301000_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
