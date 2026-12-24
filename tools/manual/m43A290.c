/* 43A290 (constructor de Monster.Physics.CollisionBucket, una por casilla del nivel): crea 4 List<T> con capacidad 4, 64, 4 y 4.
   Casi todas se quedan vacias: en bunker (78.848 casillas) son ~78 MiB de huecos y el nivel no cabe en la Vita. Se crean con capacidad 0
   (la matriz vacia compartida de .NET); cada lista crece sola al primer elemento. Contenido y orden, iguales.
   CARRION_SIN_MANUAL=16384: capacidades originales.
@parche antes|  M64(rsp-8)=(uint64_t)(g_img + 0x43A2C1u)|  rdx=4u&cubo_;
@parche antes|  M64(rsp-8)=(uint64_t)(g_img + 0x43A2E9u)|  rdx=64u&cubo_;
@parche antes|  M64(rsp-8)=(uint64_t)(g_img + 0x43A311u)|  rdx=4u&cubo_;
@parche antes|  M64(rsp-8)=(uint64_t)(g_img + 0x43A339u)|  rdx=4u&cubo_;
@parche antes|  uint64_t rax=0, rbx=|  extern int x64_sin_manual; const uint64_t cubo_=x64_sin_manual&16384?~0ull:0;
*/
uint64_t fa_43A290_trad(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3);
uint64_t fa_43A290(GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3) {
    return fa_43A290_trad(rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
