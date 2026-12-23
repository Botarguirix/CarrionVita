/* 449AB0 (consulta de la rejilla del hilo de fisica: vacia la lista de resultados y mete los cuerpos de las casillas del
   rectangulo que chocan con el dado), reescrita a mano con ayuda de Ghidra a partir del x86. Las llamadas (vaciar el
   array, guardar con barrera, crecer la lista: puede llegar al GC; excepciones de indice) se hacen como el traducido:
   marco en la pila del invitado con los conservados empujados, direccion de retorno, g_cs con los registros vivos y
   las referencias derramadas en [rsp+0x20/0x28/0x30], y se releen despues (el GC puede moverlas). Al salir, g_cs se
   recarga de los huecos empujados (el GC tambien puede haberlos tocado).
   Cache de casillas (20-12): dentro de un trabajo de fisica las casillas no cambian y muchos cuerpos miran las mismas. La
   primera vez que se mira una se copian las mascaras de sus cuerpos (y su OR): una casilla que no puede chocar se salta
   entera, y solo los cuerpos cuya mascara choca se leen (con la comprobacion completa del original). El trabajo se conoce por
   su hora de inicio (*(th+0xC8)+0x10, la pone 443DD0 antes de este bucle) y solo la usa el hilo que la estreno.
   Con -DX64_COMPRUEBA_MANUAL: tras la nativa se ejecuta la traducida y se compara la lista (cuenta, elementos y
   cuantas veces cambio la version). */
uint64_t fa_449AB0_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t f_36590(X64_P);
uint64_t fa_32F070(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_8E84F0(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_B59B60(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_556760(GSP rsp, struct x64_hilo *H, double xa0);
uint64_t fa_9DFB70(GSP rsp, struct x64_hilo *H, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
#include <stdlib.h>
#include <string.h>
struct m449_cel { uint32_t sello, de, n; uint64_t o30, o38; };
#define M449_MAX 32768u
static struct m449_cel *m449_c; static uint32_t m449_nc, m449_sello, m449_usadas; static uint64_t (*m449_m)[2], m449_job; static struct x64_hilo *m449_h;
#ifdef X64_COMPRUEBA_MANUAL
static __thread int m449_movido; static unsigned long long m449_vis, m449_salt, m449_cand, m449_pasan, m449_rap;
#endif
/* 1 si la cache sirve para esta llamada */
static int m449_abre(struct x64_hilo *H, uint64_t th, uint32_t ncel) {
    uint64_t job = M64(MP(th + 0xC8) + 0x10);
    if (!m449_h) { m449_h = H; m449_m = malloc(M449_MAX * 16); }
    if (m449_h != H || !m449_m || !job) return 0;
    if (ncel > m449_nc) { free(m449_c); m449_c = calloc(ncel, sizeof *m449_c); m449_nc = m449_c ? ncel : 0; m449_sello = 0; m449_job = 0; if (!m449_c) return 0; }
    if (job != m449_job) { m449_job = job; m449_usadas = 0; if (!++m449_sello) { memset(m449_c, 0, m449_nc * sizeof *m449_c); m449_sello = 1; } }
    return 1;
}
static struct m449_cel *m449_llena(uint32_t idx, uint64_t cell) {
    struct m449_cel *c = &m449_c[idx]; uint64_t l = MP(cell + 0x10), it = MP(l + 0x8); uint32_t n = M32(l + 0x10);
    if ((int32_t)n < 0) n = 0;
    if (n > M32(it + 0x8) || m449_usadas + n > M449_MAX) return 0;
    c->sello = m449_sello; c->de = m449_usadas; c->n = n; m449_usadas += n; uint64_t a = 0, b = 0;
    for (uint32_t k = 0; k < n; k++) { uint64_t x = MP(it + (uint64_t)k * 8 + 0x10); uint64_t p = M64(x + 0x30), q = M64(x + 0x38); m449_m[c->de + k][0] = p; m449_m[c->de + k][1] = q; a |= p; b |= q; }
    c->o30 = a; c->o38 = b;
    return c;
}
static uint64_t m449AB0_nat(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    g_x[0].u64[0] = BITS64(xa0);
    if (M32(r9 + 0x10) == 0) {   /* salida rapida, sin marco: lista vacia y ninguna casilla puede chocar */
        uint64_t arr = MP(MP(rcx + 0xA8) + 0xB0), a30 = M64(r8 + 0x30), a38 = M64(r8 + 0x38); uint32_t nc = M32(arr + 0x8), w = M32(MP(rcx + 0xA8) + 0x120);
        if (m449_abre(H, rcx, nc)) {
            int32_t cx = (int32_t)M32(rdx), dx = (int32_t)M32(rdx + 4) - cx, cy = (int32_t)M32(rdx + 8), dy = (int32_t)M32(rdx + 12) - cy, j, i; uint32_t f = (uint32_t)cx + (uint32_t)cy * w;
            for (j = 0; j <= dy; j++, f += w) for (i = 0; i <= dx; i++) {
                uint32_t q = f + (uint32_t)i; if (q >= nc) goto entera;
                struct m449_cel *c = &m449_c[q]; if (c->sello != m449_sello && !(c = m449_llena(q, MP(arr + (uint64_t)q * 8 + 0x10)))) goto entera;
                if ((c->o30 & a38) | (c->o38 & a30)) goto entera;
            }
            M32(r9 + 0x14) = M32(r9 + 0x14) + 1;
#ifdef X64_COMPRUEBA_MANUAL
            m449_rap++;
#endif
            return 0;
        }
    }
entera:
    for (int k = 0; k < 8; k++) M64(rsp - 8 * (k + 1)) = g_cs[7 - k];      /* push r15, r14, r13, r12, rdi, rsi, rbp, rbx */
    GSP sp = rsp - 64 - 0x58;
    uint64_t th = rcx, body = r8, lst = r9;
    uint64_t x0 = M32(rdx), x1 = M32(rdx + 4), y0 = M32(rdx + 8), y1 = M32(rdx + 0xC);
    M32(lst + 0x14) = M32(lst + 0x14) + 1;
    uint64_t cnt = M32(lst + 0x10); M32(lst + 0x10) = 0;
    if ((int32_t)cnt > 0) {
        uint64_t arr = M64(lst + 0x8); M64(sp + 0x20) = arr;
        M64(sp - 8) = g_img + 0x449AFEu;
        g_cs[0] = th; g_cs[1] = x0; g_cs[2] = lst; g_cs[3] = body; g_cs[4] = y1; g_cs[5] = cnt; g_cs[6] = x1; g_cs[7] = y0;
        uint64_t r = f_36590(sp - 8, H, arr, 0, (uint32_t)cnt, r9, xa0, xa1, xa2, xa3);
        th = g_cs[0]; x0 = g_cs[1]; lst = g_cs[2]; body = g_cs[3]; y1 = g_cs[4]; cnt = g_cs[5]; x1 = g_cs[6]; y0 = g_cs[7];
        if (!(uint8_t)r) {
            M64(sp - 8) = g_img + 0x449B11u;
            g_cs[0] = th; g_cs[1] = x0; g_cs[2] = lst; g_cs[3] = body; g_cs[4] = y1; g_cs[6] = x1; g_cs[7] = y0;
            fa_32F070(sp - 8, H, M64(sp + 0x20), 0, (uint32_t)cnt, r9, xa0, xa1, xa2, xa3);
            th = g_cs[0]; x0 = g_cs[1]; lst = g_cs[2]; body = g_cs[3]; y1 = g_cs[4]; x1 = g_cs[6]; y0 = g_cs[7];
        }
    }
    uint32_t w = M32(MP(th + 0xA8) + 0x120);
    uint32_t xr = (uint32_t)x1 - (uint32_t)x0, yr = (uint32_t)y1 - (uint32_t)y0, fila = (uint32_t)x0 + (uint32_t)y0 * w;
    uint64_t flag = M8(body + 0x5F), grp = M64(body + 0x20);
    int cache = m449_abre(H, th, M32(MP(MP(th + 0xA8) + 0xB0) + 0x8)); uint64_t b30 = M64(body + 0x30), b38 = M64(body + 0x38);
    for (uint32_t j = 0; (int32_t)yr >= 0 && (int32_t)j <= (int32_t)yr; j++, fila += w) {
        uint32_t idx = fila;
        for (uint32_t i = 0; (int32_t)xr >= 0 && (int32_t)i <= (int32_t)xr; i++) {
            uint64_t cel = MP(MP(th + 0xA8) + 0xB0);
            if (idx >= M32(cel + 0x8)) { M64(sp - 8) = g_img + 0x449CDEu; fa_9DFB70(sp - 8, H, cel, idx, j, xa0, xa1, xa2, xa3); TRAP(0x140449CDE); }
            uint64_t cell = MP(cel + (uint64_t)(int64_t)(int32_t)idx * 8 + 0x10); idx++;
            uint32_t n; const uint64_t (*mm)[2] = 0;
            if (cache) {
                struct m449_cel *c = &m449_c[idx - 1]; if (c->sello != m449_sello) c = m449_llena(idx - 1, cell);
#ifdef X64_COMPRUEBA_MANUAL
                m449_vis++; if (c && !((c->o30 & b38) | (c->o38 & b30))) m449_salt++; else if (c) m449_cand += c->n;
#endif
                if (c) { if (!((c->o30 & b38) | (c->o38 & b30))) continue; mm = (const uint64_t (*)[2])&m449_m[c->de]; n = c->n; }
            }
            if (!mm) n = M32(MP(cell + 0x10) + 0x10);
            for (uint32_t k = 0; (int32_t)k < (int32_t)n; k++) {
                if (mm && !((mm[k][0] & b38) | (mm[k][1] & b30))) continue;
#ifdef X64_COMPRUEBA_MANUAL
                m449_pasan++;
#endif
                uint64_t l2 = MP(cell + 0x10);
                if (k >= M32(l2 + 0x10)) { M64(sp - 8) = g_img + 0x449CD8u; fa_556760(sp - 8, H, xa0); TRAP(0x140449CD8); }
                uint64_t it = MP(l2 + 0x8);
                if (k >= M32(it + 0x8)) { M64(sp - 8) = g_img + 0x449CDEu; fa_9DFB70(sp - 8, H, cel, k, j, xa0, xa1, xa2, xa3); TRAP(0x140449CDE); }
                uint64_t ot = MP(it + (uint64_t)(int64_t)(int32_t)k * 8 + 0x10);
                if (body == ot) continue;
                if (((M64(ot + 0x30) & M64(body + 0x38)) | (M64(ot + 0x38) & M64(body + 0x30))) == 0) continue;
                if ((uint32_t)flag || M8(ot + 0x5F)) { if (grp == M64(ot + 0x20)) continue; }
                M32(lst + 0x14) = M32(lst + 0x14) + 1;
                uint64_t a = MP(lst + 0x8); uint32_t c = M32(lst + 0x10);
                M64(sp + 0x28) = cell; M64(sp + 0x30) = grp;
                g_cs[0] = th; g_cs[2] = lst; g_cs[3] = body; g_cs[6] = xr; g_cs[7] = flag;
                if (M32(a + 0x8) > c) {
                    M32(lst + 0x10) = c + 1;
                    M64(sp - 8) = g_img + 0x449C3Du;
                    fa_8E84F0(sp - 8, H, a, c, ot, c + 1, xa0, xa1, xa2, xa3);
                } else {
                    M64(sp - 8) = g_img + 0x449C54u;
                    fa_B59B60(sp - 8, H, lst, ot, k, j, xa0, xa1, xa2, xa3);
                }
                th = g_cs[0]; lst = g_cs[2]; body = g_cs[3]; xr = (uint32_t)g_cs[6]; flag = g_cs[7];
                grp = M64(sp + 0x30); cell = M64(sp + 0x28);
#ifdef X64_COMPRUEBA_MANUAL
                if (th != rcx || body != r8 || lst != r9) m449_movido = 1;
#endif
            }
        }
    }
    for (int k = 0; k < 8; k++) g_cs[7 - k] = M64(rsp - 8 * (k + 1));
    return 0;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m449AB0_n, m449AB0_mal; static unsigned long long m449_dadas;
#endif
uint64_t fa_449AB0(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t lst = r9; uint32_t v0 = M32(lst + 0x14);
    m449_movido = 0; m449AB0_nat(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    if (m449_movido) return 0;   /* el GC movio fis, cuerpo o lista (crecer la lista o la cache de tipos de 8E84F0 reservan memoria): rcx/r8/r9 ya no valen para la traducida (caidas al cargar sequence2 en el arnes, 23-12) */
    uint32_t cn = M32(lst + 0x10), vn = M32(lst + 0x14); static uint64_t el[4096]; int cabe = cn <= 4096;
    if (cabe) for (uint32_t i = 0; i < cn; i++) el[i] = MP(MP(lst + 8) + 0x10 + 8 * i);
    uint64_t rr = fa_449AB0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3); m449AB0_n++;
    uint32_t ct = M32(lst + 0x10), vt = M32(lst + 0x14); int mal = ct != cn || vt - vn != vn - v0;
    if (cabe && !mal) for (uint32_t i = 0; i < cn; i++) mal |= MP(MP(lst + 8) + 0x10 + 8 * i) != el[i];
    M32(lst + 0x14) = vn; m449_dadas += ct;
    if (mal && m449AB0_mal++ < 20) fprintf(stderr, "[manual] 449AB0 distinta (%u de %u): cuenta %u/%u\n", m449AB0_mal, m449AB0_n, cn, ct);
    if (!(m449AB0_n % 1000000)) fprintf(stderr, "[manual] 449AB0: %u llamadas, %u distintas; %.0f %% por la rapida; por llamada %.1f casillas (%.1f saltadas), %.1f cuerpos, %.1f con mascara, %.1f dados\n", m449AB0_n, m449AB0_mal, 100.0 * m449_rap / m449AB0_n, (double)m449_vis / m449AB0_n, (double)m449_salt / m449AB0_n, (double)m449_cand / m449AB0_n, (double)m449_pasan / m449AB0_n, (double)m449_dadas / m449AB0_n);
    return rr;
#else
    extern int x64_sin_manual __attribute__((weak));   /* vita/main.c, CARRION_SIN_MANUAL: bit 1 = esta va por la traducida */
    if (&x64_sin_manual && (x64_sin_manual & 1)) return fa_449AB0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    X64_ENTRY(0x449AB0u, rsp, rcx);
    return m449AB0_nat(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
#endif
}
