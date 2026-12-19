/* Capa Win32 minima (fase 4b): lo que el runtime de .NET y el juego piden a Windows, sobre os.h. */
#ifndef WIN32MINI_H
#define WIN32MINI_H
#include "x64rt.h"

void w32_bloque_previo(void *p, size_t n, size_t fijo_o, size_t fijo_n);   /* antes de w32_inicia: bloque del GC con la imagen dentro */
void w32_inicia(const char *exe_utf8, const uint16_t *cmdw);   /* antes de rellenar las importaciones */
uint64_t w32_direccion(const char *nombre);       /* direccion (ficticia) de una funcion de la capa; 0 si no la tiene */
uint64_t w32_direccion_falta(const char *nombre); /* para importaciones sin version propia: al llamarla se anota y devuelve 0 */
xfn w32_resuelve(uint64_t a);                     /* direccion ficticia -> funcion; NULL si no es de la capa */
const char *w32_nombre(uint64_t a);
void w32_informe(void);
uint64_t w32_peb(void);
uint64_t w32_reserva(int *i, uint64_t *n);                           /* memoria y objetos, al registro */

/* lo pone el anfitrion (arnes o Vita) */
uint64_t anfitrion_ejecuta(uint64_t fn, uint64_t arg);   /* llama a una funcion del juego en este hilo, creando su estado si falta */
struct x64_hilo *anfitrion_hilo(void);
void bench_log(const char *fmt, ...);
void bench_fatal(void);
#endif
