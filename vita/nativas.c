/* Funciones nativas que pide el juego, hechas para la Vita: SDL2 (ventana, eventos, mando), OpenGL sobre vitaGL,
 * FMOD mudo y steam_api sin Steam. Se buscan por nombre; lo que falta aqui se anota en el registro ([falta]). */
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
N(s_evento) {
    uint32_t t = 0, q = 0; sceCtrlPeekBufferPositive(0, &g_pad, 1);
    if (!g_mando_avisado) { g_mando_avisado = 1; t = 0x605; }                /* JOYDEVICEADDED, indice 0 */
    if (!t) return 0;
    if (rcx) { memset(P(rcx), 0, 56); M32(rcx) = t; M32(rcx + 4) = (uint32_t)(ahora() / 1000); M32(rcx + 8) = q; }
    return 1;
}
/* SDL: A B X Y BACK GUIDE START LS RS LB RB arriba abajo izquierda derecha */
static const uint32_t BOT[15] = {SCE_CTRL_CROSS, SCE_CTRL_CIRCLE, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE, SCE_CTRL_SELECT, 0, SCE_CTRL_START, 0, 0, 0, 0, SCE_CTRL_UP, SCE_CTRL_DOWN, SCE_CTRL_LEFT, SCE_CTRL_RIGHT};
N(s_boton) { return (uint32_t)rdx < 15 && (g_pad.buttons & BOT[(uint32_t)rdx]) != 0; }
static int eje(uint8_t v) { int x = (v - 128) * 258; return x < -32768 ? -32768 : x > 32767 ? 32767 : x; }
N(s_eje) {
    int v = 0; switch ((uint32_t)rdx) { case 0: v = eje(g_pad.lx); break; case 1: v = eje(g_pad.ly); break; case 2: v = eje(g_pad.rx); break; case 3: v = eje(g_pad.ry); break;
        case 4: v = g_pad.buttons & SCE_CTRL_LTRIGGER ? 32767 : 0; break; case 5: v = g_pad.buttons & SCE_CTRL_RTRIGGER ? 32767 : 0; break; }
    return (uint64_t)(int64_t)v;
}

/* ======================= OpenGL ======================= */
static int g_gl; static uint32_t g_tipo[512]; static char g_ok[512]; static int g_tex, g_avisos;
static void fallo_gl(const char *donde) { GLenum e = glGetError(); if (e && g_avisos < 60) { g_avisos++; bench_log("[gl] error 0x%X en %s\n", e, donde); } }
static void gl_arranca(void) {
    if (g_gl) return;
    g_gl = 1; uint64_t t = ahora(); char b[16]; int ram = os_entorno("CARRION_GLRAM", b, sizeof b) > 0 ? atoi(b) : 12, vram = os_entorno("CARRION_GLVRAM", b, sizeof b) > 0 ? atoi(b) : 96;
    bench_log("[memoria] antes de vitaGL: %u MiB libres\n", (unsigned)(os_vita_libre() >> 20));
    vglSetupRenderTargetScenesNum(2, 4); vglSetCircularPoolSize(8u << 20); vglSetParamBufferSize(6u << 20); vglUseTripleBuffering(GL_FALSE);
    vglInitWithCustomSizes(0, ANCHO, ALTO, ram << 20, vram << 20, 0, 0, SCE_GXM_MULTISAMPLE_NONE); vglWaitVblankStart(GL_FALSE);
    bench_log("[gl] vitaGL en marcha en %u ms; VRAM libre %u KiB, RAM propia libre %u KiB; sistema %u MiB\n", (unsigned)((ahora() - t) / 1000), (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10), (unsigned)(os_vita_libre() >> 20));
    fallo_gl("arranque");
}
/* --- shaders: Cg compilado en la consola y guardado en ux0:data/carrion/shaders --- */
static int g_shark; static char g_shlog[512];
static void shark_dice(const char *m, shark_log_level n, int l) { if (n >= SHARK_LOG_ERROR) bench_log("[shader] linea %d: %s\n", l, m); }
static uint32_t huella(const char *s) { uint32_t h = 2166136261u; for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u; return h; }
static void shader_compila(GLuint h, const char *glsl) {
    int vert = g_tipo[h & 511] == GL_VERTEX_SHADER; char *cg = getenv("CARRION_SHADER_CG") ? shader_a_cg(glsl, vert) : strdup(glsl), ruta[96];   /* vitaGL traduce el GLSL; nuestro Cg compila pero rompe glLinkProgram (15-12) */ if (!cg) return;
    uint32_t k = huella(cg), n = 0; void *bin = NULL; snprintf(ruta, sizeof ruta, RAIZ "/shaders/%08X.gxp", (unsigned)k);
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
        if (getenv("CARRION_GUARDA_GXP") && n && (bin = malloc(n))) {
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
N(g_CompileShader) { uint32_t i = rcx & 511; if (g_fuente[i]) { shader_compila((GLuint)rcx, g_fuente[i]); free(g_fuente[i]); g_fuente[i] = NULL; } return 0; }
N(g_GetShaderiv) { if ((uint32_t)rdx == GL_COMPILE_STATUS) M32(r8) = g_ok[rcx & 511]; else M32(r8) = 0; return 0; }
N(g_GetShaderInfoLog) { strcpy(g_shlog, "ver registro.txt"); if (r8) M32(r8) = 16; if (r9 && (int)rdx > 17) strcpy(P(r9), g_shlog); return 0; }
N(g_LinkProgram) { glLinkProgram((GLuint)rcx); fallo_gl("glLinkProgram"); return 0; }
N(g_GetAttribLocation) { int r = glGetAttribLocation((GLuint)rcx, P(rdx)); static int n; if (n++ < 12) bench_log("[gl] atributo %s: %d\n", (char *)P(rdx), r); return (uint32_t)r; }
N(g_GetUniformLocation) { int r = glGetUniformLocation((GLuint)rcx, P(rdx)); static int n; if (n++ < 12) bench_log("[gl] uniforme %s: %d\n", (char *)P(rdx), r); return (uint32_t)r; }
N(g_GetString) {
    switch ((uint32_t)rcx) { case GL_VENDOR: return (uintptr_t)"PS Vita"; case GL_RENDERER: return (uintptr_t)"SGX543MP4+ (vitaGL)"; case GL_VERSION: return (uintptr_t)"3.0.0 vitaGL";
        case GL_SHADING_LANGUAGE_VERSION: return (uintptr_t)"1.20"; default: return (uintptr_t)"GL_ARB_framebuffer_object GL_EXT_framebuffer_object GL_ARB_texture_non_power_of_two GL_EXT_blend_func_separate GL_ARB_half_float_pixel"; }
}
N(g_GetIntegerv) {
    uint32_t v; switch ((uint32_t)rcx) { case 0x8872: v = 16; break; case 0x0D33: v = 4096; break; case 0x8869: v = 16; break; case 0x8824: v = 1; break; case 0x84FF: v = 1; break; case 0x8D57: v = 0; break; case 0x8069: v = (uint32_t)g_tex; break;
        default: { GLint x = 0; glGetIntegerv((GLenum)rcx, &x); v = (uint32_t)x; static int n; if (n++ < 20) bench_log("[gl] glGetIntegerv 0x%X = %d\n", (unsigned)rcx, x); } }
    M32(rdx) = v; return 0;
}
N(g_TexImage2D) {
    uint32_t w = (uint32_t)r9, h = (uint32_t)PILA(4), fmt = (uint32_t)PILA(6), tipo = (uint32_t)PILA(7); void *d = P(PILA(8)); GLint f = (GLint)r8;
    glTexImage2D((GLenum)rcx, (GLint)rdx, f, w, h, 0, fmt, tipo, d); GLenum e = glGetError(); static int n;
    if (e || n++ < 8 || w * h > 1024 * 1024) bench_log("[gl] textura %d: %ux%u interno 0x%X formato 0x%X tipo 0x%X%s -> 0x%X; VRAM libre %u KiB\n", g_tex, (unsigned)w, (unsigned)h, (unsigned)f, (unsigned)fmt, (unsigned)tipo, d ? "" : " vacia", e, (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10));
    if (e && !d) { glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); bench_log("[gl]   sustituida por RGBA8 (menos precision): 0x%X\n", glGetError()); }
    return 0;
}
N(g_TexSubImage2D) { glTexSubImage2D((GLenum)rcx, (GLint)rdx, (GLint)r8, (GLint)r9, (GLsizei)PILA(4), (GLsizei)PILA(5), (GLenum)PILA(6), (GLenum)PILA(7), P(PILA(8))); fallo_gl("glTexSubImage2D"); return 0; }
N(g_BindTexture) { g_tex = (int)rdx; glBindTexture((GLenum)rcx, (GLuint)rdx); return 0; }
N(g_TexParameteri) {
    uint32_t p = (uint32_t)rdx, v = (uint32_t)r8; if (p != GL_TEXTURE_MIN_FILTER && p != GL_TEXTURE_MAG_FILTER && p != GL_TEXTURE_WRAP_S && p != GL_TEXTURE_WRAP_T) return 0;
    glTexParameteri((GLenum)rcx, p, v); return 0;
}
N(g_GenTextures) { glGenTextures((GLsizei)rcx, P(rdx)); return 0; }
N(g_DeleteTextures) { glDeleteTextures((GLsizei)rcx, P(rdx)); return 0; }
N(g_GenFramebuffers) { static int n; glGenFramebuffers((GLsizei)rcx, P(rdx)); n += (int)rcx; bench_log("[gl] framebuffers creados: %d\n", n); return 0; }
N(g_DeleteFramebuffers) { bench_log("[gl] borra %d framebuffers\n", (int)rcx); glDeleteFramebuffers((GLsizei)rcx, P(rdx)); return 0; }
N(g_GenRenderbuffers) { glGenRenderbuffers((GLsizei)rcx, P(rdx)); return 0; }
N(g_DeleteRenderbuffers) { glDeleteRenderbuffers((GLsizei)rcx, P(rdx)); return 0; }
N(g_GenBuffers) { glGenBuffers((GLsizei)rcx, P(rdx)); return 0; }
N(g_DeleteBuffers) { glDeleteBuffers((GLsizei)rcx, P(rdx)); return 0; }
N(g_BindFramebuffer) { glBindFramebuffer((GLenum)rcx, (GLuint)rdx); return 0; }
N(g_BindRenderbuffer) { glBindRenderbuffer((GLenum)rcx, (GLuint)rdx); return 0; }
N(g_BindBuffer) { glBindBuffer((GLenum)rcx, (GLuint)rdx); return 0; }
N(g_BufferData) { glBufferData((GLenum)rcx, (GLsizei)rdx, P(r8), (GLenum)r9); fallo_gl("glBufferData"); return 0; }
N(g_BufferSubData) { glBufferSubData((GLenum)rcx, (GLintptr)rdx, (GLsizeiptr)r8, P(r9)); fallo_gl("glBufferSubData"); return 0; }
N(g_RenderbufferStorage) { glRenderbufferStorage((GLenum)rcx, GL_DEPTH24_STENCIL8, (GLsizei)r8, (GLsizei)r9); fallo_gl("glRenderbufferStorage"); return 0; }
N(g_FramebufferRenderbuffer) { if ((uint32_t)rdx == GL_STENCIL_ATTACHMENT && !r9) return 0; glFramebufferRenderbuffer((GLenum)rcx, (GLenum)rdx, (GLenum)r8, (GLuint)r9); fallo_gl("glFramebufferRenderbuffer"); return 0; }
N(g_FramebufferTexture2D) { glFramebufferTexture2D((GLenum)rcx, (GLenum)rdx, (GLenum)r8, (GLuint)r9, 0); fallo_gl("glFramebufferTexture2D"); return 0; }
N(g_CheckFramebufferStatus) { uint32_t e = glCheckFramebufferStatus((GLenum)rcx); if (e != GL_FRAMEBUFFER_COMPLETE) bench_log("[gl] framebuffer incompleto: 0x%X\n", (unsigned)e); return e; }
N(g_ActiveTexture) { glActiveTexture((GLenum)rcx); return 0; }
N(g_Enable) { uint32_t c = (uint32_t)rcx; if (c == GL_BLEND || c == GL_DEPTH_TEST || c == GL_STENCIL_TEST || c == GL_SCISSOR_TEST || c == GL_CULL_FACE || c == GL_POLYGON_OFFSET_FILL) glEnable(c); return 0; }
N(g_Disable) { uint32_t c = (uint32_t)rcx; if (c == GL_BLEND || c == GL_DEPTH_TEST || c == GL_STENCIL_TEST || c == GL_SCISSOR_TEST || c == GL_CULL_FACE || c == GL_POLYGON_OFFSET_FILL) glDisable(c); return 0; }
N(g_BlendFuncSeparate) { glBlendFuncSeparate((GLenum)rcx, (GLenum)rdx, (GLenum)r8, (GLenum)r9); return 0; }
N(g_BlendEquationSeparate) { glBlendEquationSeparate((GLenum)rcx, (GLenum)rdx); return 0; }
N(g_BlendColor) { return 0; }
N(g_ColorMask) { glColorMask(rcx & 1, rdx & 1, r8 & 1, r9 & 1); return 0; }
N(g_DepthFunc) { glDepthFunc((GLenum)rcx); return 0; }
N(g_DepthMask) { glDepthMask(rcx & 1); return 0; }
N(g_DepthRange) { glDepthRangef((float)xa0, (float)xa1); return 0; }
N(g_DepthRangef) { glDepthRangef(fl(xa0), fl(xa1)); return 0; }
N(g_CullFace) { glCullFace((GLenum)rcx); return 0; }
N(g_FrontFace) { glFrontFace((GLenum)rcx); return 0; }
N(g_PolygonOffset) { glPolygonOffset(fl(xa0), fl(xa1)); return 0; }
N(g_StencilFunc) { glStencilFunc((GLenum)rcx, (GLint)rdx, (GLuint)r8); return 0; }
N(g_StencilFuncSeparate) { glStencilFuncSeparate((GLenum)rcx, (GLenum)rdx, (GLint)r8, (GLuint)r9); return 0; }
N(g_StencilOp) { glStencilOp((GLenum)rcx, (GLenum)rdx, (GLenum)r8); return 0; }
N(g_StencilOpSeparate) { glStencilOpSeparate((GLenum)rcx, (GLenum)rdx, (GLenum)r8, (GLenum)r9); return 0; }
N(g_StencilMask) { glStencilMask((GLuint)rcx); return 0; }
N(g_Viewport) { glViewport((GLint)rcx, (GLint)rdx, (GLsizei)r8, (GLsizei)r9); return 0; }
N(g_Scissor) { glScissor((GLint)rcx, (GLint)rdx, (GLsizei)r8, (GLsizei)r9); return 0; }
N(g_ClearColor) { glClearColor(fl(xa0), fl(xa1), fl(xa2), fl(xa3)); return 0; }
N(g_ClearDepth) { glClearDepth(xa0); return 0; }
N(g_ClearStencil) { glClearStencil((GLint)rcx); return 0; }
N(g_Clear) { glClear((GLbitfield)rcx); return 0; }
N(g_Finish) { glFinish(); return 0; }
N(g_Flush) { glFlush(); return 0; }
N(g_GetError) { return glGetError(); }
N(g_PixelStorei) { glPixelStorei((GLenum)rcx, (GLint)rdx); return 0; }
N(g_CreateProgram) { return glCreateProgram(); }
N(g_AttachShader) { glAttachShader((GLuint)rcx, (GLuint)rdx); return 0; }
N(g_DeleteShader) { glDeleteShader((GLuint)rcx); return 0; }
N(g_DeleteProgram) { glDeleteProgram((GLuint)rcx); return 0; }
N(g_GetProgramiv) { GLint v = 0; glGetProgramiv((GLuint)rcx, (GLenum)rdx, &v); M32(r8) = (uint32_t)v; return 0; }
N(g_UseProgram) { glUseProgram((GLuint)rcx); return 0; }
N(g_Uniform1i) { glUniform1i((GLint)rcx, (GLint)rdx); return 0; }
N(g_Uniform4fv) { glUniform4fv((GLint)rcx, (GLsizei)rdx, P(r8)); return 0; }
N(g_EnableVertexAttribArray) { glEnableVertexAttribArray((GLuint)rcx); return 0; }
N(g_DisableVertexAttribArray) { glDisableVertexAttribArray((GLuint)rcx); return 0; }
N(g_VertexAttribPointer) { glVertexAttribPointer((GLuint)rcx, (GLint)rdx, (GLenum)r8, r9 & 1, (GLsizei)PILA(4), P(PILA(5))); return 0; }
N(g_VertexAttribDivisor) { if (rdx) glVertexAttribDivisor((GLuint)rcx, (GLuint)rdx); return 0; }
static unsigned g_dibujos, g_vertices;
N(g_DrawArrays) { g_dibujos++; g_vertices += (unsigned)r8; glDrawArrays((GLenum)rcx, (GLint)rdx, (GLsizei)r8); fallo_gl("glDrawArrays"); return 0; }
N(g_DrawElements) { g_dibujos++; g_vertices += (unsigned)rdx; glDrawElements((GLenum)rcx, (GLsizei)rdx, (GLenum)r8, P(r9)); fallo_gl("glDrawElements"); return 0; }
N(g_DrawBuffers) { if ((uint32_t)rcx > 1) { static int n; if (!n++) bench_log("[gl] pide %d destinos a la vez: solo se dibuja en el primero\n", (int)rcx); } return 0; }
N(g_ReadPixels) { glReadPixels((GLint)rcx, (GLint)rdx, (GLsizei)r8, (GLsizei)r9, (GLenum)PILA(4), (GLenum)PILA(5), P(PILA(6))); return 0; }
N(g_BlitFramebuffer) { glBlitFramebuffer((GLint)rcx, (GLint)rdx, (GLint)r8, (GLint)r9, (GLint)PILA(4), (GLint)PILA(5), (GLint)PILA(6), (GLint)PILA(7), (GLbitfield)PILA(8), (GLenum)PILA(9)); return 0; }
N(g_GenerateMipmap) { glGenerateMipmap((GLenum)rcx); return 0; }
/* --- fin de fotograma y medidas --- */
N(s_presenta) {
    static uint64_t t0, peor, ult, enswap; static unsigned n, tot; static int avisado; uint64_t t = ahora();
    if (!avisado) { avisado = 1; bench_log("[hito] primer fotograma a los %u ms\n", (unsigned)(t / 1000)); }
    vglSwapBuffers(GL_FALSE); uint64_t f = ahora(); enswap += f - t; if (ult && f - ult > peor) peor = f - ult;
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
xfn nativa(const char *nombre) { for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (!strcmp(T[i].n, nombre)) return T[i].f; return 0; }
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
