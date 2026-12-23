
/* 42A190 (BloomFog: una pasada del desenfoque de la iluminacion). BloomFog (4297A0) llama cinco veces: entrada -> A (+0x48), A -> B (+0x50),
   B -> C (+0x58), C -> B, B -> A, y despues mezcla A. Con el resplandor recortado (CARRION_RESPLANDOR=0, por defecto en la Vita) solo se dibuja
   la primera, asi que las otras cuatro no se preparan: SpriteBatch, estados y destinos (4-5 % del hilo principal en el PC). Es la misma imagen
   que saltarse sus dibujos en vita/nativas.c. Se reconocen porque leen A, B o C. */
uint64_t fa_42A190_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_42A190(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    extern int x64_sin_desenfoque(void) __attribute__((weak));
    if (r9 && (r9 == M64(rcx + 0x48) || r9 == M64(rcx + 0x50) || r9 == M64(rcx + 0x58)) && x64_sin_desenfoque && x64_sin_desenfoque()) return 0;
    return fa_42A190_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
