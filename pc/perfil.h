/* Perfil exacto por funcion (fase 3b): instrucciones x64 ejecutadas, propias e incluidas, y aristas llamador->llamada.
 * CARRION_PERFIL="40:60" mide entre esos segundos (desde el primer frame) y escribe perfil.txt. Solo con -DX64_PERFIL. */
#ifdef X64_PERFIL
#define PN (1u << 18)
struct parista { uint32_t de, a; uint64_t incl, propio, n; };
struct philo { DWORD tid; struct x64_prof *cima; uint64_t total; struct parista *t; };
static struct philo g_ph[64]; static volatile LONG g_nph; static __thread struct philo *t_ph;
static volatile int g_pon; static double g_pt0 = -1, g_pt1 = -1;
static uint32_t *g_pfr; static int g_npfr;
static uint32_t *g_cls;   /* por RVA de funcion: EEType (rva) del objeto que recibe en rcx, para ponerle nombre de clase (tools/perfil_ver.py) */
static int legible(uint64_t a) { MEMORY_BASIC_INFORMATION m; return a > 0x10000 && !(a & 7) && VirtualQuery((void *)a, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)); }
static void apunta_clase(uint32_t rva, uint64_t rcx) {
    uint32_t c = g_cls[rva]; if (c > 3) return;   /* 0-3: intentos; mas: EEType ya apuntado */
    g_cls[rva] = c + 1;
    if (!legible(rcx)) return;
    uint64_t ee = *(uint64_t *)rcx; if (INIMG(ee) && ee - g_img > 0x1000000) g_cls[rva] = (uint32_t)(ee - g_img);
}
static struct philo *ph_yo(void) {
    if (!t_ph) {
        LONG k = InterlockedIncrement(&g_nph) - 1; if (k > 63) k = 63;
        g_ph[k].tid = GetCurrentThreadId(); g_ph[k].t = VirtualAlloc(NULL, PN * sizeof(struct parista), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        t_ph = &g_ph[k];
    }
    return t_ph;
}
void x64_prof_entra(struct x64_prof *p, uint64_t rsp, uint64_t rcx) {
    struct philo *h = ph_yo(); p->hilo = h; p->padre = h->cima; h->cima = p;
    struct x64_traza *t = &g_traza[g_traza_n++ & 63]; t->rva = p->rva; t->rsp = rsp; t->rcx = rcx;
    if (g_pon && g_cls && p->rva < 1u << 24) apunta_clase(p->rva, rcx);
}
void x64_prof_sale(struct x64_prof *p) {
    struct philo *h = p->hilo; uint64_t inc = p->incl + p->n; uint32_t de = p->padre ? p->padre->rva : 0;
    h->cima = p->padre; if (p->padre) p->padre->incl += inc;
    h->total += p->n;
    if (!g_pon) return;
    uint32_t k = (de * 2654435761u ^ p->rva * 2246822519u) >> 7 & (PN - 1);
    for (int i = 0; i < 4096; i++, k = (k + 1) & (PN - 1)) {
        struct parista *e = &h->t[k];
        if (!e->n && !e->a) { e->de = de; e->a = p->rva; }
        if (e->de == de && e->a == p->rva) { e->n++; e->propio += p->n; e->incl += inc; return; }
    }
}
int x64_salta(uint32_t rva) {
    static uint32_t l[32]; static volatile int n = -1;
    if (n < 0) { char b[512] = ""; int k = 0; GetEnvironmentVariableA("CARRION_SALTA", b, sizeof b);
        for (char *t = b; *t && k < 32;) { char *e; l[k] = strtoul(t, &e, 16); if (e == t) break; k++; t = *e ? e + 1 : e; } n = k; }
    static int f0 = -1; if (f0 < 0) { char b[16]; f0 = GetEnvironmentVariableA("CARRION_SALTA_DESDE", b, sizeof b) ? atoi(b) : 10; }   /* fotograma en que empiezan los saltos */
    if (g_frames < f0) return 0;
    for (int i = 0; i < n; i++) if (l[i] == rva) return 1;
    return 0;
}
static void nativas_volcar(FILE *f, int reset);
static void perfil_frame(double s) {
    static int ini; static uint64_t prev; static LONG n0; struct philo *h = ph_yo();
    if (!ini) { char b[64]; ini = 1; if (GetEnvironmentVariableA("CARRION_PERFIL", b, sizeof b)) sscanf(b, "%lf:%lf", &g_pt0, &g_pt1); g_pfr = calloc(1 << 20, 4); }
    uint64_t d = h->total - prev; prev = h->total;
    if (g_pt0 < 0) return;
    if (!g_pon && s >= g_pt0 && s < g_pt1) { nativas_volcar(NULL, 1); g_cls = VirtualAlloc(NULL, 4u << 24, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); g_pon = 1; n0 = 0; return; }
    if (g_pon && g_npfr < 1 << 20) g_pfr[g_npfr++] = (uint32_t)d;
    if (g_pon && s >= g_pt1) {
        g_pon = 0; WCHAR fn[MAX_PATH]; swprintf(fn, MAX_PATH, L"%ls\\perfil.txt", g_capdir);
        FILE *f = _wfopen(fn, L"w");
        fprintf(f, "frames %d segundos %.3f hilo %lu\n", g_npfr, g_pt1 - g_pt0, h->tid);
        for (int i = 0; i < g_npfr; i++) fprintf(f, "F %u\n", g_pfr[i]);
        for (int k = 0; k < g_nph && k < 64; k++) for (uint32_t i = 0; i < PN; i++) { struct parista *e = &g_ph[k].t[i];
            if (e->n) fprintf(f, "A %lu %X %X %llu %llu %llu\n", g_ph[k].tid, e->de, e->a, e->n, e->propio, e->incl); }
        if (g_cls) for (uint32_t i = 0; i < 1u << 24; i++) if (g_cls[i] > 3) fprintf(f, "C %X %X\n", i, g_cls[i]);
        nativas_volcar(f, 0); fclose(f);
        bench_log("[perfil] escrito perfil.txt (%d frames)\n", g_npfr); Sleep(200); TerminateProcess(GetCurrentProcess(), 0);
    }
}
#else
static void perfil_frame(double s) { (void)s; }
#endif
