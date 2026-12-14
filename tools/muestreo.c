/* Muestreador de CPU para Carrion en PC (fase 0). Mira ~1000 veces/s en que codigo esta cada hilo
   del proceso y cuenta por hilo y por modulo. Una muestra en ntdll/win32u se toma como espera.
   Solo lee; no modifica el proceso.
   Uso: muestreo.exe PID SEGUNDOS SALIDA_RIPS.txt
   SALIDA_RIPS: "tid rva" de cada muestra dentro de Carrion.exe (para agrupar por funcion con .pdata). */
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { DWORD64 base, end; char name[64]; } Mod;
typedef struct { DWORD tid; HANDLE h; long n, game, gl, sdl, fmod, wait, other; } Thr;

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "uso: PID SEGUNDOS SALIDA\n"); return 1; }
    DWORD pid = atoi(argv[1]); int secs = atoi(argv[2]);
    HANDLE hp = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!hp) { fprintf(stderr, "no se pudo abrir el proceso (%lu)\n", GetLastError()); return 1; }
    HMODULE mods[1024]; DWORD need; EnumProcessModules(hp, mods, sizeof mods, &need);
    int nm = need / sizeof(HMODULE); Mod *m = calloc(nm, sizeof(Mod));
    for (int i = 0; i < nm; i++) {
        MODULEINFO mi; GetModuleInformation(hp, mods[i], &mi, sizeof mi);
        m[i].base = (DWORD64)mi.lpBaseOfDll; m[i].end = m[i].base + mi.SizeOfImage;
        GetModuleBaseNameA(hp, mods[i], m[i].name, sizeof m[i].name);
    }
    Thr th[256]; int nt = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te; te.dwSize = sizeof te;
    for (BOOL ok = Thread32First(snap, &te); ok && nt < 256; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != pid) continue;
        HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, te.th32ThreadID);
        if (!h) continue;
        memset(&th[nt], 0, sizeof(Thr)); th[nt].tid = te.th32ThreadID; th[nt].h = h; nt++;
    }
    CloseHandle(snap);
    timeBeginPeriod(1);
    FILE *f = fopen(argv[3], "w");
    long rounds = 0;
    DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < (DWORD)secs * 1000) {
        for (int j = 0; j < nt; j++) {
            if (SuspendThread(th[j].h) == (DWORD)-1) continue;
            CONTEXT c; c.ContextFlags = CONTEXT_CONTROL;
            if (GetThreadContext(th[j].h, &c)) {
                const char *nmod = "";
                DWORD64 rva = 0;
                for (int i = 0; i < nm; i++) if (c.Rip >= m[i].base && c.Rip < m[i].end) { nmod = m[i].name; rva = c.Rip - m[i].base; break; }
                th[j].n++;
                if (!_stricmp(nmod, "Carrion.exe")) { th[j].game++; fprintf(f, "%lu %llx\n", th[j].tid, (unsigned long long)rva); }
                else if (!_strnicmp(nmod, "nvogl", 5) || !_stricmp(nmod, "OPENGL32.DLL") || !_strnicmp(nmod, "atio", 4) || !_strnicmp(nmod, "ig", 2)) th[j].gl++;
                else if (!_stricmp(nmod, "SDL2.dll")) th[j].sdl++;
                else if (!_strnicmp(nmod, "fmod", 4) || !_strnicmp(nmod, "libfsb", 6)) th[j].fmod++;
                else if (!_stricmp(nmod, "ntdll.dll") || !_stricmp(nmod, "win32u.dll") || !_stricmp(nmod, "KERNELBASE.dll")) th[j].wait++;
                else th[j].other++;
            }
            ResumeThread(th[j].h);
        }
        rounds++;
        Sleep(1);
    }
    fclose(f);
    double ms = (GetTickCount() - t0);
    printf("rondas %ld en %.1f s (%.0f muestras/s por hilo)\n", rounds, ms / 1000, rounds * 1000.0 / ms);
    printf("%-7s %8s %8s %8s %8s %8s %8s   (%% del tiempo de cada hilo)\n", "hilo", "juego", "GL", "SDL", "FMOD", "otros", "espera");
    for (int j = 0; j < nt; j++) {
        if (!th[j].n || th[j].n - th[j].wait < th[j].n / 100) continue;
        double k = 100.0 / th[j].n;
        printf("%-7lu %8.1f %8.1f %8.1f %8.1f %8.1f %8.1f\n", th[j].tid, th[j].game * k, th[j].gl * k, th[j].sdl * k, th[j].fmod * k, th[j].other * k, th[j].wait * k);
    }
    return 0;
}
