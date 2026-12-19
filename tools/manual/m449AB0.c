/* 449AB0 (consulta de la rejilla del hilo de fisica: vacia la lista de resultados y mete los cuerpos de las casillas del
   rectangulo que chocan con el dado), reescrita a mano con ayuda de Ghidra a partir del x86. Las llamadas (vaciar el
   array, guardar con barrera, crecer la lista: puede llegar al GC; excepciones de indice) se hacen como el traducido:
   marco en la pila del invitado con los conservados empujados, direccion de retorno, g_cs con los registros vivos y
   las referencias derramadas en [rsp+0x20/0x28/0x30], y se releen despues (el GC puede moverlas). Al salir, g_cs se
   recarga de los huecos empujados (el GC tambien puede haberlos tocado).
   Con -DX64_COMPRUEBA_MANUAL: tras la nativa se ejecuta la traducida y se compara la lista (cuenta, elementos y
   cuantas veces cambio la version). */
uint64_t fa_449AB0_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t f_36590(X64_P);
uint64_t fa_32F070(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_8E84F0(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_B59B60(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_556760(GSP rsp, struct x64_hilo *H, double xa0);
uint64_t fa_9DFB70(GSP rsp, struct x64_hilo *H, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
static uint64_t m449AB0_nat(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    g_x[0].u64[0] = BITS64(xa0);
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
    for (uint32_t j = 0; (int32_t)yr >= 0 && (int32_t)j <= (int32_t)yr; j++, fila += w) {
        uint32_t idx = fila;
        for (uint32_t i = 0; (int32_t)xr >= 0 && (int32_t)i <= (int32_t)xr; i++) {
            uint64_t cel = MP(MP(th + 0xA8) + 0xB0);
            if (idx >= M32(cel + 0x8)) { M64(sp - 8) = g_img + 0x449CDEu; fa_9DFB70(sp - 8, H, cel, idx, j, xa0, xa1, xa2, xa3); TRAP(0x140449CDE); }
            uint64_t cell = MP(cel + (uint64_t)(int64_t)(int32_t)idx * 8 + 0x10); idx++;
            uint32_t n = M32(MP(cell + 0x10) + 0x10);
            for (uint32_t k = 0; (int32_t)k < (int32_t)n; k++) {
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
            }
        }
    }
    for (int k = 0; k < 8; k++) g_cs[7 - k] = M64(rsp - 8 * (k + 1));
    return 0;
}
#ifdef X64_COMPRUEBA_MANUAL
#include <stdio.h>
static unsigned m449AB0_n, m449AB0_mal;
#endif
uint64_t fa_449AB0(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
#ifdef X64_COMPRUEBA_MANUAL
    uint64_t lst = r9; uint32_t v0 = M32(lst + 0x14);
    m449AB0_nat(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    uint32_t cn = M32(lst + 0x10), vn = M32(lst + 0x14); static uint64_t el[4096]; int cabe = cn <= 4096;
    if (cabe) for (uint32_t i = 0; i < cn; i++) el[i] = MP(MP(lst + 8) + 0x10 + 8 * i);
    uint64_t rr = fa_449AB0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3); m449AB0_n++;
    uint32_t ct = M32(lst + 0x10), vt = M32(lst + 0x14); int mal = ct != cn || vt - vn != vn - v0;
    if (cabe && !mal) for (uint32_t i = 0; i < cn; i++) mal |= MP(MP(lst + 8) + 0x10 + 8 * i) != el[i];
    M32(lst + 0x14) = vn;
    if (mal && m449AB0_mal++ < 20) fprintf(stderr, "[manual] 449AB0 distinta (%u de %u): cuenta %u/%u\n", m449AB0_mal, m449AB0_n, cn, ct);
    if (!(m449AB0_n % 1000000)) fprintf(stderr, "[manual] 449AB0: %u llamadas, %u distintas\n", m449AB0_n, m449AB0_mal);
    return rr;
#else
    extern int x64_sin_manual __attribute__((weak));   /* vita/main.c, CARRION_SIN_MANUAL: bit 1 = esta va por la traducida */
    if (&x64_sin_manual && (x64_sin_manual & 1)) return fa_449AB0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    X64_ENTRY(0x449AB0u, rsp, rcx);
    return m449AB0_nat(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
#endif
}
