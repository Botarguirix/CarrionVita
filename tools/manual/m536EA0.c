/* 536EA0 (SimplePlant: un paso de muelle y de viento de cada brizna). Con CARRION_PLANTAS_QUIETAS=1 no se hace: las plantas se quedan como
   nacen, sin balanceo ni reaccion al rozarlas. Recorte visible (solo adorno: no toca colisiones ni velocidad del juego); apagado por defecto. */
uint64_t fa_536EA0_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_536EA0(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    extern int x64_plantas_quietas(void) __attribute__((weak));
    if (x64_plantas_quietas && x64_plantas_quietas()) return 0;
    return fa_536EA0_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
