/* Arnes de PC (fase 3): ejecuta el C traducido de Carrion.exe en Windows x64 con las DLL reales.
 * Uso: arnes.exe <ruta de Carrion.exe> [argumentos del juego...]
 * Lee el .exe de la instalacion del usuario en tiempo de ejecucion: nada del juego se copia ni se distribuye.
 * Registro: arnes.log junto al arnes. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <x86intrin.h>
#include "x64rt.h"
#include "../runtime/win32mini.h"

/* ---------------- registro ---------------- */
static FILE *g_log;
static CRITICAL_SECTION g_logcs;
void bench_log(const char *fmt, ...) {
    va_list ap;
    EnterCriticalSection(&g_logcs);
    va_start(ap, fmt); vfprintf(g_log ? g_log : stderr, fmt, ap); va_end(ap);
    va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap);
    if (g_log) fflush(g_log); fflush(stderr);
    LeaveCriticalSection(&g_logcs);
}
static void dump_traza(int n);
static void textos_net(void);
void bench_fatal(void) { dump_traza(16); textos_net(); bench_log("[error] fin anticipado (hilo %lu)\n", GetCurrentThreadId()); fflush(stderr); if (g_log) fflush(g_log); TerminateProcess(GetCurrentProcess(), 3); }
int x64_load_pe(const uint8_t *d, size_t n, void *(*alloc_low)(size_t));

static uint8_t *IMG;                 /* imagen cargada */
static uint32_t ENTRY_RVA;
static WCHAR g_exe_path[MAX_PATH];

/* ---------------- bloque de paso nativo <-> juego (ver tramp.S) ---------------- */
struct nblk { uint64_t gpr[4]; X128 x[4]; uint64_t cs[8]; uint64_t stk[16]; uint64_t target; uint64_t ret; };
_Static_assert(sizeof(struct nblk) == 0x130, "nblk");
uint64_t nb_call_native(struct nblk *b);
void nb_guest_entry(void);

#define INIMG(a) ((uint64_t)(a) - (uint64_t)g_img < g_img_size)

/* ---------------- estado por hilo ---------------- */
#define GSTACK (8u << 20)
static __thread uint64_t t_gsp;      /* rsp del juego en la llamada nativa en curso (0: ninguna) */
static __thread uint8_t *t_stack;    /* pila del juego de este hilo */
static __thread uint64_t t_ntarget;  /* destino nativo pendiente */
static __thread struct x64_hilo t_hilo;   /* estado del codigo traducido de este hilo (parametro H) */
static uint8_t *tls_tmpl; static size_t tls_raw, tls_zero; static uint64_t *tls_cbs;

static void run_tls_callbacks(uint32_t reason);
X64_TLS struct x64_traza g_traza[64];
X64_TLS uint32_t g_traza_n;
struct hinfo { DWORD tid; struct x64_traza *tr; volatile uint32_t *n; uint32_t visto; };
static struct hinfo g_hilos[128]; static volatile LONG g_nhilos;
static WCHAR g_capdir[MAX_PATH]; static volatile LONG g_frames;
#include "perfil.h"
int x64_sin_manual;   /* en la Vita, CARRION_SIN_MANUAL (vita/main.c); en el PC, la misma variable (wmain) */
int x64_plantas_quietas(void) { static int v = -1; if (v < 0) { char t[8]; v = GetEnvironmentVariableA("CARRION_PLANTAS_QUIETAS", t, sizeof t) && t[0] == '1'; if (v) bench_log("[plantas] quietas: la actualizacion no se hace\n"); } return v; }
int x64_sin_desenfoque(void) { static int v = -1; if (v < 0) { char b[8]; v = GetEnvironmentVariableA("CARRION_RESPLANDOR", b, sizeof b) && b[0] == '0'; } return v; }   /* en el PC, solo si se pide */
static int con_capa(void);
static void ensure_thread(int main_thread) {
    if (t_stack) return;
    t_stack = VirtualAlloc(NULL, GSTACK, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    uint8_t *teb = calloc(1, 0x2000);
    uint8_t **tlsarr = calloc(4, sizeof(void *));
    if (tls_tmpl) { tlsarr[0] = calloc(1, tls_raw + tls_zero + 16); memcpy(tlsarr[0], tls_tmpl, tls_raw); }
    *(uint64_t *)(teb + 0x08) = (uint64_t)(t_stack + GSTACK);   /* StackBase */
    *(uint64_t *)(teb + 0x10) = (uint64_t)t_stack;              /* StackLimit */
    *(uint64_t *)(teb + 0x30) = (uint64_t)teb;                  /* Self */
    *(uint64_t *)(teb + 0x40) = GetCurrentProcessId();
    *(uint64_t *)(teb + 0x48) = GetCurrentThreadId();
    *(uint64_t *)(teb + 0x58) = (uint64_t)tlsarr;               /* ThreadLocalStoragePointer */
    *(uint64_t *)(teb + 0x60) = con_capa() ? w32_peb() : __readgsqword(0x60);
    t_hilo.teb = (GADDR)teb;
    { LONG k = InterlockedIncrement(&g_nhilos) - 1;
      if (k < 128) { g_hilos[k].tid = GetCurrentThreadId(); g_hilos[k].tr = g_traza; g_hilos[k].n = &g_traza_n; } }
    if (!main_thread) run_tls_callbacks(DLL_THREAD_ATTACH);
}

/* ---------------- contadores de llamadas nativas (diagnostico) ---------------- */
#define NCONT 1024
static struct { volatile uint64_t t; volatile LONG n; } g_cont[NCONT];
static void contar_nativa(uint64_t t) {
    unsigned h = (unsigned)((t >> 4) * 2654435761u) & (NCONT - 1);
    for (int i = 0; i < 16; i++, h = (h + 1) & (NCONT - 1)) {
        if (g_cont[h].t == t) { InterlockedIncrement(&g_cont[h].n); return; }
        if (!g_cont[h].t && InterlockedCompareExchange64((volatile LONG64 *)&g_cont[h].t, (LONG64)t, 0) == 0) { InterlockedIncrement(&g_cont[h].n); return; }
    }
}
/* inventario (fase 4a): nombre con el que el juego pidio cada funcion (importacion o GetProcAddress) y quien la llama */
#define NSIMB 2048
static struct { uint64_t a; const char *dll, *nom; char org; } g_simb[NSIMB]; static volatile LONG g_nsimb;
static void simbolo_pedido(uint64_t a, const char *dll, const char *nom, char org) {
    if (!a) return;
    for (LONG i = 0; i < g_nsimb && i < NSIMB; i++) if (g_simb[i].a == a && g_simb[i].nom && !strcmp(g_simb[i].nom, nom)) return;
    LONG k = InterlockedIncrement(&g_nsimb) - 1;
    if (k < NSIMB) { g_simb[k].dll = _strdup(dll); g_simb[k].org = org; g_simb[k].a = a; g_simb[k].nom = _strdup(nom); }
}
#define NLLAM 8192
static struct { volatile uint64_t k; volatile LONG n; } g_llam[NLLAM];   /* clave: destino (48 bits) mezclado con rva de vuelta */
static struct { uint64_t t; uint32_t ret; } g_llamd[NLLAM];
static void contar_llamador(uint64_t t, uint64_t ret) {
    uint32_t r = (uint32_t)(ret - (uint64_t)g_img < g_img_size ? ret - g_img : 0);
    uint64_t k = (t * 0x9E3779B97F4A7C15ull) ^ ((uint64_t)r * 0xC2B2AE3D27D4EB4Full) | 1;
    unsigned h = (unsigned)(k >> 40) & (NLLAM - 1);
    for (int i = 0; i < 32; i++, h = (h + 1) & (NLLAM - 1)) {
        if (g_llam[h].k == k) { InterlockedIncrement(&g_llam[h].n); return; }
        if (!g_llam[h].k && InterlockedCompareExchange64((volatile LONG64 *)&g_llam[h].k, (LONG64)k, 0) == 0) {
            g_llamd[h].t = t; g_llamd[h].ret = r; InterlockedIncrement(&g_llam[h].n); return; }
    }
}
/* nombre "modulo!exportacion+desp" de una direccion nativa */
static void nombre_nativo(uint64_t a, char *out, size_t n) {
    if (w32_nombre(a)) { snprintf(out, n, "capa!%s+0x0", w32_nombre(a)); return; }
    HMODULE m = NULL; char mod[MAX_PATH] = "?";
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)a, &m) || !m) {
        snprintf(out, n, "0x%llX", (unsigned long long)a); return;
    }
    GetModuleFileNameA(m, mod, sizeof mod);
    const char *base = strrchr(mod, '\\'); base = base ? base + 1 : mod;
    uint8_t *b = (uint8_t *)m; IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    const char *best = NULL; uint64_t bd = ~0ull;
    if (dd->VirtualAddress) {
        IMAGE_EXPORT_DIRECTORY *ed = (IMAGE_EXPORT_DIRECTORY *)(b + dd->VirtualAddress);
        DWORD *fn = (DWORD *)(b + ed->AddressOfFunctions), *nm = (DWORD *)(b + ed->AddressOfNames);
        WORD *ord = (WORD *)(b + ed->AddressOfNameOrdinals);
        for (DWORD i = 0; i < ed->NumberOfNames; i++) {
            uint64_t f = (uint64_t)b + fn[ord[i]];
            if (f <= a && a - f < bd) { bd = a - f; best = (const char *)(b + nm[i]); }
        }
    }
    if (best) snprintf(out, n, "%s!%s+0x%llX", base, best, (unsigned long long)bd);
    else snprintf(out, n, "%s+0x%llX", base, (unsigned long long)(a - (uint64_t)b));
}
static void top_nativas(void) {
    static LONG prev[NCONT];
    int idx[6] = { -1, -1, -1, -1, -1, -1 }; LONG dv[6] = { 0 };
    for (int h = 0; h < NCONT; h++) {
        LONG d = g_cont[h].n - prev[h]; prev[h] = g_cont[h].n;
        for (int k = 0; k < 6; k++) if (d > dv[k]) { for (int j = 5; j > k; j--) { dv[j] = dv[j - 1]; idx[j] = idx[j - 1]; } dv[k] = d; idx[k] = h; break; }
    }
    for (int k = 0; k < 6 && idx[k] >= 0; k++) {
        char nm[300]; nombre_nativo(g_cont[idx[k]].t, nm, sizeof nm);
        bench_log("    nativa %8ld llamadas: %s\n", dv[k], nm);
    }
}

/* inventario.txt: S origen dll nombre direccion | N llamadas direccion modulo!export | C llamadas direccion rva_vuelta */
static void inventario_volcar(void) {
    WCHAR fn[MAX_PATH]; swprintf(fn, MAX_PATH, L"%ls\\inventario.txt", g_capdir);
    FILE *f = _wfopen(fn, L"w"); if (!f) return;
    fprintf(f, "F %ld\n", g_frames);
    for (LONG i = 0; i < g_nsimb && i < NSIMB; i++) if (g_simb[i].nom) fprintf(f, "S %c %s %s %llX\n", g_simb[i].org, g_simb[i].dll, g_simb[i].nom, (unsigned long long)g_simb[i].a);
    for (int h = 0; h < NCONT; h++) if (g_cont[h].n) { char nm[300]; nombre_nativo(g_cont[h].t, nm, sizeof nm); fprintf(f, "N %ld %llX %s\n", g_cont[h].n, (unsigned long long)g_cont[h].t, nm); }
    for (int h = 0; h < NLLAM; h++) if (g_llam[h].n) fprintf(f, "C %ld %llX %X\n", g_llam[h].n, (unsigned long long)g_llamd[h].t, g_llamd[h].ret);
    fclose(f);
}

#ifdef X64_PERFIL
static void nativas_volcar(FILE *f, int reset) {
    static LONG base[NCONT];
    for (int h = 0; h < NCONT; h++) {
        if (reset) base[h] = g_cont[h].n;
        else if (g_cont[h].n != base[h]) { char nm[300]; nombre_nativo(g_cont[h].t, nm, sizeof nm); fprintf(f, "N %ld %s\n", g_cont[h].n - base[h], nm); }
    }
}
#endif

/* ---------------- frames: SDL_GL_SwapWindow (fps y capturas del framebuffer) ---------------- */
static uint64_t g_swap; 
static uint64_t g_poll;                           /* SDL_PollEvent: se ocultan la perdida de foco y el minimizado */
static uint64_t g_mouse1, g_mouse2, g_mouse3;     /* SDL_GetMouseState, SDL_GetGlobalMouseState, SDL_GetRelativeMouseState */
static volatile uint32_t g_botones;               /* botones del raton del guion (SDL_BUTTON_LMASK=1, RMASK=4) */
/* aislamiento del escritorio: nunca pantalla completa, ventana fuera de los monitores (CARRION_VER=1: a la vista), sin activarse,
   sin mover el cursor del usuario ni leer su raton */
static uint64_t w_crea, w_full, w_pos, w_show, w_warp; static void (*w_getpos)(uint64_t, int *, int *);
static uint64_t g_win, w_flags; static HWND g_hwnd;
static int a_la_vista(void) { static int v = -1; if (v < 0) { char b[8]; v = GetEnvironmentVariableA("CARRION_VER", b, sizeof b) && b[0] == '1'; } return v; }
static int x_ventana(void) { return a_la_vista() ? 60 : GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) + 200; }
static BOOL CALLBACK busca_hwnd(HWND h, LPARAM p) { char c[64]; GetClassNameA(h, c, sizeof c); if (!strcmp(c, "SDL_app")) { *(HWND *)p = h; return FALSE; } return TRUE; }
/* devuelve 1 si la llamada ya esta atendida */
static int ventana_antes(uint64_t t, struct nblk *b) {
    if (!t) return 0;
    if (t == w_full || t == w_warp) { b->ret = 0; return 1; }
    if (t == w_crea) { b->gpr[1] = (uint32_t)x_ventana(); b->gpr[2] = 60; b->stk[1] = (b->stk[1] & ~0x1005ull) | 8; }   /* ni FULLSCREEN ni SHOWN; HIDDEN */
    if (t == w_pos) { b->gpr[1] = (uint32_t)x_ventana(); b->gpr[2] = 60; }
    if (t == w_show && g_hwnd) { ShowWindow(g_hwnd, SW_SHOWNOACTIVATE); b->ret = 0; return 1; }
    return 0;
}
static void ventana_despues(uint64_t t, struct nblk *b) {
    if (t && t == w_flags) b->ret |= 0x600;      /* INPUT_FOCUS | MOUSE_FOCUS: MonoGame solo lee los botones con el raton encima */
    if (!t || t != w_crea || !b->ret) return;
    g_win = b->ret; EnumThreadWindows(GetCurrentThreadId(), busca_hwnd, (LPARAM)&g_hwnd);
    if (g_hwnd) SetWindowLongPtrW(g_hwnd, GWL_EXSTYLE, GetWindowLongPtrW(g_hwnd, GWL_EXSTYLE) | WS_EX_NOACTIVATE);
    bench_log("[sdl] ventana creada sin pantalla completa, x=%d (hwnd %p)\n", x_ventana(), (void *)g_hwnd);
}
static void resolver_swap(void) {
    static int hecho; if (hecho) return;
    HMODULE m = GetModuleHandleA("SDL2.dll"); if (!m) return;
    g_swap = (uint64_t)GetProcAddress(m, "SDL_GL_SwapWindow"); hecho = 1;
    g_mouse1 = (uint64_t)GetProcAddress(m, "SDL_GetMouseState");
    g_mouse2 = (uint64_t)GetProcAddress(m, "SDL_GetGlobalMouseState");
    g_mouse3 = (uint64_t)GetProcAddress(m, "SDL_GetRelativeMouseState");
    g_poll = (uint64_t)GetProcAddress(m, "SDL_PollEvent");
    w_crea = (uint64_t)GetProcAddress(m, "SDL_CreateWindow"); w_full = (uint64_t)GetProcAddress(m, "SDL_SetWindowFullscreen");
    w_pos = (uint64_t)GetProcAddress(m, "SDL_SetWindowPosition"); w_show = (uint64_t)GetProcAddress(m, "SDL_ShowWindow");
    w_flags = (uint64_t)GetProcAddress(m, "SDL_GetWindowFlags"); w_warp = (uint64_t)GetProcAddress(m, "SDL_WarpMouseInWindow"); w_getpos = (void *)GetProcAddress(m, "SDL_GetWindowPosition");
    bench_log("[sdl] SDL2.dll cargada; SDL_GL_SwapWindow en %p\n", (void *)g_swap);
}
static int gl_nulo(void);
static void capturar(uint64_t win, int n) {
    if (gl_nulo()) return;
    HMODULE sdl = GetModuleHandleA("SDL2.dll"), gl = GetModuleHandleA("opengl32.dll");
    if (!sdl || !gl) return;
    void (*getsize)(uint64_t, int *, int *) = (void *)GetProcAddress(sdl, "SDL_GL_GetDrawableSize");
    void (*readpix)(int, int, int, int, unsigned, unsigned, void *) = (void *)GetProcAddress(gl, "glReadPixels");
    void (*readbuf)(unsigned) = (void *)GetProcAddress(gl, "glReadBuffer");
    void (*bindfb)(unsigned, unsigned) = NULL;
    void *(*gpa)(const char *) = (void *)GetProcAddress(gl, "wglGetProcAddress");
    if (gpa) bindfb = (void *)gpa("glBindFramebuffer");
    int w = 0, h = 0; if (getsize) getsize(win, &w, &h);
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || !readpix) return;
    uint8_t *px = malloc((size_t)w * h * 4); if (!px) return;
    if (bindfb) bindfb(0x8CA8 /* GL_READ_FRAMEBUFFER */, 0);
    if (readbuf) readbuf(0x0405 /* GL_BACK */);
    readpix(0, 0, w, h, 0x80E1 /* GL_BGRA */, 0x1401 /* UNSIGNED_BYTE */, px);
    WCHAR fn[MAX_PATH]; swprintf(fn, MAX_PATH, L"%ls\\captura_%03d.bmp", g_capdir, n);
    FILE *f = _wfopen(fn, L"wb");
    if (f) {
        BITMAPFILEHEADER bf = { 0x4D42, (DWORD)(54 + (size_t)w * h * 4), 0, 0, 54 };
        BITMAPINFOHEADER bi = { sizeof bi, w, h, 1, 32, BI_RGB, 0, 2835, 2835, 0, 0 };   /* de abajo arriba, como GL */
        fwrite(&bf, sizeof bf, 1, f); fwrite(&bi, sizeof bi, 1, f); fwrite(px, (size_t)w * h * 4, 1, f); fclose(f);
        uint32_t (*wf)(uint64_t) = (void *)GetProcAddress(sdl, "SDL_GetWindowFlags");
        bench_log("[sdl] captura %d (%dx%d) ventana 0x%X en %ls\n", n, w, h, wf ? wf(win) : 0, fn);
    }
    free(px);
}
/* guion de teclas: CARRION_TECLAS="8:RETURN,10:DOWN,12.5:z" (segundos desde el primer frame) */
struct tecla { DWORD t; int sc, sym, fase; };
static struct tecla g_tec[64]; static int g_ntec;
static void cargar_guion(void) {
    char buf[1024]; if (!GetEnvironmentVariableA("CARRION_TECLAS", buf, sizeof buf)) return;
    static const struct { const char *n; int sc, sym; } T[] = {
        { "RETURN", 40, 13 }, { "ESCAPE", 41, 27 }, { "SPACE", 44, 32 }, { "UP", 82, 0x40000052 }, { "DOWN", 81, 0x40000051 },
        { "LEFT", 80, 0x40000050 }, { "RIGHT", 79, 0x4000004F }, { "LSHIFT", 225, 0x400000E1 }, { "TAB", 43, 9 } };
    for (char *tok = strtok(buf, ","); tok && g_ntec < 64; tok = strtok(NULL, ",")) {
        char *c = strchr(tok, ':'); if (!c) continue; *c++ = 0;
        struct tecla *k = &g_tec[g_ntec]; k->t = (DWORD)(atof(tok) * 1000); k->sc = 0;
        for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (!_stricmp(c, T[i].n)) { k->sc = T[i].sc; k->sym = T[i].sym; }
        if (!k->sc && c[0] >= 'a' && c[0] <= 'z' && !c[1]) { k->sc = 4 + (c[0] - 'a'); k->sym = c[0]; }
        if (!_stricmp(c, "CLICK")) { k->sc = -1; k->sym = 1; }       /* boton izquierdo */
        if (!_stricmp(c, "CLICKD")) { k->sc = -1; k->sym = 4; }      /* boton derecho */
        if (k->sc) { bench_log("[teclas] %s a los %.1f s\n", c, k->t / 1000.0); g_ntec++; }
    }
}
static void pulsar(uint64_t win, struct tecla *k, int baja) {
    if (k->sc < 0) {
        if (baja) g_botones |= k->sym; else g_botones &= ~k->sym;
        bench_log("[teclas] raton %s 0x%X (frame %ld)\n", baja ? "baja" : "sube", k->sym, g_frames); return;
    }
    HMODULE sdl = GetModuleHandleA("SDL2.dll"); if (!sdl) return;
    int (*push)(void *) = (void *)GetProcAddress(sdl, "SDL_PushEvent");
    uint32_t (*wid)(uint64_t) = (void *)GetProcAddress(sdl, "SDL_GetWindowID");
    uint8_t ev[56] = { 0 };
    *(uint32_t *)(ev + 0) = baja ? 0x300 : 0x301;                 /* SDL_KEYDOWN / SDL_KEYUP */
    *(uint32_t *)(ev + 8) = wid ? wid(win) : 0;
    ev[12] = baja ? 1 : 0;                                          /* state */
    *(int32_t *)(ev + 16) = k->sc; *(int32_t *)(ev + 20) = k->sym;
    if (push) push(ev);
    bench_log("[teclas] %s scancode %d (frame %ld)\n", baja ? "baja" : "sube", k->sc, g_frames);
}
static void antes_de_swap(uint64_t win) {
    static DWORD t_next, t0; static int ncap;
    LONG f = InterlockedIncrement(&g_frames);
    DWORD now = GetTickCount();
    if (f == 1) { t_next = now + 5000; t0 = now; cargar_guion(); bench_log("[sdl] primer frame\n"); }
    if (f % 60 == 1 && !gl_nulo()) {   /* sin esperar al refresco: con la pantalla apagada el intercambio se queda parado (los fps los marca CARRION_FPS) */
        HMODULE sdl = GetModuleHandleA("SDL2.dll"); int (*si)(int) = sdl ? (void *)GetProcAddress(sdl, "SDL_GL_SetSwapInterval") : NULL; if (si) si(0);
    }
    for (int i = 0; i < g_ntec; i++) {
        struct tecla *k = &g_tec[i];
        if (k->fase == 0 && now - t0 >= k->t) { pulsar(win, k, 1); k->fase = 1; }
        else if (k->fase == 1 && now - t0 >= k->t + (k->sc < 0 ? 250 : k->sc == 44 ? 700 : 120)) { pulsar(win, k, 0); k->fase = 2; }
    }
    if ((LONG)(now - t_next) >= 0 && ncap < 40) { t_next = now + 5000; capturar(win, ++ncap); }
}

/* paseo automatico (CARRION_PASEO=segundo de inicio): el raton recorre objetivos pseudoaleatorios repetibles con el boton
   izquierdo pulsado (mover la criatura) y pulsos del derecho (agarrar); sirve de jugador para medir con movimiento. */
static double g_paseo = -1; static int g_fps, g_psx = 960, g_psy = 540; static volatile int g_paseando;
/* tiempo de CPU del hilo principal por fotograma (sin las esperas): para comparar versiones con CARRION_FPS=30 y CARRION_GLNULO=1 */
static void mide_cpu(void) {
    static uint64_t c0; static int n; static double hz; uint64_t c; QueryThreadCycleTime(GetCurrentThread(), &c);
    if (!hz) { LARGE_INTEGER f, a, z; uint64_t x, y; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); x = __rdtsc(); do QueryPerformanceCounter(&z); while (z.QuadPart - a.QuadPart < f.QuadPart / 50); y = __rdtsc(); hz = (double)(y - x) * f.QuadPart / (z.QuadPart - a.QuadPart); QueryThreadCycleTime(GetCurrentThread(), &c); c0 = c; return; }
    if (++n == 300) {
        static uint64_t ant[128]; static HANDLE h[128]; double mayor = 0; int m = -1;   /* el hilo del juego que mas CPU gasta aparte del principal: en los niveles, el de fisica */
        for (int k = 0; k < 128 && k < g_nhilos; k++) { uint64_t t; if (g_hilos[k].tid == GetCurrentThreadId()) continue;
            if (!h[k]) h[k] = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, g_hilos[k].tid);
            if (!h[k] || !QueryThreadCycleTime(h[k], &t)) continue;
            double d = (double)(t - ant[k]) / hz * 1000 / n; ant[k] = t; if (d > mayor) { mayor = d; m = k; } }
        bench_log("[cpu] fotograma %ld: hilo principal %.3f ms de CPU por fotograma; otro %d: %.3f ms\n", g_frames, (double)(c - c0) / hz * 1000 / n, m, mayor); n = 0; c0 = c; }
}
static void despues_de_swap(void) {
    static int ini; static LARGE_INTEGER f, t0, sig; LARGE_INTEGER t;
    if (!ini) { char b[32]; ini = 1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0); sig = t0;
        if (GetEnvironmentVariableA("CARRION_FPS", b, sizeof b)) g_fps = atoi(b);
        if (GetEnvironmentVariableA("CARRION_PASEO", b, sizeof b)) g_paseo = atof(b); }
    { static int m = -1; if (m < 0) m = GetEnvironmentVariableA("CARRION_CPU", NULL, 0) > 0; if (m) mide_cpu(); }
    if (g_fps > 0) {
        sig.QuadPart += f.QuadPart / g_fps; QueryPerformanceCounter(&t);
        if (t.QuadPart > sig.QuadPart + f.QuadPart / 4) sig = t;
        while (t.QuadPart < sig.QuadPart) { if (sig.QuadPart - t.QuadPart > f.QuadPart / 300) Sleep(1); QueryPerformanceCounter(&t); }
    }
    QueryPerformanceCounter(&t); double s = (double)(t.QuadPart - t0.QuadPart) / f.QuadPart;
    perfil_frame(s);
    if (g_paseo >= 0 && s >= g_paseo) {
        uint32_t k = (uint32_t)((s - g_paseo) / 1.2), h = (k + 1) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
        g_psx = 200 + (int)(h % 1520); g_psy = 150 + (int)((h >> 12) % 780); g_paseando = 1;
        g_botones = 1u | ((k % 3 == 2) ? 4u : 0);
    }
}

/* con MOUSE_FOCUS, MonoGame toma la posicion del evento de movimiento */
static void mover_raton(uint64_t win) {
    static int ux = -1, uy = -1; if (g_psx == ux && g_psy == uy) return;
    HMODULE sdl = GetModuleHandleA("SDL2.dll"); if (!sdl) return;
    int (*push)(void *) = (void *)GetProcAddress(sdl, "SDL_PushEvent"); uint32_t (*wid)(uint64_t) = (void *)GetProcAddress(sdl, "SDL_GetWindowID");
    int32_t ev[14] = { 0x400, 0, (int32_t)wid(win), 0, (int32_t)g_botones, g_psx, g_psy, g_psx - ux, g_psy - uy };   /* SDL_MOUSEMOTION */
    ux = g_psx; uy = g_psy; push(ev);
}

/* CARRION_GLTRAZA=f1,f2,...: todas las llamadas a SDL, OpenGL, FMOD y Steam de esos frames (y las de antes del primero) con sus
   argumentos, en gltraza.txt; los shaders del juego, en shaders\\NNN.glsl. Es material del juego: no sale de work/. */
static struct { uint64_t a; char n[64]; } g_gl[256]; static int g_ngl; static FILE *g_glf; static LONG g_glfr[16]; static int g_nglfr = -1;
static void gl_traza(uint64_t t, struct nblk *b) {
    static uint64_t gpa; static int nsh;
    if (g_nglfr < 0) { char v[128]; g_nglfr = 0; if (GetEnvironmentVariableA("CARRION_GLTRAZA", v, sizeof v)) { for (char *p = strtok(v, ","); p && g_nglfr < 16; p = strtok(NULL, ",")) g_glfr[g_nglfr++] = atoi(p); WCHAR fn[MAX_PATH]; swprintf(fn, MAX_PATH, L"%ls\\gltraza.txt", g_capdir); g_glf = _wfopen(fn, L"w"); } }
    if (!g_glf) return;
    if (!gpa) { HMODULE m = GetModuleHandleA("SDL2.dll"); if (m) gpa = (uint64_t)GetProcAddress(m, "SDL_GL_GetProcAddress"); }
    if (t == gpa && gpa) { int i = 0; while (i < g_ngl && g_gl[i].a != b->ret) i++; if (i == g_ngl && b->ret && g_ngl < 256) { g_gl[i].a = b->ret; snprintf(g_gl[i].n, 64, "%s", (char *)b->gpr[0]); g_ngl++; } fprintf(g_glf, "GPA %s\n", (char *)b->gpr[0]); return; }
    const char *n = NULL; char nm[300]; for (int i = 0; i < g_ngl; i++) if (g_gl[i].a == t) n = g_gl[i].n;
    if (n && !strcmp(n, "glShaderSource")) {
        WCHAR fn[MAX_PATH]; swprintf(fn, MAX_PATH, L"%ls\\shaders", g_capdir); CreateDirectoryW(fn, NULL); swprintf(fn, MAX_PATH, L"%ls\\shaders\\%03d.glsl", g_capdir, (int)b->gpr[0]); FILE *f = _wfopen(fn, L"wb"); nsh++;
        char **s = (char **)b->gpr[2]; int32_t *l = (int32_t *)b->gpr[3]; for (int i = 0; f && i < (int)b->gpr[1]; i++) fwrite(s[i], 1, l && l[i] >= 0 ? (size_t)l[i] : strlen(s[i]), f); if (f) fclose(f);
    }
    if (n && (strstr(n, "Framebuffers") || strstr(n, "Renderbuffers") || strstr(n, "Textures")) && (!strncmp(n, "glGen", 5) || !strncmp(n, "glDelete", 8)))
        fprintf(g_glf, "VIDA %ld %s %d %u\n", g_frames, n, (int)b->gpr[0], b->gpr[1] ? *(uint32_t *)b->gpr[1] : 0);
    static long ndib; if (n && !strncmp(n, "glDraw", 6)) ndib++;
    if (n && !strcmp(n, "glBindFramebuffer")) { fprintf(g_glf, "BIND %ld %llX %ld\n", g_frames, (unsigned long long)b->gpr[1], ndib); ndib = 0; }
    if (n && (!strcmp(n, "glTexImage2D") || !strcmp(n, "glRenderbufferStorage") || !strcmp(n, "glRenderbufferStorageMultisample") || !strcmp(n, "glBindTexture") || !strcmp(n, "glFramebufferTexture2D")))
        fprintf(g_glf, "TAM %ld %s %llX %llX %llX %llX %llX %llX %llX\n", g_frames, n, (unsigned long long)b->gpr[0], (unsigned long long)b->gpr[1], (unsigned long long)b->gpr[2], (unsigned long long)b->gpr[3], (unsigned long long)b->stk[0], (unsigned long long)b->stk[1], (unsigned long long)b->stk[2]);
    int si = g_frames < 1; for (int i = 0; i < g_nglfr; i++) if (g_glfr[i] == g_frames) si = 1;
    if (!si) return;
    if (!n) { nombre_nativo(t, nm, sizeof nm); n = strchr(nm, '!') ? strchr(nm, '!') + 1 : nm; }
    fprintf(g_glf, "%ld %s", g_frames, n); for (int i = 0; i < 4; i++) fprintf(g_glf, " %llX", (unsigned long long)b->gpr[i]); for (int i = 0; i < 5; i++) fprintf(g_glf, " %llX", (unsigned long long)b->stk[i]);
    fprintf(g_glf, " | %g %g %g %g -> %llX", b->x[0].f[0], b->x[1].f[0], b->x[2].f[0], b->x[3].f[0], (unsigned long long)b->ret);
    if (strstr(n, "AttribLocation") || strstr(n, "UniformLocation") || strstr(n, "GetEvent") || strstr(n, "LoadLibrary")) fprintf(g_glf, " \"%.60s\"", (char *)b->gpr[1]);
    fputc('\n', g_glf); fflush(g_glf);
}

/* CARRION_GLNULO=1: OpenGL de mentira (no dibuja nada). Para contar instrucciones y comparar reescrituras sin depender de la grafica:
   con la pantalla apagada Windows solo da el OpenGL basico y el juego no puede crear el dispositivo. La logica y las llamadas GL son las mismas. */
static uint32_t gn_id; static uint8_t *gn_buf;
static uint64_t gn_cero(void) { return 0; }
static uint64_t gn_nuevo(void) { return ++gn_id; }
static uint64_t gn_gen(int n, uint32_t *p) { for (int i = 0; i < n; i++) p[i] = ++gn_id; return 0; }
static uint64_t gn_fb(void) { return 0x8CD5; }
static uint64_t gn_param(uint32_t o, uint32_t q, int *p) { (void)o; *p = q == 0x8B84 ? 0 : 1; return 0; }   /* INFO_LOG_LENGTH 0; estados y consultas, bien */
static uint64_t gn_sitio(uint32_t pr, const char *n) { (void)pr; int v = 0; for (; *n; n++) if (*n >= '0' && *n <= '9') v = v * 10 + *n - '0'; return v & 15; }
static uint64_t gn_mapa(void) { if (!gn_buf) gn_buf = VirtualAlloc(NULL, 64u << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); return (uint64_t)gn_buf; }
static uint64_t gn_int(uint32_t q, int *p) {
    *p = q == 0x0D33 ? 16384 : q == 0x8872 || q == 0x8869 || q == 0x8B4C || q == 0x8B4D || q == 0x84FF ? 16 : q == 0x8824 ? 8 : q == 0x8D57 ? 8 : q == 0x821B ? 4 : q == 0x821C ? 6 : 0; return 0; }
static const char *gn_texto(uint32_t q) {
    return q == 0x1F02 ? "4.6.0 nulo" : q == 0x1F03 ? "GL_ARB_framebuffer_object GL_EXT_framebuffer_object GL_EXT_texture_compression_s3tc GL_EXT_texture_compression_dxt1 GL_EXT_texture_filter_anisotropic "
        "GL_EXT_texture_sRGB GL_ARB_depth_clamp GL_ARB_texture_float GL_ARB_half_float_pixel GL_EXT_framebuffer_sRGB GL_ARB_draw_buffers_blend" : "nulo"; }
static int gl_nulo(void) { static int v = -1; if (v < 0) { char b[8]; v = GetEnvironmentVariableA("CARRION_GLNULO", b, sizeof b) && b[0] == '1'; } return v; }
static int gl_nulo_antes(uint64_t t, struct nblk *b) {
    static uint64_t gpa, sw, mk, cc, dc, si, sa; static int hecho; if (!gl_nulo()) return 0;
    if (!hecho) { HMODULE m = GetModuleHandleA("SDL2.dll"); if (!m) return 0; hecho = 1;
#define G(v, n) v = (uint64_t)GetProcAddress(m, n)
        G(gpa, "SDL_GL_GetProcAddress"); G(sw, "SDL_GL_SwapWindow"); G(mk, "SDL_GL_MakeCurrent"); G(cc, "SDL_GL_CreateContext"); G(dc, "SDL_GL_DeleteContext"); G(si, "SDL_GL_SetSwapInterval"); G(sa, "SDL_GL_SetAttribute"); }
#undef G
    if (t == sw || t == mk || t == dc || t == si || t == sa) { b->ret = 0; return 1; }
    if (t == cc) { b->ret = 0x1000; bench_log("[gl] nulo: no se dibuja nada\n"); return 1; }
    if (t != gpa) return 0;
    const char *n = (const char *)b->gpr[0]; void *f = gn_cero;
    if (!strncmp(n, "glGen", 5) && n[strlen(n) - 1] != 'p' && !strstr(n, "Mipmap")) f = gn_gen;
    else if (!strcmp(n, "glCreateShader") || !strcmp(n, "glCreateProgram")) f = gn_nuevo;
    else if (!strncmp(n, "glCheckFramebufferStatus", 24)) f = gn_fb;
    else if (!strcmp(n, "glGetShaderiv") || !strcmp(n, "glGetProgramiv") || !strncmp(n, "glGetQueryObject", 16)) f = gn_param;
    else if (!strcmp(n, "glGetAttribLocation") || !strcmp(n, "glGetUniformLocation")) f = gn_sitio;
    else if (!strcmp(n, "glMapBuffer")) f = gn_mapa;
    else if (!strcmp(n, "glGetIntegerv")) f = gn_int;
    else if (!strcmp(n, "glGetString")) f = gn_texto;
    b->ret = (uint64_t)f; return 1;
}

/* ---------------- llamada del juego a una funcion nativa ---------------- */
static uint64_t call_native_with(uint64_t target, X64_P) {
    struct nblk b;
    if (target < 0x10000) {
        uint64_t ra = M64(rsp);
        bench_log("[error] llamada a puntero invalido 0x%llX desde rva 0x%llX (rcx=0x%llX rdx=0x%llX)\n", (unsigned long long)target,
                  (unsigned long long)(INIMG(ra) ? ra - g_img : ra), (unsigned long long)rcx, (unsigned long long)rdx);
        bench_fatal();
    }
    b.gpr[0] = rcx; b.gpr[1] = rdx; b.gpr[2] = r8; b.gpr[3] = r9;
    { double xa[4] = { xa0, xa1, xa2, xa3 }; for (int i = 0; i < 4; i++) { memcpy(&b.x[i].u64[0], &xa[i], 8); b.x[i].u64[1] = 0; } }
    for (int i = 0; i < 16; i++) b.stk[i] = M64(rsp + 0x28 + 8 * i);
    b.target = target; contar_llamador(target, M64(rsp));
    if (!g_swap) resolver_swap();
    if (target == g_swap && g_swap) antes_de_swap(rcx);
    uint64_t cs[8]; memcpy(cs, g_cs, sizeof cs);       /* el nativo conserva los registros del juego */
    uint64_t save = t_gsp; t_gsp = rsp;
    if (!gl_nulo_antes(target, &b) && !ventana_antes(target, &b)) nb_call_native(&b);
    gl_traza(target, &b); ventana_despues(target, &b);
    t_gsp = save;
    if (target == g_swap && g_swap) { despues_de_swap(); mover_raton(rcx); }
    if (target == g_poll && g_poll && (uint32_t)b.ret && rcx && M32(rcx) == 0x200) {      /* SDL_WINDOWEVENT */
        int ev = M8(rcx + 12);
        bench_log("[sdl] evento de ventana %d%s\n", ev, ev == 7 || ev == 13 ? " (oculto al juego)" : "");
        if (ev == 7 || ev == 13) M8(rcx + 12) = 0;        /* MINIMIZED, FOCUS_LOST: el juego sigue creyendose activo */
    }
    if (target && (target == g_mouse1 || target == g_mouse2)) {      /* raton del guion, nunca el del usuario */
        int wx = 0, wy = 0; if (target == g_mouse2 && g_win && w_getpos) w_getpos(g_win, &wx, &wy);
        if (rcx) M32(rcx) = (uint32_t)(g_psx + wx); if (rdx) M32(rdx) = (uint32_t)(g_psy + wy);
        b.ret = g_botones;
    }
    memcpy(g_cs, cs, sizeof cs);
    g_x[0] = b.x[0];
    return b.ret;
}
static uint64_t call_native(X64_P) {
    return call_native_with(t_ntarget, rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}

/* funciones del sistema que hay que emular (direccion real -> version propia) */
struct ovr { uint64_t addr; xfn fn; const char *name; };
static struct ovr g_ovr[64]; static int g_novr;
static uint64_t real_of(const char *name);
#define ARG5 M64(rsp + 0x28)
#define ARG6 M64(rsp + 0x30)

static uint64_t o_GetModuleHandleW(X64_P) {
    if (!rcx) return g_img;
    return call_native_with(real_of("GetModuleHandleW"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
static uint64_t o_GetModuleHandleExW(X64_P) {
    if ((!rdx && !(rcx & GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS)) || ((rcx & GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS) && INIMG(rdx))) {
        if (r8) { M64(r8) = g_img; }
        return 1;
    }
    return call_native_with(real_of("GetModuleHandleExW"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
static uint64_t o_GetModuleFileNameW(X64_P) {
    if (rcx && rcx != g_img) return call_native_with(real_of("GetModuleFileNameW"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    size_t n = wcslen(g_exe_path);
    if (r8 == 0) return 0;
    size_t c = n < r8 ? n : r8 - 1;
    memcpy((void *)HP(rdx), g_exe_path, c * 2); ((WCHAR *)HP(rdx))[c] = 0;
    return c;
}
static uint64_t o_RtlPcToFileHeader(X64_P) {
    if (INIMG(rcx)) { M64(rdx) = g_img; return g_img; }
    return call_native_with(real_of("RtlPcToFileHeader"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
static uint64_t o_RtlCaptureContext(X64_P) {
    CONTEXT *c = (CONTEXT *)HP(rcx);
    RtlCaptureContext(c);                       /* rellena segmentos, flags y MXCSR */
    c->Rip = M64(rsp); c->Rsp = rsp + 8;        /* vista del juego: vuelta a la funcion que llamo */
    c->Rcx = rcx; c->Rdx = rdx; c->R8 = r8; c->R9 = r9;
    c->Rbx = g_cs[0]; c->Rbp = g_cs[1]; c->Rsi = g_cs[2]; c->Rdi = g_cs[3];
    c->R12 = g_cs[4]; c->R13 = g_cs[5]; c->R14 = g_cs[6]; c->R15 = g_cs[7];
    return 0;
}
static uint64_t o_CreateThread(X64_P) {
    /* el codigo traducido usa mas pila C que el original: reserva 64 MB por hilo */
    uint64_t flags = ARG5, tid = ARG6;
    HANDLE h = CreateThread((LPSECURITY_ATTRIBUTES)HP(rcx), 64u << 20, (LPTHREAD_START_ROUTINE)HP(r8), (void *)HP(r9),
                            (DWORD)(flags | STACK_SIZE_PARAM_IS_A_RESERVATION), (DWORD *)HP(tid));
    bench_log("[hilo] CreateThread inicio=0x%llX (rva 0x%llX) -> %p\n", (unsigned long long)r8,
              (unsigned long long)(INIMG(r8) ? r8 - g_img : 0), h);
    return (uint64_t)h;
}

/* vuelca las direcciones de vuelta del juego que haya en la pila (diagnostico) */
static void dump_guest_stack(GSP rsp, int n) {
    int k = 0;
    for (int i = 0; i < 512 && k < n; i++) {
        uint64_t v = M64(rsp + 8 * i);
        if (INIMG(v) && v - g_img >= 0x1000) { bench_log("    [pila+0x%03X] rva 0x%llX\n", 8 * i, (unsigned long long)(v - g_img)); k++; }
    }
}
static uint64_t o_IsProcessorFeaturePresent(X64_P) {
    if ((uint32_t)rcx == 0x17) { bench_log("[error] __report_gsfailure (cookie de pila): pila del juego\n"); dump_guest_stack(rsp, 16); }
    return call_native_with(real_of("IsProcessorFeaturePresent"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
static uint64_t o_AddVectoredExceptionHandler(X64_P) {
    /* el manejador del arnes debe ir siempre primero (desvia los saltos nativos a la imagen) */
    bench_log("[veh] el juego registra un manejador en rva 0x%llX (primero=%llu): se pone detras\n",
              (unsigned long long)(INIMG(rdx) ? rdx - g_img : rdx), (unsigned long long)rcx);
    return call_native_with(real_of("AddVectoredExceptionHandler"), rsp, H, 0, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
static uint64_t o_SetUnhandledExceptionFilter(X64_P) {
    bench_log("[veh] SetUnhandledExceptionFilter rva 0x%llX\n", (unsigned long long)(INIMG(rcx) ? rcx - g_img : rcx));
    return call_native_with(real_of("SetUnhandledExceptionFilter"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
static volatile LONG g_npar, g_hist[8], g_parmax; static int sin_susp(void); static int con_capa(void);
/* CARRION_MONTON=1: que hay en el monticulo del GC, por tipo (tabla de metodos). Se lee con el juego en marcha y cuenta
   tambien la basura aun sin recoger: es una aproximacion. Segmento: +0 fin usado, +0x10 fin reservado, +0x20 primer objeto. */
static void monton(void) {
    enum { NT = 4096 }; static struct { uint32_t rva, n; uint64_t b; } t[NT]; memset(t, 0, sizeof t);
    uint64_t seg = M64(g_img + 0x1BBABA0), n, b, tot = 0; int i = 0, nseg = 0, perdidos = 0;
    while ((b = w32_reserva(&i, &n))) for (uint64_t s = b; s < b + n; s += seg) {
        uint64_t fin = M64(s), res = M64(s + 0x10), p = M64(s + 0x20);
        if (p <= s || p > s + 0x2000 || res <= s || res > b + n || fin < p || fin > res) break;    /* no es un segmento */
        nseg++; uint64_t ini = p;
        while (p + 24 <= fin) {
            uint64_t m = M64(p) & ~7ull;
            if (m - g_img >= g_img_size - 8) { p += 8; perdidos++; continue; }
            uint64_t cs = (M16(m + 2) & 0x8000) || M16(m) ? M16(m) : 0, z = M32(m + 4) + cs * M32(p + 8); z = (z + 7) & ~7ull;
            if (z < 24 || z > fin - p) { p += 8; perdidos++; continue; }
            uint32_t rva = (uint32_t)(m - g_img), h = (rva >> 3) * 2654435761u >> 20;
            while (t[h].rva && t[h].rva != rva) h = (h + 1) % NT;
            t[h].rva = rva; t[h].n++; t[h].b += z;
            if (z >= 4u << 20) bench_log("    objeto de %.1f MiB, tipo rva 0x%X, elemento %u, %u elementos, empieza por \"%.4s\"\n", z / 1048576.0, rva, (unsigned)cs, M32(p + 8), (char *)HP(p + 16));
            p += z;
        }
        tot += fin - ini;
    }
    bench_log("[monton] %d segmentos, %.1f MiB usados, %d palabras sin reconocer\n", nseg, tot / 1048576.0, perdidos);
    for (int k = 0; k < 14; k++) {
        int m = 0; for (int j = 1; j < NT; j++) if (t[j].b > t[m].b) m = j;
        if (!t[m].b) break;
        bench_log("    tipo rva 0x%-8X elemento %-3u %8u objetos %8.2f MiB\n", t[m].rva, M16(g_img + t[m].rva), t[m].n, t[m].b / 1048576.0); t[m].b = 0;
    }
}
static DWORD WINAPI vigia(void *p) {
    (void)p;
    for (int vuelta = 1;; vuelta++) {
        Sleep(10000);
        static LONG fprev;
        LONG fr = g_frames;
        bench_log("[vigia] %d s, %ld hilos del juego, %ld frames (%.1f fps)\n", vuelta * 10, g_nhilos, fr, (fr - fprev) / 10.0);
        fprev = fr; fflush(stderr);
        for (LONG k = 0; k < g_nhilos && k < 128; k++) {
            struct hinfo *h = &g_hilos[k];
            uint32_t n = *h->n, d = n - h->visto; h->visto = n;
            if (!n) continue;
            struct x64_traza *a = &h->tr[(n - 1) & 63], *b = &h->tr[(n - 2) & 63], *c = &h->tr[(n - 3) & 63];
            bench_log("    hilo %5lu: %10u entradas (+%u) ultimas rva 0x%X 0x%X 0x%X\n", h->tid, n, d, a->rva, b->rva, c->rva);
        }
        { extern volatile uint32_t x64_n_catch, x64_n_marcos; bench_log("    excepciones de .NET capturadas: %u; entradas en funciones con catch: %u\n", x64_n_catch, x64_n_marcos); }
        bench_log("    paradas del GC: %ld, max %ld us; <50:%ld <100:%ld <250:%ld <500:%ld <1ms:%ld <5ms:%ld <20ms:%ld mas:%ld%s\n", g_npar, g_parmax,
                  g_hist[0], g_hist[1], g_hist[2], g_hist[3], g_hist[4], g_hist[5], g_hist[6], g_hist[7], sin_susp() ? " (sin SuspendThread)" : "");
        if (con_capa()) { w32_informe(); if (GetEnvironmentVariableA("CARRION_MONTON", NULL, 0)) monton(); }
        top_nativas(); inventario_volcar();
        if (g_log) fflush(g_log);
    }
    return 0;
}
static uint64_t o_LoadLibraryExW(X64_P) {
    uint64_t r = call_native_with(real_of("LoadLibraryExW"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    bench_log("[dll] LoadLibraryExW \"%ls\" flags 0x%llX -> %p\n", (WCHAR *)HP(rcx), (unsigned long long)r8, (void *)r);
    return r;
}
static uint64_t o_LoadLibraryW(X64_P) {
    uint64_t r = call_native_with(real_of("LoadLibraryW"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    bench_log("[dll] LoadLibraryW \"%ls\" -> %p\n", (WCHAR *)HP(rcx), (void *)r);
    return r;
}
static uint64_t o_LoadLibraryA(X64_P) {
    uint64_t r = call_native_with(real_of("LoadLibraryA"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    bench_log("[dll] LoadLibraryA \"%s\" -> %p\n", (char *)HP(rcx), (void *)r);
    return r;
}
static uint64_t o_GetProcAddress(X64_P) {
    uint64_t r = call_native_with(real_of("GetProcAddress"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
    if (r && rdx >> 16) {
        char m[MAX_PATH] = "?"; GetModuleFileNameA((HMODULE)HP(rcx), m, sizeof m); char *q = strrchr(m, '\\');
        simbolo_pedido(r, q ? q + 1 : m, (const char *)HP(rdx), 'G');
    }
    return r;
}
/* parada de hilos para el GC (fase 4d). El runtime llama a FlushProcessWriteBuffers una vez por parada y despues insiste con
   SuspendThread/SwitchToThread hasta que todos estan en un punto seguro. La espera se mide hasta la siguiente llamada nativa
   de otro tipo del hilo que para (cota superior). CARRION_SINSUSP=1: SuspendThread falla siempre, como en la Vita. */
static uint64_t p_flush, p_susp, p_resume, p_getctx, p_switch, p_sleep, p_glerr;
static __thread LARGE_INTEGER t_para; static volatile LONG g_npar, g_hist[8], g_parmax;
static int sin_susp(void) { static int v = -1; if (v < 0) { char b[8]; v = GetEnvironmentVariableA("CARRION_SINSUSP", b, sizeof b) && b[0] == '1'; } return v; }
static uint64_t o_SuspendThread(X64_P) {
    if (sin_susp()) { SetLastError(ERROR_ACCESS_DENIED); return 0xFFFFFFFFu; }
    return call_native_with(real_of("SuspendThread"), rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3);
}
/* CARRION_CAPA=1 (fase 4b): las funciones de Windows las da runtime/win32mini.c; siguen reales SDL2, OpenGL, FMOD y steam_api. */
static int con_capa(void) { static int v = -1; if (v < 0) { char b[8]; v = GetEnvironmentVariableA("CARRION_CAPA", b, sizeof b) && b[0] == '1'; } return v; }
struct x64_hilo *anfitrion_hilo(void) { ensure_thread(0); return &t_hilo; }
uint64_t anfitrion_ejecuta(uint64_t fn, uint64_t arg) {
    ensure_thread(0);
    uint64_t top = t_gsp ? t_gsp - 0x400 : (uint64_t)(t_stack + GSTACK - 0x100), rsp = (top & ~15ull) - 0x100 - 8, save = t_gsp;
    M64(rsp) = 0; t_gsp = rsp;
    uint64_t r = x64_dispatch(fn)(rsp, &t_hilo, arg, 0, 0, 0, 0, 0, 0, 0);
    t_gsp = save; return r;
}
static void medir_parada(uint64_t a) {
    if (!p_flush && con_capa()) {
        p_susp = w32_direccion("SuspendThread"); p_resume = w32_direccion("ResumeThread"); p_getctx = w32_direccion("GetThreadContext");
        p_switch = w32_direccion("SwitchToThread"); p_sleep = w32_direccion("SleepEx"); p_glerr = w32_direccion("GetLastError");
        p_flush = w32_direccion("FlushProcessWriteBuffers");
    }
    if (!p_flush) {
        HMODULE k = GetModuleHandleA("kernel32.dll");
        p_susp = (uint64_t)GetProcAddress(k, "SuspendThread"); p_resume = (uint64_t)GetProcAddress(k, "ResumeThread");
        p_getctx = (uint64_t)GetProcAddress(k, "GetThreadContext"); p_switch = (uint64_t)GetProcAddress(k, "SwitchToThread");
        p_sleep = (uint64_t)GetProcAddress(k, "Sleep"); p_glerr = (uint64_t)GetProcAddress(k, "GetLastError");
        p_flush = (uint64_t)GetProcAddress(k, "FlushProcessWriteBuffers");
    }
    if (a == p_flush) { QueryPerformanceCounter(&t_para); return; }
    if (!t_para.QuadPart || a == p_susp || a == p_resume || a == p_getctx || a == p_switch || a == p_sleep || a == p_glerr) return;
    LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f);
    LONG us = (LONG)((n.QuadPart - t_para.QuadPart) * 1000000 / f.QuadPart); t_para.QuadPart = 0;
    InterlockedIncrement(&g_npar); if (us > g_parmax) g_parmax = us;
    int c = us < 50 ? 0 : us < 100 ? 1 : us < 250 ? 2 : us < 500 ? 3 : us < 1000 ? 4 : us < 5000 ? 5 : us < 20000 ? 6 : 7;
    InterlockedIncrement(&g_hist[c]);
}
static WCHAR *g_cmdw; static char *g_cmda;   /* linea de comandos que ve el juego: "Carrion.exe" args */
static uint64_t o_GetCommandLineW(X64_P) { return (uint64_t)g_cmdw; }
static uint64_t o_GetCommandLineA(X64_P) { return (uint64_t)g_cmda; }

static const struct { const char *name; xfn fn; } OVR_TAB[] = {
    { "IsProcessorFeaturePresent", o_IsProcessorFeaturePresent }, { "AddVectoredExceptionHandler", o_AddVectoredExceptionHandler },
    { "SetUnhandledExceptionFilter", o_SetUnhandledExceptionFilter },
    { "GetProcAddress", o_GetProcAddress }, { "SuspendThread", o_SuspendThread }, { "LoadLibraryExW", o_LoadLibraryExW }, { "LoadLibraryW", o_LoadLibraryW }, { "LoadLibraryA", o_LoadLibraryA }, { "GetCommandLineW", o_GetCommandLineW }, { "GetCommandLineA", o_GetCommandLineA },
    { "GetModuleHandleW", o_GetModuleHandleW }, { "GetModuleHandleExW", o_GetModuleHandleExW },
    { "GetModuleFileNameW", o_GetModuleFileNameW }, { "RtlPcToFileHeader", o_RtlPcToFileHeader },
    { "RtlCaptureContext", o_RtlCaptureContext }, { "CreateThread", o_CreateThread },
};
static uint64_t real_of(const char *name) {
    for (int i = 0; i < g_novr; i++) if (!strcmp(g_ovr[i].name, name)) return g_ovr[i].addr;
    return 0;
}

xfn x64_dispatch_native(uint64_t a) {
    contar_nativa(a); medir_parada(a);
    { xfn f = w32_resuelve(a); if (f) return f; }
    for (int i = 0; i < g_novr; i++) if (g_ovr[i].addr == a) return g_ovr[i].fn;
    t_ntarget = a;
    return call_native;
}

/* ---------------- entrada desde codigo nativo a una funcion del juego ---------------- */
uint64_t nb_guest_enter_c(struct nblk *b, uint64_t ret_nativa) {
    ensure_thread(0);
    uint64_t top = t_gsp ? t_gsp - 0x400 : (uint64_t)(t_stack + GSTACK - 0x100);
    uint64_t rsp = (top & ~15ull) - 0x100 - 8;          /* entrada: rsp+8 alineado a 16 */
    M64(rsp) = ret_nativa;
    for (int i = 0; i < 4; i++) M64(rsp + 8 + 8 * i) = 0;
    for (int i = 0; i < 16; i++) M64(rsp + 0x28 + 8 * i) = b->stk[i];
    uint64_t save_gsp = t_gsp; t_gsp = rsp;
    struct x64_hilo *H = &t_hilo;
    memcpy(g_cs, b->cs, sizeof b->cs);
    xfn f = x64_dispatch(b->target);
    uint64_t r = f(rsp, H, b->gpr[0], b->gpr[1], b->gpr[2], b->gpr[3], b->x[0].d[0], b->x[1].d[0], b->x[2].d[0], b->x[3].d[0]);
    memcpy(b->cs, g_cs, sizeof b->cs);
    b->x[0] = g_x[0];
    t_gsp = save_gsp;
    return r;
}

/* al caer: cadenas de .NET a la vista desde la pila del juego (el mensaje de la excepcion sin capturar) */
static int leg(uint64_t a) { MEMORY_BASIC_INFORMATION m; return a > 0x10000 && !(a & 7) && VirtualQuery((void *)a, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)); }
static int texto_net(uint64_t o) {
    enum { EE_STRING = 0x1542AA0 }; if (!leg(o) || M64(o) != g_img + EE_STRING) return 0;
    int n = (int)M32(o + 8); if (n < 6 || n > 4000) return 0;
    char t[401]; int k = 0; for (; k < n && k < 400; k++) { uint16_t c = M16(o + 12 + 2 * k); t[k] = c >= 32 && c < 127 ? (char)c : ' '; }
    t[k] = 0; bench_log("    [texto] %s\n", t); return 1;
}
static void textos_net(void) {
    uint64_t sp = g_traza[(g_traza_n - 1) & 63].rsp & ~7ull; int q = 0;
    for (int i = 0; i < 1024 && q < 12 && leg(sp + 8 * i); i++) {
        uint64_t o = M64(sp + 8 * i); if (texto_net(o)) { q++; continue; }
        if (leg(o) && INIMG(M64(o)) && !INIMG(o)) for (int f = 1; f < 10 && q < 12 && leg(o + 8 * f); f++) q += texto_net(M64(o + 8 * f));
    }
}
static void dump_traza(int n) {
    bench_log("    ultimas funciones del juego (la mas reciente primero):\n");
    for (int i = 1; i <= n && i <= 64 && (uint32_t)i <= g_traza_n; i++) {
        struct x64_traza *t = &g_traza[(g_traza_n - i) & 63];
        bench_log("      rva 0x%06X  rsp=0x%llX rcx=0x%llX vuelta=rva 0x%llX\n", t->rva, (unsigned long long)t->rsp, (unsigned long long)t->rcx,
                  (unsigned long long)(INIMG(M64(t->rsp)) ? M64(t->rsp) - g_img : M64(t->rsp)));
    }
}
/* en un fallo, tambien lo que hacian los demas hilos del juego (carreras) */
static void dump_otros(void) {
    static volatile LONG una; if (InterlockedExchange(&una, 1)) return;
    for (int k = 0; k < 128 && k < g_nhilos; k++) { struct hinfo *h = &g_hilos[k]; if (!h->tr || h->tid == GetCurrentThreadId()) continue; uint32_t n = *h->n;
        bench_log("    hilo %lu (%d):\n", h->tid, k);
        for (uint32_t i = 1; i <= 24 && i <= n; i++) { struct x64_traza *t = &h->tr[(n - i) & 63]; uint64_t v = t->rsp ? M64(t->rsp) : 0;
            bench_log("      rva 0x%06X rcx=0x%llX vuelta=0x%llX\n", t->rva, (unsigned long long)t->rcx, (unsigned long long)(INIMG(v) ? v - g_img : v)); } }
}
/* CARRION_PRUEBA=desenrollar: RtlVirtualUnwind y RtlLookupFunctionEntry de la capa contra los de Windows, con registros y pila
   al azar, en las direcciones de vuelta de las llamadas directas de todas las funciones del juego, y dentro de cada prologo. */
static int prueba_una(uint64_t pc, int *vistos) {
    static _Alignas(16) uint8_t pila[1 << 20]; static _Alignas(16) CONTEXT a, b; static uint64_t sem = 88172645463325252ull;
    static uint64_t parg[16]; KNONVOLATILE_CONTEXT_POINTERS pa, pb; DWORD64 base, ea, eb; void *da = NULL, *db = NULL; uint64_t bb = 0;
    if (!*vistos) for (size_t i = 0; i < sizeof pila / 8; i++) { sem ^= sem << 13; sem ^= sem >> 7; sem ^= sem << 17; ((uint64_t *)pila)[i] = sem; }
    PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(pc, &base, NULL);
    uint64_t g = w32_resuelve(w32_direccion("RtlLookupFunctionEntry"))(0, &t_hilo, pc, (uint64_t)&bb, 0, 0, 0, 0, 0, 0);
    (*vistos)++;
    if (!f || (uint64_t)f->BeginAddress != M32(g) || base != bb) return 1;
    memset(&a, 0, sizeof a); a.ContextFlags = CONTEXT_FULL;
    for (int i = 0; i < 16; i++) (&a.Rax)[i] = (uint64_t)pila + 0x8000 + 16 * (i * 37 % 64);       /* cualquier registro puede ser el de marco */
    a.Rip = pc; b = a; memset(&pa, 0, sizeof pa); memset(&pb, 0, sizeof pb); ea = eb = 0;
    int tipo = *vistos % 3;                                   /* 0, 1 (excepcion) o 2 (terminacion) */
    void *ha = RtlVirtualUnwind(tipo, base, pc, f, &a, &da, &ea, &pa);
    parg[5] = (uint64_t)&b; parg[6] = (uint64_t)&db; parg[7] = (uint64_t)&eb; parg[8] = (uint64_t)&pb;
    uint64_t hb = w32_resuelve(w32_direccion("RtlVirtualUnwind"))((uint64_t)parg, &t_hilo, tipo, base, pc, (uint64_t)f, 0, 0, 0, 0);
    int m = (memcmp(&a.Rax, &b.Rax, 17 * 8) != 0) | (memcmp(&a.Xmm0, &b.Xmm0, 256) != 0) << 1 | (ea != eb) << 2 | (memcmp(&pa, &pb, sizeof pa) != 0) << 3 | ((uint64_t)ha != hb) << 4 | (ha && da != db) << 5;
    return m ? m << 1 : 0;
}
static void prueba_desenrollar(void) {
    uint64_t d = g_img + M32(g_img + 0x3C) + 24 + 112 + 24, t = g_img + M32(d); uint32_t n = M32(d + 4) / 12; int vis = 0, mal = 0, pro = 0, malp = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t b = M32(t + 12ull * i), e = M32(t + 12ull * i + 4), u = M32(t + 12ull * i + 8) & ~3u; int r;
        for (uint32_t p = b; p + 5 < e; p++) if (M8(g_img + p) == 0xE8) {
            uint32_t q = p + 5 + M32(g_img + p + 1); uint64_t z = q < g_img_size ? (uint64_t)RtlLookupFunctionEntry(g_img + q, &(DWORD64){0}, NULL) : 0;
            if (!z || M32(z) != q) continue;                  /* no es una llamada */
            if ((r = prueba_una(g_img + p + 5, &vis))) { if (mal++ < 20 || r != 0x20) bench_log("[prueba] DISTINTO (0x%X) en rva 0x%X, funcion 0x%X, info 0x%X\n", r, p + 5, b, u); }
        }
        uint32_t np = M8(g_img + u + 1); if (np >= e - b) np = e - b - 1;
        for (uint32_t k = 0; k < M8(g_img + u + 2) && k < 6 && np; k++) {
            uint32_t o = M8(g_img + u + 4 + 2 * k); if (o > np) continue;
            pro++; if ((r = prueba_una(g_img + b + o, &vis))) { if (malp++ < 8) bench_log("[prueba] prologo DISTINTO (0x%X) en rva 0x%X+%u\n", r, b, o); }
        }
    }
    bench_log("[prueba] desenrollado: %u funciones, %d casos; tras llamada: %d distintos; en prologo: %d casos, %d distintos\n", n, vis, mal, pro, malp);
}
/* CARRION_INYECTA=rvaF:T[:veces]: la proxima vez que se entre en la funcion F del juego, T=0 simula una referencia nula, T=1 una
   division por cero y otro valor salta a la funcion T (por ejemplo, una que lanza una excepcion). T=FFFF: solo avisa.
   Se admiten varias con ','. */
static struct iny { uint8_t *p, v; uint32_t f, t; int n; } g_iny[128]; static int g_niny;
static void iny_byte(struct iny *i, uint8_t b) { DWORD v; VirtualProtect(i->p, 1, PAGE_EXECUTE_READWRITE, &v); *i->p = b; FlushInstructionCache(GetCurrentProcess(), i->p, 1); }
static void iny_prepara(void) {
    static char b[4096]; if (!GetEnvironmentVariableA("CARRION_INYECTA", b, sizeof b)) return;
    for (char *q = strtok(b, ","); q && g_niny < 128; q = strtok(NULL, ",")) {
        struct iny *i = &g_iny[g_niny]; i->n = 0; if (sscanf(q, "%x:%x:%d", &i->f, &i->t, &i->n) < 2) continue;
        i->p = (uint8_t *)x64_dispatch(g_img + i->f); i->v = *i->p; iny_byte(i, 0xCC); g_niny++;      /* n: entradas que se dejan pasar */
        if (i->t != 0xFFFF) bench_log("[inyecta] en rva 0x%X: %X, tras %d entradas\n", i->f, i->t, i->n);
    }
}
static void a_fallo(CONTEXT *c, uint32_t cod) {
    c->Rip = (DWORD64)x64_fallo; c->Rcx = (DWORD64)&t_hilo; c->Rdx = cod; c->Rsp = ((c->Rsp - 256) & ~15ull) - 8 - 32;
}
static __thread struct iny *t_paso;
static int iny_veh(EXCEPTION_RECORD *r, CONTEXT *c) {
    if (r->ExceptionCode == EXCEPTION_SINGLE_STEP && t_paso) { iny_byte(t_paso, 0xCC); t_paso = NULL; return 1; }
    if (r->ExceptionCode != EXCEPTION_BREAKPOINT) return 0;
    for (int k = 0; k < g_niny; k++) if (r->ExceptionAddress == g_iny[k].p) {
        struct iny *i = &g_iny[k]; iny_byte(i, i->v); c->Rip = (DWORD64)i->p;
        if (i->n-- > 0) { t_paso = i; c->EFlags |= 0x100; return 1; }
        bench_log("[inyecta] entra en 0x%X, vuelta rva 0x%llX: %X\n", i->f, (unsigned long long)(M64(c->Rcx) - g_img), i->t);
        if (i->f == 0x9A7FE0) bench_log("[inyecta]   delegado rva 0x%llX\n", (unsigned long long)(M64(M64(c->R8 + 8) + 0x20) - g_img));   /* tarea con try del juego */
        if (i->t == 0xFFFF) return 1;
        if (i->t > 1) c->Rip = (DWORD64)x64_dispatch(g_img + i->t); else a_fallo(c, i->t ? 0xC0000094u : 0);
        return 1;
    }
    return 0;
}
int prueba_hilos(int vueltas);   /* runtime/prueba_hilos.c */
static LONG CALLBACK veh(EXCEPTION_POINTERS *ep) {
    EXCEPTION_RECORD *r = ep->ExceptionRecord; CONTEXT *c = ep->ContextRecord;
    if (g_niny && iny_veh(r, c)) return EXCEPTION_CONTINUE_EXECUTION;
    {   /* traza cruda, por si el registro normal falla */
        char t[160]; DWORD w;
        int n = wsprintfA(t, "[veh] codigo %08lX rip %p hilo %lu\r\n", r->ExceptionCode, r->ExceptionAddress, GetCurrentThreadId());
        if (!(r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->ExceptionInformation[0] == 8)) WriteFile(GetStdHandle(STD_ERROR_HANDLE), t, n, &w, NULL);
    }
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2 && r->ExceptionInformation[0] == 8 &&
        INIMG(r->ExceptionInformation[1])) {
        c->R11 = r->ExceptionInformation[1];
        c->Rip = (DWORD64)nb_guest_entry;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (r->ExceptionCode == 0x406D1388 || r->ExceptionCode == DBG_PRINTEXCEPTION_C || r->ExceptionCode == 0x4001000A) return EXCEPTION_CONTINUE_SEARCH;
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && GetEnvironmentVariableA("CARRION_OTROS", NULL, 0)) dump_otros();
    bench_log("[excepcion] codigo 0x%08lX en rip nativo %p (arnes+0x%llX, ver tools/simbolo.py) direccion 0x%llX, hilo %lu\n",
              r->ExceptionCode, r->ExceptionAddress, (unsigned long long)((uint64_t)r->ExceptionAddress - (uint64_t)GetModuleHandleW(NULL)),
              r->NumberParameters >= 2 ? (unsigned long long)r->ExceptionInformation[1] : 0ull, GetCurrentThreadId());
    bench_log("    pila del juego en la ultima llamada nativa: 0x%llX\n", (unsigned long long)t_gsp);
    dump_traza(24);
    {   /* referencia nula o division por cero dentro del propio arnes.exe (el codigo traducido): excepcion de .NET */
        HMODULE m = NULL; int nulo = r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2 && r->ExceptionInformation[1] < 0x10000;
        GetModuleHandleExW(6, (LPCWSTR)r->ExceptionAddress, &m);
        if (m == GetModuleHandleW(NULL) && t_hilo.cat && (nulo || r->ExceptionCode == EXCEPTION_INT_DIVIDE_BY_ZERO)) {
            a_fallo(c, nulo ? 0 : 0xC0000094u); return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    if (0 && t_stack) {   /* rsp del juego: el valor mas bajo dentro de su pila entre registros y pila nativa */
        uint64_t lo = (uint64_t)t_stack, hi = lo + GSTACK, best = hi;
        uint64_t regs[] = { c->Rax, c->Rbx, c->Rcx, c->Rdx, c->Rsi, c->Rdi, c->Rbp, c->R8, c->R9, c->R10, c->R11, c->R12, c->R13, c->R14, c->R15 };
        for (unsigned i = 0; i < sizeof regs / 8; i++) if (regs[i] >= lo && regs[i] < best) best = regs[i];
        for (uint64_t *q = (uint64_t *)c->Rsp; q < (uint64_t *)c->Rsp + 64; q++) if (*q >= lo && *q < best) best = *q;
        if (best < hi) { bench_log("    rsp del juego ~0x%llX\n", (unsigned long long)best); dump_guest_stack(best & ~7ull, 12); }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void x64_unimpl(uint32_t a) { bench_log("[error] instruccion sin traducir en 0x%X (hilo %lu)\n", a, GetCurrentThreadId()); bench_fatal(); }
void x64_trap(uint32_t a) { bench_log("[error] int3 en 0x%X (hilo %lu)\n", a, GetCurrentThreadId()); bench_fatal(); }

static void run_tls_callbacks(uint32_t reason) {
    if (!tls_cbs) return;
    for (uint64_t *p = tls_cbs; *p; p++) {
        bench_log("[tls] callback rva 0x%llX motivo %u\n", (unsigned long long)(*p - g_img), reason);
        uint64_t rsp = ((uint64_t)(t_stack + GSTACK - 0x200) & ~15ull) - 8;
        x64_dispatch(*p)(rsp, &t_hilo, g_img, reason, 0, 0, 0, 0, 0, 0);
    }
}

static void *alloc_img(size_t n) { return VirtualAlloc(NULL, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); }

int wmain(int argc, WCHAR **argv) {
    { char b[16]; if (GetEnvironmentVariableA("CARRION_SIN_MANUAL", b, sizeof b)) x64_sin_manual = (int)strtoul(b, NULL, 0); }
    setvbuf(stderr, NULL, _IOFBF, 1 << 16);   /* sin esto va caracter a caracter: con el PC en reposo, 20 bytes/s y el juego parado escribiendo */
    InitializeCriticalSection(&g_logcs);
    g_log = fopen("arnes.log", "w"); GetCurrentDirectoryW(MAX_PATH, g_capdir);
    if (argc < 2) { bench_log("uso: arnes.exe <ruta de Carrion.exe> [argumentos]\n"); return 2; }
    GetFullPathNameW(argv[1], MAX_PATH, g_exe_path, NULL);
    FILE *f = _wfopen(g_exe_path, L"rb");
    if (!f) { bench_log("[error] no puedo abrir el exe\n"); return 2; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n); fread(d, 1, n, f); fclose(f);
    if (x64_load_pe(d, n, alloc_img)) return 2;
    IMG = (uint8_t *)HP(g_img);
    memcpy(IMG, d, 0x1000);                                     /* cabeceras (el runtime las lee) */
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(IMG + ((IMAGE_DOS_HEADER *)IMG)->e_lfanew);
    nt->OptionalHeader.ImageBase = g_img;
    ENTRY_RVA = nt->OptionalHeader.AddressOfEntryPoint;
    IMAGE_DATA_DIRECTORY *dd = nt->OptionalHeader.DataDirectory;

    {   size_t len = wcslen(g_exe_path) + 4;
        for (int i = 2; i < argc; i++) len += wcslen(argv[i]) + 3;
        g_cmdw = calloc(len, 2);
        wcscat(g_cmdw, L"\""); wcscat(g_cmdw, g_exe_path); wcscat(g_cmdw, L"\"");
        for (int i = 2; i < argc; i++) { wcscat(g_cmdw, L" "); wcscat(g_cmdw, argv[i]); }
        g_cmda = calloc(len * 3, 1);
        WideCharToMultiByte(CP_ACP, 0, g_cmdw, -1, g_cmda, (int)len * 3, NULL, NULL);
        bench_log("[arnes] linea de comandos del juego: %ls\n", g_cmdw); }

    /* directorio del juego: DLL (SDL2, FMOD...) y Content se buscan ahi */
    WCHAR dir[MAX_PATH]; wcscpy(dir, g_exe_path); *wcsrchr(dir, L'\\') = 0;
    SetDllDirectoryW(dir); SetCurrentDirectoryW(dir);
    /* sin esto steam_api relanza el juego original desde Steam */
    SetEnvironmentVariableA("SDL_VIDEO_MINIMIZE_ON_FOCUS_LOSS", "0");   /* las pruebas no dependen del foco del escritorio */
    SetEnvironmentVariableW(L"SteamAppId", L"953490"); SetEnvironmentVariableW(L"SteamGameId", L"953490");

    /* CARRION_SIN_MANAGED=1: el codigo x64 del juego (.managed) sin acceso, para ver si alguien lo lee (en la Vita no haria falta en RAM) */
    if (GetEnvironmentVariableA("CARRION_SIN_MANAGED", NULL, 0)) {
        IMAGE_SECTION_HEADER *sh = IMAGE_FIRST_SECTION(nt); DWORD viejo;
        for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) if (!memcmp(sh[i].Name, ".managed", 8)) {
            BOOL ok = VirtualProtect(IMG + sh[i].VirtualAddress, sh[i].Misc.VirtualSize, PAGE_NOACCESS, &viejo);
            bench_log("[arnes] .managed (rva 0x%lX, %lu KiB) sin acceso: %s\n", sh[i].VirtualAddress, sh[i].Misc.VirtualSize >> 10, ok ? "bien" : "fallo"); }
    }
    /* tabla de funciones para RtlVirtualUnwind / RtlLookupFunctionEntry sobre direcciones del juego */
    if (!RtlAddFunctionTable((PRUNTIME_FUNCTION)(IMG + dd[3].VirtualAddress), dd[3].Size / 12, g_img))
        bench_log("[aviso] RtlAddFunctionTable fallo\n");

    if (con_capa()) { char u[MAX_PATH * 3]; WideCharToMultiByte(CP_UTF8, 0, g_exe_path, -1, u, sizeof u, NULL, NULL); w32_inicia(u, (const uint16_t *)g_cmdw); }
    /* importaciones: direcciones reales; algunas se emulan */
    int nimp = 0, ncapa = 0, nfalta = 0;
    for (IMAGE_IMPORT_DESCRIPTOR *id = (void *)(IMG + dd[1].VirtualAddress); id->Name; id++) {
        const char *dll = (const char *)(IMG + id->Name);
        HMODULE h = LoadLibraryA(dll);
        if (!h) { bench_log("[error] no carga %s\n", dll); return 2; }
        uint64_t *th = (uint64_t *)(IMG + (id->OriginalFirstThunk ? id->OriginalFirstThunk : id->FirstThunk));
        uint64_t *iat = (uint64_t *)(IMG + id->FirstThunk);
        for (; *th; th++, iat++) {
            const char *nm = (*th >> 63) ? NULL : (const char *)(IMG + (uint32_t)*th + 2);
            FARPROC p = nm ? GetProcAddress(h, nm) : GetProcAddress(h, (LPCSTR)(uintptr_t)(*th & 0xFFFF));
            if (!p) { bench_log("[error] falta %s!%s\n", dll, nm ? nm : "#ordinal"); return 2; }
            if (con_capa() && nm) {
                uint64_t a = w32_direccion(nm); *iat = a ? a : w32_direccion_falta(nm); nimp++; ncapa += a != 0; nfalta += !a; continue;
            }
            *iat = (uint64_t)p; nimp++; if (nm) simbolo_pedido((uint64_t)p, dll, nm, 'I');
            if (nm) for (unsigned k = 0; k < sizeof OVR_TAB / sizeof *OVR_TAB; k++)
                if (!strcmp(nm, OVR_TAB[k].name)) g_ovr[g_novr++] = (struct ovr){ (uint64_t)p, OVR_TAB[k].fn, OVR_TAB[k].name };
        }
    }
    bench_log("[arnes] imagen en 0x%llX, %d importaciones (%d emuladas), %u funciones traducidas\n",
              (unsigned long long)g_img, nimp, g_novr, x64_table_n);

    if (con_capa()) bench_log("[arnes] capa propia: %d importaciones, %d sin hacer, %d de Windows\n", ncapa, nfalta, nimp - ncapa - nfalta);
    /* Ajustes del GC (GCConfig de CoreRT): el runtime solo los toca si la configuracion los da, asi que basta escribirlos antes.
       CARRION_GCSEG: GCSegmentSize en MiB (potencia de 2, minimo 4; con la capa, 16 si no se dice otra cosa); los objetos grandes usan la mitad. */
    { char b[16] = "16"; if (GetEnvironmentVariableA("CARRION_GCSEG", b, sizeof b) || con_capa()) { M64(g_img + 0x1BBA838) = (uint64_t)atoi(b) << 20; bench_log("[arnes] segmentos del GC de %s MiB\n", b); } }
    /* CARRION_GEN0: GCGen0MaxBudget en KiB (poco: muchas mas recolecciones) */
    /* CARRION_GEN0MIN: GCgen0size en KiB (cuanto se puede crear antes de recolectar; tope: medio segmento) */
    { char b[16]; if (GetEnvironmentVariableA("CARRION_GEN0MIN", b, sizeof b)) { M64(g_img + 0x1BBA830) = (uint64_t)atoi(b) << 10; bench_log("[arnes] generacion 0 minima: %s KiB\n", b); } }
    { char b[16]; if (GetEnvironmentVariableA("CARRION_GEN0", b, sizeof b)) { M64(g_img + 0x1BBA868) = (uint64_t)atoi(b) << 10; bench_log("[arnes] generacion 0 del GC: %s KiB\n", b); } }
    /* TLS implicito */
    if (dd[9].Size) {
        IMAGE_TLS_DIRECTORY64 *td = (void *)(IMG + dd[9].VirtualAddress);
        tls_tmpl = (uint8_t *)HP(td->StartAddressOfRawData);
        tls_raw = td->EndAddressOfRawData - td->StartAddressOfRawData; tls_zero = td->SizeOfZeroFill;
        M32(td->AddressOfIndex) = 0;
        tls_cbs = td->AddressOfCallBacks ? (uint64_t *)HP(td->AddressOfCallBacks) : NULL;
        bench_log("[arnes] TLS: %zu + %zu bytes\n", tls_raw, tls_zero);
    }
    { char b[32] = ""; if (con_capa() && GetEnvironmentVariableA("CARRION_PRUEBA", b, sizeof b) && !strcmp(b, "desenrollar")) { ensure_thread(0); prueba_desenrollar(); return 0; }
      if (con_capa() && !strcmp(b, "hilos")) { prueba_hilos(0); return 0; } }
    AddVectoredExceptionHandler(1, veh); iny_prepara();
    ensure_thread(1);
    run_tls_callbacks(DLL_PROCESS_ATTACH);

    CreateThread(NULL, 0, vigia, NULL, 0, NULL);
    bench_log("[arnes] entrando en el punto de entrada (rva 0x%X)\n", ENTRY_RVA);
    uint64_t rsp = ((uint64_t)(t_stack + GSTACK - 0x200) & ~15ull) - 8;
    M64(rsp) = 0;
    uint64_t r = x64_dispatch(g_img + ENTRY_RVA)(rsp, &t_hilo, 0, 0, 0, 0, 0, 0, 0, 0);
    bench_log("[arnes] el punto de entrada volvio: %llu\n", (unsigned long long)r);
    return (int)r;
}
