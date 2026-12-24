/* os.h sobre Windows: solo para probar win32mini.c en el arnes de PC. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "os.h"

static int env_num(const char *n, int d) { char b[32]; return GetEnvironmentVariableA(n, b, sizeof b) ? atoi(b) : d; }
static WCHAR *ancho(const char *s, WCHAR *b) { if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, b, 1024)) b[0] = 0; return b; }

void *os_bloque(size_t n) { return VirtualAlloc(NULL, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); }
void *os_zona_muerta(size_t n) { return VirtualAlloc(NULL, n, MEM_RESERVE, PAGE_NOACCESS); }
size_t os_bloque_tam(void) { return (size_t)env_num("CARRION_BLOQUE", 1024) << 20; }
void os_ejecutable(void *p, size_t n) { DWORD v; VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &v); }
uint64_t os_ram_total(void) { return (uint64_t)env_num("CARRION_RAM", 256) << 20; }
int os_nucleos(void) { return env_num("CARRION_NUCLEOS", 4); }

void os_cerrojo_ini(os_cerrojo *c) { InitializeSRWLock((SRWLOCK *)c); }
void os_cerrar(os_cerrojo *c) { AcquireSRWLockExclusive((SRWLOCK *)c); }
void os_abrir(os_cerrojo *c) { ReleaseSRWLockExclusive((SRWLOCK *)c); }
os_sem *os_sem_crea(void) { return (os_sem *)CreateSemaphoreW(NULL, 0, 0x7FFFFFFF, NULL); }
void os_sem_borra(os_sem *s) { CloseHandle((HANDLE)s); }
void os_sem_sube(os_sem *s) { ReleaseSemaphore((HANDLE)s, 1, NULL); }
int os_sem_baja(os_sem *s, uint32_t ms) { return WaitForSingleObject((HANDLE)s, ms) == WAIT_OBJECT_0; }
struct arr { void (*fn)(void *); void *arg; };
static DWORD WINAPI arranca(void *p) { struct arr a = *(struct arr *)p; free(p); a.fn(a.arg); return 0; }
void *os_hilo_crea(void (*fn)(void *), void *arg) {
    struct arr *a = malloc(sizeof *a); a->fn = fn; a->arg = arg;
    HANDLE h = CreateThread(NULL, 64u << 20, arranca, a, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (!h) free(a);
    return h;
}
void os_hilo_prioridad(void *h, int p) { SetThreadPriority(h ? (HANDLE)h : GetCurrentThread(), p); }
uint32_t os_hilo_id(void) { return GetCurrentThreadId(); }
void os_cede(void) { SwitchToThread(); }
void os_duerme(uint32_t ms) { Sleep(ms); }
void os_barrera_global(void) { FlushProcessWriteBuffers(); }

uint64_t os_reloj(void) {
    static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (uint64_t)(t.QuadPart / f.QuadPart) * 10000000ull + (uint64_t)(t.QuadPart % f.QuadPart) * 10000000ull / f.QuadPart;
}
uint64_t os_fecha(void) { FILETIME t; GetSystemTimePreciseAsFileTime(&t); return (uint64_t)t.dwHighDateTime << 32 | t.dwLowDateTime; }
int os_desfase_min(void) {
    TIME_ZONE_INFORMATION z; DWORD r = GetTimeZoneInformation(&z);
    return z.Bias + (r == TIME_ZONE_ID_DAYLIGHT ? z.DaylightBias : z.StandardBias);
}

static uint64_t ft(FILETIME t) { return (uint64_t)t.dwHighDateTime << 32 | t.dwLowDateTime; }
void *os_abre(const char *ruta, int m, int *err) {
    WCHAR w[1024];
    DWORD acc = (m & OS_LEER ? GENERIC_READ : 0) | (m & OS_ESCRIBIR ? GENERIC_WRITE : 0);
    DWORD disp = m & OS_EXCLUSIVO ? CREATE_NEW : m & OS_VACIAR ? (m & OS_CREAR ? CREATE_ALWAYS : TRUNCATE_EXISTING) : m & OS_CREAR ? OPEN_ALWAYS : OPEN_EXISTING;
    HANDLE h = CreateFileW(ancho(ruta, w), acc, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, disp, 0, NULL);
    *err = (int)GetLastError();
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (m & OS_ANADIR) SetFilePointer(h, 0, NULL, FILE_END);
    *err = 0; return h;
}
int64_t os_lee(void *f, void *b, uint32_t n) { DWORD r; return ReadFile(f, b, n, &r, NULL) ? (int64_t)r : -1; }
int64_t os_escribe(void *f, const void *b, uint32_t n) { DWORD r; return WriteFile(f, b, n, &r, NULL) ? (int64_t)r : -1; }
int64_t os_mueve(void *f, int64_t d, int desde) { LARGE_INTEGER a, r; a.QuadPart = d; return SetFilePointerEx(f, a, &r, desde) ? r.QuadPart : -1; }
void os_vuelca(void *f) { FlushFileBuffers(f); }
void os_cierra(void *f) { CloseHandle(f); }
int os_info_ruta(const char *ruta, struct os_info *i) {
    WCHAR w[1024]; WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(ancho(ruta, w), GetFileExInfoStandard, &d)) return (int)GetLastError();
    i->tam = (uint64_t)d.nFileSizeHigh << 32 | d.nFileSizeLow; i->creado = ft(d.ftCreationTime); i->usado = ft(d.ftLastAccessTime);
    i->escrito = ft(d.ftLastWriteTime); i->carpeta = !!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY); return 0;
}
int os_info_abierto(void *f, struct os_info *i) {
    BY_HANDLE_FILE_INFORMATION d; if (!GetFileInformationByHandle(f, &d)) return (int)GetLastError();
    i->tam = (uint64_t)d.nFileSizeHigh << 32 | d.nFileSizeLow; i->creado = ft(d.ftCreationTime); i->usado = ft(d.ftLastAccessTime);
    i->escrito = ft(d.ftLastWriteTime); i->carpeta = !!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY); return 0;
}
int os_borra(const char *ruta, int c) { WCHAR w[1024]; ancho(ruta, w); return (c ? RemoveDirectoryW(w) : DeleteFileW(w)) ? 0 : (int)GetLastError(); }
int os_crea_carpeta(const char *ruta) { WCHAR w[1024]; return CreateDirectoryW(ancho(ruta, w), NULL) ? 0 : (int)GetLastError(); }
int os_renombra(const char *de, const char *a, int r) {
    WCHAR w[1024], v[1024];
    return MoveFileExW(ancho(de, w), ancho(a, v), MOVEFILE_COPY_ALLOWED | (r ? MOVEFILE_REPLACE_EXISTING : 0)) ? 0 : (int)GetLastError();
}
int os_recorta(void *f) { return SetEndOfFile(f) ? 0 : (int)GetLastError(); }
int os_cambia_dir(const char *ruta) { WCHAR w[1024]; return SetCurrentDirectoryW(ancho(ruta, w)) ? 0 : (int)GetLastError(); }
void os_dir_actual(char *b, size_t n) { WCHAR w[1024]; GetCurrentDirectoryW(1024, w); WideCharToMultiByte(CP_UTF8, 0, w, -1, b, (int)n, NULL, NULL); }
int os_carpeta(const uint8_t guid[16], char *b, size_t n) {
    if (os_entorno("CARRION_USUARIO", b, n) > 0) return 0;   /* pruebas de guardado: no tocar las partidas reales del usuario */
    PWSTR p = NULL; GUID g; memcpy(&g, guid, 16);
    HRESULT r = SHGetKnownFolderPath(&g, 0, NULL, &p);
    if (r == S_OK) WideCharToMultiByte(CP_UTF8, 0, p, -1, b, (int)n, NULL, NULL);
    CoTaskMemFree(p); return (int)r;
}

void os_consola(const void *b, uint32_t n) { DWORD w; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), b, n, &w, NULL); }
int os_entorno(const char *nombre, char *b, size_t n) {
    WCHAR w[256], v[4096]; MultiByteToWideChar(CP_UTF8, 0, nombre, -1, w, 256); SetLastError(0);
    DWORD r = GetEnvironmentVariableW(w, v, 4096); if ((!r && GetLastError()) || r >= 4096) return -1;
    int k = WideCharToMultiByte(CP_UTF8, 0, v, -1, b, (int)n, NULL, NULL); return k ? k - 1 : -1;
}
void os_azar(void *b, uint32_t n) {
    static BOOLEAN (WINAPI *f)(void *, ULONG); if (!f) f = (void *)GetProcAddress(LoadLibraryA("advapi32.dll"), "SystemFunction036");
    f(b, n);
}
void os_relanza(void) { }
void os_fin(int codigo) { fflush(NULL); ExitProcess((UINT)codigo); }
void *os_dl_abre(const char *nombre) { WCHAR w[1024]; return LoadLibraryW(ancho(nombre, w)); }
/* CARRION_SINSONIDO en el PC: el mismo FMOD mudo que vita/nativas.c (lo que no esta en la lista devuelve 0, como alli) */
static uint64_t m_falso(void) { static volatile LONG n; return 0x5D800000u + 16 * (InterlockedIncrement(&n) & 0xFFFF); }
static uint64_t m_cero(void) { return 0; }
static uint64_t m_s0(uint64_t *a) { if (a) *a = m_falso(); return 0; }
static uint64_t m_s1(void *a, uint64_t *b) { (void)a; if (b) *b = m_falso(); return 0; }
static uint64_t m_s2(void *a, void *b, uint64_t *c) { (void)a; (void)b; if (c) *c = m_falso(); return 0; }
static uint64_t m_parado(void *a, uint32_t *b) { (void)a; if (b) *b = 2; return 0; }
static uint64_t m_int0(void *a, uint32_t *b) { (void)a; if (b) *b = 0; return 0; }
static void *mudo(const char *n) {
    static const struct { const char *n; void *f; } T[] = { {"System_Create", m_s0}, {"System_GetLowLevelSystem", m_s1}, {"System_GetBank", m_s2}, {"System_GetEvent", m_s2}, {"System_GetBus", m_s2}, {"System_GetVCA", m_s2},
        {"EventDescription_CreateInstance", m_s1}, {"EventInstance_GetParameter", m_s2}, {"EventInstance_GetParameterByIndex", m_s2}, {"EventInstance_GetPlaybackState", m_parado}, {"EventInstance_GetDescription", m_s1},
        {"EventDescription_GetParameterCount", m_int0}, {"EventDescription_GetLength", m_int0} };
    if (!strncmp(n, "FMOD_Studio_", 12)) for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (!strcmp(n + 12, T[i].n)) return T[i].f;
    return (void *)m_cero;
}
void *os_dl_busca(void *m, const char *nombre) {
    static int s = -1; if (s < 0) s = GetEnvironmentVariableA("CARRION_SINSONIDO", NULL, 0) > 0;
    void *p = (void *)GetProcAddress((HMODULE)m, nombre);
    return s && p && !strncmp(nombre, "FMOD_", 5) ? mudo(nombre) : p;
}

#if defined(X64_PTR64) && defined(X64_COMPRUEBA_PUNTEROS)
#include <stdint.h>
void bench_log(const char *fmt, ...);
__attribute__((noinline)) uint64_t x64_mp_pc(uint64_t a) {   /* carga que x64c.py estrecha en la Vita: debe ser 0 o un puntero */
    static volatile uint64_t vistos[512]; static volatile LONG n;
    uint64_t v = *(uint64_t *)(uintptr_t)a;
    if (v == 0) return v;
    uint64_t z = v >> 20; volatile uint64_t *c = &vistos[(z ^ (z >> 9)) & 511];
    if (*c == z) return v;
    MEMORY_BASIC_INFORMATION mi;
    if (VirtualQuery((void *)(uintptr_t)v, &mi, sizeof mi) && mi.State == MEM_COMMIT) { *c = z; return v; }
    if (InterlockedIncrement(&n) <= 60) bench_log("[punteros] carga de 0x%llX en %p no es puntero (dir 0x%llX)\n", (unsigned long long)v, __builtin_return_address(0), (unsigned long long)a);
    return v;
}
#endif
