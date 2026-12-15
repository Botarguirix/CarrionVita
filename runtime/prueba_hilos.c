/* Prueba de cada pieza de sincronizacion de la capa y de las atomicas del traductor, con varios hilos y recuento exacto.
   La usan el arnes de PC y la Vita (CARRION_PRUEBA=hilos). */
#include <string.h>
#include "win32mini.h"
#include "os.h"
#define D(p) ((uint64_t)(uintptr_t)(p))
#define CAPA(n, ...) ph_llama(n, (uint64_t[6]){ __VA_ARGS__ })
static uint64_t ph_llama(const char *n, const uint64_t *a) {
    uint64_t pila[16] = { 0 }; pila[5] = a[4]; pila[6] = a[5];
    return w32_resuelve(w32_direccion(n))((GSP)D(pila), anfitrion_hilo(), a[0], a[1], a[2], a[3], 0, 0, 0, 0);
}
static _Alignas(16) struct { uint64_t cs[5], cv, cv2, mutex, sem, huecos, autoev, manual, fin; uint32_t giro, atom, marcas; uint64_t atom64; int cuenta_cs, cuenta_mx, cuenta_ev, cuenta_giro; int cola, hechos, quitados, dentro; volatile int semdentro, malos, pasos, acabados; } ph;
enum { PH_N = 12 };
static int PH_V = 20000;
#define MAS(v) __atomic_add_fetch(&(v), 1, __ATOMIC_SEQ_CST)
#define MENOS(v) __atomic_sub_fetch(&(v), 1, __ATOMIC_SEQ_CST)
static void ph_hilo(void *p) {
    int id = (int)(intptr_t)p; uint64_t cs = D(ph.cs); uint64_t dos[2] = { ph.mutex, ph.manual };
    for (int i = 0; i < PH_V; i++) {
        CAPA("EnterCriticalSection", cs); CAPA("EnterCriticalSection", cs); if (ph.dentro++) ph.malos++; ph.cuenta_cs++; ph.dentro--; CAPA("LeaveCriticalSection", cs); CAPA("LeaveCriticalSection", cs);
        if (CAPA("WaitForSingleObject", ph.mutex, 0xFFFFFFFF)) ph.malos++; ph.cuenta_mx++; CAPA("ReleaseMutex", ph.mutex);
        if (i % 4 == 0) { if (CAPA("WaitForMultipleObjectsEx", 2, D(dos), 1, 0xFFFFFFFF)) ph.malos++; ph.cuenta_mx++; CAPA("ReleaseMutex", ph.mutex); }   /* todos */
        CAPA("WaitForSingleObject", ph.sem, 0xFFFFFFFF); if (MAS(ph.semdentro) > 3) ph.malos++; MENOS(ph.semdentro); CAPA("ReleaseSemaphore", ph.sem, 1, 0);
        while (CAPA("WaitForSingleObject", ph.autoev, (uint64_t)(i % 3)) == 0x102) { }                    /* evento automatico como cerrojo, con tiempo limite */
        ph.cuenta_ev++; CAPA("SetEvent", ph.autoev);
        for (int g = 0; x64_xchg32(D(&ph.giro), 1); g++) { X64_PAUSA(); if (g > 1000) os_cede(); }        /* como los cerrojos del GC: se sueltan con mov */
        ph.cuenta_giro++; __atomic_signal_fence(__ATOMIC_SEQ_CST); M32(D(&ph.giro)) = 0;
        x64_add32(D(&ph.atom), 3); x64_add64(D(&ph.atom64), 0x100000001ull);
        if (x64_or32(D(&ph.marcas), 1u << id) & (1u << id)) ph.malos++;
        if (!(x64_and32(D(&ph.marcas), ~(1u << id)) & (1u << id))) ph.malos++;
        CAPA("EnterCriticalSection", cs);                                                               /* productor y consumidor */
        if (id & 1) { while (!ph.cola) CAPA("SleepConditionVariableCS", D(&ph.cv), cs, 0xFFFFFFFF); ph.cola--; ph.quitados++; CAPA("WakeConditionVariable", D(&ph.cv2)); }
        else { while (ph.cola >= 4) CAPA("SleepConditionVariableCS", D(&ph.cv2), cs, 0xFFFFFFFF); ph.cola++; ph.hechos++; CAPA("WakeConditionVariable", D(&ph.cv)); }
        CAPA("LeaveCriticalSection", cs);
        MAS(ph.pasos);
    }
    MAS(ph.acabados);
}
int prueba_hilos(int vueltas) {
    if (vueltas) PH_V = vueltas;
    uint64_t t0 = os_reloj(); int n = PH_N * PH_V;
    CAPA("InitializeCriticalSection", D(ph.cs)); ph.mutex = CAPA("CreateMutexExW", 0, 0, 0); ph.sem = CAPA("CreateSemaphoreExW", 0, 3, 3);
    ph.autoev = CAPA("CreateEventW", 0, 0, 1); ph.manual = CAPA("CreateEventW", 0, 1, 1);
    for (int i = 0; i < PH_N; i++) if (!os_hilo_crea(ph_hilo, (void *)(intptr_t)i)) { bench_log("[prueba] hilo %d NO CREADO\n", i); return 0; }
    for (int a = -1, k = 0; ph.acabados < PH_N;) {
        os_duerme(100); if (++k < 100) continue;
        k = 0; if (a == ph.pasos) { bench_log("[prueba] hilos BLOQUEADOS en %d de %d\n", a, n); return 0; } a = ph.pasos;
    }
    int ok = !ph.malos && ph.cuenta_cs == n && ph.cuenta_mx == n + n / 4 && ph.cuenta_ev == n && ph.cuenta_giro == n && ph.atom == (uint32_t)(3 * n) && ph.atom64 == 0x100000001ull * n && !ph.marcas && !ph.cola && ph.hechos == n / 2 && ph.quitados == n / 2;
    bench_log("[prueba] hilos %s: %d hilos x %d vueltas en %u ms; malos %d, cs %d, mutex %d, evento %d, giro %d, cola %d/%d\n", ok ? "BIEN" : "MAL", PH_N, PH_V, (unsigned)((os_reloj() - t0) / 10000), ph.malos, ph.cuenta_cs, ph.cuenta_mx, ph.cuenta_ev, ph.cuenta_giro, ph.hechos, ph.quitados);
    return ok;
}
