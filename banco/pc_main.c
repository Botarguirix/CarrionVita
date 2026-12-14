/* Version de PC del banco: ejecuta los nucleos x64 y mide. El mismo .exe es el que se traduce. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

typedef struct { float x, y, vx, vy; } Node;
typedef struct Obj Obj;
uint64_t k_springs(Node *n, int64_t count, int64_t steps);
void k_objs_init(Obj *o, int64_t count);
uint64_t k_objs(Obj *o, int64_t frames);
uint64_t k_hash(uint64_t *table, int64_t size_pow2, int64_t ops);

static double now(void) { LARGE_INTEGER f, c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart / f.QuadPart; }

int main(void) {
    enum { NN = 512, NO = 2048, NH = 8192 };
    Node *n = calloc(NN, sizeof(Node)); void *o = calloc(NO, 64); uint64_t *t = calloc(NH, 8);
    for (int r = 0; r < 3; r++) {
        for (int i = 0; i < NN; i++) { n[i].x = (float)i; n[i].y = 0; n[i].vx = n[i].vy = 0; }
        double a = now(); uint64_t h1 = k_springs(n, NN, 2000); double b = now();
        k_objs_init(o, NO); double c = now(); uint64_t h2 = k_objs(o, 500); double d = now();
        uint64_t h3 = k_hash(t, NH, 2000000); double e = now();
        printf("muelles %.2f ms %016llx | objetos %.2f ms %016llx | hash %.2f ms %016llx\n", (b - a) * 1e3, (unsigned long long)h1, (d - c) * 1e3, (unsigned long long)h2, (e - d) * 1e3, (unsigned long long)h3);
    }
    return 0;
}
