/* GLSL de MojoShader (el que genera MonoGame en el PC) -> Cg de la Vita. Solo el subconjunto que emite MojoShader: una funcion main,
 * vec4 sueltos, texture2D, discard. No es un traductor general. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char *pon(char *o, const char *s) { size_t n = strlen(s); memcpy(o, s, n); return o + n; }
/* copia una linea; vecN(numero) necesita un valor por componente en Cg */
static char *linea(char *o, const char *s, const char *fin) {
    while (s < fin) {
        if (!strncmp(s, "vec", 3) && s[3] >= '2' && s[3] <= '4' && s[4] == '(') {
            const char *a = s + 5, *b = a; while (b < fin && (isdigit((unsigned char)*b) || *b == '.' || *b == '-')) b++;
            if (b > a && *b == ')') { int n = s[3] - '0'; o += sprintf(o, "float%d(", n); for (int i = 0; i < n; i++) o += sprintf(o, "%s%.*s", i ? "," : "", (int)(b - a), a); *o++ = ')'; s = b + 1; continue; }
        }
        *o++ = *s++;
    }
    *o++ = '\n'; return o;
}
/* devuelve el Cg (malloc) */
char *shader_a_cg(const char *g, int vertice) {
    char *r = malloc(strlen(g) * 2 + 4096), *o = r; char at[16][24], va[16][24]; int nat = 0, nva = 0, saltar = 0; if (!r) return NULL;
    o = pon(o, "#define vec2 float2\n#define vec3 float3\n#define vec4 float4\n#define fract frac\n#define mix lerp\n#define inversesqrt rsqrt\n#define texture2D tex2D\n#define lessThan(a,b) ((a)<(b))\n");
    for (const char *s = g; *s;) {
        const char *f = strchr(s, '\n'); if (!f) f = s + strlen(s);
        const char *z = f; if (z > s && z[-1] == '\r') z--;
        if (!strncmp(s, "#ifdef GL_ES", 12)) saltar = 1;
        else if (saltar) { if (!strncmp(s, "#endif", 6)) saltar = 0; }
        else if (!strncmp(s, "#version", 8) || !strncmp(s, "precision", 9)) {}
        else if (!strncmp(s, "attribute vec4 ", 15) && nat < 16) sscanf(s + 15, "%23[A-Za-z0-9_]", at[nat++]);
        else if (!strncmp(s, "varying vec4 ", 13) && nva < 16) sscanf(s + 13, "%23[A-Za-z0-9_]", va[nva++]);
        else if (!strncmp(s, "const ", 6) || !strncmp(s, "vec", 3)) { o = pon(o, "static "); o = linea(o, s, z); }
        else if (!strncmp(s, "void main()", 11)) {
            o = pon(o, "void main("); int n = 0;
            for (int i = 0; i < nat; i++) o += sprintf(o, "%sfloat4 %s", n++ ? ", " : "", at[i]);
            for (int i = 0; i < nva; i++) { o += sprintf(o, "%s%sfloat4 %s : ", n++ ? ", " : "", vertice ? "out " : "", va[i]); if (!strncmp(va[i], "vTexCoord", 9)) o += sprintf(o, "TEXCOORD%s", va[i] + 9); else o = pon(o, strstr(va[i], "Secondary") ? "COLOR1" : "COLOR0"); }
            o += sprintf(o, "%s%s)\n{\n", n ? ", " : "", vertice ? "out float4 gl_Position : POSITION" : "out float4 gl_FragColor : COLOR");
            if (vertice) for (int i = 0; i < nva; i++) o += sprintf(o, "\t%s = float4(0.0,0.0,0.0,0.0);\n", va[i]);
            s = strchr(f, '{'); if (!s) break; s++; continue;
        }
        else o = linea(o, s, z);
        s = *f ? f + 1 : f;
    }
    *o = 0; return r;
}
#ifdef PRUEBA
int main(int c, char **v) { for (int i = 1; i < c; i++) { static char b[65536]; FILE *f = fopen(v[i], "rb"); b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); printf("//// %s\n%s\n", v[i], shader_a_cg(b, !!strstr(b, "attribute "))); } return 0; }
#endif
