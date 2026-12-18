/* Cabecera del codigo traducido x86-64 -> C (prototipo de fase 0). Ver tools/x64c.py y docs/TRADUCTOR.md. */
#ifndef X64RT_H
#define X64RT_H
#include <stdint.h>
#include <math.h>

typedef union { float f[4]; double d[2]; uint32_t u32[4]; uint64_t u64[2]; uint8_t u8[16]; int8_t s8[16]; uint16_t u16[8]; int16_t s16[8]; int32_t s32[4]; } X128;
/* memoria del juego sin alinear: escalares con alineacion 1 (no struct packed): con struct packed, GCC 15 parte en bytes
   (strb) cualquier constante que se guarda, p. ej. M64(x)=0 eran 8 strb; asi sale un str por palabra, como con los valores */
typedef uint8_t U8U __attribute__((aligned(1)));
typedef uint16_t U16U __attribute__((aligned(1)));
typedef uint32_t U32U __attribute__((aligned(1)));
typedef uint64_t U64U __attribute__((aligned(1)));
/* .NET alinea los campos float/double a 4 u 8 bytes: con X64_FP_ALIGNED (por defecto) se leen con VLDR directo.
   Riesgo: un movss/movsd sobre direccion desalineada daria fallo de alineacion en ARM. Definir X64_FP_UNALIGNED para el modo seguro. */
#ifdef X64_FP_UNALIGNED
typedef struct __attribute__((packed)) { float v; } PF32;
typedef struct __attribute__((packed)) { double v; } PF64;
#else
typedef struct __attribute__((packed, aligned(4))) { float v; } PF32;
typedef struct __attribute__((packed, aligned(4))) { double v; } PF64;
#endif
typedef struct __attribute__((packed)) { X128 v; } PV;
/* xmm que solo lleva una copia de 16 bytes o un cero (x64c.py, xmm_conductos): en ARM por NEON, vld1/vst1 sin alinear */
#if defined(__ARM_NEON) && !defined(X64_PTR64)
#include <arm_neon.h>
typedef uint8x16_t XT16;
#define XT_LD(a)    vld1q_u8((const uint8_t *)HP(a))
#define XT_ST(a, x_) vst1q_u8((uint8_t *)HP(a), (x_))
#define XT_CERO     vdupq_n_u8(0)
#else
typedef X128 XT16;
#define XT_LD(a)    (((PV*)HP(a))->v)
#define XT_ST(a, x_) ((((PV*)HP(a))->v) = (x_))
#define XT_CERO     ((X128){ .u64 = { 0, 0 } })
#endif
/* Hueco de la pila del x64 hecho variable local (x64c.py, huecos): mismos bits que en memoria, en registros. */
typedef union { uint8_t u8; uint16_t u16; uint32_t u32; float f; uint64_t u64; double d; uint32_t w2[2]; float f2[2]; } X64S;

/* Vita: las direcciones del juego caben en 32 bits (imagen y monticulo por debajo de 4 GB).
   Arnes de PC (X64_PTR64): punteros de 64 bits, porque las DLL reales devuelven memoria en cualquier sitio. */
#ifdef X64_PTR64
typedef uint64_t GSP;
typedef uint64_t GADDR;
#define HP(a) ((uintptr_t)(a))
#else
typedef uint32_t GSP;
typedef uint32_t GADDR;
#define HP(a) ((uintptr_t)(uint32_t)(a))
#endif
/* Estado por hilo (registros conservados, xmm de paso, TEB): por hilo cuando hay varios hilos. */
#ifdef X64_THREADS
#define X64_TLS __thread
#else
#define X64_TLS
#endif
#define M8(a)   (*(U8U*)HP(a))
#define M16(a)  (*(U16U*)HP(a))
#define M32(a)  (*(U32U*)HP(a))
#define M64(a)  (*(U64U*)HP(a))
/* carga de 64 bits que el traductor sabe puntero (x64c.py, punteros): en la Vita los 32 bits altos son 0.
   ZP(x): registro que el traductor sabe puntero (su valor llega a usarse como base de una direccion) */
#if defined(X64_PTR64) && defined(X64_COMPRUEBA_PUNTEROS)
uint64_t x64_mp_pc(uint64_t a);   /* arnes: avisa si lo cargado no es 0 ni apunta a memoria (runtime/win32mini.c) */
#define MP(a)   x64_mp_pc((uint64_t)(a))
#define ZP(x)   (x)
#elif defined(X64_PTR64)
#define MP(a)   M64(a)
#define ZP(x)   (x)
#elif defined(X64_COMPRUEBA_PUNTEROS)
void x64_mp_mal(uint32_t dir, uint32_t alto, void *donde);
static inline uint64_t x64_mp(uint32_t a) { uint32_t hi = M32(a + 4); if (hi) x64_mp_mal(a, hi, __builtin_return_address(0)); return M32(a); }
static inline uint64_t x64_zp(uint64_t x) { if (x >> 32) x64_mp_mal(0, (uint32_t)(x >> 32), __builtin_return_address(0)); return (uint32_t)x; }
#define MP(a)   x64_mp((uint32_t)(a))
#define ZP(x)   x64_zp(x)
#else
#define MP(a)   ((uint64_t)M32(a))
#define ZP(x)   ((uint64_t)(uint32_t)(x))
#endif
#define MF32(a) (((PF32*)HP(a))->v)
#define MF64(a) (((PF64*)HP(a))->v)
#define MV(a)   (((PV*)HP(a))->v)

struct x64_hilo;
/* firma de toda funcion traducida: rsp, hilo, rcx, rdx, r8, r9 y xmm0-3 (los 64 bits bajos, como double: en ARM, d0-d3) */
#define X64_P GSP rsp, struct x64_hilo *H, uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9, double xa0, double xa1, double xa2, double xa3
typedef uint64_t (*xfn)(GSP, struct x64_hilo *, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double);
struct x64_ent { uint32_t rva; xfn fn; };
extern GADDR g_img;             /* base donde se cargo la imagen */
extern uint32_t g_img_size;     /* tamano de la imagen en memoria */
/* Estado de cada hilo del juego: llega a cada funcion traducida como parametro H (en ARM va en r1, que estaba libre:
   rcx de 64 bits empieza en r2). Medido el 15-12 en la Vita: __thread de vitasdk es emulado y TPIDRURO es lento. */
struct x64_hilo { uint64_t cs[9]; uint64_t ain[3]; X128 x[4]; GADDR teb; struct x64_catch *cat; uint64_t cat_pc; GSP cat_sp; };
/* reanudar tras un catch de .NET: las funciones con catch entran por x64_con_catch, que deja un punto de retorno de C;
   RhpCallCatchFunclet termina en x64_reanudar, que vuelve a ese punto y sigue por la entrada f_<punto de reanudacion> */
/* pila: bytes del marco desde rsp de entrada (0: no fijo); rbp: rbp - rsp tras el prologo */
struct x64_marco { uint32_t lo, hi; xfn cuerpo; uint32_t pila, rbp; };
struct x64_catch { struct x64_catch *prev; const struct x64_marco *m; GSP sp; void *jb[5]; uint64_t cs[8]; };   /* cs: registros conservados al entrar, para x64_fallo */
uint64_t x64_con_catch(const struct x64_marco *m, X64_P);
void x64_fallo(struct x64_hilo *H, uint32_t codigo) __attribute__((noreturn));
void x64_limpia_mal(struct x64_hilo *H, uint32_t llamada, uint32_t destino);   /* depuracion de LIMPIAS (X64C_COMPRUEBA_LIMPIAS) */   /* fallo de memoria o division por cero -> excepcion de .NET */
void x64_reanudar(struct x64_hilo *H, GSP sp, uint64_t pc) __attribute__((noreturn));
#define g_cs (H->cs)      /* registros conservados, visibles para el GC; [8]: epoca del GC (solo con X64C_EPOCA) */
#define g_ain (H->ain)    /* rax, r10, r11 de entrada para ayudantes del runtime (__chkstk, despacho de interfaces) */
#define g_x (H->x)        /* xmm0 de salida (los de entrada van como parametros xa0-xa3) */
#define g_teb (H->teb)    /* bloque del hilo (gs:) */
xfn x64_dispatch(uint64_t guest_addr);
extern const struct x64_ent x64_table[];
extern const unsigned x64_table_n;
void x64_unimpl(uint32_t a);
void x64_trap(uint32_t a);

extern const struct x64_ent *x64_hc[1 << 16];
xfn x64_dispatch_slow(uint32_t rva);
xfn x64_dispatch_native(uint64_t a);   /* destino fuera de la imagen: funcion nativa (DLL) */
static inline xfn x64_dispatch_fast(uint64_t a) {
    uint64_t d_ = a - (uint64_t)g_img;
    if (__builtin_expect(d_ >= g_img_size, 0)) return x64_dispatch_native(a);
    uint32_t rva = (uint32_t)d_;
    const struct x64_ent *e = x64_hc[(rva >> 1) & 0xFFFF];
    if (__builtin_expect(e && e->rva == rva, 1)) return e->fn;
    return x64_dispatch_slow(rva);
}
/* traza de diagnostico (solo arnes de PC con -DX64_TRAZA): ultimas funciones del juego en las que se entro */
/* perfil exacto (solo arnes de PC con -DX64_PERFIL, sobre el C de tools/perfil_c.py): instrucciones x64 por funcion */
#ifdef X64_PERFIL
struct x64_prof { uint32_t rva; uint32_t n; uint64_t incl; struct x64_prof *padre; void *hilo; };
void x64_prof_entra(struct x64_prof *p, uint64_t rsp, uint64_t rcx);
void x64_prof_sale(struct x64_prof *p);
int x64_salta(uint32_t rva);
#define X64_BB(k) (p_.n += (k))
#endif
#ifdef X64_TRAZA
struct x64_traza { uint32_t rva; uint32_t pad; uint64_t rsp, rcx; };
extern X64_TLS struct x64_traza g_traza[64];
extern X64_TLS uint32_t g_traza_n;
#ifdef X64_PERFIL
#define X64_ENTRY(r, s, c) struct x64_prof p_ __attribute__((cleanup(x64_prof_sale))); p_.rva = (r); p_.n = 0; p_.incl = 0; x64_prof_entra(&p_, (uint64_t)(s), (c))
#else
#define X64_ENTRY(r, s, c) do { struct x64_traza *t_ = &g_traza[g_traza_n++ & 63]; t_->rva = (r); t_->rsp = (uint64_t)(s); t_->rcx = (c); } while (0)
#endif
#elif defined(X64_MUESTRA)
/* muestreo en la Vita (vita/main.c, CARRION_MUESTRA): la funcion traducida que esta corriendo en el hilo vigilado. Al salir
   se vuelve a la del llamador, para que el tiempo tras una llamada (y el de las nativas) no se cuente a la ultima llamada.
   Tambien una pila de las funciones abiertas (x64_mu_pila), para repartir el coste de una funcion entre sus llamadas. */
extern struct x64_hilo *volatile x64_muestra_h; extern volatile uint32_t x64_rva_actual, x64_mu_pila[256]; extern volatile int x64_mu_prof;
static inline uint64_t x64_mu_entra(uint32_t r) { uint32_t p = x64_rva_actual; int d = x64_mu_prof; if (d < 256) x64_mu_pila[d] = r; x64_mu_prof = d + 1; x64_rva_actual = r; return ((uint64_t)(uint32_t)d << 32) | p; }
static inline void x64_mu_sale(uint64_t *p) { if (!(*p >> 63)) { x64_mu_prof = (int)(*p >> 32); x64_rva_actual = (uint32_t)*p; } }
#define X64_ENTRY(r, s, c) uint64_t mu_ __attribute__((cleanup(x64_mu_sale))) = H == x64_muestra_h ? x64_mu_entra(r) : ~0ull
#else
#define X64_ENTRY(r, s, c) ((void)0)
#endif
#define DISPATCH(t) x64_dispatch_fast(t)
#define TAILJMP(t, a0, a1, a2, a3) x64_dispatch_fast(t)(rsp, H, rcx, rdx, r8, r9, a0, a1, a2, a3)
#define UNIMPL(a) x64_unimpl(a)
#define TRAP(a) x64_trap(a)
#define CLOBBER() ((void)0)
#define PF(r) (__builtin_parity((uint8_t)(r)) == 0)

static inline uint64_t CVTT32(double v) { return (v != v || v >= 2147483648.0 || v < -2147483648.0) ? 0x80000000u : (uint32_t)(int32_t)v; }
static inline uint64_t CVTT64(double v) { return (v != v || v >= 9223372036854775808.0 || v < -9223372036854775808.0) ? 0x8000000000000000ull : (uint64_t)(int64_t)v; }
uint64_t x64_mulu(uint64_t a, uint64_t b, uint64_t *hi);
uint64_t x64_muls(uint64_t a, uint64_t b, uint64_t *hi);
uint64_t x64_divu(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *rem);
uint64_t x64_divs(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *rem);

/* operaciones de bits sobre float/double escalares (xorps/andps/orps/andnps en modo escalar) */
static inline uint32_t BITS32(float f) { union { float f; uint32_t u; } t = { .f = f }; return t.u; }
static inline uint64_t BITS64(double d) { union { double d; uint64_t u; } t = { .d = d }; return t.u; }
static inline float FB32(uint32_t u) { union { float f; uint32_t u; } t = { .u = u }; return t.f; }
static inline double FB64(uint64_t u) { union { double d; uint64_t u; } t = { .u = u }; return t.d; }
/* xmm como argumento: los 64 bits bajos viajan como double */
#define XA_D(d) (d)
#define XA_F(f) FB64((uint64_t)BITS32(f))
#define XA_V(v) FB64((v).u64[0])
#define XF_A(a) FB32((uint32_t)BITS64(a))
static inline X128 XV_A(double a) { X128 r; r.u64[0] = BITS64(a); r.u64[1] = 0; return r; }
#define F32XOR(a, m) FB32(BITS32(a) ^ (uint32_t)(m))
#define F32AND(a, m) FB32(BITS32(a) & (uint32_t)(m))
#define F32OR(a, m) FB32(BITS32(a) | (uint32_t)(m))
#define F32ANDN(a, m) FB32(~BITS32(a) & (uint32_t)(m))
#define F64XOR(a, m) FB64(BITS64(a) ^ (uint64_t)(m))
#define F64AND(a, m) FB64(BITS64(a) & (uint64_t)(m))
#define F64OR(a, m) FB64(BITS64(a) | (uint64_t)(m))
#define F64ANDN(a, m) FB64(~BITS64(a) & (uint64_t)(m))

/* ---- SSE entero empaquetado (busquedas en cadenas del runtime) ---- */
void x64_cpuid(uint64_t *a, uint64_t *b, uint64_t *c, uint64_t *d);
extern uint32_t x64_mxcsr;
#define XL(n, body) for (int j_ = 0; j_ < (n); j_++) { body; } return r;
static inline uint32_t X_PMOVMSKB(X128 a) { uint32_t m = 0; for (int j = 0; j < 16; j++) m |= (uint32_t)(a.u8[j] >> 7) << j; return m; }
static inline uint32_t X_MOVMSKPS(X128 a) { uint32_t m = 0; for (int j = 0; j < 4; j++) m |= (a.u32[j] >> 31) << j; return m; }
static inline uint32_t X_MOVMSKPD(X128 a) { return (uint32_t)(a.u64[0] >> 63) | (uint32_t)(a.u64[1] >> 63) << 1; }
static inline X128 X_PCMPEQB(X128 a, X128 b) { X128 r; XL(16, r.u8[j_] = a.u8[j_] == b.u8[j_] ? 0xFF : 0) }
static inline X128 X_PCMPEQW(X128 a, X128 b) { X128 r; XL(8, r.u16[j_] = a.u16[j_] == b.u16[j_] ? 0xFFFF : 0) }
static inline X128 X_PCMPEQD(X128 a, X128 b) { X128 r; XL(4, r.u32[j_] = a.u32[j_] == b.u32[j_] ? 0xFFFFFFFFu : 0) }
static inline X128 X_PCMPGTB(X128 a, X128 b) { X128 r; XL(16, r.u8[j_] = a.s8[j_] > b.s8[j_] ? 0xFF : 0) }
static inline X128 X_PCMPGTW(X128 a, X128 b) { X128 r; XL(8, r.u16[j_] = a.s16[j_] > b.s16[j_] ? 0xFFFF : 0) }
static inline X128 X_PCMPGTD(X128 a, X128 b) { X128 r; XL(4, r.u32[j_] = a.s32[j_] > b.s32[j_] ? 0xFFFFFFFFu : 0) }
static inline X128 X_PUNPCKLBW(X128 a, X128 b) { X128 r; XL(8, (r.u8[2 * j_] = a.u8[j_], r.u8[2 * j_ + 1] = b.u8[j_])) }
static inline X128 X_PUNPCKHBW(X128 a, X128 b) { X128 r; XL(8, (r.u8[2 * j_] = a.u8[8 + j_], r.u8[2 * j_ + 1] = b.u8[8 + j_])) }
static inline X128 X_PUNPCKLWD(X128 a, X128 b) { X128 r; XL(4, (r.u16[2 * j_] = a.u16[j_], r.u16[2 * j_ + 1] = b.u16[j_])) }
static inline X128 X_PUNPCKHWD(X128 a, X128 b) { X128 r; XL(4, (r.u16[2 * j_] = a.u16[4 + j_], r.u16[2 * j_ + 1] = b.u16[4 + j_])) }
static inline X128 X_PUNPCKLDQ(X128 a, X128 b) { X128 r; XL(2, (r.u32[2 * j_] = a.u32[j_], r.u32[2 * j_ + 1] = b.u32[j_])) }
static inline X128 X_UNPCKLPD(X128 a, X128 b) { X128 r; r.u64[0] = a.u64[0]; r.u64[1] = b.u64[0]; return r; }
static inline X128 X_PSUBB(X128 a, X128 b) { X128 r; XL(16, r.u8[j_] = a.u8[j_] - b.u8[j_]) }
static inline X128 X_PSUBW(X128 a, X128 b) { X128 r; XL(8, r.u16[j_] = a.u16[j_] - b.u16[j_]) }
static inline X128 X_PSUBD(X128 a, X128 b) { X128 r; XL(4, r.u32[j_] = a.u32[j_] - b.u32[j_]) }
static inline X128 X_PSUBQ(X128 a, X128 b) { X128 r; XL(2, r.u64[j_] = a.u64[j_] - b.u64[j_]) }
static inline X128 X_PADDB(X128 a, X128 b) { X128 r; XL(16, r.u8[j_] = a.u8[j_] + b.u8[j_]) }
static inline X128 X_PADDW(X128 a, X128 b) { X128 r; XL(8, r.u16[j_] = a.u16[j_] + b.u16[j_]) }
static inline X128 X_PADDD(X128 a, X128 b) { X128 r; XL(4, r.u32[j_] = a.u32[j_] + b.u32[j_]) }
static inline X128 X_PADDQ(X128 a, X128 b) { X128 r; XL(2, r.u64[j_] = a.u64[j_] + b.u64[j_]) }
static inline uint8_t x_satub(int16_t v) { return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v; }
static inline X128 X_PACKUSWB(X128 a, X128 b) { X128 r; XL(8, (r.u8[j_] = x_satub(a.s16[j_]), r.u8[8 + j_] = x_satub(b.s16[j_]))) }
static inline X128 X_PMINUB(X128 a, X128 b) { X128 r; XL(16, r.u8[j_] = a.u8[j_] < b.u8[j_] ? a.u8[j_] : b.u8[j_]) }
static inline X128 X_PMAXUB(X128 a, X128 b) { X128 r; XL(16, r.u8[j_] = a.u8[j_] > b.u8[j_] ? a.u8[j_] : b.u8[j_]) }
static inline X128 X_PSHUFB(X128 a, X128 b) { X128 r; XL(16, r.u8[j_] = (b.u8[j_] & 0x80) ? 0 : a.u8[b.u8[j_] & 15]) }
static inline X128 X_CMPEQPS(X128 a, X128 b) { X128 r; XL(4, r.u32[j_] = a.f[j_] == b.f[j_] ? 0xFFFFFFFFu : 0) }
static inline X128 X_CMPEQPD(X128 a, X128 b) { X128 r; XL(2, r.u64[j_] = a.d[j_] == b.d[j_] ? ~0ull : 0) }
static inline X128 X_ADDPS(X128 a, X128 b) { X128 r; XL(4, r.f[j_] = a.f[j_] + b.f[j_]) }
static inline X128 X_SUBPS(X128 a, X128 b) { X128 r; XL(4, r.f[j_] = a.f[j_] - b.f[j_]) }
static inline X128 X_MULPS(X128 a, X128 b) { X128 r; XL(4, r.f[j_] = a.f[j_] * b.f[j_]) }
static inline X128 X_ADDPD(X128 a, X128 b) { X128 r; XL(2, r.d[j_] = a.d[j_] + b.d[j_]) }
static inline X128 X_SUBPD(X128 a, X128 b) { X128 r; XL(2, r.d[j_] = a.d[j_] - b.d[j_]) }
static inline X128 X_MULPD(X128 a, X128 b) { X128 r; XL(2, r.d[j_] = a.d[j_] * b.d[j_]) }
static inline X128 X_PSRLW(X128 a, uint64_t n) { X128 r; XL(8, r.u16[j_] = n > 15 ? 0 : a.u16[j_] >> n) }
static inline X128 X_PSRLD(X128 a, uint64_t n) { X128 r; XL(4, r.u32[j_] = n > 31 ? 0 : a.u32[j_] >> n) }
static inline X128 X_PSRLQ(X128 a, uint64_t n) { X128 r; XL(2, r.u64[j_] = n > 63 ? 0 : a.u64[j_] >> n) }
static inline X128 X_PSLLW(X128 a, uint64_t n) { X128 r; XL(8, r.u16[j_] = n > 15 ? 0 : (uint16_t)(a.u16[j_] << n)) }
static inline X128 X_PSLLD(X128 a, uint64_t n) { X128 r; XL(4, r.u32[j_] = n > 31 ? 0 : a.u32[j_] << n) }
static inline X128 X_PSLLQ(X128 a, uint64_t n) { X128 r; XL(2, r.u64[j_] = n > 63 ? 0 : a.u64[j_] << n) }
static inline X128 X_PSRAW(X128 a, uint64_t n) { X128 r; XL(8, r.s16[j_] = (int16_t)(a.s16[j_] >> (n > 15 ? 15 : n))) }
static inline X128 X_PSRAD(X128 a, uint64_t n) { X128 r; XL(4, r.s32[j_] = a.s32[j_] >> (n > 31 ? 31 : n)) }
static inline X128 X_PSRLDQ(X128 a, uint64_t n) { X128 r; XL(16, r.u8[j_] = (j_ + n < 16) ? a.u8[j_ + n] : 0) }
static inline X128 X_PSLLDQ(X128 a, uint64_t n) { X128 r; XL(16, r.u8[j_] = ((uint64_t)j_ >= n && n < 16) ? a.u8[j_ - n] : 0) }
static inline X128 X_CVTDQ2PD(X128 a) { X128 r; r.d[0] = a.s32[0]; r.d[1] = a.s32[1]; return r; }
static inline X128 X_CVTDQ2PS(X128 a) { X128 r; for (int i = 0; i < 4; i++) r.f[i] = (float)a.s32[i]; return r; }
static inline int32_t x_f2i_t(float f) { return (f >= -2147483648.0f && f < 2147483648.0f) ? (int32_t)f : INT32_MIN; }
static inline X128 X_CVTTPS2DQ(X128 a) { X128 r; for (int i = 0; i < 4; i++) r.s32[i] = x_f2i_t(a.f[i]); return r; }
static inline X128 X_CVTPS2DQ(X128 a) { X128 r; for (int i = 0; i < 4; i++) r.s32[i] = x_f2i_t(__builtin_rintf(a.f[i])); return r; }
static inline X128 X_CVTPS2PD(X128 a) { X128 r; r.d[0] = a.f[0]; r.d[1] = a.f[1]; return r; }

/* Instrucciones lock (y xchg con memoria): atomicas del procesador (ldrex/strex en ARM). Hasta el 15-12 iban con un cerrojo por
   direccion, que pierde las escrituras normales simultaneas: soltar un cerrojo con mov mientras otro hilo hace xchg lo dejaba
   tomado para siempre. Todas devuelven el valor anterior. */
#define X64_ATOM(n) \
static inline uint64_t x64_xchg##n(uint64_t a, uint64_t v) { return __atomic_exchange_n((uint##n##_t *)HP(a), (uint##n##_t)v, __ATOMIC_SEQ_CST); } \
static inline uint64_t x64_add##n(uint64_t a, uint64_t v) { return __atomic_fetch_add((uint##n##_t *)HP(a), (uint##n##_t)v, __ATOMIC_SEQ_CST); } \
static inline uint64_t x64_or##n(uint64_t a, uint64_t v) { return __atomic_fetch_or((uint##n##_t *)HP(a), (uint##n##_t)v, __ATOMIC_SEQ_CST); } \
static inline uint64_t x64_and##n(uint64_t a, uint64_t v) { return __atomic_fetch_and((uint##n##_t *)HP(a), (uint##n##_t)v, __ATOMIC_SEQ_CST); } \
static inline uint64_t x64_cas##n(uint64_t a, uint64_t e, uint64_t v) { uint##n##_t x = (uint##n##_t)e; __atomic_compare_exchange_n((uint##n##_t *)HP(a), &x, (uint##n##_t)v, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); return x; }
X64_ATOM(8) X64_ATOM(16) X64_ATOM(32)
#if defined(__x86_64__)
X64_ATOM(64)
#else
/* el juego tiene celdas de 64 bits alineadas solo a 4: ldrexd daria fallo de alineacion; esas van con cerrojo (x64rt.c) */
uint64_t x64_atom64_suelto(uint64_t a, int op, uint64_t e, uint64_t v);   /* 0 xchg, 1 add, 2 or, 3 and, 4 cas */
#define X64_SUELTA(a) __builtin_expect((uint32_t)(a) & 7, 0)
static inline uint64_t x64_xchg64(uint64_t a, uint64_t v) { return X64_SUELTA(a) ? x64_atom64_suelto(a, 0, 0, v) : __atomic_exchange_n((uint64_t *)HP(a), v, __ATOMIC_SEQ_CST); }
static inline uint64_t x64_add64(uint64_t a, uint64_t v) { return X64_SUELTA(a) ? x64_atom64_suelto(a, 1, 0, v) : __atomic_fetch_add((uint64_t *)HP(a), v, __ATOMIC_SEQ_CST); }
static inline uint64_t x64_or64(uint64_t a, uint64_t v) { return X64_SUELTA(a) ? x64_atom64_suelto(a, 2, 0, v) : __atomic_fetch_or((uint64_t *)HP(a), v, __ATOMIC_SEQ_CST); }
static inline uint64_t x64_and64(uint64_t a, uint64_t v) { return X64_SUELTA(a) ? x64_atom64_suelto(a, 3, 0, v) : __atomic_fetch_and((uint64_t *)HP(a), v, __ATOMIC_SEQ_CST); }
static inline uint64_t x64_cas64(uint64_t a, uint64_t e, uint64_t v) { if (X64_SUELTA(a)) return x64_atom64_suelto(a, 4, e, v); __atomic_compare_exchange_n((uint64_t *)HP(a), &e, v, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); return e; }
#endif
/* bucles de espera: obliga a releer la memoria en cada vuelta */
#if defined(__x86_64__)
#define X64_PAUSA() __asm__ volatile("pause" ::: "memory")
#else
#define X64_PAUSA() __asm__ volatile("yield" ::: "memory")
#endif
/* el resto (cmpxchg16b en ARM): cerrojo por direccion */
extern volatile uint8_t x64_locks[64];
void x64_cede(void);   /* con un solo nucleo, quien espera tiene que dejar correr a quien tiene el cerrojo */
static inline uint32_t x64_lock(uint64_t a) {
    uint32_t l = ((uint32_t)a >> 3) & 63;
    while (__atomic_test_and_set(&x64_locks[l], __ATOMIC_ACQUIRE)) x64_cede();
    return l;
}
static inline void x64_unlock(uint32_t l) { __atomic_clear(&x64_locks[l], __ATOMIC_RELEASE); }
/* cmpxchg16b: solo lo usa la cache de despacho de interfaces, que se lee sin cerrojo. En ARM la mitad alta (la cache, que solo
   crece) se escribe antes que la baja (el codigo que la recorre): quien lea a medias recorre de menos, nunca de mas. */
static inline int x64_cas128(uint64_t a, uint64_t *lo, uint64_t *hi, uint64_t nlo, uint64_t nhi) {
#if defined(__x86_64__)
    uint8_t ok; __asm__ volatile("lock cmpxchg16b %1; sete %0" : "=q"(ok), "+m"(*(X128 *)HP(a)), "+a"(*lo), "+d"(*hi) : "b"(nlo), "c"(nhi) : "cc", "memory"); return ok;
#else
    uint32_t l = x64_lock(a); uint64_t vl = M64(a), vh = M64(a + 8); int ok = vl == *lo && vh == *hi;
    if (ok) { M64(a + 8) = nhi; __atomic_thread_fence(__ATOMIC_SEQ_CST); M64(a) = nlo; } else { *lo = vl; *hi = vh; }
    x64_unlock(l); return ok;
#endif
}
#endif
