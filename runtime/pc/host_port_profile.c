/* Profileur par échantillonnage de pes5_port.exe (PC seulement).
 *
 * PES5_PROFILE=<image>[-<dernière image>] : à partir de cette image, un thread interrompt le thread principal
 * du jeu environ mille fois par seconde, note la fonction traduite en cours et écrit le
 * classement dans profil.txt (à côté de l'exécutable) toutes les 10 secondes. Les fonctions
 * les plus coûteuses sur PC servent à orienter l'optimisation pour la Vita. */
#include "host.h"
#include "host_os.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

uint32_t host_frame_count(void);

typedef struct { uintptr_t addr; uint32_t va; uint32_t hits; } Fn;
static Fn *s_fn;
static uint32_t s_nfn;
static HANDLE s_target;
static uint32_t s_from, s_to;

static int by_addr(const void *a, const void *b) {
    uintptr_t x = ((const Fn *)a)->addr, y = ((const Fn *)b)->addr;
    return x < y ? -1 : x > y;
}
static int by_hits(const void *a, const void *b) {
    uint32_t x = ((const Fn *)a)->hits, y = ((const Fn *)b)->hits;
    return x > y ? -1 : x < y;
}

static void dump(uint64_t total, uint64_t host) {
    char path[512];
    host_os_data_path("profil.txt", path, sizeof path);
    FILE *f = fopen(path, "w");
    if (!f) return;
    Fn *c = malloc(sizeof(Fn) * s_nfn);
    memcpy(c, s_fn, sizeof(Fn) * s_nfn);
    qsort(c, s_nfn, sizeof(Fn), by_hits);
    fprintf(f, "# %llu échantillons, %.1f %% hors du code traduit\n", (unsigned long long)total,
            total ? 100.0 * (double)host / (double)total : 0.0);
    uint64_t cum = 0;
    for (uint32_t i = 0; i < s_nfn && c[i].hits; i++) {
        cum += c[i].hits;
        fprintf(f, "sub_%08X %u %.2f %.2f\n", c[i].va, c[i].hits, 100.0 * c[i].hits / (double)total,
                100.0 * (double)cum / (double)total);
    }
    free(c);
    fclose(f);
}

static DWORD WINAPI sampler(void *arg) {
    (void)arg;
    uint64_t total = 0, host = 0;
    DWORD last = GetTickCount();
    LARGE_INTEGER freq, now, next;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&next);
    uint32_t rnd = 12345;
    for (;;) {
        /* Attente active d'une durée irrégulière (0,5 à 1,5 ms) : un Sleep se réveillerait au
         * même rythme que le jeu et ne verrait que ses temps d'attente. */
        rnd = rnd * 1103515245u + 12345u;
        next.QuadPart += freq.QuadPart / 2000 + (LONGLONG)((rnd >> 16) % 1000u) * freq.QuadPart / 1000000;
        do QueryPerformanceCounter(&now); while (now.QuadPart < next.QuadPart);
        uint32_t frame = host_frame_count();
        if (frame < s_from) continue;
        if (s_to && frame > s_to) { dump(total, host); return 0; }
        if (SuspendThread(s_target) == (DWORD)-1) return 0;
        CONTEXT c;
        c.ContextFlags = CONTEXT_CONTROL;
        BOOL ok = GetThreadContext(s_target, &c);
        ResumeThread(s_target);
        if (!ok) continue;
        uintptr_t pc = c.Eip;
        uint32_t lo = 0, hi = s_nfn;
        while (lo < hi) {
            uint32_t mid = (lo + hi) / 2;
            if (s_fn[mid].addr <= pc) lo = mid + 1; else hi = mid;
        }
        total++;
        if (lo && pc - s_fn[lo - 1].addr < (256u << 10)) s_fn[lo - 1].hits++;
        else host++;
        if (GetTickCount() - last > 10000u) { last = GetTickCount(); dump(total, host); }
    }
}

void host_port_profile_start(void) {
    const char *e = getenv("PES5_PROFILE");
    if (!e) return;
    s_from = (uint32_t)atoi(e);
    const char *d = strchr(e, '-');
    s_to = d ? (uint32_t)atoi(d + 1) : 0;
    s_nfn = host_dispatch_count;
    s_fn = calloc(s_nfn, sizeof(Fn));
    for (uint32_t i = 0; i < s_nfn; i++) {
        s_fn[i].addr = (uintptr_t)host_dispatch_table[i].fn;
        s_fn[i].va = host_dispatch_table[i].va;
    }
    qsort(s_fn, s_nfn, sizeof(Fn), by_addr);
    s_target = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, GetCurrentThreadId());
    CreateThread(NULL, 1u << 20, sampler, NULL, 0, NULL);
    host_log("Profileur actif à partir de l'image %u", s_from);
}
