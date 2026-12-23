#include <math.h>
/* Funciones nativas que pide el juego, hechas para la Vita: SDL2 (ventana, eventos, mando), OpenGL sobre vitaGL,
 * FMOD mudo (si no hay FMOD de verdad: fmod.c) y steam_api sin Steam. Se buscan por nombre; lo que falta aqui se anota en el registro ([falta]). */
#include <psp2/display.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vitaGL.h>
#include <vitashark.h>
#include "x64rt.h"
#include "../runtime/os.h"
#include "../runtime/win32mini.h"
#define RAIZ "ux0:data/carrion"
void bench_log(const char *fmt, ...); uint32_t os_vita_libre(void); char *shader_a_cg(const char *, int); void *os_dl_abre(const char *); void *os_dl_busca(void *, const char *);
static void glchk_(const char *n, uint64_t a, uint64_t b, uint64_t c); static int g_glchk;
#define glchk(n, a, b, c) do { if (g_glchk) glchk_(n, a, b, c); } while (0)
#define N(nombre) static uint64_t nombre(X64_P)
#define P(v) ((void *)(uintptr_t)(uint32_t)(v))
#define PILA(i) M64(rsp + 8 + 8 * (i))      /* argumento i (desde 0): los cuatro primeros van en registros */
static inline float fl(double d) { union { double d; float f[2]; } u = {d}; return u.f[0]; }
static uint64_t ahora(void) { return sceKernelGetProcessTimeWide(); }
N(n_cero) { return 0; }
N(n_uno) { return 1; }

/* ======================= SDL2 ======================= */
#define ANCHO 960
#define ALTO 544
static int g_raton_x = ANCHO / 2, g_raton_y = ALTO / 2, g_mando_avisado; static SceCtrlData g_pad;
static void gl_arranca(void);
N(s_version) { memcpy(P(rcx), "\2\0\14", 3); return 0; }                    /* 2.0.12 */
N(s_init) { bench_log("[hito] SDL_Init a los %u ms\n", (unsigned)(ahora() / 1000)); sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE); return 0; }
N(s_ventana) { return 0x5D100000; }
N(s_contexto) { gl_arranca(); return 0x5D200000; }
N(s_pos) { if (rdx) M32(rdx) = 0; if (r8) M32(r8) = 0; return 0; }
N(s_tam) { if (rdx) M32(rdx) = ANCHO; if (r8) M32(r8) = ALTO; return 0; }
N(s_bordes) { if (rdx) M32(rdx) = 0; if (r8) M32(r8) = 0; if (r9) M32(r9) = 0; if (PILA(4)) M32(PILA(4)) = 0; return 0; }
N(s_flags) { return 0x1 | 0x2 | 0x4 | 0x200 | 0x400; }                       /* pantalla completa, OpenGL, visible, con el foco */
static void modo(uint64_t p) { if (!p) return; M32(p) = 0x16161804; M32(p + 4) = ANCHO; M32(p + 8) = ALTO; M32(p + 12) = 60; M64(p + 16) = 0; }
N(s_modo) { modo(rdx); return 0; }
N(s_modo_i) { modo(r8); return 0; }
N(s_modo_cerca) { modo(r8); return r8; }
N(s_area) { M32(rdx) = M32(rdx + 4) = 0; M32(rdx + 8) = ANCHO; M32(rdx + 12) = ALTO; return 0; }
N(s_nombre) { return (uintptr_t)"PS Vita"; }
N(s_vacio) { return (uintptr_t)""; }
N(s_raton) { if (rcx) M32(rcx) = g_raton_x; if (rdx) M32(rdx) = g_raton_y; return 0; }
N(s_raton_mueve) { g_raton_x = (int)rdx; g_raton_y = (int)r8; return 0; }
N(s_objeto) { return 0x5D300000; }
/* SDL_JoystickGetGUID devuelve 16 bytes por el puntero oculto rcx: los de un mando de Xbox 360 por XInput */
N(s_guid) { static const uint8_t g[16] = {0x78, 0x69, 0x6E, 0x70, 0x75, 0x74, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}; memcpy(P(rcx), g, 16); return rcx; }
/* CARRION_PASEO=segundo de inicio (desde el primer evento): como el del arnes del PC, objetivos pseudoaleatorios repetibles cada 1,2 s;
   aqui la criatura va con el stick izquierdo hacia el objetivo (desde el centro de una pantalla de 1920x1080) y R da pulsos de agarrar */
static void paseo(void) {
    static int ini; static double desde = -1; static uint64_t t0;
    if (!ini) { char b[16]; ini = 1; t0 = ahora(); if (os_entorno("CARRION_PASEO", b, sizeof b) > 0) desde = atof(b); }
    if (desde < 0) return;
    double sg = (double)(ahora() - t0) / 1e6; if (sg < desde) return;
    uint32_t k = (uint32_t)((sg - desde) / 1.2), h = (k + 1) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    int x = 200 + (int)(h % 1520) - 960, y = 150 + (int)((h >> 12) % 780) - 540; float m = sqrtf((float)(x * x + y * y)); if (m < 1) m = 1;
    g_pad.lx = (uint8_t)(128 + (int)(127 * x / m)); g_pad.ly = (uint8_t)(128 + (int)(127 * y / m));
    if (k % 3 == 2) g_pad.buttons |= SCE_CTRL_RTRIGGER; else g_pad.buttons &= ~SCE_CTRL_RTRIGGER;
}
/* CARRION_PULSA=seg:boton,seg:boton...: pulsaciones programadas de 0,5 s (segundos desde el primer evento, boton de SceCtrl en decimal); para pruebas */
static void pulsa(void) {
    static struct { double t; unsigned b; int dicho; } P_[16]; static int n = -1; static uint64_t t0;
    if (n < 0) { char b[256]; n = 0; t0 = ahora(); if (os_entorno("CARRION_PULSA", b, sizeof b) > 0) for (char *q = strtok(b, ","); q && n < 16; q = strtok(NULL, ",")) { char *c = strchr(q, ':'); if (c) { P_[n].t = atof(q); P_[n++].b = (unsigned)atoi(c + 1); } } }
    double sg = n ? (double)(ahora() - t0) / 1e6 : 0;
    for (int i = 0; i < n; i++) if (sg >= P_[i].t && (sg < P_[i].t + 0.5 || !P_[i].dicho)) { if (!P_[i].dicho) { P_[i].dicho = 1; P_[i].t = sg; bench_log("[pulsa] 0x%X a los %.1f s\n", P_[i].b, sg); } g_pad.buttons |= P_[i].b; }
}
N(s_evento) {
    uint32_t t = 0, q = 0; sceCtrlPeekBufferPositive(0, &g_pad, 1);
    { static int reg = -1; static uint32_t antes; if (reg < 0) { char b[8]; reg = os_entorno("CARRION_MANDO", b, sizeof b) > 0; }
      if (reg > 0) { static int ej; int e = 0; const uint8_t v[4] = { g_pad.lx, g_pad.ly, g_pad.rx, g_pad.ry }; for (int k = 0; k < 4; k++) if (v[k] < 128 - 40 || v[k] > 128 + 40) e |= 1 << k;
        if (e != ej) { ej = e; bench_log("[mando] sticks %d %d %d %d\n", v[0], v[1], v[2], v[3]); } }
      if (reg && g_pad.buttons != antes) { bench_log("[mando] botones 0x%X\n", (unsigned)g_pad.buttons); antes = g_pad.buttons; } }
    paseo(); pulsa();
    if (!g_mando_avisado) { g_mando_avisado = 1; t = 0x605; }                /* JOYDEVICEADDED, indice 0 */
    if (!t) return 0;
    if (rcx) { memset(P(rcx), 0, 56); M32(rcx) = t; M32(rcx + 4) = (uint32_t)(ahora() / 1000); M32(rcx + 8) = q; }
    return 1;
}
/* SDL: A B X Y BACK GUIDE START LS RS LB RB arriba abajo izquierda derecha */
/* Reparto en la Vita (solo L y R arriba): L = LT (rugido/correr) y R = RT (agarrar/atacar), en s_eje; Cuadrado = RB (ofensiva),
   Circulo = B (atras en menus) y tambien LB (defensiva: B no hace nada en partida); X del mando no se usa en el juego */
static const uint32_t BOT[15] = {SCE_CTRL_CROSS, SCE_CTRL_CIRCLE, 0, SCE_CTRL_TRIANGLE, SCE_CTRL_SELECT, 0, SCE_CTRL_START, 0, 0, SCE_CTRL_CIRCLE, SCE_CTRL_SQUARE, SCE_CTRL_UP, SCE_CTRL_DOWN, SCE_CTRL_LEFT, SCE_CTRL_RIGHT};
N(s_boton) { return (uint32_t)rdx < 15 && (g_pad.buttons & BOT[(uint32_t)rdx]) != 0; }
static int eje(uint8_t v) { int x = (v - 128) * 258; return x < -32768 ? -32768 : x > 32767 ? 32767 : x; }
N(s_eje) {
    int v = 0; switch ((uint32_t)rdx) { case 0: v = eje(g_pad.lx); break; case 1: v = eje(g_pad.ly); break; case 2: v = eje(g_pad.rx); break; case 3: v = eje(g_pad.ry); break;
        case 4: v = g_pad.buttons & SCE_CTRL_LTRIGGER ? 32767 : 0; break; case 5: v = g_pad.buttons & SCE_CTRL_RTRIGGER ? 32767 : 0; break; }
    return (uint64_t)(int64_t)v;
}

/* ======================= OpenGL ======================= */
static int g_gl; static uint32_t g_tipo[512]; static char g_ok[512]; static int g_tex, g_avisos; static uint16_t g_texw[8192], g_texh[8192]; static uint8_t g_texrt[8192], g_texdxt[8192]; static unsigned g_ndxt, g_dxtkib, g_dxtparc; static int g_vcur, g_rcur = -1;
/* cache de estado de GL: no repetir lo que ya esta puesto (mismo resultado, menos trabajo en vitaGL) */
static uint32_t g_ce_unidad = GL_TEXTURE0, g_ce_tex[32] = {[0 ... 31] = 0xFFFFFFFFu}, g_ce_prog = 0xFFFFFFFFu, g_ce_bf[4], g_ce_on[8] = {2, 2, 2, 2, 2, 2, 2, 2}; static int g_ce_bfok;
static int ce_cap(uint32_t c) { switch (c) { case GL_BLEND: return 0; case GL_DEPTH_TEST: return 1; case GL_STENCIL_TEST: return 2; case GL_SCISSOR_TEST: return 3; case GL_CULL_FACE: return 4; case GL_POLYGON_OFFSET_FILL: return 5; } return -1; }
static void fallo_gl(const char *donde) { GLenum e = glGetError(); if (e && g_avisos < 60) { g_avisos++; bench_log("[gl] error 0x%X en %s\n", e, donde); } }
/* CARRION_PARPADEO=1: en cada refresco lee una rejilla del bufer que esta de verdad en pantalla (las capturas no ven esto).
   "pintado a la vista": el mismo bufer cambia mientras se muestra. "destello": un fotograma se aparta a la vez del anterior y del siguiente. */
#define PX 24
#define PY 14
static void par_lee(const SceDisplayFrameBuf *f, uint8_t *g) {
    for (int y = 0; y < PY; y++) for (int x = 0; x < PX; x++) { uint32_t c = ((volatile uint32_t *)f->base)[(y * 39 + 18) * f->pitch + x * 40 + 20]; g[y * PX + x] = (uint8_t)(((c & 0xFF) + ((c >> 8) & 0xFF) * 2 + ((c >> 16) & 0xFF)) >> 2); }
}
static int par_hilo(SceSize n, void *a) {
    (void)n; (void)a; static uint8_t g[3][PX * PY], v[PX * PY]; void *base = 0; unsigned ref = 0, vista = 0, cambios = 0, dest = 0, avis = 0, nf = 0; uint64_t t0 = ahora();
    for (;;) {
        sceDisplayWaitVblankStart(); SceDisplayFrameBuf f = {.size = sizeof f}; if (sceDisplayGetFrameBuf(&f, SCE_DISPLAY_SETBUF_IMMEDIATE) < 0 || !f.base) continue;
        ref++; if (f.base != base) { base = f.base; cambios++; memcpy(g[0], g[1], sizeof v); memcpy(g[1], g[2], sizeof v); par_lee(&f, g[2]); nf++;
            if (nf > 3) { int m = 0, x0 = PX, x1 = 0, y0 = PY, y1 = 0; for (int i = 0; i < PX * PY; i++) { int p = g[0][i], q = g[1][i], r = g[2][i], d = q - p, e = q - r, h = p - r; if (((d > 24 && e > 24) || (d < -24 && e < -24)) && h < 12 && h > -12) { int x = i % PX, y = i / PX; m++; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; } }
                if (m > 12) { dest++; if (avis++ < 40) bench_log("[parpadeo] destello a los %.1f s: %d de %d puntos, zona %d,%d a %d,%d\n", ahora() / 1e6, m, PX * PY, x0 * 40, y0 * 39, x1 * 40 + 39, y1 * 39 + 38); } } }
        sceKernelDelayThread(9000); SceDisplayFrameBuf k = {.size = sizeof k}; sceDisplayGetFrameBuf(&k, SCE_DISPLAY_SETBUF_IMMEDIATE); par_lee(&f, v);
        { int m = 0; for (int i = 0; i < PX * PY; i++) m += v[i] != g[2][i]; if (m) { vista++; memcpy(g[2], v, sizeof v); } }
        if (ahora() - t0 >= 5000000) { bench_log("[parpadeo] %u refrescos, %u cambios de bufer, %u pintado a la vista, %u destellos\n", ref, cambios, vista, dest); t0 = ahora(); ref = cambios = vista = dest = 0; }
    }
    return 0;
}
static void gl_arranca(void) {
    if (g_gl) return;
    g_gl = 1; uint64_t t = ahora(); char b[16]; g_glchk = os_entorno("CARRION_GLCHK", b, sizeof b) > 0; int ram = os_entorno("CARRION_GLRAM", b, sizeof b) > 0 ? atoi(b) : 12, vram = os_entorno("CARRION_GLVRAM", b, sizeof b) > 0 ? atoi(b) : 106;
    bench_log("[memoria] antes de vitaGL: %u MiB libres\n", (unsigned)(os_vita_libre() >> 20));
    { int r = os_entorno("CARRION_SHADER_RAPIDO", b, sizeof b) > 0 ? atoi(b) : 1;   /* 1 (por defecto): media precision donde se pueda (los shaders piden mediump; lab 25,8 -> 28,5 fps, imagen igual); 0: como vitaGL; 2: ademas optimizacion insegura */
      if (r) { vglSetupRuntimeShaderCompiler(r >= 2 ? SHARK_OPT_UNSAFE : SHARK_OPT_FAST, GL_TRUE, GL_TRUE, GL_TRUE); bench_log("[gl] shaders: precision rapida%s\n", r >= 2 ? " y optimizacion insegura" : ""); } }
    vglSetupRenderTargetScenesNum(2, 4); vglSetCircularPoolSize(8u << 20); vglSetParamBufferSize(6u << 20); { int tri = os_entorno("CARRION_TRIPLE", b, sizeof b) > 0 ? atoi(b) : 1; vglUseTripleBuffering(tri ? GL_TRUE : GL_FALSE); bench_log("[gl] buferes de pantalla: %d\n", tri ? 3 : 2); }   /* con tres, esperar al refresco no frena al juego (2 MiB de VRAM) */
    vglInitWithCustomSizes(0, ANCHO, ALTO, ram << 20, vram << 20, 0, 0, SCE_GXM_MULTISAMPLE_NONE); { int vs = os_entorno("CARRION_VSYNC", b, sizeof b) > 0 ? atoi(b) : 1; vglWaitVblankStart(vs ? GL_TRUE : GL_FALSE); bench_log("[gl] espera al refresco: %s\n", vs ? "si" : "no"); }   /* sin espera, con dos buferes la GPU puede pintar el que aun esta en pantalla */
    if (os_entorno("CARRION_PARPADEO", b, sizeof b) > 0 && atoi(b)) { SceUID h = sceKernelCreateThread("parpadeo", par_hilo, 64, 0x4000, 0, 0, NULL); if (h >= 0) sceKernelStartThread(h, 0, NULL); }
    bench_log("[gl] vitaGL en marcha en %u ms; VRAM libre %u KiB, RAM propia libre %u KiB; sistema %u MiB\n", (unsigned)((ahora() - t) / 1000), (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10), (unsigned)(os_vita_libre() >> 20));
    fallo_gl("arranque");
}
/* --- shaders: Cg compilado en la consola y guardado en ux0:data/carrion/shaders --- */
static int g_shark; static char g_shlog[512];
static void shark_dice(const char *m, shark_log_level n, int l) { if (n >= SHARK_LOG_ERROR) bench_log("[shader] linea %d: %s\n", l, m); }
static uint32_t huella(const char *s) { uint32_t h = 2166136261u; for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u; return h; }
static int volcar_sh(void) { static int v = -1; if (v < 0) { char b[8]; v = os_entorno("CARRION_SHADER_VOLCAR", b, sizeof b) > 0; } return v; }
static void shader_compila(GLuint h, const char *glsl) {
    int vert = g_tipo[h & 511] == GL_VERTEX_SHADER; char *cg = getenv("CARRION_SHADER_CG") ? shader_a_cg(glsl, vert) : strdup(glsl), ruta[96];   /* vitaGL traduce el GLSL; nuestro Cg compila pero rompe glLinkProgram (15-12) */ if (!cg) return;
    uint32_t k = huella(cg), n = 0; void *bin = NULL; snprintf(ruta, sizeof ruta, RAIZ "/shaders/%08X.gxp", (unsigned)k);
    if (volcar_sh()) { bench_log("[fuente] shader %u (%s) huella %08X\n", (unsigned)h, vert ? "vertices" : "pixeles", (unsigned)k);
        for (const char *q = cg; *q;) { size_t m = strcspn(q, "\n"); bench_log("[fuente] | %.*s\n", (int)(m > 300 ? 300 : m), q); q += m + (q[m] != 0); } }
    SceUID f = sceIoOpen(ruta, SCE_O_RDONLY, 0); if (f >= 0) { n = (uint32_t)sceIoLseek32(f, 0, SCE_SEEK_END); sceIoLseek32(f, 0, SCE_SEEK_SET); bin = malloc(n); if (bin) sceIoRead(f, bin, n); sceIoClose(f); }
    if (!bin) {
        /* por vitaGL: llamar a vitashark directamente da siempre "fatal internal error" (.61 y .48, 15-12); glCompileShader si compila */
        uint64_t t = ahora(); GLint ok = 0;
        glShaderSource(h, 1, (const char *const *)&cg, NULL); glCompileShader(h); glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char lg[512] = ""; glGetShaderInfoLog(h, sizeof lg, NULL, lg); bench_log("[shader] %08X no compila: %s\n", (unsigned)k, lg);
            for (const char *s = cg; *s;) { char l[201]; size_t m = strcspn(s, "\n"); snprintf(l, sizeof l, "%.*s", (int)m, s); bench_log("    %s\n", l); s += m + (s[m] != 0); }
            free(cg); return;
        }
        n = 256u << 10;   /* vglGetShaderBinary dice cuanto ocupo */
        /* guardar el .gxp: vglGetShaderBinary cae en serialize_shader (.61, 15-12): apagado hasta mirarlo */
        char gg[8]; if (os_entorno("CARRION_GUARDA_GXP", gg, sizeof gg) > 0 && n && (bin = malloc(n))) {
            GLsizei got = 0; vglGetShaderBinary(h, (GLsizei)n, &got, bin); n = (uint32_t)got;
            sceIoMkdir(RAIZ "/shaders", 0777); f = sceIoOpen(ruta, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666); if (f >= 0) { sceIoWrite(f, bin, n); sceIoClose(f); }
            free(bin);
        }
        bench_log("[shader] %08X %s, %u bytes, %u ms\n", (unsigned)k, vert ? "vertices" : "pixeles", (unsigned)n, (unsigned)((ahora() - t) / 1000));
        g_ok[h & 511] = 1; free(cg); return;
    }
    vglShaderGxpBinary(1, &h, bin, (GLsizei)n); fallo_gl("vglShaderGxpBinary"); g_ok[h & 511] = 1; free(bin); free(cg);
}
static char *g_fuente[512];
N(g_CreateShader) { GLuint h = glCreateShader((GLenum)rcx); g_tipo[h & 511] = (uint32_t)rcx; g_ok[h & 511] = 0; return h; }
N(g_ShaderSource) {
    size_t n = 1; for (uint32_t i = 0; i < (uint32_t)rdx; i++) n += r9 && (int)M32(r9 + 4 * i) >= 0 ? M32(r9 + 4 * i) : strlen(P(M64(r8 + 8 * i)));
    char *b = calloc(1, n); for (uint32_t i = 0; i < (uint32_t)rdx; i++) strncat(b, P(M64(r8 + 8 * i)), r9 && (int)M32(r9 + 4 * i) >= 0 ? M32(r9 + 4 * i) : n);
    free(g_fuente[rcx & 511]); g_fuente[rcx & 511] = b; return 0;
}
/* CARRION_RESPLANDOR: la cadena de desenfoque de la iluminacion (en jungle 5 pasadas: 280x168 -> 1/2 -> 1/4 -> 1/2 -> 280x168, cada una
   una escena de vitaGL). El sombreador 019 del juego la MEZCLA con la luz (no la suma): dejarla en negro oscurece la escena, asi que
   no se quita entera. 1 = como el juego; 0 (por defecto desde el 22-12, lab 28 -> 36 fps) = solo la primera pasada (ya desenfoca a tamano completo; 4 escenas menos, halo mas corto);
   2 = la cadena entera un fotograma si y otro no (la luz va un fotograma tarde). El sombreador se reconoce por su fuente (9 lecturas
   en cruz, constante 0.03125); los destinos, por haber dibujado con el. */
static uint8_t g_sh_desenf[512], g_prog_desenf[512], g_vfb_desenf[512]; static int g_res_modo = -1, g_res_n, g_res_salta; static unsigned g_res_fot, g_res_saltadas;
static int res_modo(void) { if (g_res_modo < 0) { char b[8]; g_res_modo = os_entorno("CARRION_RESPLANDOR", b, sizeof b) > 0 ? atoi(b) : 0; if (g_res_modo < 0 || g_res_modo > 2) g_res_modo = 0; bench_log("[gl] resplandor: modo %d\n", g_res_modo); } return g_res_modo; }
int x64_sin_desenfoque(void) { return res_modo() == 0; }   /* tools/manual/m42A190.c: el juego ni prepara las pasadas 2 a 5 */
int x64_plantas_quietas(void) { static int v = -1; if (v < 0) { char b[8]; v = os_entorno("CARRION_PLANTAS_QUIETAS", b, sizeof b) > 0 && b[0] == '1'; } return v; }   /* tools/manual/m536EA0.c */
N(g_CompileShader) { uint32_t i = rcx & 511;
    if (g_fuente[i]) { int n = 0; for (const char *q = g_fuente[i]; (q = strstr(q, "texture2D(")); q++) n++; g_sh_desenf[i] = n == 9 && strstr(g_fuente[i], "0.03125") && strstr(g_fuente[i], "vec4(6.0"); if (g_sh_desenf[i]) bench_log("[gl] sombreador %u: desenfoque de la iluminacion\n", (unsigned)rcx); }
    if (g_fuente[i]) { shader_compila((GLuint)rcx, g_fuente[i]); free(g_fuente[i]); g_fuente[i] = NULL; } return 0; }
N(g_GetShaderiv) { if ((uint32_t)rdx == GL_COMPILE_STATUS) M32(r8) = g_ok[rcx & 511]; else M32(r8) = 0; return 0; }
N(g_GetShaderInfoLog) { strcpy(g_shlog, "ver registro.txt"); if (r8) M32(r8) = 16; if (r9 && (int)rdx > 17) strcpy(P(r9), g_shlog); return 0; }
N(g_LinkProgram) { if ((uint32_t)rcx == g_ce_prog) g_ce_prog = 0xFFFFFFFFu; glLinkProgram((GLuint)rcx); fallo_gl("glLinkProgram"); glchk("glLinkProgram", rcx, rdx, r8); return 0; }
N(g_GetAttribLocation) { int r = glGetAttribLocation((GLuint)rcx, P(rdx)); static int n; if (n++ < 12) bench_log("[gl] atributo %s: %d\n", (char *)P(rdx), r); return (uint32_t)r; }
N(g_GetUniformLocation) { int r = glGetUniformLocation((GLuint)rcx, P(rdx)); static int n; if (n++ < 12) bench_log("[gl] uniforme %s: %d\n", (char *)P(rdx), r); return (uint32_t)r; }
N(g_GetString) {
    switch ((uint32_t)rcx) { case GL_VENDOR: return (uintptr_t)"PS Vita"; case GL_RENDERER: return (uintptr_t)"SGX543MP4+ (vitaGL)"; case GL_VERSION: return (uintptr_t)"3.0.0 vitaGL";
        case GL_SHADING_LANGUAGE_VERSION: return (uintptr_t)"1.20"; default: return (uintptr_t)"GL_ARB_framebuffer_object GL_EXT_framebuffer_object GL_ARB_texture_non_power_of_two GL_EXT_blend_func_separate GL_ARB_half_float_pixel"; }
}
N(g_GetIntegerv) {
    uint32_t v; switch ((uint32_t)rcx) { case 0x8872: v = 16; break; case 0x0D33: v = 4096; break; case 0x8869: v = 16; break; case 0x8824: v = 1; break; case 0x84FF: v = 1; break; case 0x8D57: v = 0; break; case 0x8069: v = (uint32_t)g_tex; break; case 0x8CA6: v = (uint32_t)g_vcur; break;
        default: { GLint x = 0; glGetIntegerv((GLenum)rcx, &x); v = (uint32_t)x; static int n; if (n++ < 20) bench_log("[gl] glGetIntegerv 0x%X = %d\n", (unsigned)rcx, x); } }
    M32(rdx) = v; return 0;
}
N(g_TexImage2D) {
    uint32_t w = (uint32_t)r9, h = (uint32_t)PILA(4), fmt = (uint32_t)PILA(6), tipo = (uint32_t)PILA(7); void *d = P(PILA(8)); GLint f = (GLint)r8;
    static int sin16 = -1; if (sin16 < 0) { char b[8]; sin16 = os_entorno("CARRION_SIN16F", b, sizeof b) > 0; }
    if (sin16 && !d && (f == 0x881A || f == 0x822F)) { f = GL_RGBA; fmt = GL_RGBA; tipo = GL_UNSIGNED_BYTE; }   /* prueba de coste en la GPU: destinos de medio float a RGBA8 */
    { GLenum v_; int k_ = 0; while ((v_ = glGetError()) && k_++ < 8) { static int m; if (m++ < 12) bench_log("[gl] error previo 0x%X antes de glTexImage2D\n", v_); } }
    if (!rdx && g_tex > 0 && g_tex < 8192) { g_texw[g_tex] = (uint16_t)w; g_texh[g_tex] = (uint16_t)h; g_texdxt[g_tex] = 0; }
    { static int dxt = -1; if (dxt < 0) { char b[8]; dxt = os_entorno("CARRION_SINDXT", b, sizeof b) <= 0; }
      if (dxt && d && !rdx && f == GL_RGBA && fmt == GL_RGBA && tipo == GL_UNSIGNED_BYTE && !(w & 3) && !(h & 3) && w >= 16 && h >= 16 && g_tex > 0 && g_tex < 8192 && !g_texrt[g_tex]) {
        glTexImage2D((GLenum)rcx, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, d);
        if (!glGetError()) { g_texdxt[g_tex] = 1; g_ndxt++; g_dxtkib += w * h * 3 / 4 >> 10; if (g_ndxt <= 4 || !(g_ndxt % 50)) bench_log("[gl] %u texturas en DXT5 (%u KiB ahorrados); VRAM libre %u KiB\n", g_ndxt, g_dxtkib, (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10)); return 0; } } }
    glTexImage2D((GLenum)rcx, (GLint)rdx, f, w, h, 0, fmt, tipo, d); GLenum e = glGetError(); static int n;
    if (e || n++ < 8 || w * h > 1024 * 1024) bench_log("[gl] textura %d: %ux%u interno 0x%X formato 0x%X tipo 0x%X%s -> 0x%X; VRAM libre %u KiB\n", g_tex, (unsigned)w, (unsigned)h, (unsigned)f, (unsigned)fmt, (unsigned)tipo, d ? "" : " vacia", e, (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10));
    if (e && !d) { glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); bench_log("[gl]   sustituida por RGBA8 (menos precision): 0x%X\n", glGetError()); }
    return 0;
}
N(g_TexSubImage2D) {
    { GLenum v_; int k_ = 0; while ((v_ = glGetError()) && k_++ < 8) { static int m; if (m++ < 12) bench_log("[gl] error previo 0x%X antes de glTexSubImage2D\n", v_); } }
    /* textura cargada entera de una vez (RGBA8, no destino de dibujo): a DXT5, que comprime vitaGL; ocupa 4 veces menos */
    static int dxt = -1; if (dxt < 0) { char b[8]; dxt = os_entorno("CARRION_SINDXT", b, sizeof b) <= 0; }
    uint32_t sw = (uint32_t)PILA(4), sh = (uint32_t)PILA(5); int t = g_tex;
    if (dxt && !rdx && !r8 && !r9 && t > 0 && t < 8192 && !g_texrt[t] && sw == g_texw[t] && sh == g_texh[t] && !(sw & 3) && !(sh & 3) && sw >= 16 && sh >= 16
        && (uint32_t)PILA(6) == GL_RGBA && (uint32_t)PILA(7) == GL_UNSIGNED_BYTE && P(PILA(8))) {
        glTexImage2D((GLenum)rcx, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, sw, sh, 0, GL_RGBA, GL_UNSIGNED_BYTE, P(PILA(8))); GLenum e = glGetError();
        if (!e) { if (!g_texdxt[t]) { g_ndxt++; g_dxtkib += sw * sh * 3 / 4 >> 10; } g_texdxt[t] = 1; if (g_ndxt <= 4 || !(g_ndxt % 50)) bench_log("[gl] %u texturas en DXT5 (%u KiB ahorrados); VRAM libre %u KiB\n", g_ndxt, g_dxtkib, (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10)); return 0; }
        bench_log("[gl] DXT5 fallo 0x%X en %ux%u: se sube sin comprimir\n", e, sw, sh); glTexImage2D((GLenum)rcx, 0, GL_RGBA, sw, sh, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    }
    if (t > 0 && t < 8192 && g_texdxt[t]) { if (g_dxtparc++ < 8) bench_log("[gl] actualizacion parcial de una textura DXT5 (%ux%u en %d,%d): se descomprime\n", sw, sh, (int)r8, (int)r9);
        g_texdxt[t] = 0; glTexImage2D((GLenum)rcx, 0, GL_RGBA, g_texw[t], g_texh[t], 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); }
    glTexSubImage2D((GLenum)rcx, (GLint)rdx, (GLint)r8, (GLint)r9, (GLsizei)PILA(4), (GLsizei)PILA(5), (GLenum)PILA(6), (GLenum)PILA(7), P(PILA(8))); GLenum e = glGetError(); static int n;
    if (e && n++ < 12) { GLint t = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &t); bench_log("[gl] glTexSubImage2D 0x%X: textura %d, nivel %d, %d,%d %ux%u formato 0x%X tipo 0x%X\n", e, t, (int)rdx, (int)r8, (int)r9, (unsigned)PILA(4), (unsigned)PILA(5), (unsigned)PILA(6), (unsigned)PILA(7)); }
    return 0;
}
N(g_BindTexture) { g_tex = (int)rdx; uint32_t u = (g_ce_unidad - GL_TEXTURE0) & 31; if ((uint32_t)rcx == GL_TEXTURE_2D) { if (g_ce_tex[u] == (uint32_t)rdx) return 0; g_ce_tex[u] = (uint32_t)rdx; } else g_ce_tex[u] = 0xFFFFFFFFu; glBindTexture((GLenum)rcx, (GLuint)rdx); glchk("glBindTexture", rcx, rdx, r8); return 0; }
static void glchk_(const char *n, uint64_t a, uint64_t b, uint64_t c) {   /* que llamada deja errores de GL pendientes (diagnostico) */
    GLenum e = glGetError(); if (!e) return; static int k; if (k++ < 40) bench_log("[gl] 0x%X tras %s(0x%X, 0x%X, 0x%X)\n", e, n, (unsigned)a, (unsigned)b, (unsigned)c);
}
N(g_TexParameteri) {
    uint32_t p = (uint32_t)rdx, v = (uint32_t)r8; if (p != GL_TEXTURE_MIN_FILTER && p != GL_TEXTURE_MAG_FILTER && p != GL_TEXTURE_WRAP_S && p != GL_TEXTURE_WRAP_T) return 0;
    glTexParameteri((GLenum)rcx, p, v); glchk("glTexParameteri", rcx, p, v); return 0;
}
N(g_GenTextures) { glGenTextures((GLsizei)rcx, P(rdx)); glchk("glGenTextures", rcx, rdx, r8); return 0; }
/* framebuffers virtuales: vitaGL cae al dibujar en el framebuffer distinto n.o 48 de la sesion (medido en la .61, ver _VitaComun
   09_ERRORES). El juego recibe sus propios numeros; por debajo hay un framebuffer real por tamano y profundidad, y al enlazar uno
   virtual se le enganchan su textura y su profundidad. */
#define NVFB 512
static struct { uint8_t usado; GLuint tex, rb; } g_vfb[NVFB];
/* CARRION_TRAZA_GL=<fotograma>: tres fotogramas desde ese, cada pasada (destino) con sus dibujos y su tiempo de GPU (glFinish al
   cambiar de destino: la CPU espera a que la GPU acabe, asi que esos fotogramas van mas lentos; solo para medir) */
static int g_traza, g_traza_fot = -1; static uint64_t g_traza_t; static unsigned g_traza_d, g_traza_v;
static char g_tz[24576]; static unsigned g_tzn;   /* la traza se guarda y se escribe al acabar: escribir el registro en medio del fotograma lo falsea */
#define TZ(...) do { if (g_tzn < sizeof g_tz - 200) g_tzn += (unsigned)snprintf(g_tz + g_tzn, sizeof g_tz - g_tzn, __VA_ARGS__); } while (0)
static void traza_fin(const char *por) {
    glFinish(); uint64_t t = ahora();
    if (g_traza_d || por[0] == 's') TZ("[traza]   %u dibujos, %u vertices: GPU %.2f ms (%s)\n", g_traza_d, g_traza_v, (t - g_traza_t) / 1000.0, por);
    g_traza_t = ahora(); g_traza_d = g_traza_v = 0;
}
static void traza_destino(int v) {
    GLuint t = v ? g_vfb[v].tex : 0; traza_fin("cambio");
    TZ("[traza] destino %d textura %u %ux%u\n", v, (unsigned)t, t < 8192 ? g_texw[t] : 0, t < 8192 ? g_texh[t] : 0);
}
static void traza_dibujo(const char *q, unsigned n) {
    g_traza_d++; g_traza_v += n; uint32_t t0 = g_ce_tex[0];
    TZ("[traza]     %s %u prog %u mezcla %d tex0 %u %ux%u\n", q, n, (unsigned)g_ce_prog, g_ce_on[0] == 1, (unsigned)t0, t0 < 8192 ? g_texw[t0] : 0, t0 < 8192 ? g_texh[t0] : 0);
}
static struct { GLuint fb, tex, rb; uint16_t w, h; } g_rfb[40]; static int g_nrfb;
static void vfb_real(void) {
    if (!g_vcur) return; GLuint t = g_vfb[g_vcur].tex, rb = g_vfb[g_vcur].rb; if (!t) return;
    uint16_t w = t < 8192 ? g_texw[t] : 0, h = t < 8192 ? g_texh[t] : 0; int i = 0;
    while (i < g_nrfb && !(g_rfb[i].w == w && g_rfb[i].h == h && g_rfb[i].rb == rb)) i++;
    if (i == g_nrfb) {
        if (g_nrfb == 40) { bench_log("[gl] sin framebuffers reales libres\n"); i = 0; }
        else { glGenFramebuffers(1, &g_rfb[i].fb); g_rfb[i].w = w; g_rfb[i].h = h; g_rfb[i].rb = rb; g_rfb[i].tex = 0; g_nrfb++; bench_log("[gl] framebuffer real %d: %ux%u profundidad %u\n", i, w, h, rb);
            glBindFramebuffer(GL_FRAMEBUFFER, g_rfb[i].fb); if (rb) glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rb); g_rcur = i; }
    }
    if (g_rcur != i) { glBindFramebuffer(GL_FRAMEBUFFER, g_rfb[i].fb); g_rcur = i; }
    if (g_rfb[i].tex != t) { glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0); g_rfb[i].tex = t; }
}
N(g_DeleteTextures) { uint32_t *o_ = P(rdx); for (int i = 0; i < (int)rcx; i++) if (o_[i] < 8192) g_texrt[o_[i]] = g_texdxt[o_[i]] = 0; for (int i = 0; i < (int)rcx; i++) for (int j = 0; j < g_nrfb; j++) if (g_rfb[j].tex == o_[i]) { if (g_rcur != j) { glBindFramebuffer(GL_FRAMEBUFFER, g_rfb[j].fb); g_rcur = j; } glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0); g_rfb[j].tex = 0; }
    if (g_rcur >= 0 && g_vcur) { g_rcur = -1; vfb_real(); } else if (g_rcur >= 0 && !g_vcur) { glBindFramebuffer(GL_FRAMEBUFFER, 0); g_rcur = -1; }
    for (int i = 0; i < 32; i++) g_ce_tex[i] = 0xFFFFFFFFu;
    glDeleteTextures((GLsizei)rcx, P(rdx)); glchk("glDeleteTextures", rcx, rdx, r8); return 0; }
N(g_GenFramebuffers) { uint32_t *o = P(rdx); int k = 1; for (int i = 0; i < (int)rcx; i++) { while (k < NVFB && g_vfb[k].usado) k++; if (k == NVFB) { bench_log("[gl] sin framebuffers virtuales\n"); o[i] = 0; continue; } g_vfb[k].usado = 1; g_vfb[k].tex = g_vfb[k].rb = 0; o[i] = k; } return 0; }
N(g_DeleteFramebuffers) { uint32_t *o = P(rdx); for (int i = 0; i < (int)rcx; i++) if (o[i] && o[i] < NVFB) { g_vfb[o[i]].usado = 0; if (g_vcur == (int)o[i]) g_vcur = 0; } return 0; }
N(g_GenRenderbuffers) { glGenRenderbuffers((GLsizei)rcx, P(rdx)); glchk("glGenRenderbuffers", rcx, rdx, r8); return 0; }
N(g_DeleteRenderbuffers) { glDeleteRenderbuffers((GLsizei)rcx, P(rdx)); glchk("glDeleteRenderbuffers", rcx, rdx, r8); return 0; }
N(g_GenBuffers) { glGenBuffers((GLsizei)rcx, P(rdx)); glchk("glGenBuffers", rcx, rdx, r8); return 0; }
N(g_DeleteBuffers) { glDeleteBuffers((GLsizei)rcx, P(rdx)); glchk("glDeleteBuffers", rcx, rdx, r8); return 0; }
N(g_BindFramebuffer) { if (g_traza) traza_destino((uint32_t)rdx < NVFB ? (int)rdx : 0); g_vcur = (uint32_t)rdx < NVFB ? (int)rdx : 0; g_res_salta = 0; if (g_vcur && g_vfb_desenf[g_vcur] && res_modo() != 1) { g_res_n++; g_res_salta = g_res_modo == 0 ? g_res_n >= 2 : (g_res_fot & 1); g_res_saltadas += g_res_salta; } if (!g_vcur) { glBindFramebuffer(GL_FRAMEBUFFER, 0); g_rcur = -1; } else vfb_real(); glchk("glBindFramebuffer", rcx, rdx, r8); return 0; }
N(g_BindRenderbuffer) { glBindRenderbuffer((GLenum)rcx, (GLuint)rdx); glchk("glBindRenderbuffer", rcx, rdx, r8); return 0; }
N(g_BindBuffer) { glBindBuffer((GLenum)rcx, (GLuint)rdx); glchk("glBindBuffer", rcx, rdx, r8); return 0; }
N(g_BufferData) { glBufferData((GLenum)rcx, (GLsizei)rdx, P(r8), (GLenum)r9); fallo_gl("glBufferData"); glchk("glBufferData", rcx, rdx, r8); return 0; }
N(g_BufferSubData) { glBufferSubData((GLenum)rcx, (GLintptr)rdx, (GLsizeiptr)r8, P(r9)); fallo_gl("glBufferSubData"); glchk("glBufferSubData", rcx, rdx, r8); return 0; }
N(g_RenderbufferStorage) { glRenderbufferStorage((GLenum)rcx, GL_DEPTH24_STENCIL8, (GLsizei)r8, (GLsizei)r9); fallo_gl("glRenderbufferStorage"); glchk("glRenderbufferStorage", rcx, rdx, r8); return 0; }
N(g_FramebufferRenderbuffer) { if ((uint32_t)rdx == GL_STENCIL_ATTACHMENT && !r9) return 0; if (g_vcur) { g_vfb[g_vcur].rb = (GLuint)r9; vfb_real(); } return 0; }
N(g_FramebufferTexture2D) { if (g_vcur && (uint32_t)rdx == GL_COLOR_ATTACHMENT0) { g_vfb[g_vcur].tex = (GLuint)r9; if ((GLuint)r9 < 8192) g_texrt[(GLuint)r9] = 1; vfb_real(); } fallo_gl("glFramebufferTexture2D"); return 0; }
N(g_CheckFramebufferStatus) { if (g_vcur && !g_vfb[g_vcur].tex) return GL_FRAMEBUFFER_COMPLETE; uint32_t e = glCheckFramebufferStatus((GLenum)rcx); if (e != GL_FRAMEBUFFER_COMPLETE) bench_log("[gl] framebuffer incompleto: 0x%X\n", (unsigned)e); return e; }
N(g_ActiveTexture) { if ((uint32_t)rcx == g_ce_unidad) return 0; g_ce_unidad = (uint32_t)rcx; glActiveTexture((GLenum)rcx); glchk("glActiveTexture", rcx, rdx, r8); return 0; }
N(g_Enable) { uint32_t c = (uint32_t)rcx; int k = ce_cap(c); if (k >= 0) { if (g_ce_on[k] == 1) return 0; g_ce_on[k] = 1; } if (c == GL_BLEND || c == GL_DEPTH_TEST || c == GL_STENCIL_TEST || c == GL_SCISSOR_TEST || c == GL_CULL_FACE || c == GL_POLYGON_OFFSET_FILL) glEnable(c); glchk("glEnable", rcx, rdx, r8); return 0; }
N(g_Disable) { uint32_t c = (uint32_t)rcx; int k = ce_cap(c); if (k >= 0) { if (g_ce_on[k] == 0) return 0; g_ce_on[k] = 0; } if (c == GL_BLEND || c == GL_DEPTH_TEST || c == GL_STENCIL_TEST || c == GL_SCISSOR_TEST || c == GL_CULL_FACE || c == GL_POLYGON_OFFSET_FILL) glDisable(c); glchk("glDisable", rcx, rdx, r8); return 0; }
N(g_BlendFuncSeparate) { uint32_t v[4] = { (uint32_t)rcx, (uint32_t)rdx, (uint32_t)r8, (uint32_t)r9 }; if (g_ce_bfok && !memcmp(v, g_ce_bf, sizeof v)) return 0; memcpy(g_ce_bf, v, sizeof v); g_ce_bfok = 1; glBlendFuncSeparate((GLenum)rcx, (GLenum)rdx, (GLenum)r8, (GLenum)r9); glchk("glBlendFuncSeparate", rcx, rdx, r8); return 0; }
N(g_BlendEquationSeparate) { glBlendEquationSeparate((GLenum)rcx, (GLenum)rdx); glchk("glBlendEquationSeparate", rcx, rdx, r8); return 0; }
N(g_BlendColor) { return 0; }
static GLboolean g_cm[4] = {1, 1, 1, 1}, g_dm = 1; static GLuint g_sm = 0xFFFFFFFFu; static GLint g_sc[4]; static float g_cc[4]; static double g_cdv = 1; static GLint g_csv;
N(g_ColorMask) { g_cm[0] = rcx & 1; g_cm[1] = rdx & 1; g_cm[2] = r8 & 1; g_cm[3] = r9 & 1; glColorMask(rcx & 1, rdx & 1, r8 & 1, r9 & 1); glchk("glColorMask", rcx, rdx, r8); return 0; }
N(g_DepthFunc) { glDepthFunc((GLenum)rcx); glchk("glDepthFunc", rcx, rdx, r8); return 0; }
N(g_DepthMask) { g_dm = rcx & 1; glDepthMask(rcx & 1); glchk("glDepthMask", rcx, rdx, r8); return 0; }
N(g_DepthRange) { glDepthRangef((float)xa0, (float)xa1); glchk("glDepthRange", rcx, rdx, r8); return 0; }
N(g_DepthRangef) { glDepthRangef(fl(xa0), fl(xa1)); glchk("glDepthRangef", rcx, rdx, r8); return 0; }
N(g_CullFace) { glCullFace((GLenum)rcx); glchk("glCullFace", rcx, rdx, r8); return 0; }
N(g_FrontFace) { glFrontFace((GLenum)rcx); glchk("glFrontFace", rcx, rdx, r8); return 0; }
N(g_PolygonOffset) { glPolygonOffset(fl(xa0), fl(xa1)); glchk("glPolygonOffset", rcx, rdx, r8); return 0; }
N(g_StencilFunc) { glStencilFunc((GLenum)rcx, (GLint)rdx, (GLuint)r8); glchk("glStencilFunc", rcx, rdx, r8); return 0; }
N(g_StencilFuncSeparate) { glStencilFuncSeparate((GLenum)rcx, (GLenum)rdx, (GLint)r8, (GLuint)r9); glchk("glStencilFuncSeparate", rcx, rdx, r8); return 0; }
N(g_StencilOp) { glStencilOp((GLenum)rcx, (GLenum)rdx, (GLenum)r8); glchk("glStencilOp", rcx, rdx, r8); return 0; }
N(g_StencilOpSeparate) { glStencilOpSeparate((GLenum)rcx, (GLenum)rdx, (GLenum)r8, (GLenum)r9); glchk("glStencilOpSeparate", rcx, rdx, r8); return 0; }
N(g_StencilMask) { g_sm = (GLuint)rcx; glStencilMask((GLuint)rcx); glchk("glStencilMask", rcx, rdx, r8); return 0; }
N(g_Viewport) { glViewport((GLint)rcx, (GLint)rdx, (GLsizei)r8, (GLsizei)r9); glchk("glViewport", rcx, rdx, r8); return 0; }
N(g_Scissor) { g_sc[0] = (GLint)rcx; g_sc[1] = (GLint)rdx; g_sc[2] = (GLint)r8; g_sc[3] = (GLint)r9; glScissor((GLint)rcx, (GLint)rdx, (GLsizei)r8, (GLsizei)r9); glchk("glScissor", rcx, rdx, r8); return 0; }
N(g_ClearColor) { g_cc[0] = fl(xa0); g_cc[1] = fl(xa1); g_cc[2] = fl(xa2); g_cc[3] = fl(xa3); glClearColor(fl(xa0), fl(xa1), fl(xa2), fl(xa3)); glchk("glClearColor", rcx, rdx, r8); return 0; }
N(g_ClearDepth) { g_cdv = xa0; glClearDepth(xa0); glchk("glClearDepth", rcx, rdx, r8); return 0; }
N(g_ClearStencil) { g_csv = (GLint)rcx; glClearStencil((GLint)rcx); glchk("glClearStencil", rcx, rdx, r8); return 0; }
/* Borrado diferido de la pantalla (CARRION_BORRADO_DIFERIDO, 1 por defecto; 0 = como antes). En jungle el juego borra el destino 0
   al empezar el fotograma, no dibuja en el y al final lo vuelve a borrar entero: en vitaGL cada borrado abre una escena, asi que el
   primero era una escena vacia por fotograma (medido el 21-12: 18 borrados por fotograma, 1,8 ms). El borrado del destino 0 se guarda
   con el estado que lo afecta y se hace de verdad antes del primer dibujo, lectura o intercambio; si antes llega otro borrado del
   destino 0 que lo cubre entero (sin tijera, mascaras abiertas), el primero no se hace. La imagen es la misma. */
static struct { int on; GLbitfield m; float c[4]; double d; GLint s; GLboolean tij, cm[4], dm; GLuint sm; GLint sc[4]; } g_cp;
static int g_cp_modo = -1; static unsigned g_cp_ahorro;
static void cp_vacia(void) {
    if (!g_cp.on) return; g_cp.on = 0; int otro = g_vcur != 0; if (otro) glBindFramebuffer(GL_FRAMEBUFFER, 0);
    GLboolean tij = glIsEnabled(GL_SCISSOR_TEST);
    if (tij != g_cp.tij) { if (g_cp.tij) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST); }
    if (g_cp.tij) glScissor(g_cp.sc[0], g_cp.sc[1], g_cp.sc[2], g_cp.sc[3]);
    glColorMask(g_cp.cm[0], g_cp.cm[1], g_cp.cm[2], g_cp.cm[3]); glDepthMask(g_cp.dm); glStencilMask(g_cp.sm);
    glClearColor(g_cp.c[0], g_cp.c[1], g_cp.c[2], g_cp.c[3]); glClearDepth(g_cp.d); glClearStencil(g_cp.s);
    glClear(g_cp.m);
    glClearColor(g_cc[0], g_cc[1], g_cc[2], g_cc[3]); glClearDepth(g_cdv); glClearStencil(g_csv);
    glColorMask(g_cm[0], g_cm[1], g_cm[2], g_cm[3]); glDepthMask(g_dm); glStencilMask(g_sm);
    if (g_cp.tij) glScissor(g_sc[0], g_sc[1], g_sc[2], g_sc[3]);
    if (tij != g_cp.tij) { if (tij) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST); }
    if (otro) { g_rcur = -1; vfb_real(); }
}
N(g_Clear) {
    if (g_res_salta) return 0; GLbitfield m = (GLbitfield)rcx;
    if (g_cp_modo < 0) { char b[8]; g_cp_modo = !(os_entorno("CARRION_BORRADO_DIFERIDO", b, sizeof b) > 0 && b[0] == '0'); }
    if (!g_cp_modo || g_vcur || g_traza) { glClear(m); glchk("glClear", rcx, rdx, r8); return 0; }
    GLboolean tij = glIsEnabled(GL_SCISSOR_TEST);
    if (g_cp.on) {
        int cubre = (m & g_cp.m) == g_cp.m && !tij && (!(m & GL_COLOR_BUFFER_BIT) || (g_cm[0] && g_cm[1] && g_cm[2] && g_cm[3]))
                 && (!(m & GL_DEPTH_BUFFER_BIT) || g_dm) && (!(m & GL_STENCIL_BUFFER_BIT) || (g_sm & 0xFF) == 0xFF);
        if (cubre) { g_cp.on = 0; g_cp_ahorro++; } else cp_vacia();
    }
    g_cp.on = 1; g_cp.m = m; memcpy(g_cp.c, g_cc, sizeof g_cc); g_cp.d = g_cdv; g_cp.s = g_csv; g_cp.tij = tij; memcpy(g_cp.sc, g_sc, sizeof g_sc);
    memcpy(g_cp.cm, g_cm, sizeof g_cm); g_cp.dm = g_dm; g_cp.sm = g_sm; return 0;
}
N(g_Finish) { glFinish(); glchk("glFinish", rcx, rdx, r8); return 0; }
N(g_Flush) { glFlush(); glchk("glFlush", rcx, rdx, r8); return 0; }
N(g_GetError) { return glGetError(); }
N(g_PixelStorei) { if (((uint32_t)rcx == GL_UNPACK_ALIGNMENT || (uint32_t)rcx == GL_PACK_ALIGNMENT) && (uint32_t)rdx == 4) return 0;   /* 4 es lo de siempre; vitaGL no admite el parametro */
    glPixelStorei((GLenum)rcx, (GLint)rdx); glchk("glPixelStorei", rcx, rdx, r8); return 0; }
N(g_CreateProgram) { return glCreateProgram(); }
N(g_AttachShader) { if (g_sh_desenf[rdx & 511]) g_prog_desenf[rcx & 511] = 1; if (volcar_sh()) bench_log("[fuente] programa %u lleva el shader %u\n", (unsigned)rcx, (unsigned)rdx); glAttachShader((GLuint)rcx, (GLuint)rdx); glchk("glAttachShader", rcx, rdx, r8); return 0; }
N(g_DeleteShader) { glDeleteShader((GLuint)rcx); glchk("glDeleteShader", rcx, rdx, r8); return 0; }
N(g_DeleteProgram) { g_ce_prog = 0xFFFFFFFFu; glDeleteProgram((GLuint)rcx); glchk("glDeleteProgram", rcx, rdx, r8); return 0; }
N(g_GetProgramiv) { GLint v = 0; glGetProgramiv((GLuint)rcx, (GLenum)rdx, &v); M32(r8) = (uint32_t)v; glchk("glGetProgramiv", rcx, rdx, r8); return 0; }
N(g_UseProgram) { if ((uint32_t)rcx == g_ce_prog) return 0; g_ce_prog = (uint32_t)rcx; glUseProgram((GLuint)rcx); glchk("glUseProgram", rcx, rdx, r8); return 0; }
N(g_Uniform1i) { glUniform1i((GLint)rcx, (GLint)rdx); glchk("glUniform1i", rcx, rdx, r8); return 0; }
N(g_Uniform4fv) { glUniform4fv((GLint)rcx, (GLsizei)rdx, P(r8)); glchk("glUniform4fv", rcx, rdx, r8); return 0; }
N(g_EnableVertexAttribArray) { glEnableVertexAttribArray((GLuint)rcx); glchk("glEnableVertexAttribArray", rcx, rdx, r8); return 0; }
N(g_DisableVertexAttribArray) { glDisableVertexAttribArray((GLuint)rcx); glchk("glDisableVertexAttribArray", rcx, rdx, r8); return 0; }
N(g_VertexAttribPointer) { glVertexAttribPointer((GLuint)rcx, (GLint)rdx, (GLenum)r8, r9 & 1, (GLsizei)PILA(4), P(PILA(5))); glchk("glVertexAttribPointer", rcx, rdx, r8); return 0; }
N(g_VertexAttribDivisor) { if (rdx) glVertexAttribDivisor((GLuint)rcx, (GLuint)rdx); glchk("glVertexAttribDivisor", rcx, rdx, r8); return 0; }
static unsigned g_dibujos, g_vertices;
N(g_DrawArrays) { if (g_res_salta) return 0; if (g_vcur && g_ce_prog < 512 && g_prog_desenf[g_ce_prog]) g_vfb_desenf[g_vcur] = 1; if (g_cp.on && !g_vcur) cp_vacia(); if (g_traza) traza_dibujo("arrays", (unsigned)r8); g_dibujos++; g_vertices += (unsigned)r8; glDrawArrays((GLenum)rcx, (GLint)rdx, (GLsizei)r8); if (g_glchk) fallo_gl("glDrawArrays"); glchk("glDrawArrays", rcx, rdx, r8); return 0; }
N(g_DrawElements) { if (g_res_salta) return 0; if (g_vcur && g_ce_prog < 512 && g_prog_desenf[g_ce_prog]) g_vfb_desenf[g_vcur] = 1; if (g_cp.on && !g_vcur) cp_vacia(); if (g_traza) traza_dibujo("elementos", (unsigned)rdx); g_dibujos++; g_vertices += (unsigned)rdx; glDrawElements((GLenum)rcx, (GLsizei)rdx, (GLenum)r8, P(r9)); if (g_glchk) fallo_gl("glDrawElements"); glchk("glDrawElements", rcx, rdx, r8); return 0; }
N(g_DrawBuffers) { if ((uint32_t)rcx > 1) { static int n; if (!n++) bench_log("[gl] pide %d destinos a la vez: solo se dibuja en el primero\n", (int)rcx); } return 0; }
N(g_ReadPixels) { cp_vacia(); glReadPixels((GLint)rcx, (GLint)rdx, (GLsizei)r8, (GLsizei)r9, (GLenum)PILA(4), (GLenum)PILA(5), P(PILA(6))); glchk("glReadPixels", rcx, rdx, r8); return 0; }
N(g_BlitFramebuffer) { cp_vacia(); glBlitFramebuffer((GLint)rcx, (GLint)rdx, (GLint)r8, (GLint)r9, (GLint)PILA(4), (GLint)PILA(5), (GLint)PILA(6), (GLint)PILA(7), (GLbitfield)PILA(8), (GLenum)PILA(9)); glchk("glBlitFramebuffer", rcx, rdx, r8); return 0; }
N(g_GenerateMipmap) { glGenerateMipmap((GLenum)rcx); glchk("glGenerateMipmap", rcx, rdx, r8); return 0; }
/* --- fin de fotograma y medidas --- */
N(s_presenta) {
    static uint64_t t0, peor, ult, enswap; static unsigned n, tot; static int avisado; uint64_t t = ahora();
    if (!avisado) { avisado = 1; bench_log("[hito] primer fotograma a los %u ms\n", (unsigned)(t / 1000)); }
    if (g_traza) traza_fin("salida, antes del intercambio");
    cp_vacia(); g_res_n = 0; g_res_fot++; vglSwapBuffers(GL_FALSE); uint64_t f = ahora();
    { static unsigned nf; if (++nf == 600) bench_log("[gl] borrado diferido %s: %u borrados de pantalla evitados en 600 fotogramas\n", g_cp_modo > 0 ? "encendido" : "apagado", g_cp_ahorro); if (nf == 600) bench_log("[gl] resplandor modo %d: %u pasadas omitidas en 600 fotogramas\n", res_modo(), g_res_saltadas); }
    { static int ini; if (!ini) { char b[16]; ini = 1; if (os_entorno("CARRION_TRAZA_GL", b, sizeof b) > 0) g_traza_fot = atoi(b); }
      if (g_traza_fot >= 0 && tot + 1 >= (unsigned)g_traza_fot && tot + 1 < (unsigned)g_traza_fot + 3) { glFinish(); g_traza = 1; g_traza_t = ahora(); g_traza_d = g_traza_v = 0; TZ("[traza] ---- fotograma %u ----\n", tot + 1); }
      else { if (g_traza) { for (char *q = g_tz; *q;) { char *e = strchr(q, '\n'); if (!e) break; *e = 0; bench_log("%s\n", q); q = e + 1; } g_tzn = 0; g_tz[0] = 0; } g_traza = 0; } } enswap += f - t; if (ult && f - ult > peor) peor = f - ult;
    if (ult && f - ult > 300000) bench_log("[tiron] fotograma de %.0f ms a los %.1f s\n", (f - ult) / 1000.0, f / 1e6);
    ult = f; n++; tot++;
    if (!t0) { t0 = f; n = 0; }
    if (f - t0 >= 5000000) {
        double s = (f - t0) / 1e6; bench_log("[fps] %.1f fps (fotograma %u), peor %.1f ms, %.1f ms por fotograma en el intercambio, %u dibujos y %u vertices por fotograma, VRAM libre %u KiB, RAM GL libre %u KiB\n", n / s, tot, peor / 1000.0, enswap / 1000.0 / n, g_dibujos / n, g_vertices / n, (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10));
        t0 = f; n = g_dibujos = g_vertices = 0; peor = enswap = 0;
    }
    return 0;
}

/* ======================= FMOD Studio: mudo =======================
 * Devuelve FMOD_OK y objetos falsos; un sonido siempre esta parado, para que nada espere a que acabe. */
static uint64_t falso(void) { static uint32_t n; return 0x5D800000u + 16 * (__atomic_fetch_add(&n, 1, __ATOMIC_SEQ_CST) & 0xFFFF); }
N(f_sale0) { if (rcx) M64(rcx) = falso(); return 0; }
N(f_sale1) { if (rdx) M64(rdx) = falso(); return 0; }
N(f_sale2) { if (r8) M64(r8) = falso(); return 0; }
N(f_sale3) { if (r9) M64(r9) = falso(); return 0; }
N(f_parado) { if (rdx) M32(rdx) = 2; return 0; }
N(f_int1_0) { if (rdx) M32(rdx) = 0; return 0; }

/* steam_api: en la Vita no hay cliente de Steam. SteamAPI_Init devuelve falso, que es la respuesta prevista para ese caso. */

N(gl_procaddress);
static const struct { const char *n; xfn f; } T[] = {
#define G(x) {"gl" #x, g_##x}
    G(CreateShader), G(ShaderSource), G(CompileShader), G(GetShaderiv), G(GetShaderInfoLog), G(LinkProgram), G(GetAttribLocation), G(GetUniformLocation), G(GetString), G(GetIntegerv), G(TexImage2D), G(TexSubImage2D), G(BindTexture), G(TexParameteri),
    G(GenTextures), G(DeleteTextures), G(GenFramebuffers), G(DeleteFramebuffers), G(GenRenderbuffers), G(DeleteRenderbuffers), G(GenBuffers), G(DeleteBuffers), G(BindFramebuffer), G(BindRenderbuffer), G(BindBuffer), G(BufferData), G(BufferSubData),
    G(RenderbufferStorage), G(FramebufferRenderbuffer), G(FramebufferTexture2D), G(CheckFramebufferStatus), G(ActiveTexture), G(Enable), G(Disable), G(BlendFuncSeparate), G(BlendEquationSeparate), G(BlendColor), G(ColorMask), G(DepthFunc), G(DepthMask),
    G(DepthRange), G(DepthRangef), G(CullFace), G(FrontFace), G(PolygonOffset), G(StencilFunc), G(StencilFuncSeparate), G(StencilOp), G(StencilOpSeparate), G(StencilMask), G(Viewport), G(Scissor), G(ClearColor), G(ClearDepth), G(ClearStencil), G(Clear),
    G(Finish), G(Flush), G(GetError), G(PixelStorei), G(CreateProgram), G(AttachShader), G(DeleteShader), G(DeleteProgram), G(GetProgramiv), G(UseProgram), G(Uniform1i), G(Uniform4fv), G(EnableVertexAttribArray), G(DisableVertexAttribArray),
    G(VertexAttribPointer), G(VertexAttribDivisor), G(DrawArrays), G(DrawElements), G(DrawBuffers), G(ReadPixels), G(BlitFramebuffer), G(GenerateMipmap),
    {"glPolygonMode", n_cero}, {"glTexParameterf", n_cero}, {"glTexParameterfv", n_cero}, {"glDetachShader", n_cero}, {"glIsShader", n_uno}, {"glIsProgram", n_uno}, {"glDrawBuffer", n_cero}, {"glReadBuffer", n_cero},
    {"SDL_GL_GetProcAddress", gl_procaddress}, {"SDL_GetVersion", s_version}, {"SDL_Init", s_init}, {"SDL_CreateWindow", s_ventana}, {"SDL_GL_CreateContext", s_contexto}, {"SDL_GL_GetCurrentContext", s_contexto}, {"SDL_GL_SwapWindow", s_presenta},
    {"SDL_GetWindowPosition", s_pos}, {"SDL_GetWindowSize", s_tam}, {"SDL_GetWindowBordersSize", s_bordes}, {"SDL_GetWindowFlags", s_flags}, {"SDL_GetCurrentDisplayMode", s_modo}, {"SDL_GetDisplayMode", s_modo_i}, {"SDL_GetClosestDisplayMode", s_modo_cerca},
    {"SDL_GetDisplayBounds", s_area}, {"SDL_GetDisplayName", s_nombre}, {"SDL_GetError", s_vacio}, {"SDL_GetHint", n_cero}, {"SDL_GetGlobalMouseState", s_raton}, {"SDL_GetMouseState", s_raton}, {"SDL_WarpMouseInWindow", s_raton_mueve}, {"SDL_PollEvent", s_evento},
    {"SDL_GetNumVideoDisplays", n_uno}, {"SDL_GetNumDisplayModes", n_uno}, {"SDL_GetWindowID", n_uno}, {"SDL_GetWindowDisplayIndex", n_cero}, {"SDL_SetHint", n_uno}, {"SDL_GL_SetAttribute", n_cero}, {"SDL_GL_MakeCurrent", n_cero}, {"SDL_GL_SetSwapInterval", n_cero},
    {"SDL_GL_GetSwapInterval", n_cero}, {"SDL_RWFromMem", s_objeto}, {"SDL_LoadBMP_RW", s_objeto}, {"SDL_CreateSystemCursor", s_objeto}, {"SDL_CreateColorCursor", s_objeto}, {"SDL_CreateRGBSurfaceFrom", s_objeto}, {"SDL_FreeSurface", n_cero}, {"SDL_FreeCursor", n_cero},
    {"SDL_SetCursor", n_cero}, {"SDL_ShowCursor", n_cero}, {"SDL_GameControllerAddMappingsFromRW", n_uno}, {"SDL_GameControllerAddMapping", n_uno}, {"SDL_DisableScreenSaver", n_cero}, {"SDL_DestroyWindow", n_cero}, {"SDL_SetWindowIcon", n_cero},
    {"SDL_SetWindowBordered", n_cero}, {"SDL_SetWindowResizable", n_cero}, {"SDL_SetWindowTitle", n_cero}, {"SDL_SetWindowFullscreen", n_cero}, {"SDL_SetWindowSize", n_cero}, {"SDL_SetWindowPosition", n_cero}, {"SDL_ShowWindow", n_cero}, {"SDL_GetModState", n_cero},
    {"SDL_ClearError", n_cero}, {"SDL_PumpEvents", n_cero}, {"SDL_NumJoysticks", n_uno}, {"SDL_IsGameController", n_uno}, {"SDL_JoystickOpen", s_objeto}, {"SDL_GameControllerOpen", s_objeto}, {"SDL_GameControllerGetJoystick", s_objeto}, {"SDL_JoystickFromInstanceID", s_objeto},
    {"SDL_GameControllerFromInstanceID", s_objeto}, {"SDL_JoystickInstanceID", n_cero}, {"SDL_JoystickGetGUID", s_guid}, {"SDL_GameControllerName", s_nombre}, {"SDL_GameControllerMapping", s_vacio}, {"SDL_GameControllerGetButton", s_boton}, {"SDL_GameControllerGetAxis", s_eje},
    {"SDL_JoystickNumAxes", n_cero}, {"SDL_JoystickNumButtons", n_cero}, {"SDL_JoystickNumHats", n_cero}, {"SDL_JoystickIsHaptic", n_cero}, {"SDL_HapticOpenFromJoystick", n_cero}, {"SDL_HapticOpen", n_cero}, {"SDL_JoystickClose", n_cero}, {"SDL_GameControllerClose", n_cero},
    {"SteamAPI_Init", n_cero},
    {"FMOD_Studio_System_Create", f_sale0}, {"FMOD_Studio_System_GetLowLevelSystem", f_sale1}, {"FMOD_Studio_System_LoadBankFile", f_sale3}, {"FMOD_Studio_System_GetBank", f_sale2}, {"FMOD_Studio_System_GetEvent", f_sale2}, {"FMOD_Studio_System_GetBus", f_sale2},
    {"FMOD_Studio_System_GetVCA", f_sale2}, {"FMOD_Studio_EventDescription_CreateInstance", f_sale1}, {"FMOD_Studio_EventInstance_GetParameter", f_sale2}, {"FMOD_Studio_EventInstance_GetParameterByIndex", f_sale2}, {"FMOD_Studio_EventInstance_GetPlaybackState", f_parado},
    {"FMOD_Studio_EventInstance_GetDescription", f_sale1}, {"FMOD_Studio_EventDescription_GetParameterCount", f_int1_0}, {"FMOD_Studio_EventDescription_GetLength", f_int1_0}, {"FMOD_Studio_EventInstance_Start", n_cero}, {"FMOD_Studio_EventInstance_Stop", n_cero},
    {"FMOD_Studio_EventInstance_Release", n_cero}, {"FMOD_Studio_EventInstance_SetVolume", n_cero}, {"FMOD_Studio_EventInstance_SetPaused", n_cero}, {"FMOD_Studio_EventInstance_SetParameterValue", n_cero}, {"FMOD_Studio_EventInstance_SetParameterValueByIndex", n_cero},
    {"FMOD_Studio_EventInstance_Set3DAttributes", n_cero}, {"FMOD_Studio_ParameterInstance_SetValue", n_cero}, {"FMOD_Studio_System_Update", n_cero}, {"FMOD_Studio_System_SetListenerAttributes", n_cero}, {"FMOD_Studio_System_Initialize", n_cero},
};
xfn fmod_nativa(const char *n);     /* fmod.c: el FMOD de verdad, si esta cargado */
xfn nativa(const char *nombre) { xfn f = fmod_nativa(nombre); if (f) return f; for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (!strcmp(T[i].n, nombre)) return T[i].f; return 0; }
/* OpenGL: las que no estan hechas se entregan igual (se anotaran si el juego las llama), salvo las variantes por destino, que son opcionales */
N(gl_procaddress) { const char *n = P(rcx); size_t k = strlen(n); if ((k > 9 && !strncmp(n + k - 9, "Separatei", 9)) || !strcmp(n, "glMakeCurrent")) return 0; return (uintptr_t)os_dl_busca(os_dl_abre("opengl"), n); }

/* ======================= prueba de graficos sin el juego (CARRION_PRUEBA=graficos) =======================
 * Compila los GLSL de juego/glsl, comprueba formatos y destinos leyendo pixeles y mide una carga como la del juego:
 * 64 dibujos a 640x360 y una ampliacion a pantalla completa. Los dibujos son de prueba, no del juego. */
#include <psp2/io/dirent.h>
static GLuint pr_shader(const char *nom, int vert) {
    char r[128]; snprintf(r, sizeof r, RAIZ "/juego/glsl/%s", nom); SceUID f = sceIoOpen(r, SCE_O_RDONLY, 0); if (f < 0) return 0;
    char *b = calloc(1, 65536); sceIoRead(f, b, 65535); sceIoClose(f); if (vert < 0) vert = strstr(b, "attribute ") != NULL;
    GLuint h = glCreateShader(vert ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER); g_tipo[h & 511] = vert ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER; g_ok[h & 511] = 0; shader_compila(h, b); free(b); return g_ok[h & 511] ? h : 0;
}
struct pv { float x, y, z; uint8_t c[4]; float u, v; };      /* 24 bytes, como los vertices del juego */
static void pr_quad(struct pv *q, float x0, float y0, float x1, float y1, uint32_t c) {
    const float X[6] = {x0, x1, x0, x1, x1, x0}, Y[6] = {y0, y0, y1, y0, y1, y1}; static const float U[6] = {0, 1, 0, 1, 1, 0}, V[6] = {0, 0, 1, 0, 1, 1};
    for (int i = 0; i < 6; i++) { q[i].x = X[i]; q[i].y = Y[i]; q[i].z = 0; memcpy(q[i].c, &c, 4); q[i].u = U[i]; q[i].v = V[i]; }
}
static void pr_matriz(GLuint p, float w, float h, int volteo) {
    const float m[16] = {2 / w, 0, 0, -1, 0, -2 / h, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1}, fx[4] = {1, volteo ? -1 : 1, 0, 0};
    glUniform4fv(glGetUniformLocation(p, "vs_uniforms_vec4"), 4, m); glUniform4fv(glGetUniformLocation(p, "posFixup"), 1, fx); glUniform1i(glGetUniformLocation(p, "ps_s0"), 0);
}
static void pr_atrib(GLuint p, const struct pv *q) {
    int a = glGetAttribLocation(p, "vs_v0"), c = glGetAttribLocation(p, "vs_v1"), t = glGetAttribLocation(p, "vs_v2");
    glEnableVertexAttribArray(a); glVertexAttribPointer(a, 3, GL_FLOAT, GL_FALSE, 24, &q->x); glEnableVertexAttribArray(c); glVertexAttribPointer(c, 4, GL_UNSIGNED_BYTE, GL_TRUE, 24, q->c); glEnableVertexAttribArray(t); glVertexAttribPointer(t, 2, GL_FLOAT, GL_FALSE, 24, &q->u);
}
static void pr_compila(const char *n, const char *src, int vert, int opt, int fm) { uint32_t k = 0; void *p = shark_compile_shader_extended(src, &k, vert ? SHARK_VERTEX_SHADER : SHARK_FRAGMENT_SHADER, opt, fm, 0, 0); bench_log("[diag] %s (opt %d, fastmath %d): %s %u\n", n, opt, fm, p ? "bien" : "MAL", (unsigned)k); shark_clear_output(); }
static uint32_t fpscr(void) { uint32_t v; __asm__ volatile("vmrs %0, fpscr" : "=r"(v)); return v; }
static void pr_diag(void *a) {
    (void)a; bench_log("[diag] fpscr %08X\n", (unsigned)fpscr());
    static const char *S = "float4 main(float4 c : COLOR0) : COLOR { return c; }", *S2 = "void main(float4 c : COLOR0, out float4 o : COLOR) { o = c * c.wwww; }", *S3 = "#define vec4 float4\nstatic vec4 r;\nvoid main(float4 c : COLOR0, out float4 gl_FragColor : COLOR)\n{\n r = c; gl_FragColor = r;\n}\n";
    for (int o = 0; o < 4; o++) pr_compila("minimo", S, 0, o, 0);
    pr_compila("minimo", S, 0, 3, 1); pr_compila("salida por out", S2, 0, 2, 0); pr_compila("macro y static", S3, 0, 2, 0);
    __asm__ volatile("vmsr fpscr, %0" : : "r"(0x03000000)); bench_log("[diag] con fpscr de fabrica:\n"); pr_compila("minimo", S, 0, 2, 0); pr_compila("macro y static", S3, 0, 2, 0);
}
void pr_diag_main(const char *donde) { int r = shark_init(NULL); shark_install_log_cb(shark_dice); bench_log("[diag] %s: shark_init %d\n", donde, r); pr_compila("minimo", "float4 main(float4 c : COLOR0) : COLOR { return c; }", 0, 2, 0); shark_end();
    r = shark_init_simple(NULL); shark_install_log_cb(shark_dice); bench_log("[diag] %s: shark_init_simple %d\n", donde, r); pr_compila("minimo", "float4 main(float4 c : COLOR0) : COLOR { return c; }", 0, 2, 0); shark_end(); }
void prueba_graficos(int seg) {
    if (getenv("CARRION_DIAG_SHARK")) { int r = shark_init(NULL); shark_install_log_cb(shark_dice); bench_log("[diag] shark_init %d, antes de vitaGL\n", r); pr_diag(NULL); void *pr = malloc(8 << 20); bench_log("[diag] malloc de 8 MiB: %p\n", pr); free(pr); g_shark = 1; }
    gl_arranca(); int bien = 0, mal = 0; uint64_t t = ahora(); SceUID d = sceIoDopen(RAIZ "/juego/glsl"); SceIoDirent e; memset(&e, 0, sizeof e);
    while (d >= 0 && sceIoDread(d, &e) > 0) if (strstr(e.d_name, ".glsl")) { if (pr_shader(e.d_name, -1)) bien++; else { mal++; bench_log("[prueba] NO compila %s\n", e.d_name); } }
    if (d >= 0) sceIoDclose(d);
    bench_log("[prueba] shaders: %d bien, %d mal, %u ms; sistema %u MiB libres\n", bien, mal, (unsigned)((ahora() - t) / 1000), (unsigned)(os_vita_libre() >> 20));
    GLuint p = glCreateProgram(); GLint ok = 0; glAttachShader(p, pr_shader("002.glsl", 1)); glAttachShader(p, pr_shader("003.glsl", 0)); glLinkProgram(p); glGetProgramiv(p, GL_LINK_STATUS, &ok); bench_log("[prueba] programa de sprites: enlace %d, atributos %d %d %d\n", ok, glGetAttribLocation(p, "vs_v0"), glGetAttribLocation(p, "vs_v1"), glGetAttribLocation(p, "vs_v2"));
    /* destinos con los tres formatos del juego */
    static const struct { const char *n; GLint i; GLenum f, t; } F[3] = {{"RGBA8", GL_RGBA, GL_RGBA, GL_UNSIGNED_BYTE}, {"RG16F", 0x822F, GL_RG, GL_HALF_FLOAT}, {"RGBA16F", GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT}};
    GLuint tx[4], fb[3]; glGenTextures(4, tx); glGenFramebuffers(3, fb); static uint32_t img[64 * 64]; for (int i = 0; i < 4096; i++) img[i] = ((i ^ (i >> 6)) & 8) ? 0xFFFFFFFFu : 0xFFC0C0C0u; static struct pv q[6 * 64]; static uint8_t leido[16];
    glBindTexture(GL_TEXTURE_2D, tx[3]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, img); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glUseProgram(p); fallo_gl("preparacion");
    for (int i = 0; i < 3; i++) {
        glBindTexture(GL_TEXTURE_2D, tx[i]); glTexImage2D(GL_TEXTURE_2D, 0, F[i].i, 640, 360, 0, F[i].f, F[i].t, NULL); unsigned er = glGetError(); glBindFramebuffer(GL_FRAMEBUFFER, fb[i]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tx[i], 0); unsigned es = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        bench_log("[prueba] destino %s: textura 0x%X, framebuffer 0x%X%s\n", F[i].n, er, es, !er && es == GL_FRAMEBUFFER_COMPLETE ? " bien" : " MAL"); if (er || i) continue;
        glViewport(0, 0, 640, 360); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); pr_matriz(p, 640, 360, 1); pr_quad(q, 0, 0, 320, 180, 0xFF204080u); pr_atrib(p, q); glBindTexture(GL_TEXTURE_2D, tx[3]); glDrawArrays(GL_TRIANGLES, 0, 6); glFinish();
        for (int k = 0; k < 2; k++) { glReadPixels(k ? 620 : 4, k ? 340 : 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, leido); bench_log("[prueba]   pixel %s: %u %u %u %u (esperado %s)\n", k ? "abajo derecha" : "arriba izquierda", leido[0], leido[1], leido[2], leido[3], k ? "0 0 0 255" : "96-128 48-64 24-32 255"); }
        fallo_gl("lectura");
    }
    uint64_t fin = ahora() + (uint64_t)seg * 1000000;
    for (unsigned n = 0; ahora() < fin; n++) {
        glBindFramebuffer(GL_FRAMEBUFFER, fb[0]); glViewport(0, 0, 640, 360); glClearColor(0.05f, 0.02f, 0.08f, 1); glClear(GL_COLOR_BUFFER_BIT); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); pr_matriz(p, 640, 360, 1); glBindTexture(GL_TEXTURE_2D, tx[3]);
        for (int i = 0; i < 64; i++) { int lleno = i < 5; float x = lleno ? 0 : (float)((i * 97 + n * 2) % 640) - 40, y = lleno ? 0 : (float)((i * 53) % 340) - 10; pr_quad(q + 6 * i, x, y, x + (lleno ? 640 : 60), y + (lleno ? 360 : 60), lleno ? 0x20401020u : 0xC0000000u | (i * 0x030704u)); pr_atrib(p, q + 6 * i); g_dibujos++; g_vertices += 6; glDrawArrays(GL_TRIANGLES, 0, 6); }
        glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, ANCHO, ALTO); glDisable(GL_BLEND); glClear(GL_COLOR_BUFFER_BIT); pr_matriz(p, 640, 360, 0); glBindTexture(GL_TEXTURE_2D, tx[0]); static struct pv z[6]; pr_quad(z, 0, 0, 640, 360, 0xFFFFFFFFu); pr_atrib(p, z); g_dibujos++; glDrawArrays(GL_TRIANGLES, 0, 6); fallo_gl("fotograma"); s_presenta(0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    }
}
