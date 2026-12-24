/* Capa Win32 minima (fase 4b). Sin cabeceras de Windows: todo pasa por os.h. Cada funcion tiene la firma del codigo traducido. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "win32mini.h"
#include "os.h"

#define W(n) static uint64_t w_##n(X64_P)
#define ARG(n) M64(rsp + 8 * (n))                  /* argumento n (desde 5) */
#define U32(v) ((uint32_t)(v))
#define P(a) ((void *)HP(a))
/* estado por hilo dentro del TEB del juego */
#define T_ERR  M32(H->teb + 0x68)
#define T_SLOT(i) M64(H->teb + 0x1480 + 8 * (i))   /* Tls* y Fls*: 64 huecos comunes */
#define T_YO   M64(H->teb + 0x1700)
#define T_COM  M32(H->teb + 0x1708)                 /* 0: sin iniciar, 1: MTA, 2: STA */
#define FALLA(e) do { T_ERR = (e); return 0; } while (0)
#define INVALIDO 0xFFFFFFFFFFFFFFFFull

/* ---------------- textos ---------------- */
static size_t largo16(const uint16_t *s) { size_t n = 0; while (s[n]) n++; return n; }
static size_t a_utf8(const uint16_t *s, size_t n, char *d, size_t dn) {       /* d NULL: solo cuenta */
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t c = s[i]; uint8_t b[4]; int m;
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < n && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (s[++i] - 0xDC00);
        else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
        if (c < 0x80) { b[0] = c; m = 1; } else if (c < 0x800) { b[0] = 0xC0 | c >> 6; b[1] = 0x80 | (c & 63); m = 2; }
        else if (c < 0x10000) { b[0] = 0xE0 | c >> 12; b[1] = 0x80 | (c >> 6 & 63); b[2] = 0x80 | (c & 63); m = 3; }
        else { b[0] = 0xF0 | c >> 18; b[1] = 0x80 | (c >> 12 & 63); b[2] = 0x80 | (c >> 6 & 63); b[3] = 0x80 | (c & 63); m = 4; }
        if (d) { if (k + m > dn) return (size_t)-1; memcpy(d + k, b, m); }
        k += m;
    }
    return k;
}
static size_t de_utf8(const uint8_t *s, size_t n, uint16_t *d, size_t dn) {
    size_t k = 0;
    for (size_t i = 0; i < n;) {
        uint32_t c = s[i++]; int m = c < 0x80 ? 0 : c >= 0xF8 ? -1 : c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : -1;
        if (m > 0) { c &= 0x3F >> m; while (m > 0 && i < n && (s[i] & 0xC0) == 0x80) { c = c << 6 | (s[i++] & 63); m--; } if (m) c = 0xFFFD; }
        else if (m < 0) c = 0xFFFD;
        int u = c >= 0x10000 ? 2 : 1;
        if (d) {
            if (k + u > dn) return (size_t)-1;
            if (u == 2) { d[k] = 0xD800 + ((c - 0x10000) >> 10); d[k + 1] = 0xDC00 + ((c - 0x10000) & 0x3FF); } else d[k] = c;
        }
        k += u;
    }
    return k;
}
static const uint16_t CP1252[32] = { 0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F,
    0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };
/* ruta del juego -> UTF-8 sin prefijo \\?\ */
static const char *ruta(uint64_t a, char *b, size_t n) {
    const uint16_t *s = P(a); size_t l = largo16(s);
    if (l > 4 && s[0] == '\\' && s[1] == '\\' && (s[2] == '?' || s[2] == '.') && s[3] == '\\') { s += 4; l -= 4; }
    size_t k = a_utf8(s, l, b, n - 1); b[k == (size_t)-1 ? 0 : k] = 0; return b;
}
static const char *corta(const char *r) { const char *q = strrchr(r, '\\'); return q ? q + 1 : r; }   /* al registro, sin carpetas del usuario */
W(MultiByteToWideChar) {   /* cp, flags, src, n, dst, dn */
    const uint8_t *s = P(r8); int n = (int32_t)r9, dn = (int32_t)ARG(6); uint16_t *d = P(ARG(5)); size_t k;
    if (!s || !n) FALLA(87);
    if (n < 0) n = (int)strlen((const char *)s) + 1;
    if (!dn) d = NULL;
    if (U32(rcx) == 65001) k = de_utf8(s, n, d, dn);
    else { k = n; if (d) { if (n > dn) FALLA(122); for (int i = 0; i < n; i++) d[i] = s[i] >= 0x80 && s[i] < 0xA0 ? CP1252[s[i] - 0x80] : s[i]; } }
    if (k == (size_t)-1) FALLA(122);
    return k;
}
W(WideCharToMultiByte) {   /* cp, flags, src, n, dst, dn, def, usado */
    const uint16_t *s = P(r8); int n = (int32_t)r9, dn = (int32_t)ARG(6); char *d = P(ARG(5)); size_t k;
    if (!s || !n) FALLA(87);
    if (n < 0) n = (int)largo16(s) + 1;
    if (!dn) d = NULL;
    if (U32(rcx) == 65001) k = a_utf8(s, n, d, dn);
    else {
        k = n;
        if (d) {
            if (n > dn) FALLA(122);
            for (int i = 0; i < n; i++) {
                int c = s[i] < 0x80 || (s[i] >= 0xA0 && s[i] < 0x100) ? s[i] : '?';
                if (c == '?' && s[i] != '?') for (int j = 0; j < 32; j++) if (CP1252[j] == s[i]) c = 0x80 + j;
                d[i] = (char)c;
            }
        }
    }
    if (k == (size_t)-1) FALLA(122);
    return k;
}
static uint16_t caja(uint16_t c, int mayus) {
    if (mayus) return (c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7) ? c - 32 : c == 0xFF ? 0x178 : c;
    return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) ? c + 32 : c;
}
static uint64_t mapea(struct x64_hilo *H, uint32_t fl, const uint16_t *s, int n, uint16_t *d, int dn) {
    if (n < 0) n = (int)largo16(s) + 1;
    if (!dn) return n;
    if (n > dn) FALLA(122);
    for (int i = 0; i < n; i++) d[i] = fl & 0x200 ? caja(s[i], 1) : fl & 0x100 ? caja(s[i], 0) : s[i];
    return n;
}
W(LCMapStringEx) { return mapea(H, U32(rdx), P(r8), (int32_t)r9, P(ARG(5)), (int32_t)ARG(6)); }
W(CompareStringW) {        /* lcid, flags, a, na, b, nb */
    const uint16_t *a = P(r8), *b = P(ARG(5)); int na = (int32_t)r9, nb = (int32_t)ARG(6), m = U32(rdx) & 1;
    if (na < 0) na = (int)largo16(a);
    if (nb < 0) nb = (int)largo16(b);
    for (int i = 0; i < na && i < nb; i++) { uint16_t x = m ? caja(a[i], 0) : a[i], y = m ? caja(b[i], 0) : b[i]; if (x != y) return x < y ? 1 : 3; }
    return na < nb ? 1 : na > nb ? 3 : 2;
}
W(GetStringTypeW) {        /* tipo, src, n, dst: solo CT_CTYPE1 */
    const uint16_t *s = P(rdx); int n = (int32_t)r8; uint16_t *d = P(r9);
    if (n < 0) n = (int)largo16(s) + 1;
    for (int i = 0; i < n; i++) {
        uint16_t c = s[i], t = 0x200;
        if (U32(rcx) != 1) { d[i] = 0; continue; }
        if (caja(c, 0) != c) t |= 0x101; else if (caja(c, 1) != c || c == 0xDF) t |= 0x102; else if (c >= 0x100) t |= 0x100;
        if (c >= '0' && c <= '9') t |= 0x84;
        if ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) t |= 0x80;
        if (c == ' ' || (c >= 9 && c <= 13) || c == 0xA0) t |= 8;
        if (c == ' ' || c == 9 || c == 0xA0) t |= 0x40;
        if (c < 32 || (c >= 0x7F && c < 0xA0)) t |= 0x20;
        if ((c > 32 && c < 0x7F && !(t & 0x104)) || (c > 0xA0 && c < 0x100 && !(t & 0x100))) t |= 0x10;
        d[i] = t;
    }
    return 1;
}
W(GetACP) { return 1252; }
W(IsValidCodePage) { return U32(rcx) == 1252 || U32(rcx) == 65001 || U32(rcx) == 20127 || U32(rcx) == 28591; }
W(GetCPInfo) { memset(P(rdx), 0, 20); M32(rdx) = U32(rcx) == 65001 ? 4 : 1; M8(rdx + 4) = '?'; return 1; }

/* ---------------- errores, datos por hilo ---------------- */
W(GetLastError) { return T_ERR; }
W(SetLastError) { T_ERR = U32(rcx); return 0; }
W(SetThreadErrorMode) { if (rdx) M32(rdx) = 0; return 1; }
static volatile uint32_t g_nslot; static uint64_t g_flscb[64];
W(FlsAlloc) { uint32_t k = __atomic_fetch_add(&g_nslot, 1, __ATOMIC_SEQ_CST); if (k >= 64) return 0xFFFFFFFFu; g_flscb[k] = rcx; return k; }
W(TlsAlloc) { return w_FlsAlloc(rsp, H, 0, 0, 0, 0, 0, 0, 0, 0); }
W(FlsGetValue) { if (U32(rcx) >= 64) FALLA(87); T_ERR = 0; return T_SLOT(U32(rcx)); }
W(FlsSetValue) { if (U32(rcx) >= 64) FALLA(87); T_SLOT(U32(rcx)) = rdx; return 1; }
W(FlsFree) { if (U32(rcx) < 64) g_flscb[U32(rcx)] = 0; return 1; }

/* ---------------- memoria: VirtualAlloc sobre un bloque unico ---------------- */
#define PAG 4096u
#define GRAN 65536u
static uint8_t *g_mem; static size_t g_mem_n; static os_cerrojo g_mem_l;
static uint32_t *g_gran;             /* por granulo de 64 KiB: 0 libre; n: inicio de una reserva de n granulos; ~0: continuacion */
static uint8_t *g_pag;               /* por pagina: 0 a cero y sin usar, 1 entregada, 2 usada y devuelta */
static size_t g_res, g_res_max, g_ent, g_ent_max; static uint32_t g_vigila;
#define BASE ((uint64_t)(uintptr_t)g_mem)
static int en_mem(uint64_t a) { return a - BASE < g_mem_n; }
/* w32_bloque_previo: el bloque ya lo dio quien cargo el .exe, con la imagen dentro; [fijo_o, +fijo_n) es la parte de la imagen
   que se queda (reserva permanente) y lo de antes (el codigo x64, que nadie lee) esta sucio de reubicaciones: se pone a cero al
   entregarlo. Asi el codigo x64 del juego no ocupa RAM aparte del GC. */
static uint8_t *g_pre; static size_t g_pre_n, g_fijo_o, g_fijo_n;
void w32_bloque_previo(void *p, size_t n, size_t fijo_o, size_t fijo_n) { g_pre = p; g_pre_n = n; g_fijo_o = fijo_o; g_fijo_n = fijo_n; }
static int es_fijo(uint64_t a) { return g_pre && a - BASE - g_fijo_o < g_fijo_n; }
static void entrega(size_t o, size_t n) {
    for (size_t p = o / PAG; p < (o + n + PAG - 1) / PAG; p++) if (g_pag[p] != 1) { if (g_pag[p] == 2) memset(g_mem + p * PAG, 0, PAG); g_pag[p] = 1; g_ent += PAG; }
    if (g_ent > g_ent_max) g_ent_max = g_ent;
}
static void devuelve(size_t o, size_t n) { for (size_t p = o / PAG; p < (o + n + PAG - 1) / PAG; p++) if (g_pag[p] == 1) { g_pag[p] = 2; g_ent -= PAG; } }
static uint64_t reserva(size_t n) {     /* n granulos seguidos, el primer hueco que valga */
    size_t tot = g_mem_n / GRAN, i = 0;
    while (i + n <= tot) {
        size_t k = 0; while (k < n && !g_gran[i + k]) k++;
        if (k == n) {
            g_gran[i] = (uint32_t)n; for (k = 1; k < n; k++) g_gran[i + k] = ~0u;
            g_res += n * GRAN; if (g_res > g_res_max) g_res_max = g_res;
            return BASE + i * GRAN;
        }
        i += k; i += g_gran[i];          /* aqui siempre empieza una reserva */
    }
    return 0;
}
W(VirtualAlloc) {          /* dir, tam, tipo, proteccion */
    uint32_t t = U32(r8); uint64_t r = 0;
    if (t & 0x80000) return rcx;                       /* MEM_RESET */
    if (t & 0x200000) { __atomic_fetch_add(&g_vigila, 1, __ATOMIC_RELAXED); FALLA(87); }   /* MEM_WRITE_WATCH: no existe en la Vita */
    if (!rdx) FALLA(87);
    os_cerrar(&g_mem_l);
    if (rcx && en_mem(rcx)) {                          /* entregar dentro de una reserva */
        size_t o = (size_t)(rcx - BASE), o0 = o & ~(size_t)(PAG - 1);
        if ((t & 0x1000) && g_gran[o / GRAN] && o + rdx <= g_mem_n) { entrega(o0, o + (size_t)rdx - o0); r = BASE + o0; }
    } else if (!rcx) {
        r = reserva((size_t)((rdx + GRAN - 1) / GRAN));
        if (r && (t & 0x1000)) entrega((size_t)(r - BASE), (size_t)rdx);
    }
    os_abrir(&g_mem_l);
    if (!rcx && (rdx >= 1u << 20 || !r)) bench_log("[capa] VirtualAlloc reserva %llu KiB (tipo 0x%X) -> %s\n", (unsigned long long)(rdx >> 10), t, r ? "bien" : "NO CABE");
    if (!r) FALLA(8);
    return r;
}
/* Censo del monton de .NET (CARRION_CENSO=1; lo llama tools/manual/m8DD430.c tras cada recoleccion pedida): objetos y bytes por clase.
   Cada segmento del GC empieza con {allocated, committed, reserved, used, mem}; los objetos van seguidos: EEType (+0 tam. de elemento, +4 tam. base), longitud en +8. */
struct censo { uint32_t rva, n; uint64_t b, lleno; };
static int censo_cmp(const void *a, const void *b) { uint64_t x = ((const struct censo *)a)->b, y = ((const struct censo *)b)->b; return x < y ? 1 : x > y ? -1 : 0; }
void w32_censo(const char *nota) {
    enum { NC = 8192 }; struct censo *c = calloc(NC, sizeof *c); uint64_t tot = 0, res = 0; unsigned seg = 0, cortes = 0, clases = 0;
    for (size_t i = 0; i < g_mem_n / GRAN; i++) {
        uint32_t n = g_gran[i]; if (!n || n == ~0u) continue;
        uint64_t s = BASE + i * GRAN, f = s + (uint64_t)n * GRAN; if (g_pag[i * (GRAN / PAG)] != 1 || (uint64_t)n * GRAN < 1u << 20) continue;
        uint64_t mem = M64(s + 32), com = M64(s + 8), rs = M64(s + 16); if (mem <= s || mem > s + 0x10000 || com > f || com < mem || rs > f || rs < com) continue;
        seg++; res += (uint64_t)n * GRAN; uint64_t o = mem, al = M64(s); if (al > com || al < mem) al = com;
        while (o + 24 <= com) {
            uint64_t ee = M64(o) & ~7ull; if (ee < g_img || ee - g_img > 0x4000000) { if (o < al) cortes++; break; }
            uint32_t es = M16(ee), bs = M32(ee + 4); uint64_t t = bs + (es ? (uint64_t)M32(o + 8) * es : 0); t = (t + 7) & ~7ull; if (t < 24 || o + t > com) { if (o < al) cortes++; break; }
            uint32_t r = (uint32_t)(ee - g_img), h = r * 2654435761u >> 19; while (c[h].n && c[h].rva != r) h = (h + 1) & (NC - 1);
            if (!c[h].n) clases++; c[h].rva = r; c[h].n++; c[h].b += t; tot += t; o += t;
        }
    }
    qsort(c, NC, sizeof *c, censo_cmp);
    bench_log("[censo] %s: %u segmentos, %u KiB reservados, %u KiB en objetos, %u clases, %u cortes\n", nota, seg, (unsigned)(res >> 10), (unsigned)(tot >> 10), clases, cortes);
    for (int i = 0; i < 60 && c[i].n; i++) bench_log("[censo]   %X %u %llu\n", c[i].rva, c[i].n, (unsigned long long)c[i].b);
    free(c);
}
W(VirtualFree) {
    if (!en_mem(rcx)) FALLA(487);
    size_t o = (size_t)(rcx - BASE); int ok = 1;
    os_cerrar(&g_mem_l);
    if (U32(r8) & 0x4000) { size_t o0 = o & ~(size_t)(PAG - 1); devuelve(o0, o + (size_t)rdx - o0); }
    else {
        size_t g = o / GRAN; uint32_t n = g_gran[g];
        if (!n || n == ~0u) ok = 0;
        else { devuelve(g * GRAN, (size_t)n * GRAN); memset(g_gran + g, 0, n * sizeof *g_gran); g_res -= (size_t)n * GRAN; }
    }
    os_abrir(&g_mem_l);
    if (!ok) FALLA(87);
    return 1;
}
W(VirtualProtect) {
    if (r9) M32(r9) = 4;
    if (U32(r8) & 0xF0) { os_ejecutable(P(rcx), (size_t)rdx); bench_log("[capa] thunks x64 ejecutables (%llu bytes)\n", (unsigned long long)rdx); }
    return 1;
}
W(VirtualQuery) {          /* MEMORY_BASIC_INFORMATION (48 bytes): el runtime solo quiere el principio de la pila */
    uint64_t lo = M64(H->teb + 0x10), hi = M64(H->teb + 0x08), b, n, p = rcx & ~(uint64_t)(PAG - 1);
    if (rcx >= lo && rcx < hi) { b = lo; n = hi - lo; }
    else if (en_mem(rcx) && !es_fijo(rcx)) { size_t g = (size_t)(rcx - BASE) / GRAN; while (g && g_gran[g] == ~0u) g--; b = BASE + g * GRAN; n = (uint64_t)(g_gran[g] ? g_gran[g] : 1) * GRAN; }
    else if (rcx - g_img < g_img_size) { b = g_img; n = g_img_size; }
    else FALLA(87);
    M64(rdx) = p; M64(rdx + 8) = b; M32(rdx + 16) = 4; M32(rdx + 20) = 0; M64(rdx + 24) = b + n - p; M32(rdx + 32) = 0x1000; M32(rdx + 36) = 4; M32(rdx + 40) = 0x20000; M32(rdx + 44) = 0;
    return 48;
}
W(GlobalMemoryStatusEx) {  /* MEMORYSTATUSEX (64 bytes) */
    uint64_t t = os_ram_total(), l = t > g_ent ? t - g_ent : 0;
    M32(rcx + 4) = (uint32_t)((t - l) * 100 / t); M64(rcx + 8) = t; M64(rcx + 16) = l; M64(rcx + 24) = t; M64(rcx + 32) = l;
    M64(rcx + 40) = g_mem_n; M64(rcx + 48) = g_mem_n - g_res; M64(rcx + 56) = 0; return 1;
}
W(GetWriteWatch) { if (ARG(5)) M64(ARG(5)) = 0; return 1; }
W(FlushProcessWriteBuffers) { os_barrera_global(); return 0; }
/* monticulos: cabecera de 16 bytes con el tamano */
static volatile uint64_t g_mon;
static uint64_t pide(uint64_t n, int cero) {
    uint64_t *p = cero ? calloc(1, (size_t)n + 16) : malloc((size_t)n + 16); if (!p) return 0;
    p[0] = n; __atomic_fetch_add(&g_mon, n, __ATOMIC_RELAXED); return (uint64_t)(uintptr_t)(p + 2);
}
static void suelta(uint64_t a) { if (!a) return; uint64_t *p = (uint64_t *)P(a) - 2; __atomic_fetch_sub(&g_mon, p[0], __ATOMIC_RELAXED); free(p); }
static uint64_t repide(uint64_t a, uint64_t n, int cero) {
    if (!a) return pide(n, cero);
    uint64_t v = ((uint64_t *)P(a))[-2], r = pide(n, cero); if (!r) return 0;
    memcpy(P(r), P(a), (size_t)(v < n ? v : n)); suelta(a); return r;
}
W(GetProcessHeap) { return 0x10000; }
W(HeapAlloc) { uint64_t r = pide(r8, U32(rdx) & 8); if (!r) FALLA(8); return r; }
W(HeapReAlloc) { if (U32(rdx) & 0x10) FALLA(8); uint64_t r = repide(r8, r9, U32(rdx) & 8); if (!r) FALLA(8); return r; }
W(HeapFree) { suelta(r8); return 1; }
W(HeapSize) { return r8 ? ((uint64_t *)P(r8))[-2] : 0; }
W(CoTaskMemAlloc) { return pide(rcx, 0); }
W(CoTaskMemRealloc) { return repide(rcx, rdx, 0); }
W(CoTaskMemFree) { suelta(rcx); return 0; }

/* ---------------- objetos y esperas ---------------- */
enum { O_EVENTO = 1, O_MUTEX, O_SEMAFORO, O_HILO, O_ARCHIVO, O_CONSOLA, O_OTRO };
struct obj {
    uint32_t magia; int tipo; volatile int refs;
    int senal, manual, tope;                 /* evento, semaforo, hilo acabado */
    struct obj *dueno; int veces;            /* mutex */
    void *hos; os_sem *sem, *arranque; int suspendido, prio; uint32_t id; uint64_t fn, arg;   /* hilo */
    void *f;                                 /* archivo */
    int corto;                               /* banco de sonido con el sonido apagado: se declara de 4 KiB (tam_dicho) */
    uint32_t l_n; uint64_t l_b, l_t; char *l_nom;   /* CARRION_LECTURAS: lecturas, bytes, tiempo (100 ns) y nombre */
};
#define MAGIA 0x4F424A31u
#define HND(o) ((uint64_t)(uintptr_t)(o))
#define SIEMPRE 0xFFFFFFFFu
struct espera { struct espera *sig; struct obj **o; int n, todos; struct obj *yo; uint64_t dir; int res; uint64_t t_aviso; uint32_t quien; };   /* n 0: espera a una direccion */
static os_cerrojo g_l; static struct espera *g_cola; static volatile int g_nobj;
/* esperas que duermen: [0] hilo principal, [1] los demas; tiempo dormido y retraso desde el aviso hasta despertar (100 ns) */
static uint32_t g_esp_principal, g_esp_n[2], g_desp_n[2]; static uint64_t g_esp_t[2], g_desp_t[2], g_desp_max[2];
static struct obj *nuevo(int tipo) { struct obj *o = calloc(1, sizeof *o); o->magia = MAGIA; o->tipo = tipo; o->refs = 1; __atomic_fetch_add(&g_nobj, 1, __ATOMIC_RELAXED); return o; }
static struct obj *yo(struct x64_hilo *H) {
    struct obj *o = P(T_YO);
    if (!o) { o = nuevo(O_HILO); o->refs = 1 << 20; o->sem = os_sem_crea(); o->id = os_hilo_id(); T_YO = HND(o); }   /* hilo principal o de una DLL */
    return o;
}
static struct obj *de(struct x64_hilo *H, uint64_t h) {
    if (h == (uint64_t)-2) return yo(H);
    if (h < 0x20000 || h == INVALIDO || (h & 7)) return NULL;
    struct obj *o = P(h); return o->magia == MAGIA ? o : NULL;
}
static void coge(struct obj *o) { __atomic_fetch_add(&o->refs, 1, __ATOMIC_RELAXED); }
/* CARRION_LECTURAS=1: al cerrar cada archivo, cuanto se leyo de el y cuanto tardo (y el total del juego hasta ahi) */
static uint64_t g_lec_b, g_lec_t; static uint32_t g_lec_n;
static void lecturas_fin(struct obj *o) {
    if (!o->l_nom) return;
    uint64_t b = __atomic_add_fetch(&g_lec_b, o->l_b, __ATOMIC_RELAXED), t = __atomic_add_fetch(&g_lec_t, o->l_t, __ATOMIC_RELAXED); uint32_t n = __atomic_add_fetch(&g_lec_n, o->l_n, __ATOMIC_RELAXED);
    bench_log("[lee] %s: %u lecturas, %u KiB, %u ms; total %u lecturas, %u KiB, %u ms\n", o->l_nom, o->l_n, (unsigned)(o->l_b >> 10), (unsigned)(o->l_t / 10000), n, (unsigned)(b >> 10), (unsigned)(t / 10000));
    free(o->l_nom);
}
static void deja(struct obj *o) {
    if (__atomic_sub_fetch(&o->refs, 1, __ATOMIC_ACQ_REL)) return;
    if (o->tipo == O_ARCHIVO) { lecturas_fin(o); os_cierra(o->f); }
    if (o->sem) os_sem_borra(o->sem);
    if (o->arranque) os_sem_borra(o->arranque);
    o->magia = 0; __atomic_fetch_sub(&g_nobj, 1, __ATOMIC_RELAXED); free(o);
}
static int lista(struct obj *o, struct obj *y) { return o->tipo == O_MUTEX ? !o->dueno || o->dueno == y : o->senal > 0; }
static void toma(struct obj *o, struct obj *y) {
    if (o->tipo == O_MUTEX) { o->dueno = y; o->veces++; }
    else if (o->tipo == O_SEMAFORO) o->senal--;
    else if (o->tipo == O_EVENTO && !o->manual) o->senal = 0;
}
static int intenta(struct espera *w) {
    if (w->todos) {
        for (int i = 0; i < w->n; i++) if (!lista(w->o[i], w->yo)) return 0;
        for (int i = 0; i < w->n; i++) toma(w->o[i], w->yo);
        w->res = 0; return 1;
    }
    for (int i = 0; i < w->n; i++) if (lista(w->o[i], w->yo)) { toma(w->o[i], w->yo); w->res = i; return 1; }
    return 0;
}
/* CARRION_CAOS=n: uno de cada n pasos por esperas, avisos y cerrojos cede el turno o duerme 1 ms, para sacar a la luz carreras */
static uint32_t g_caos;
static void caos(void) {
    static volatile uint32_t sem = 2463534242u; if (!g_caos) return;
    uint32_t x = __atomic_fetch_add(&sem, 0x9E3779B9u, __ATOMIC_RELAXED); x ^= x >> 16; x *= 0x45D9F3Bu; x ^= x >> 15;
    if (x % g_caos == 0) { if (x >> 28) os_cede(); else os_duerme(1); }
}
static void encola(struct espera *w) { struct espera **p = &g_cola; while (*p) p = &(*p)->sig; w->sig = NULL; *p = w; }
static void avisa(void) {           /* con g_l cerrado: algun objeto cambio */
    for (struct espera **p = &g_cola; *p;) {
        struct espera *w = *p;
        if (w->n && intenta(w)) { os_sem *s = w->yo->sem; *p = w->sig; w->t_aviso = os_reloj(); w->quien = os_hilo_id(); os_sem_sube(s); } else p = &w->sig;
    }
}
static void avisa_dir(uint64_t dir, int todos) {
    for (struct espera **p = &g_cola; *p;) {
        struct espera *w = *p;
        if (!w->n && w->dir == dir) { os_sem *s = w->yo->sem; *p = w->sig; w->res = 0; os_sem_sube(s); if (!todos) return; } else p = &w->sig;
    }
}
/* w ya encolada y g_l abierto. -1: tiempo agotado */
static int aguarda(struct espera *w, uint32_t ms) {
    if (os_sem_baja(w->yo->sem, ms)) return w->res;
    os_cerrar(&g_l);
    if (w->res < 0) { for (struct espera **p = &g_cola; *p; p = &(*p)->sig) if (*p == w) { *p = w->sig; break; } os_abrir(&g_l); return -1; }
    os_abrir(&g_l); os_sem_baja(w->yo->sem, SIEMPRE); return w->res;      /* llego justo al agotarse */
}
/* detalle de las esperas del hilo principal: quien la pide (rva con CARRION_MUESTRA), objeto, plazo, quien despierta */
#ifdef __vita__
extern volatile uint32_t x64_rva_actual;
#else
static volatile uint32_t x64_rva_actual;   /* en el arnes de PC no hay muestreador */
#endif
struct det_esp { uint32_t rva, ms, quien, n, agot; int tipo, nobj; void *o0; uint64_t t; };
static struct det_esp g_det[24]; static int g_ndet;
static void det_apunta(struct espera *w, uint32_t ms, uint64_t t, int r) {
    uint32_t rva = x64_rva_actual, q = r < 0 ? 0 : w->quien; int i;
    for (i = 0; i < g_ndet; i++) if (g_det[i].rva == rva && g_det[i].o0 == w->o[0] && g_det[i].ms == ms && g_det[i].quien == q) break;
    if (i == g_ndet) { if (g_ndet == 24) return; g_ndet++; g_det[i] = (struct det_esp){ rva, ms, q, 0, 0, w->o[0]->tipo, w->n, w->o[0], 0 }; }
    g_det[i].n++; g_det[i].t += t; if (r < 0) g_det[i].agot++;
}
static uint32_t espera(struct x64_hilo *H, uint32_t n, const uint64_t *hs, int todos, uint32_t ms) {
    caos();
    struct obj *o[64]; if (n < 1 || n > 64) { T_ERR = 87; return 0xFFFFFFFFu; }
    for (uint32_t i = 0; i < n; i++) { o[i] = de(H, hs[i]); if (!o[i]) { bench_log("[capa] espera con handle invalido 0x%llX\n", (unsigned long long)hs[i]); T_ERR = 6; return 0xFFFFFFFFu; } }
    struct espera w = { NULL, o, (int)n, todos, yo(H), 0, -1, 0, 0 };
    os_cerrar(&g_l);
    if (intenta(&w)) { os_abrir(&g_l); return (uint32_t)w.res; }
    if (!ms) { os_abrir(&g_l); return 0x102; }
    for (uint32_t i = 0; i < n; i++) coge(o[i]);
    encola(&w); os_abrir(&g_l);
    uint64_t t0 = os_reloj(); int r = aguarda(&w, ms); uint64_t t1 = os_reloj();
    { int k = w.yo->id == g_esp_principal ? 0 : 1; g_esp_n[k]++; g_esp_t[k] += t1 - t0; if (!k) det_apunta(&w, ms, t1 - t0, r); if (w.t_aviso && t1 > w.t_aviso) { uint64_t d = t1 - w.t_aviso; g_desp_n[k]++; g_desp_t[k] += d; if (d > g_desp_max[k]) g_desp_max[k] = d; } }
    for (uint32_t i = 0; i < n; i++) deja(o[i]);
    return r < 0 ? 0x102 : (uint32_t)r;
}
W(CloseHandle) { struct obj *o = rcx == (uint64_t)-2 ? NULL : de(H, rcx); if (!o) FALLA(6); if (o->tipo != O_CONSOLA) deja(o); return 1; }
W(DuplicateHandle) { struct obj *o = de(H, rdx); if (!o) FALLA(6); coge(o); M64(r9) = HND(o); return 1; }
W(CreateEventW) { struct obj *o = nuevo(O_EVENTO); o->manual = U32(rdx) != 0; o->senal = U32(r8) != 0; T_ERR = 0; return HND(o); }
W(CreateEventExW) { struct obj *o = nuevo(O_EVENTO); o->manual = U32(r8) & 1; o->senal = U32(r8) >> 1 & 1; T_ERR = 0; return HND(o); }
W(SetEvent) { struct obj *o = de(H, rcx); if (!o) FALLA(6); caos(); os_cerrar(&g_l); o->senal = 1; avisa(); os_abrir(&g_l); caos(); return 1; }
W(ResetEvent) { struct obj *o = de(H, rcx); if (!o) FALLA(6); os_cerrar(&g_l); o->senal = 0; os_abrir(&g_l); return 1; }
W(CreateMutexExW) { struct obj *o = nuevo(O_MUTEX); if (U32(r8) & 1) { o->dueno = yo(H); o->veces = 1; } T_ERR = 0; return HND(o); }
W(ReleaseMutex) {
    struct obj *o = de(H, rcx), *y = yo(H); if (!o) FALLA(6);
    os_cerrar(&g_l); int ok = o->dueno == y; if (ok && !--o->veces) { o->dueno = NULL; avisa(); } os_abrir(&g_l);
    if (!ok) FALLA(288);
    return 1;
}
W(CreateSemaphoreExW) { struct obj *o = nuevo(O_SEMAFORO); o->senal = (int32_t)rdx; o->tope = (int32_t)r8; T_ERR = 0; return HND(o); }
W(ReleaseSemaphore) {
    struct obj *o = de(H, rcx); if (!o) FALLA(6);
    os_cerrar(&g_l); int v = o->senal, ok = (int64_t)v + (int32_t)rdx <= o->tope; if (ok) { o->senal += (int32_t)rdx; avisa(); } os_abrir(&g_l);
    if (!ok) FALLA(298);
    if (r8) M32(r8) = v;
    return 1;
}
W(WaitForSingleObject) { return espera(H, 1, &rcx, 0, U32(rdx)); }
W(WaitForMultipleObjectsEx) { return espera(H, U32(rcx), P(rdx), U32(r8) != 0, U32(r9)); }
W(CoWaitForMultipleHandles) {   /* flags, ms, n, handles, &indice */
    uint32_t r = espera(H, U32(r8), P(r9), U32(rcx) & 1, U32(rdx));
    if (r == 0x102) return 0x80010115u;
    if (r == 0xFFFFFFFFu) return 0x80070006u;
    M32(ARG(5)) = r; return 0;
}
/* seccion critica en la estructura del juego (40 bytes): +8 estado (0 libre, 1 tomada, 2 con espera), +12 veces, +16 dueno */
static void cs_entra(struct x64_hilo *H, uint64_t c) {
    uint64_t y = HND(yo(H)); int32_t *e = P(c + 8); int32_t z = 0;
    if (__atomic_load_n((uint64_t *)P(c + 16), __ATOMIC_RELAXED) == y) { M32(c + 12)++; return; }
    if (!__atomic_compare_exchange_n(e, &z, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
        for (;;) {
            os_cerrar(&g_l);
            if (!__atomic_exchange_n(e, 2, __ATOMIC_ACQUIRE)) { os_abrir(&g_l); break; }
            struct espera w = { NULL, NULL, 0, 0, yo(H), c, -1 }; encola(&w); os_abrir(&g_l); aguarda(&w, SIEMPRE);
        }
    __atomic_store_n((uint64_t *)P(c + 16), y, __ATOMIC_RELAXED); M32(c + 12) = 1;
}
static void cs_sale(uint64_t c) {
    if (--M32(c + 12)) return;
    __atomic_store_n((uint64_t *)P(c + 16), 0, __ATOMIC_RELAXED);
    if (__atomic_exchange_n((int32_t *)P(c + 8), 0, __ATOMIC_RELEASE) == 2) { os_cerrar(&g_l); avisa_dir(c, 0); os_abrir(&g_l); }
}
W(InitializeCriticalSection) { memset(P(rcx), 0, 40); return 1; }
W(EnterCriticalSection) { cs_entra(H, rcx); caos(); return 0; }
W(LeaveCriticalSection) { caos(); cs_sale(rcx); return 0; }
W(SleepConditionVariableCS) {
    struct espera w = { NULL, NULL, 0, 0, yo(H), rcx, -1 };
    os_cerrar(&g_l); encola(&w); os_abrir(&g_l);
    caos(); cs_sale(rdx); int r = aguarda(&w, U32(r8)); cs_entra(H, rdx);
    if (r < 0) FALLA(1460);
    return 1;
}
W(WakeAllConditionVariable) { os_cerrar(&g_l); avisa_dir(rcx, 1); os_abrir(&g_l); return 0; }
W(WakeConditionVariable) { os_cerrar(&g_l); avisa_dir(rcx, 0); os_abrir(&g_l); return 0; }
W(InitializeConditionVariable) { M64(rcx) = 0; return 0; }
W(InitializeSListHead) { memset(P(rcx), 0, 16); return 0; }

/* ---------------- hilos ---------------- */
static void hilo_c(void *p) {
    struct obj *o = p;
    if (o->arranque) os_sem_baja(o->arranque, SIEMPRE);
    o->id = os_hilo_id(); if (o->prio) os_hilo_prioridad(NULL, o->prio);
    struct x64_hilo *H = anfitrion_hilo(); T_YO = HND(o);
    anfitrion_ejecuta(o->fn, o->arg);
    for (int i = 0; i < 64; i++) { uint64_t v = T_SLOT(i); if (v && g_flscb[i]) { T_SLOT(i) = 0; anfitrion_ejecuta(g_flscb[i], v); } }   /* el runtime da de baja el hilo */
    os_cerrar(&g_l); o->senal = 1; avisa(); os_abrir(&g_l);
    deja(o);
}
W(CreateThread) {          /* sa, pila, fn, arg, flags, &id */
    struct obj *o = nuevo(O_HILO); o->refs = 2; o->sem = os_sem_crea(); o->fn = r8; o->arg = r9;
    if (U32(ARG(5)) & 4) { o->arranque = os_sem_crea(); o->suspendido = 1; }
    o->hos = os_hilo_crea(hilo_c, o);
    bench_log("[capa] hilo rva 0x%llX%s\n", (unsigned long long)(r8 - g_img), o->hos ? "" : " NO CREADO");
    if (!o->hos) { o->refs = 1; deja(o); FALLA(8); }
    if (ARG(6)) M32(ARG(6)) = o->id;
    return HND(o);
}
W(ResumeThread) {
    struct obj *o = de(H, rcx); if (!o) { T_ERR = 6; return 0xFFFFFFFFu; }
    if (__atomic_exchange_n(&o->suspendido, 0, __ATOMIC_SEQ_CST)) { os_sem_sube(o->arranque); return 1; }
    return 0;
}
W(SuspendThread) { T_ERR = 5; return 0xFFFFFFFFu; }       /* en la Vita no existe: el GC espera a que cada hilo pare solo (FASE4.md) */
W(GetThreadContext) { FALLA(5); }
W(SetThreadPriority) { struct obj *o = de(H, rcx); if (!o) FALLA(6); o->prio = (int32_t)rdx; if (o->hos || o == yo(H)) os_hilo_prioridad(o->hos, o->prio); return 1; }
W(GetThreadPriority) { struct obj *o = de(H, rcx); if (!o) { T_ERR = 6; return 0x7FFFFFFF; } return U32(o->prio); }
W(GetCurrentThread) { return (uint64_t)-2; }
W(GetCurrentThreadId) { return os_hilo_id(); }
W(GetCurrentProcess) { return INVALIDO; }
W(GetCurrentProcessId) { return 1000; }
W(SwitchToThread) { caos(); os_cede(); return 1; }
W(Sleep) { if (U32(rcx)) os_duerme(U32(rcx)); else os_cede(); return 0; }

/* ---------------- tiempo ---------------- */
W(QueryPerformanceCounter) { M64(rcx) = os_reloj(); return 1; }
W(QueryPerformanceFrequency) { M64(rcx) = 10000000; return 1; }
W(GetTickCount) { return U32(os_reloj() / 10000); }
W(GetTickCount64) { return os_reloj() / 10000; }
W(GetSystemTimeAsFileTime) { M64(rcx) = os_fecha(); return 0; }
W(FileTimeToSystemTime) {
    uint64_t t = M64(rcx) / 10000, s = t / 1000; int64_t d = (int64_t)(s / 86400); uint16_t *o = P(rdx);     /* d: dias desde 1601 (lunes) */
    int64_t z = d - 134774 + 719468, era = z / 146097; uint32_t doe = (uint32_t)(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153, m = mp < 10 ? mp + 3 : mp - 9;
    o[0] = (uint16_t)(yoe + era * 400 + (m <= 2)); o[1] = m; o[2] = (uint16_t)((d + 1) % 7); o[3] = doy - (153 * mp + 2) / 5 + 1;
    o[4] = s / 3600 % 24; o[5] = s / 60 % 60; o[6] = s % 60; o[7] = t % 1000; return 1;
}
W(GetTimeZoneInformation) { memset(P(rcx), 0, 172); M32(rcx) = (uint32_t)os_desfase_min(); return 0; }
W(GetDynamicTimeZoneInformation) { memset(P(rcx), 0, 432); M32(rcx) = (uint32_t)os_desfase_min(); return 0; }   /* TIME_ZONE_INFORMATION + nombre de clave + 1: sin horario de verano */
/* registro de Windows: no hay; .NET lo lee para las zonas horarias y sigue sin el (hora local = la de GetTimeZoneInformation) */
W(RegOpenKeyExW) { uint64_t ph = ARG(5); if (ph) M64(ph) = 0; return 2; }   /* ERROR_FILE_NOT_FOUND */
W(RegCloseKey) { return 0; }
W(RegQueryValueExW) { return 2; }
W(RegEnumKeyExW) { return 259; }   /* ERROR_NO_MORE_ITEMS */

/* ---------------- archivos ---------------- */
static struct obj *g_std[3];
W(GetStdHandle) { int k = -10 - (int32_t)rcx; if (k < 0 || k > 2) { T_ERR = 6; return INVALIDO; } return HND(g_std[k]); }
W(GetFileType) { struct obj *o = de(H, rcx); T_ERR = 0; if (!o) FALLA(6); return o->tipo == O_ARCHIVO ? 1 : o->tipo == O_CONSOLA ? 3 : 0; }
/* Con CARRION_SINSONIDO el juego lee enteros MasterBank.bank y Sounds.bank (94 MiB, ~8 s en la Vita) para un FMOD mudo que no los mira.
   Se le dice que miden 4 KiB y solo lee eso. Con sonido no cambia nada. CARRION_BANCOS=1: leerlos enteros igualmente. */
static int banco_mudo(const char *r) {
    static int mudo = -1; if (mudo < 0) { char v[8]; mudo = os_entorno("CARRION_SINSONIDO", v, sizeof v) > 0 && !(os_entorno("CARRION_BANCOS", v, sizeof v) > 0 && v[0] == '1'); }
    size_t k = strlen(r); return mudo && k > 5 && !strcmp(r + k - 5, ".bank");
}
static uint64_t tam_dicho(struct obj *o, uint64_t t) { return o->corto && t > 4096 ? 4096 : t; }
W(CreateFileW) {           /* ruta, acceso, compartir, sa, disposicion, flags, plantilla */
    char b[1024]; uint32_t a = U32(rdx), d = U32(ARG(5)); int e, m = 0;
    if (a & 0x90000001u) m |= OS_LEER;
    if (a & 0x50000006u) m |= OS_ESCRIBIR;
    if (d == 1) m |= OS_CREAR | OS_EXCLUSIVO;
    if (d == 2) m |= OS_CREAR | OS_VACIAR;
    if (d == 4) m |= OS_CREAR;
    if (d == 5) m |= OS_VACIAR;
    ruta(rcx, b, sizeof b);
    {   /* CARRION_SUSTITUYE=final=ruta: solo pruebas, abre otro archivo cuando la ruta acaba asi (p. ej. un nivel recortado) */
        static char sus[600]; static int ns = -1; if (ns < 0) ns = os_entorno("CARRION_SUSTITUYE", sus, sizeof sus);
        char *ig = ns > 0 ? strchr(sus, '=') : NULL; size_t lf = ig ? (size_t)(ig - sus) : 0, lb = strlen(b);
        if (ig && lb >= lf && !memcmp(b + lb - lf, sus, lf) && strlen(ig + 1) < sizeof b) { bench_log("[capa] sustituye %s\n", corta(b)); strcpy(b, ig + 1); }
    }
    void *f = os_abre(b, m, &e); T_ERR = (uint32_t)e;
    if (!f) { bench_log("[capa] no abre \"%s\": error %d\n", corta(b), e); return INVALIDO; }
    struct obj *o = nuevo(O_ARCHIVO); o->f = f; if (!(m & OS_ESCRIBIR) && banco_mudo(b)) { o->corto = 1; bench_log("[capa] sin sonido: no se lee el banco %s\n", corta(b)); }
    { static int lec = -1; if (lec < 0) { char v[8]; lec = os_entorno("CARRION_LECTURAS", v, sizeof v) > 0 && v[0] == '1'; } if (lec) { size_t k = strlen(b); o->l_nom = malloc(80); snprintf(o->l_nom, 80, "%s", k > 60 ? b + k - 60 : b); } }
    return HND(o);
}
#define ARCH(v) struct obj *v = de(H, rcx); if (!v) FALLA(6)
static void ov_mueve(struct obj *o, uint64_t ov) { if (ov) os_mueve(o->f, (int64_t)M64(ov + 16), 0); }
W(ReadFile) {              /* h, buf, n, &leidos, overlapped */
    ARCH(o);
    if (o->tipo != O_ARCHIVO) { if (r9) M32(r9) = 0; return 1; }
    uint64_t t = o->l_nom ? os_reloj() : 0;
    ov_mueve(o, ARG(5)); int64_t r = os_lee(o->f, P(rdx), U32(r8)); if (r < 0) FALLA(30);
    if (o->l_nom) { o->l_t += os_reloj() - t; o->l_n++; o->l_b += (uint64_t)r; }
    if (r9) M32(r9) = (uint32_t)r;
    return 1;
}
W(WriteFile) {
    ARCH(o); int64_t r = U32(r8);
    if (o->tipo == O_ARCHIVO) { ov_mueve(o, ARG(5)); r = os_escribe(o->f, P(rdx), U32(r8)); } else os_consola(P(rdx), U32(r8));
    if (r < 0) FALLA(29);
    if (r9) M32(r9) = (uint32_t)r;
    return 1;
}
W(WriteConsoleW) { if (r9) M32(r9) = U32(r8); return 1; }
W(SetFilePointerEx) { ARCH(o); if (o->tipo != O_ARCHIVO) FALLA(6); int64_t r = os_mueve(o->f, (int64_t)rdx, (int)U32(r9)); if (r < 0) FALLA(131); if (r8) M64(r8) = (uint64_t)r; return 1; }
W(SetEndOfFile) { ARCH(o); if (o->tipo != O_ARCHIVO) FALLA(6); int e = os_recorta(o->f); if (e) FALLA(e); return 1; }
W(FlushFileBuffers) { ARCH(o); if (o->tipo == O_ARCHIVO) os_vuelca(o->f); return 1; }
W(GetFileSizeEx) { ARCH(o); struct os_info i; if (o->tipo != O_ARCHIVO || os_info_abierto(o->f, &i)) FALLA(6); M64(rdx) = tam_dicho(o, i.tam); return 1; }
#define ATRIB(i) ((i).carpeta ? 0x10u : 0x80u)
W(GetFileInformationByHandleEx) {
    ARCH(o); struct os_info i; if (o->tipo != O_ARCHIVO || os_info_abierto(o->f, &i)) FALLA(6);
    i.tam = tam_dicho(o, i.tam);
    if (U32(rdx) == 1 && U32(r9) >= 24) { M64(r8) = (i.tam + 4095) & ~4095ull; M64(r8 + 8) = i.tam; M32(r8 + 16) = 1; M8(r8 + 20) = 0; M8(r8 + 21) = (uint8_t)i.carpeta; return 1; }
    if (!U32(rdx) && U32(r9) >= 40) { M64(r8) = i.creado; M64(r8 + 8) = i.usado; M64(r8 + 16) = M64(r8 + 24) = i.escrito; M32(r8 + 32) = ATRIB(i); return 1; }
    bench_log("[capa] FALTA GetFileInformationByHandleEx clase %u\n", U32(rdx)); FALLA(87);
}
W(GetFileAttributesExW) {
    char b[1024]; struct os_info i; int e = os_info_ruta(ruta(rcx, b, sizeof b), &i); if (e) FALLA(e);
    M32(r8) = ATRIB(i); M64(r8 + 4) = i.creado; M64(r8 + 12) = i.usado; M64(r8 + 20) = i.escrito; M32(r8 + 28) = (uint32_t)(i.tam >> 32); M32(r8 + 32) = (uint32_t)i.tam; return 1;
}
W(DeleteFileW) { char b[1024]; int e = os_borra(ruta(rcx, b, sizeof b), 0); if (e) FALLA(e); return 1; }
W(RemoveDirectoryW) { char b[1024]; int e = os_borra(ruta(rcx, b, sizeof b), 1); if (e) FALLA(e); return 1; }
W(CreateDirectoryW) { char b[1024]; int e = os_crea_carpeta(ruta(rcx, b, sizeof b)); if (e) FALLA(e); return 1; }
W(MoveFileExW) { char b[1024], c[1024]; int e = os_renombra(ruta(rcx, b, sizeof b), ruta(rdx, c, sizeof c), U32(r8) & 1); if (e) FALLA(e); return 1; }
W(GetFullPathNameW) {      /* ruta, n, buf, &nombre. Devuelve caracteres sin el 0, o los que hacen falta con el 0 */
    const uint16_t *s = P(rcx); uint16_t t[2100], c16[1024]; size_t k = 0, n = largo16(s); char cd[1024];
    if (!n) FALLA(161);
    if (n > 1000) FALLA(206);
    #define BARRA(c) ((c) == '\\' || (c) == '/')
    int unidad = n > 1 && s[1] == ':', raiz = BARRA(s[0]);
    if (raiz && n > 1 && BARRA(s[1])) { memcpy(t, s, n * 2); k = n; }         /* UNC o \\?\: tal cual */
    else {
        if (unidad) { t[0] = s[0]; t[1] = ':'; k = 2; s += 2; n -= 2; }
        else { os_dir_actual(cd, sizeof cd); size_t c = de_utf8((uint8_t *)cd, strlen(cd), c16, 1023); if (c > 1023) FALLA(206); if (raiz) c = 2; memcpy(t, c16, c * 2); k = c; }
        if (k > 2 && t[k - 1] == '\\') k--;
        for (size_t i = 0, j; i < n; i = j) {
            while (i < n && BARRA(s[i])) i++;
            for (j = i; j < n && !BARRA(s[j]);) j++;
            size_t l = j - i;
            if (!l || (l == 1 && s[i] == '.')) continue;
            if (l == 2 && s[i] == '.' && s[i + 1] == '.') { while (k > 2 && t[k - 1] != '\\') k--; if (k > 2) k--; continue; }
            t[k++] = '\\'; memcpy(t + k, s + i, l * 2); k += l; while (t[k - 1] == ' ' || t[k - 1] == '.') k--;
        }
        if (k == 2 || (n && BARRA(s[n - 1]) && t[k - 1] != '\\')) t[k++] = '\\';
    }
    if (k + 1 > U32(rdx)) return k + 1;
    memcpy(P(r8), t, k * 2); ((uint16_t *)P(r8))[k] = 0;
    if (r9) { size_t q = k; while (q && t[q - 1] != '\\') q--; M64(r9) = q < k ? r8 + q * 2 : 0; }
    return k;
}
W(SetCurrentDirectoryW) { char b[1024]; int e = os_cambia_dir(ruta(rcx, b, sizeof b)); if (e) FALLA(e); return 1; }
W(GetCurrentDirectoryW) {
    char b[1024]; uint16_t t[1024]; os_dir_actual(b, sizeof b); size_t k = de_utf8((uint8_t *)b, strlen(b), t, 1023); if (k > 1023) FALLA(206);
    t[k] = 0; if (k + 1 > U32(rcx)) return k + 1;
    memcpy(P(rdx), t, k * 2 + 2); return k;
}
W(SHGetKnownFolderPath) {  /* guid, flags, token, &ruta */
    char b[1024]; int e = os_carpeta(P(rcx), b, sizeof b); M64(r9) = 0;
    if (e) { bench_log("[capa] carpeta conocida %08X: error 0x%X\n", M32(rcx), e); return U32(e); }
    size_t n = strlen(b); uint64_t p = pide((n + 1) * 2, 1); de_utf8((uint8_t *)b, n, P(p), n); M64(r9) = p; return 0;
}

/* ---------------- proceso, modulos, entorno ---------------- */
static uint16_t g_exe[1024]; static const uint16_t *g_cmdw; static char g_cmda[4096];
static uint64_t g_zona;
#define N_ZONA 4096                  /* direcciones ficticias de funcion, 16 bytes cada una; detras, las de modulo */
#define MOD(k) (g_zona + (uint64_t)(N_ZONA + 16 + (k)) * 16)
static const char *const SISTEMA[] = { "kernel32", "kernelbase", "ntdll", "user32", "advapi32", "ole32", "shell32", "bcrypt", "oleaut32", "version", "psapi", NULL };
static uint64_t modulo_sistema(const char *nom) {
    char b[300]; const char *q = corta(nom); size_t n = 0;
    for (; q[n] && n < 299; n++) b[n] = (char)(q[n] >= 'A' && q[n] <= 'Z' ? q[n] + 32 : q[n]);
    b[n] = 0; if (n > 4 && !strcmp(b + n - 4, ".dll")) b[n - 4] = 0;
    for (int i = 0; SISTEMA[i]; i++) if (!strcmp(b, SISTEMA[i])) return MOD(i);
    return !strncmp(b, "api-ms-", 7) || !strncmp(b, "ext-ms-", 7) ? MOD(15) : 0;
}
static uint64_t carga(struct x64_hilo *H, const char *nom, int solo_ya) {
    uint64_t m = modulo_sistema(nom); T_ERR = 0; if (m) return m;
    if (!solo_ya) m = HND(os_dl_abre(nom));
    bench_log("[capa] biblioteca \"%s\" -> %s\n", corta(nom), m ? "real" : "no");
    if (!m) T_ERR = 126;
    return m;
}
W(LoadLibraryExW) { char b[1024]; return carga(H, ruta(rcx, b, sizeof b), 0); }
W(LoadLibraryA) { return carga(H, P(rcx), 0); }
W(GetModuleHandleW) { char b[1024]; return rcx ? carga(H, ruta(rcx, b, sizeof b), 1) : g_img; }
W(GetModuleHandleExW) {    /* flags, nombre o direccion, &modulo */
    uint64_t m = !rdx || ((U32(rcx) & 4) && rdx - g_img < g_img_size) ? g_img : 0; char b[1024];
    if (!m && !(U32(rcx) & 4)) m = carga(H, ruta(rdx, b, sizeof b), 1);
    if (r8) M64(r8) = m;
    if (!m) FALLA(126);
    return 1;
}
W(GetModuleFileNameW) {
    size_t n = largo16(g_exe), c = U32(r8); if (!c) return 0;
    if (n >= c) { n = c - 1; T_ERR = 122; }
    memcpy(P(rdx), g_exe, n * 2); ((uint16_t *)P(rdx))[n] = 0; return n;
}
W(GetProcAddress) {
    if (!(rdx >> 16)) FALLA(127);
    if (rcx >= MOD(0) && rcx <= MOD(15)) {
        uint64_t a = w32_direccion(P(rdx)); size_t l = strlen(P(rdx));
        if (!a) { if (l < 2 || strcmp((char *)P(rdx) + l - 2, "WW")) bench_log("[capa] FALTA por GetProcAddress: %s\n", (char *)P(rdx)); FALLA(127); }   /* .NET prueba antes NombreW */
        return a;
    }
    uint64_t a = HND(os_dl_busca(P(rcx), P(rdx))); if (!a) T_ERR = 127;
    return a;
}
W(GetCommandLineW) { return HND(g_cmdw); }
W(GetCommandLineA) { return HND(g_cmda); }
W(GetStartupInfoW) { memset(P(rcx), 0, 104); M32(rcx) = 104; return 0; }
W(GetEnvironmentVariableW) {
    char nom[256], v[4096]; uint16_t t[4096]; ruta(rcx, nom, sizeof nom); int r = os_entorno(nom, v, sizeof v);
    bench_log("[capa] variable de entorno %s: %s\n", nom, r < 0 ? "no" : "si");
    if (r < 0) FALLA(203);
    size_t k = de_utf8((uint8_t *)v, r, t, 4095); t[k] = 0; T_ERR = 0; if (k + 1 > U32(r8)) return k + 1;
    memcpy(P(rdx), t, k * 2 + 2); return k;
}
W(GetEnvironmentStringsW) { static const uint16_t vacio[4]; return HND(vacio); }
W(si) { return 1; }                                 /* respuestas fijas */
W(no) { return 0; }
W(GetSystemInfo) {
    memset(P(rcx), 0, 48); M16(rcx) = 9; M32(rcx + 4) = PAG; M64(rcx + 8) = 0x10000; M64(rcx + 16) = 0x7FFFFFFEFFFFull;
    M64(rcx + 24) = (1ull << os_nucleos()) - 1; M32(rcx + 32) = (uint32_t)os_nucleos(); M32(rcx + 36) = 8664; M32(rcx + 40) = GRAN; M16(rcx + 44) = 6; return 0;
}
W(GetProcessAffinityMask) { M64(rdx) = M64(r8) = (1ull << os_nucleos()) - 1; return 1; }
W(GetNumaHighestNodeNumber) { M32(rcx) = 0; return 1; }
W(GetLogicalProcessorInformation) {   /* una entrada: cache L2 de 2 MiB, como la Vita (el GC ajusta con ella su generacion 0) */
    uint32_t n = M32(rdx); M32(rdx) = 32; if (!rcx || n < 32) FALLA(122);
    memset(P(rcx), 0, 32); M64(rcx) = (1ull << os_nucleos()) - 1; M32(rcx + 8) = 2; M8(rcx + 16) = 2; M8(rcx + 17) = 16; M16(rcx + 18) = 32; M32(rcx + 20) = 2u << 20; return 1;
}
W(IsProcessorFeaturePresent) { uint32_t f = U32(rcx); return f == 23 || f == 10 || f == 6 || f == 8 || f == 12; }
W(IsProcessInJob) { M32(r8) = 0; return 1; }
W(OpenProcess) { return HND(nuevo(O_OTRO)); }
W(GetExitCodeProcess) { M32(rdx) = 259; return 1; }
W(OpenProcessToken) { M64(r8) = HND(nuevo(O_OTRO)); return 1; }
W(LookupPrivilegeValueW) { M64(r8) = 20; return 1; }
W(GetVersionExW) { uint32_t n = M32(rcx); memset(P(rcx + 4), 0, n - 4); M32(rcx + 4) = 6; M32(rcx + 8) = 2; M32(rcx + 12) = 9200; M32(rcx + 16) = 2; return 1; }
W(VerSetConditionMask) { return rcx | 0x8000000000000000ull; }
W(NtQuerySystemInformation) { return 0xC0000003u; }   /* clase no admitida: .NET deja de mirar los segundos intercalares */
W(EventRegister) { if (r9) M64(r9) = 1; return 0; }
W(GetConsoleScreenBufferInfo) { FALLA(6); }
W(GetConsoleOutputCP) { return 65001; }
W(BCryptGenRandom) { os_azar(P(rdx), U32(r8)); return 0; }
/* BCrypt: solo SHA-1, con lo que el juego firma y comprueba cada partida guardada (sin esto, "Save error" y un .crn de 0 bytes) */
struct sha1 { uint32_t h[5]; uint64_t n; uint8_t b[64]; };
static void sha1_ini(struct sha1 *s) { static const uint32_t I[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u}; memcpy(s->h, I, 20); s->n = 0; }
static void sha1_bloque(uint32_t *h, const uint8_t *p) {
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    #define ROL(x, n) ((x) << (n) | (x) >> (32 - (n)))
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 80; i++) { uint32_t x = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]; w[i] = ROL(x, 1); }
    for (int i = 0; i < 80; i++) {
        uint32_t f = i < 20 ? ((b & c) | (~b & d)) + 0x5A827999u : i < 40 ? (b ^ c ^ d) + 0x6ED9EBA1u : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8F1BBCDCu : (b ^ c ^ d) + 0xCA62C1D6u;
        uint32_t t = ROL(a, 5) + f + e + w[i]; e = d; d = c; c = ROL(b, 30); b = a; a = t;
    }
    #undef ROL
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
static void sha1_mas(struct sha1 *s, const uint8_t *p, size_t n) {
    size_t k = s->n & 63; s->n += n;
    if (k) { size_t q = 64 - k; if (q > n) q = n; memcpy(s->b + k, p, q); p += q; n -= q; if (k + q < 64) return; sha1_bloque(s->h, s->b); }
    for (; n >= 64; p += 64, n -= 64) sha1_bloque(s->h, p);
    memcpy(s->b, p, n);
}
static void sha1_fin(struct sha1 *s, uint8_t *o) {
    uint64_t bits = s->n * 8; uint8_t z[72] = {0x80}; size_t k = s->n & 63, q = (k < 56 ? 56 : 120) - k;
    for (int i = 0; i < 8; i++) z[q + i] = (uint8_t)(bits >> (56 - 8 * i));
    sha1_mas(s, z, q + 8); for (int i = 0; i < 20; i++) o[i] = (uint8_t)(s->h[i / 4] >> (24 - 8 * (i % 4)));
}
static int es16(uint64_t a, const char *t) { const uint16_t *s = P(a); if (!a) return 0; while (*t && *s == (uint8_t)*t) s++, t++; return !*t && !*s; }
#define BC_NO 0xC0000225u   /* STATUS_NOT_FOUND */
W(BCryptOpenAlgorithmProvider) {   /* &alg, nombre, proveedor, marcas (8: HMAC) */
    if (!es16(rdx, "SHA1") || U32(r9) & 8) { char b[64]; bench_log("[capa] FALTA BCrypt %s marcas 0x%X\n", ruta(rdx, b, sizeof b), U32(r9)); return BC_NO; }
    static uint64_t alg; M64(rcx) = HND(&alg); return 0;
}
W(BCryptCloseAlgorithmProvider) { return 0; }
W(BCryptGetProperty) {             /* objeto, nombre, salida, tam, &escrito */
    uint64_t pn = ARG(5); uint32_t v; if (es16(rdx, "HashDigestLength")) v = 20; else if (es16(rdx, "ObjectLength")) v = sizeof(struct sha1); else if (es16(rdx, "HashBlockLength")) v = 64; else return BC_NO;
    if (pn) M32(pn) = 4; if (r8) { if (U32(r9) < 4) return 0xC0000023u; M32(r8) = v; } return 0;
}
W(BCryptCreateHash) { struct sha1 *s = malloc(sizeof *s); if (!s) return 0xC0000017u; sha1_ini(s); M64(rdx) = HND(s); return 0; }   /* alg, &hash, ... */
W(BCryptHashData) { sha1_mas(P(rcx), P(rdx), U32(r8)); return 0; }
W(BCryptFinishHash) { if (U32(r8) != 20) return 0xC000000Du; sha1_fin(P(rcx), P(rdx)); sha1_ini(P(rcx)); return 0; }   /* reutilizable: queda listo para otro */
W(BCryptDestroyHash) { free(P(rcx)); return 0; }
/* "Mod Loader" del menu reinicia el juego lanzando otro proceso: aqui se acepta y el juego se cierra limpio */
W(CreateProcessW) {
    uint64_t pi = ARG(10); bench_log("[capa] CreateProcessW: el juego pide reiniciarse\n"); os_relanza();
    M64(pi) = HND(nuevo(O_OTRO)); M64(pi + 8) = HND(nuevo(O_OTRO)); M32(pi + 16) = 1001; M32(pi + 20) = 1001; return 1;
}
W(CoCreateGuid) { uint8_t *g = P(rcx); os_azar(g, 16); g[7] = (g[7] & 15) | 0x40; g[8] = (g[8] & 63) | 0x80; return 0; }
W(CoInitializeEx) { uint32_t q = U32(rdx) & 2 ? 2 : 1, v = T_COM; if (v && v != q) return 0x80010106u; T_COM = q; return v ? 1 : 0; }
/* CoCreateInstance(clsid, externo, contexto, iid, &obj): no hay COM en la Vita; "clase no registrada" para que el juego siga su
   camino sin el objeto (al volver al menu desde un nivel). Se anota la clase pedida. */
W(CoCreateInstance) {
    const uint8_t *g = P(rcx); uint64_t obj = M64(rsp + 40); if (obj) M64(obj) = 0;   /* quinto argumento, en la pila */
    static int n; if (n++ < 8) bench_log("[capa] CoCreateInstance de la clase %08X-%04X-%04X-%02X%02X: sin COM, clase no registrada\n", (unsigned)M32(rcx), (unsigned)(g[4] | g[5] << 8), (unsigned)(g[6] | g[7] << 8), g[8], g[9]);
    return 0x80040154u;
}
W(CoGetApartmentType) { uint32_t v = T_COM; M32(rcx) = v == 2 ? 3 : 1; M32(rdx) = 0; return v ? 0 : 0x800401F0u; }
W(ExitProcess) { bench_log("[capa] ExitProcess(%u)\n", U32(rcx)); os_fin((int)U32(rcx)); }
W(TerminateProcess) { bench_log("[capa] TerminateProcess(%u)\n", U32(rdx)); os_fin((int)U32(rdx)); }
W(RaiseFailFastException) { bench_log("[error] RaiseFailFastException codigo 0x%X desde rva 0x%llX\n", rcx ? M32(rcx) : 0, (unsigned long long)(M64(rsp) - g_img)); bench_fatal(); return 0; }
W(RtlPcToFileHeader) { uint64_t b = rcx - g_img < g_img_size ? g_img : 0; M64(rdx) = b; return b; }

/* ---------------- desenrollado (fase 4c) ----------------
   El recorrido de la pila de .NET solo necesita RtlVirtualUnwind sobre direcciones que siguen a una llamada: por eso no se
   tratan los epilogos. Las demas funciones solo se usan al cerrar por error o en las excepciones de C++ del runtime (sin memoria). */
#define CTX_R(n) M64(ctx + 0x78 + 8 * (n))          /* rax rcx rdx rbx rsp rbp rsi rdi r8..r15 */
#define CTX_RIP  M64(ctx + 0xF8)
#define CTX_X(n) MV(ctx + 0x1A0 + 16 * (n))
static uint64_t pdata(uint32_t *n) { uint64_t d = g_img + M32(g_img + 0x3C) + 24 + 112 + 8 * 3; *n = M32(d + 4) / 12; return g_img + M32(d); }
W(RtlLookupFunctionEntry) {      /* pc, &base, historia */
    uint32_t n, rva = (uint32_t)(rcx - g_img); if (rcx - g_img >= g_img_size) { if (rdx) M64(rdx) = 0; return 0; }
    uint64_t t = pdata(&n); uint32_t lo = 0, hi = n;
    if (rdx) M64(rdx) = g_img;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (M32(t + 12ull * m + 4) <= rva) lo = m + 1; else hi = m; }
    return lo < n && M32(t + 12ull * lo) <= rva ? t + 12ull * lo : 0;
}
W(RtlVirtualUnwind) {            /* tipo, base, pc, entrada, contexto, &datos, &marco, punteros */
    uint64_t base = rdx, ent = r9, ctx = ARG(5), dat = ARG(6), est = ARG(7), ptr = ARG(8); int maquina = 0;
    uint32_t off = (uint32_t)(r8 - base) - M32(ent); uint64_t u = base + (M32(ent + 8) & ~3u); int primero = 1;
    for (;;) {
        uint32_t fl = M8(u) >> 3, pro = M8(u + 1), nc = M8(u + 2), fr = M8(u + 3) & 15, fo = M8(u + 3) >> 4; int todo = !primero || off >= pro;
        if (primero) {
            int fija = todo || (fl & 4);
            for (uint32_t i = 0; fr && !fija && i < nc; i++) if ((M8(u + 5 + 2 * i) & 15) == 3 && M8(u + 4 + 2 * i) <= off) fija = 1;
            M64(est) = fr && fija ? CTX_R(fr) - 16 * fo : CTX_R(4);
        }
        for (uint32_t i = 0; i < nc;) {
            uint64_t c = u + 4 + 2 * i; uint32_t op = M8(c + 1) & 15, x = M8(c + 1) >> 4, v; uint64_t a;
            int vale = todo || M8(c) <= off;
            switch (op) {
            case 0: if (vale) { a = CTX_R(4); CTX_R(x) = M64(a); if (ptr) M64(ptr + 0x80 + 8 * x) = a; CTX_R(4) = a + 8; } i += 1; break;
            case 1: v = x ? M32(c + 2) : M16(c + 2) * 8u; if (vale) CTX_R(4) += v; i += x ? 3 : 2; break;
            case 2: if (vale) CTX_R(4) += x * 8 + 8; i += 1; break;
            case 3: if (vale) CTX_R(4) = CTX_R(fr) - 16 * fo; i += 1; break;
            case 4: case 5:
                v = op == 4 ? M16(c + 2) * 8u : M32(c + 2);
                if (vale) { a = M64(est) + v; CTX_R(x) = M64(a); if (ptr) M64(ptr + 0x80 + 8 * x) = a; }
                i += op == 4 ? 2 : 3; break;
            case 6: i += 2; break;       /* version 2: descripcion de epilogos */
            case 8: case 9:
                v = op == 8 ? M16(c + 2) * 16u : M32(c + 2);
                if (vale) { a = M64(est) + v; CTX_X(x) = MV(a); if (ptr) M64(ptr + 8 * x) = a; }
                i += op == 8 ? 2 : 3; break;
            case 10: if (vale) { a = CTX_R(4) + (x ? 8 : 0); CTX_RIP = M64(a); CTX_R(4) = M64(a + 24); maquina = 1; } i += 1; break;
            default: bench_log("[error] desenrollado: codigo %u en rva 0x%X\n", op, M32(ent)); bench_fatal();
            }
        }
        uint64_t fin = u + 4 + 2 * ((nc + 1) & ~1u);
        if (fl & 4) { u = base + (M32(fin + 8) & ~3u); primero = 0; continue; }
        if (!maquina) { CTX_RIP = M64(CTX_R(4)); CTX_R(4) += 8; }
        if (!(fl & U32(rcx) & 3) || off < (primero ? pro : 0)) return 0;
        if (dat) M64(dat) = fin + 4;
        return base + M32(fin);
    }
}
void x64_limpia_mal(struct x64_hilo *H, uint32_t llamada, uint32_t destino) {   /* una llamada "limpia" llego al runtime */
    static int n; (void)H; if (n++ < 40) bench_log("[limpias] la llamada en rva 0x%X a 0x%X paso por el runtime\n", llamada, destino);
}
W(RtlCaptureContext) {           /* vista del juego: vuelta a la funcion que llamo */
    uint64_t ctx = rcx; memset(P(ctx), 0, 1232); M32(ctx + 0x30) = 0x10000F; M32(ctx + 0x34) = 0x1F80;
    CTX_RIP = M64(rsp); CTX_R(4) = rsp + 8; CTX_R(1) = rcx; CTX_R(2) = rdx; CTX_R(8) = r8; CTX_R(9) = r9;
    CTX_R(3) = g_cs[0]; CTX_R(5) = g_cs[1]; CTX_R(6) = g_cs[2]; CTX_R(7) = g_cs[3]; for (int i = 0; i < 4; i++) CTX_R(12 + i) = g_cs[4 + i];
    return 0;
}
W(RaiseException) {              /* codigo, marcas, n, argumentos */
    if (U32(rcx) == 0x04040400) return 0;        /* aviso de .NET al depurador: sin el, el propio runtime lo captura y sigue */
    bench_log("[error] RaiseException codigo 0x%X desde rva 0x%llX\n", U32(rcx), (unsigned long long)(M64(rsp) - g_img)); bench_fatal(); return 0;
}
W(RtlUnwindEx) { bench_log("[error] RtlUnwindEx: excepcion de C++ del runtime, sin hacer (rva 0x%llX)\n", (unsigned long long)(M64(rsp) - g_img)); bench_fatal(); return 0; }

/* ---------------- tabla ---------------- */
#define F(n) { #n, w_##n }
#define G(n, m) { #n, w_##m }
#define SI(n) { #n, w_si }
#define NO(n) { #n, w_no }
static const struct { const char *nom; xfn fn; } TAB[] = {
    F(MultiByteToWideChar), F(WideCharToMultiByte), F(LCMapStringEx), G(LCMapStringW, LCMapStringEx), F(CompareStringW), F(GetStringTypeW), F(GetACP), G(GetOEMCP, GetACP), F(IsValidCodePage), F(GetCPInfo),
    F(GetLastError), F(SetLastError), F(SetThreadErrorMode), F(FlsAlloc), F(FlsGetValue), F(FlsSetValue), F(FlsFree), F(TlsAlloc), G(TlsGetValue, FlsGetValue), G(TlsSetValue, FlsSetValue), G(TlsFree, FlsFree),
    F(VirtualAlloc), F(VirtualFree), F(VirtualProtect), SI(VirtualUnlock), F(VirtualQuery), F(GlobalMemoryStatusEx), F(GetWriteWatch), SI(ResetWriteWatch), F(FlushProcessWriteBuffers),
    F(GetProcessHeap), F(HeapAlloc), F(HeapReAlloc), F(HeapFree), F(HeapSize), F(CoTaskMemAlloc), F(CoTaskMemRealloc), F(CoTaskMemFree),
    F(CloseHandle), F(DuplicateHandle), F(CreateEventW), F(CreateEventExW), F(SetEvent), F(ResetEvent), F(CreateMutexExW), F(ReleaseMutex), F(CreateSemaphoreExW), F(ReleaseSemaphore),
    F(WaitForSingleObject), G(WaitForSingleObjectEx, WaitForSingleObject), F(WaitForMultipleObjectsEx), F(CoWaitForMultipleHandles),
    F(InitializeCriticalSection), G(InitializeCriticalSectionEx, InitializeCriticalSection), G(InitializeCriticalSectionAndSpinCount, InitializeCriticalSection), G(DeleteCriticalSection, InitializeCriticalSection),
    F(EnterCriticalSection), F(LeaveCriticalSection), F(SleepConditionVariableCS), F(WakeAllConditionVariable), F(WakeConditionVariable), F(InitializeConditionVariable), F(InitializeSListHead),
    F(CreateThread), F(ResumeThread), F(SuspendThread), F(GetThreadContext), F(SetThreadPriority), F(GetThreadPriority), F(GetCurrentThread), F(GetCurrentThreadId), F(GetCurrentProcess), F(GetCurrentProcessId),
    NO(GetCurrentProcessorNumber), F(SwitchToThread), F(Sleep), G(SleepEx, Sleep),
    F(QueryPerformanceCounter), F(QueryPerformanceFrequency), F(GetTickCount), F(GetTickCount64), F(GetSystemTimeAsFileTime), G(GetSystemTimePreciseAsFileTime, GetSystemTimeAsFileTime), F(FileTimeToSystemTime), F(GetTimeZoneInformation), F(GetDynamicTimeZoneInformation), F(RegOpenKeyExW), F(RegCloseKey), F(RegQueryValueExW), F(RegEnumKeyExW),
    F(GetStdHandle), SI(SetStdHandle), F(GetFileType), F(CreateFileW), F(ReadFile), F(WriteFile), F(WriteConsoleW), F(SetFilePointerEx), F(SetEndOfFile), F(FlushFileBuffers), F(GetFileSizeEx), F(GetFileInformationByHandleEx), F(GetFileAttributesExW),
    F(DeleteFileW), F(RemoveDirectoryW), F(CreateDirectoryW), F(MoveFileExW), F(GetFullPathNameW), F(SetCurrentDirectoryW), F(GetCurrentDirectoryW), F(SHGetKnownFolderPath),
    F(LoadLibraryExW), G(LoadLibraryW, LoadLibraryExW), F(LoadLibraryA), SI(FreeLibrary), F(GetModuleHandleW), F(GetModuleHandleExW), F(GetModuleFileNameW), F(GetProcAddress), F(GetCommandLineW), F(GetCommandLineA), F(GetStartupInfoW),
    F(GetEnvironmentVariableW), SI(SetEnvironmentVariableW), F(GetEnvironmentStringsW), SI(FreeEnvironmentStringsW), F(GetSystemInfo), F(GetProcessAffinityMask), F(GetNumaHighestNodeNumber), F(GetLogicalProcessorInformation), NO(GetLargePageMinimum),
    F(IsProcessorFeaturePresent), NO(IsDebuggerPresent), F(IsProcessInJob), F(OpenProcess), F(GetExitCodeProcess), SI(SetProcessWorkingSetSize), F(OpenProcessToken), F(LookupPrivilegeValueW), SI(AdjustTokenPrivileges), F(GetVersionExW), F(VerSetConditionMask), SI(VerifyVersionInfoW),
    F(NtQuerySystemInformation), F(EventRegister), NO(EventEnabled), NO(EventWrite), NO(EventSetInformation), NO(EventUnregister), F(GetConsoleScreenBufferInfo), NO(SetConsoleTextAttribute), NO(GetConsoleMode), F(GetConsoleOutputCP), SI(SetProcessDPIAware),
    F(BCryptGenRandom), F(BCryptOpenAlgorithmProvider), F(BCryptCloseAlgorithmProvider), F(BCryptGetProperty), F(BCryptCreateHash), F(BCryptHashData), F(BCryptFinishHash), F(BCryptDestroyHash), F(CreateProcessW), F(CoCreateGuid), F(CoInitializeEx), F(CoCreateInstance), NO(CoUninitialize), F(CoGetApartmentType), F(ExitProcess), F(TerminateProcess), F(RaiseFailFastException), F(RtlPcToFileHeader),
    F(RtlLookupFunctionEntry), F(RtlVirtualUnwind), F(RtlCaptureContext), F(RaiseException), F(RtlUnwindEx),
    SI(AddVectoredExceptionHandler), NO(SetUnhandledExceptionFilter), NO(UnhandledExceptionFilter), NO(DebugBreak),
};
#define NTAB ((int)(sizeof TAB / sizeof *TAB))
static char *g_falta[512]; static volatile uint8_t g_dicho[512]; static int g_nfalta;
W(falta) { FALLA(120); }
uint64_t w32_direccion(const char *n) { for (int i = 0; i < NTAB; i++) if (!strcmp(TAB[i].nom, n)) return g_zona + (uint64_t)i * 16; return 0; }
uint64_t w32_direccion_falta(const char *n) {
    if (g_nfalta >= 512) return 0;
    g_falta[g_nfalta] = strcpy(malloc(strlen(n) + 1), n); return g_zona + (uint64_t)(NTAB + g_nfalta++) * 16;
}
const char *w32_nombre(uint64_t a) {
    uint64_t k = (a - g_zona) >> 4; if (!g_zona || a < g_zona || k >= N_ZONA) return NULL;
    return k < (uint64_t)NTAB ? TAB[k].nom : k < (uint64_t)(NTAB + g_nfalta) ? g_falta[k - NTAB] : NULL;
}
xfn w32_resuelve(uint64_t a) {
    uint64_t k = (a - g_zona) >> 4; if (!g_zona || a < g_zona || k >= N_ZONA) return NULL;
    if (k < (uint64_t)NTAB) return TAB[k].fn;
    k -= NTAB; if (k < (uint64_t)g_nfalta && !g_dicho[k]) { g_dicho[k] = 1; bench_log("[capa] FALTA: el juego llama a %s\n", g_falta[k]); }
    return w_falta;
}
uint64_t w32_reserva(int *i, uint64_t *n) {     /* recorre las reservas vivas; 0: no hay mas */
    size_t tot = g_mem_n / GRAN, g = (size_t)*i;
    while (g < tot && (!g_gran[g] || g_gran[g] == ~0u)) g++;
    if (g >= tot) return 0;
    *n = (uint64_t)g_gran[g] * GRAN; *i = (int)(g + g_gran[g]); return BASE + g * GRAN;
}
/* bloque de proceso (gs:0x60): solo lo que lee el runtime: su base, la lista de modulos con su nombre y unos parametros vacios */
uint64_t w32_peb(void) {
    static _Alignas(16) uint8_t peb[0x800], ldr[0x60], mod[0x120], par[0x400];
    if (!M64(HND(peb) + 0x10)) {
        uint64_t l = HND(ldr), m = HND(mod); uint32_t n = (uint32_t)largo16(g_exe) * 2;
        for (int i = 0; i < 3; i++) { uint64_t a = l + 0x10 + 16 * i, b = m + 16 * i; M64(a) = M64(a + 8) = b; M64(b) = M64(b + 8) = a; }   /* tres listas de un solo modulo */
        M64(m + 0x30) = g_img; M32(m + 0x40) = g_img_size; M16(m + 0x48) = M16(m + 0x58) = (uint16_t)n; M16(m + 0x4A) = M16(m + 0x5A) = (uint16_t)(n + 2); M64(m + 0x50) = M64(m + 0x60) = HND(g_exe);
        M64(HND(peb) + 0x18) = l; M64(HND(peb) + 0x20) = HND(par); M64(HND(peb) + 0x10) = g_img;
    }
    return HND(peb);
}
void w32_informe(void) {
    for (int k = 0; k < 2; k++) if (g_esp_n[k]) { bench_log("[capa] esperas que duermen (%s): %u, %llu ms dormido; despertar tras el aviso: media %llu us, max %llu us\n", k ? "otros hilos" : "hilo principal", g_esp_n[k], (unsigned long long)(g_esp_t[k] / 10000), (unsigned long long)(g_desp_n[k] ? g_desp_t[k] / g_desp_n[k] / 10 : 0), (unsigned long long)(g_desp_max[k] / 10));
        g_esp_n[k] = g_desp_n[k] = 0; g_esp_t[k] = g_desp_t[k] = g_desp_max[k] = 0; }
    for (int i = 0; i < g_ndet; i++) bench_log("[espera] rva %X objeto %p (tipo %d, %d obj) plazo %d ms: %u veces, %llu ms, %u agotadas, despierta 0x%X\n",
        g_det[i].rva, g_det[i].o0, g_det[i].tipo, g_det[i].nobj, (int)g_det[i].ms, g_det[i].n, (unsigned long long)(g_det[i].t / 10000), g_det[i].agot, g_det[i].quien);
    g_ndet = 0;
    bench_log("[capa] memoria: reservado %llu MiB (max %llu), entregado %llu MiB (max %llu), monticulo %llu KiB; %d objetos; vigilancia de escrituras rechazada %u veces\n",
              (unsigned long long)g_res >> 20, (unsigned long long)g_res_max >> 20, (unsigned long long)g_ent >> 20, (unsigned long long)g_ent_max >> 20, (unsigned long long)(g_mon >> 10), g_nobj, g_vigila);
}
void w32_inicia(const char *exe, const uint16_t *cmdw) {
    g_esp_principal = os_hilo_id();
    os_cerrojo_ini(&g_l); os_cerrojo_ini(&g_mem_l);
    { char b[16]; if (os_entorno("CARRION_CAOS", b, sizeof b) > 0) { g_caos = (uint32_t)atoi(b); bench_log("[capa] caos: 1 de cada %u pasos\n", g_caos); } }
    g_zona = HND(os_zona_muerta((N_ZONA + 64) * 16));
    if (g_pre) { g_mem = g_pre; g_mem_n = g_pre_n & ~(size_t)(GRAN - 1); }
    else {
        g_mem_n = os_bloque_tam(); uint8_t *m = os_bloque(g_mem_n + GRAN);
        if (!m) { bench_log("[error] sin memoria para el bloque de %llu MiB\n", (unsigned long long)g_mem_n >> 20); bench_fatal(); }
        g_mem = (uint8_t *)(((uintptr_t)m + GRAN - 1) & ~(uintptr_t)(GRAN - 1));
    }
    g_gran = calloc(g_mem_n / GRAN + 1, sizeof *g_gran); g_pag = calloc(g_mem_n / PAG + 1, 1);
    if (g_pre) {
        size_t a = g_fijo_o / GRAN, z = (g_fijo_o + g_fijo_n + GRAN - 1) / GRAN;
        g_gran[a] = (uint32_t)(z - a); for (size_t k = a + 1; k < z; k++) g_gran[k] = ~0u;
        memset(g_pag, 2, g_fijo_o / PAG);
        bench_log("[capa] bloque con la imagen dentro: %llu MiB libres para el GC (%llu antes de la imagen)\n",
                  (unsigned long long)(g_mem_n - (z - a) * GRAN) >> 20, (unsigned long long)g_fijo_o >> 20);
    }
    for (int i = 0; i < 3; i++) { g_std[i] = nuevo(O_CONSOLA); g_std[i]->senal = 1; }
    size_t k = de_utf8((const uint8_t *)exe, strlen(exe), g_exe, 1023); g_exe[k == (size_t)-1 ? 0 : k] = 0; g_cmdw = cmdw;
    k = a_utf8(cmdw, largo16(cmdw), g_cmda, sizeof g_cmda - 1); g_cmda[k == (size_t)-1 ? 0 : k] = 0;
    bench_log("[capa] win32mini: %d funciones, bloque de %llu MiB, RAM declarada %llu MiB, %d nucleos\n", NTAB, (unsigned long long)g_mem_n >> 20, (unsigned long long)(os_ram_total() >> 20), os_nucleos());
}
