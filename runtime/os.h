/* Interfaz minima con el sistema (fase 4b). win32mini.c solo usa esto: portar a la Vita es escribir os_vita.c.
 * Rutas: las del juego (C:\...), en UTF-8; cada version las traduce. */
#ifndef CARRION_OS_H
#define CARRION_OS_H
#include <stdint.h>
#include <stddef.h>

/* memoria: un unico bloque a cero, alineado a 64 KiB, del que win32mini reparte (VirtualAlloc) */
void *os_bloque(size_t n);
void *os_zona_muerta(size_t n);      /* direcciones unicas a las que nadie accede (punteros de funcion de la capa) */
size_t os_bloque_tam(void);          /* cuanto pedir con os_bloque */
void os_ejecutable(void *p, size_t n); /* thunks x64 que genera el runtime: solo tiene sentido en el PC */
uint64_t os_ram_total(void);         /* lo que se le dice al GC */
int os_nucleos(void);

/* hilos y sincronizacion */
typedef struct os_cerrojo { uint64_t p[4]; } os_cerrojo;
void os_cerrojo_ini(os_cerrojo *c);
void os_cerrar(os_cerrojo *c);
void os_abrir(os_cerrojo *c);
typedef struct os_sem os_sem;
os_sem *os_sem_crea(void);
void os_sem_borra(os_sem *s);
void os_sem_sube(os_sem *s);
int os_sem_baja(os_sem *s, uint32_t ms);             /* 0xFFFFFFFF: sin limite. 1: conseguido, 0: tiempo agotado */
void *os_hilo_crea(void (*fn)(void *), void *arg);   /* pila C de sobra para el codigo traducido */
void os_hilo_prioridad(void *h, int p);              /* escala de Windows: -15..15; h NULL: el actual */
uint32_t os_hilo_id(void);
void os_cede(void);
void os_duerme(uint32_t ms);
void os_barrera_global(void);                         /* FlushProcessWriteBuffers */

/* tiempo */
uint64_t os_reloj(void);                              /* monotono, unidades de 100 ns */
uint64_t os_fecha(void);                              /* UTC, 100 ns desde 1601 (FILETIME) */
int os_desfase_min(void);                             /* UTC = local + esto (Bias de Windows) */

/* archivos */
struct os_info { uint64_t tam, creado, usado, escrito; int carpeta; };
enum { OS_LEER = 1, OS_ESCRIBIR = 2, OS_CREAR = 4, OS_EXCLUSIVO = 8, OS_VACIAR = 16, OS_ANADIR = 32 };
void *os_abre(const char *ruta, int modo, int *err);  /* err: codigo de error de Windows */
int64_t os_lee(void *f, void *b, uint32_t n);         /* -1: error */
int64_t os_escribe(void *f, const void *b, uint32_t n);
int64_t os_mueve(void *f, int64_t d, int desde);
void os_vuelca(void *f);
void os_cierra(void *f);
int os_info_ruta(const char *ruta, struct os_info *i); /* 0: bien; si no, error de Windows */
int os_info_abierto(void *f, struct os_info *i);
int os_borra(const char *ruta, int carpeta);
int os_crea_carpeta(const char *ruta);
int os_renombra(const char *de, const char *a, int reemplaza);
int os_recorta(void *f);                               /* fin de archivo en la posicion actual */
int os_cambia_dir(const char *ruta);
void os_dir_actual(char *b, size_t n);
int os_carpeta(const uint8_t guid[16], char *b, size_t n);

/* varios */
void os_consola(const void *b, uint32_t n);
int os_entorno(const char *nombre, char *b, size_t n); /* longitud, o -1 si no existe */
void os_azar(void *b, uint32_t n);
void os_relanza(void);   /* el juego ha pedido reiniciarse */
void os_fin(int codigo) __attribute__((noreturn));
void *os_dl_abre(const char *nombre);                  /* bibliotecas que no son de Windows: SDL2, FMOD, steam_api... */
void *os_dl_busca(void *m, const char *nombre);
#endif
