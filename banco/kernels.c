/* Nucleos de prueba parecidos al trabajo de Carrion: fisica de muelles en coma flotante, objetos con
   punteros de 64 bits y llamadas indirectas, y tabla hash de enteros de 64 bits.
   Se compila tres veces: x64 (PC, y luego se traduce), ARM nativo (Vita). Sin llamadas a la CRT. */
#include <stdint.h>

typedef struct { float x, y, vx, vy; } Node;

uint64_t k_springs(Node *n, int64_t count, int64_t steps) {
    const float rest = 1.0f, k = 0.35f, damp = 0.985f, g = 0.02f;
    for (int64_t s = 0; s < steps; s++) {
        for (int64_t i = 1; i < count; i++) {
            float dx = n[i].x - n[i - 1].x, dy = n[i].y - n[i - 1].y;
            float d = __builtin_sqrtf(dx * dx + dy * dy) + 1e-6f;
            float f = (d - rest) * k / d;
            n[i].vx -= dx * f; n[i].vy -= dy * f - g;
            n[i - 1].vx += dx * f * 0.5f; n[i - 1].vy += dy * f * 0.5f;
        }
        for (int64_t i = 1; i < count; i++) {
            n[i].vx *= damp; n[i].vy *= damp;
            n[i].x += n[i].vx; n[i].y += n[i].vy;
            if (n[i].y > 100.0f) { n[i].y = 100.0f; n[i].vy = -n[i].vy * 0.5f; }
        }
    }
    uint64_t h = 0;
    for (int64_t i = 0; i < count; i++) { union { float f; uint32_t u; } a = { n[i].x }, b = { n[i].y }; h = h * 1000003u ^ a.u ^ ((uint64_t)b.u << 17); }
    return h;
}

typedef struct Obj Obj;
typedef int64_t (*UpdFn)(Obj *, int64_t);
struct Obj { UpdFn update; Obj *next; Obj *target; int64_t hp; int32_t state; float px, py; };

static int64_t upd_walker(Obj *o, int64_t t) { o->px += 0.5f; if (o->px > 50.0f) o->px = 0.0f; o->state = (o->state + 1) & 7; return o->hp + o->state; }
static int64_t upd_chaser(Obj *o, int64_t t) {
    if (o->target) { o->px += (o->target->px - o->px) * 0.1f; o->py += (o->target->py - o->py) * 0.1f; }
    o->hp -= (t & 3) == 0; if (o->hp < 0) o->hp = 100; return o->hp;
}
static int64_t upd_idle(Obj *o, int64_t t) { return o->state ^ t; }

void k_objs_init(Obj *o, int64_t count) {
    UpdFn fns[3] = { upd_walker, upd_chaser, upd_idle };
    for (int64_t i = 0; i < count; i++) {
        o[i].update = fns[i % 3]; o[i].next = (i + 1 < count) ? &o[i + 1] : 0;
        o[i].target = &o[(i * 7 + 3) % count]; o[i].hp = 50 + i % 50; o[i].state = (int32_t)i; o[i].px = (float)(i % 40); o[i].py = (float)(i % 13);
    }
}

uint64_t k_objs(Obj *o, int64_t frames) {
    uint64_t acc = 0;
    for (int64_t t = 0; t < frames; t++)
        for (Obj *p = o; p; p = p->next) acc = acc * 31 + (uint64_t)p->update(p, t);
    return acc;
}

uint64_t k_hash(uint64_t *table, int64_t size_pow2, int64_t ops) {
    uint64_t mask = (uint64_t)size_pow2 - 1, seed = 0x9E3779B97F4A7C15ull, found = 0;
    for (int64_t i = 0; i < (int64_t)size_pow2; i++) table[i] = 0;
    for (int64_t i = 0; i < ops; i++) {
        seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17;
        uint64_t key = (seed % 4096) | 1, h = (key * 0xFF51AFD7ED558CCDull) >> 20;
        for (;;) {
            uint64_t *slot = &table[h & mask];
            if (*slot == key) { found++; break; }
            if (*slot == 0) { *slot = key; break; }
            h++;
        }
    }
    return found ^ (seed << 1);
}

/* 4: llamadas con float/double como argumento y retorno (xmm0-3 entre funciones), abs y negacion */
typedef float (*FFn)(float, float, double);
__attribute__((noinline)) static float f_mix(float a, float b, double w) { return (float)(a * (1.0 - w) + b * w); }
__attribute__((noinline)) static float f_bounce(float a, float b, double w) { float d = a - b; return d < 0 ? -d * (float)w : d; }
__attribute__((noinline)) static double f_len(float x, float y) { return __builtin_sqrt((double)x * x + (double)y * y); }
uint64_t k_fcalls(float *v, int64_t count, int64_t steps) {
    static const FFn tab[2] = { f_mix, f_bounce };
    uint64_t h = 1469598103934665603ull;
    for (int64_t s = 0; s < steps; s++) {
        for (int64_t i = 1; i < count; i++) {
            float a = v[i - 1], b = v[i];
            float r = tab[(i + s) & 1](a, b, 0.25 + 0.001 * (double)(s & 7));
            double l = f_len(r, -a);
            v[i] = __builtin_fabsf(r) < 1000.0f ? (float)(l * 0.5) - r : -r * 0.001f;
            uint32_t u; __builtin_memcpy(&u, &v[i], 4); h = (h ^ u) * 1099511628211ull;
        }
    }
    return h;
}
