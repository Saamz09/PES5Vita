/* Profileur par échantillonnage de pes5_port.exe (PC seulement).
 *
 * PES5_PROFILE=<image>[-<dernière image>] : à partir de cette image, un thread interrompt le thread principal
 * du jeu environ mille fois par seconde, note la fonction traduite en cours et écrit le
 * classement dans profil.txt (à côté de l'exécutable) toutes les 10 secondes. Les fonctions
 * les plus coûteuses sur PC servent à orienter l'optimisation pour la Vita.
 * PES5_PROFILE_LONGUES=<ms> : ne compte que les images qui ont duré au moins ce temps, pour
 * trouver la cause des arrêts ; chacune est notée dans le journal avec ses trois fonctions.
 * Les fonctions appelantes sont alors classées dans profil_appels.txt : part des échantillons
 * pris pendant qu'elles étaient en cours, et rang moyen dans la pile (0 : la plus profonde). */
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
static uint32_t s_longues;             /* durée minimale d'une image, en ms ; 0 : toutes */
#define IMAGE_MAX 8192                 /* échantillons gardés pour une image */
static uint32_t s_image[IMAGE_MAX], s_nimage;
#define PILE_MOTS 16384                /* mots de la pile relus à chaque échantillon */
typedef struct { uint32_t n, dernier, total; uint64_t rang, rang_total; } Appel;
static Appel *s_appel;                 /* par fonction : dans l'image en cours, puis dans les images longues */
static uintptr_t s_pile[PILE_MOTS], s_pile_fin;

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

static int par_appels(const void *a, const void *b) {
    uint32_t x = s_appel[*(const uint32_t *)a].total, y = s_appel[*(const uint32_t *)b].total;
    return x > y ? -1 : x < y;
}
static void dump_appels(uint64_t total) {
    char path[512];
    host_os_data_path("profil_appels.txt", path, sizeof path);
    FILE *f = fopen(path, "w");
    if (!f) return;
    uint32_t *o = malloc(sizeof *o * s_nfn);
    for (uint32_t i = 0; i < s_nfn; i++) o[i] = i;
    qsort(o, s_nfn, sizeof *o, par_appels);
    fprintf(f, "# %llu échantillons d'images longues ; fonction, échantillons où elle est en cours, %%, rang moyen dans la pile\n",
            (unsigned long long)total);
    for (uint32_t i = 0; i < s_nfn && s_appel[o[i]].total; i++) {
        const Appel *a = &s_appel[o[i]];
        fprintf(f, "sub_%08X %u %.1f %.1f\n", s_fn[o[i]].va, a->total, 100.0 * a->total / (double)total,
                (double)a->rang_total / a->total);
    }
    free(o);
    fclose(f);
}

/* Fonction traduite qui contient cette adresse, ou UINT32_MAX. */
static uint32_t fonction(uintptr_t pc) {
    uint32_t lo = 0, hi = s_nfn;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2;
        if (s_fn[mid].addr <= pc) lo = mid + 1; else hi = mid;
    }
    /* La dernière fonction traduite est suivie du code de l'hôte : ne lui compter que le sien. */
    return lo && pc - s_fn[lo - 1].addr < (lo == s_nfn ? 4u << 10 : 256u << 10) ? lo - 1 : UINT32_MAX;
}

/* Adresses de retour trouvées dans la pile : chaque fonction compte une fois par échantillon. */
static void appelants(uint32_t mots) {
    static uint32_t numero;
    uint32_t rang = 0;
    numero++;
    for (uint32_t i = 0; i < mots; i++) {
        uintptr_t v = s_pile[i];
        if (v < s_fn[0].addr || v > s_fn[s_nfn - 1].addr + (4u << 10)) continue;
        uint32_t k = fonction(v);
        if (k == UINT32_MAX || s_appel[k].dernier == numero) continue;
        s_appel[k].dernier = numero;
        s_appel[k].n++;
        s_appel[k].rang += rang++;
    }
}

/* Fin d'une image : ses échantillons sont comptés si elle a été assez longue. */
static void fin_image(uint32_t image, double ms, uint64_t *total, uint64_t *host) {
    if (ms >= (double)s_longues && s_nimage) {
        uint32_t meilleur[3] = {0}, fn[3] = {0}, dehors = 0;
        for (uint32_t i = 0; i < s_nimage; i++) {
            if (s_image[i] == UINT32_MAX) { dehors++; continue; }
            s_fn[s_image[i]].hits++;
            uint32_t n = 0;
            int vue = 0;
            for (uint32_t j = 0; j < s_nimage && !vue; j++)
                if (s_image[j] == s_image[i]) { if (j < i) vue = 1; else n++; }
            for (int k = 0; k < 3 && !vue; k++)
                if (n > meilleur[k]) {
                    for (int l = 2; l > k; l--) { meilleur[l] = meilleur[l - 1]; fn[l] = fn[l - 1]; }
                    meilleur[k] = n; fn[k] = s_image[i];
                    break;
                }
        }
        *total += s_nimage;
        *host += dehors;
        host_log("  profil, image longue %u : %.0f ms, %u échantillons dont %u hors du jeu ; %08X %u, %08X %u, %08X %u",
                 image, ms, s_nimage, dehors, s_fn[fn[0]].va, meilleur[0], s_fn[fn[1]].va, meilleur[1], s_fn[fn[2]].va, meilleur[2]);
    }
    for (uint32_t i = 0; i < s_nfn; i++) {
        if (ms >= (double)s_longues) { s_appel[i].total += s_appel[i].n; s_appel[i].rang_total += s_appel[i].rang; }
        s_appel[i].n = 0;
        s_appel[i].rang = 0;
    }
    s_nimage = 0;
}

static DWORD WINAPI sampler(void *arg) {
    (void)arg;
    uint64_t total = 0, host = 0;
    DWORD last = GetTickCount();
    LARGE_INTEGER freq, now, next;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&next);
    uint32_t rnd = 12345, image = 0;
    LONGLONG debut = 0;
    for (;;) {
        /* Attente active d'une durée irrégulière (0,5 à 1,5 ms) : un Sleep se réveillerait au
         * même rythme que le jeu et ne verrait que ses temps d'attente. */
        rnd = rnd * 1103515245u + 12345u;
        next.QuadPart += freq.QuadPart / 2000 + (LONGLONG)((rnd >> 16) % 1000u) * freq.QuadPart / 1000000;
        do QueryPerformanceCounter(&now); while (now.QuadPart < next.QuadPart);
        uint32_t frame = host_frame_count();
        if (frame < s_from) continue;
        if (s_to && frame > s_to) { dump(total, host); if (s_longues) dump_appels(total); return 0; }
        if (s_longues && frame != image) {
            if (image) fin_image(image, 1000.0 * (double)(now.QuadPart - debut) / (double)freq.QuadPart, &total, &host);
            image = frame;
            debut = now.QuadPart;
        }
        if (SuspendThread(s_target) == (DWORD)-1) return 0;
        CONTEXT c;
        c.ContextFlags = CONTEXT_CONTROL;
        BOOL ok = GetThreadContext(s_target, &c);
        uint32_t mots = 0;
        if (ok && s_longues && c.Esp < s_pile_fin) {
            mots = (uint32_t)((s_pile_fin - c.Esp) / sizeof(uintptr_t));
            if (mots > PILE_MOTS) mots = PILE_MOTS;
            memcpy(s_pile, (const void *)(uintptr_t)c.Esp, mots * sizeof(uintptr_t));
        }
        ResumeThread(s_target);
        if (!ok) continue;
        uint32_t k = fonction(c.Eip);
        if (s_longues) {
            if (s_nimage < IMAGE_MAX) { s_image[s_nimage++] = k; appelants(mots); }
        } else {
            total++;
            if (k != UINT32_MAX) s_fn[k].hits++;
            else host++;
        }
        if (GetTickCount() - last > 10000u) { last = GetTickCount(); dump(total, host); if (s_longues) dump_appels(total); }
    }
}

void host_port_profile_start(void) {
    const char *e = getenv("PES5_PROFILE");
    if (!e) return;
    s_from = (uint32_t)atoi(e);
    const char *d = strchr(e, '-');
    s_to = d ? (uint32_t)atoi(d + 1) : 0;
    const char *l = getenv("PES5_PROFILE_LONGUES");
    s_longues = l ? (uint32_t)atoi(l) : 0;
    s_nfn = host_dispatch_count;
    s_fn = calloc(s_nfn, sizeof(Fn));
    for (uint32_t i = 0; i < s_nfn; i++) {
        s_fn[i].addr = (uintptr_t)host_dispatch_table[i].fn;
        s_fn[i].va = host_dispatch_table[i].va;
    }
    qsort(s_fn, s_nfn, sizeof(Fn), by_addr);
    s_appel = calloc(s_nfn, sizeof(Appel));
    s_pile_fin = (uintptr_t)((NT_TIB *)NtCurrentTeb())->StackBase;
    s_target = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, GetCurrentThreadId());
    CreateThread(NULL, 1u << 20, sampler, NULL, 0, NULL);
    host_log("Profileur actif à partir de l'image %u", s_from);
}
