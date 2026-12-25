/* Profileur par échantillonnage du thread du jeu, sur la Vita.
 *
 * Seulement dans la version de profil : PROFIL=1 bash runtime/vita/build_vita.sh, qui compile
 * le C traduit marqué par tools/pe2xrecomp/prof_marks.py (chaque fonction écrit son adresse
 * dans la case 376 du bloc de registres de son thread) et définit PES5_PROFIL.
 *
 * Un thread lit la case du thread du jeu toutes les 0,5 à 1,5 ms (durée irrégulière, pour ne
 * pas se caler sur le rythme du jeu) et compte les adresses. Les fonctions de la couche hôte
 * appelées par le jeu (Direct3D, fichiers…) apparaissent sous leur adresse 0xFE…… avec leur nom.
 * Les échantillons « match » sont ceux des fenêtres de 300 images où le jeu dessine plus de
 * 100 fois par shader par image ; les échantillons « image longue » sont ceux du match pris
 * alors que l'image en cours dure déjà depuis plus de 40 ms (brefs arrêts). Le classement,
 * par échantillons d'images longues puis de match, est réécrit toutes les 10 s dans
 * ux0:data/pes5/profil.txt.
 *
 * Arrêts : quand une image du match dure plus de 150 ms, chaque échantillon note aussi les
 * fonctions appelantes, d'après les adresses de retour de la pile du jeu (quelques anciennes
 * valeurs peuvent s'y mêler). À la fin de l'arrêt, ses fonctions sont ajoutées à profil_arrets.txt :
 * « ici » : échantillons pris dans la fonction elle-même ; « en cours » : dans elle ou dans une
 * fonction qu'elle appelle ; « rang » : place moyenne dans la pile (0 : la plus profonde). */
#include "host.h"
#include "host_dispatch.h"
#include "host_os.h"

void host_profile_start(void *game_cpu);

#ifdef PES5_PROFIL
#include <stdio.h>
#include <string.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/io/fcntl.h>

extern volatile uint32_t g_pes5_vs_draws;          /* host_port_d3d8_dev.c */
extern volatile uint64_t g_pes5_present_t;         /* idem : horloge au dernier Present */
uint32_t host_frame_count(void);
const char *host_import_name_for(uint32_t va);     /* host_port_imports.c */

#define NSLOT 16384u
typedef struct { uint32_t va, all, match, longue; } Entry;
static Entry s_tab[NSLOT];
static Entry s_sorted[NSLOT];
static volatile const char *s_cpu;
static uintptr_t s_mem;                            /* mémoire du jeu : ce thread n'a pas le registre réservé de MEM32 */
static uint32_t s_esp;                             /* place de l'esp du jeu dans son bloc de registres */
static uint32_t s_all, s_match, s_longue, s_none;
static char s_buf[96 << 10];

static void count(uint32_t va, int match, int longue) {
    uint32_t k = (va * 2654435761u) >> 18;
    for (uint32_t n = 0; n < NSLOT; n++, k = (k + 1) & (NSLOT - 1)) {
        if (s_tab[k].va == va || !s_tab[k].va) {
            s_tab[k].va = va;
            s_tab[k].all++;
            if (match) s_tab[k].match++;
            if (longue) s_tab[k].longue++;
            return;
        }
    }
}

static int by_match(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    if (x->longue != y->longue) return x->longue > y->longue ? -1 : 1;
    if (x->match != y->match) return x->match > y->match ? -1 : 1;
    return x->all > y->all ? -1 : x->all < y->all;
}

static void dump(void) {
    uint32_t n = 0;
    for (uint32_t k = 0; k < NSLOT; k++)
        if (s_tab[k].va) s_sorted[n++] = s_tab[k];
    qsort(s_sorted, n, sizeof(Entry), by_match);
    size_t len = (size_t)snprintf(s_buf, sizeof s_buf,
        "# %u échantillons, dont %u en match et %u pendant des images longues du match ; %u hors du code traduit\n"
        "# adresse, échantillons d'images longues, %% des images longues, %% cumulé, échantillons en match, "
        "%% du match, échantillons au total, nom (couche hôte)\n",
        s_all, s_match, s_longue, s_none);
    uint32_t cum = 0;
    for (uint32_t i = 0; i < n && i < 600 && len < sizeof s_buf - 200; i++) {
        cum += s_sorted[i].longue;
        const char *name = s_sorted[i].va >= 0xFE000000u ? host_import_name_for(s_sorted[i].va) : NULL;
        len += (size_t)snprintf(s_buf + len, sizeof s_buf - len, "%08X %u %.2f %.2f %u %.2f %u %s\n", s_sorted[i].va,
                                s_sorted[i].longue, s_longue ? 100.0 * s_sorted[i].longue / s_longue : 0.0,
                                s_longue ? 100.0 * cum / s_longue : 0.0, s_sorted[i].match,
                                s_match ? 100.0 * s_sorted[i].match / s_match : 0.0, s_sorted[i].all, name ? name : "");
    }
    SceUID fd = sceIoOpen(JEU_VITA_DATA "/profil.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (fd >= 0) {
        sceIoWrite(fd, s_buf, len);
        sceIoClose(fd);
    }
}

/* ---- Arrêts ---- */
#define LIS8(va)  (*(volatile const uint8_t *)(s_mem + (va)))
#define LIS32(va) (*(volatile const uint32_t *)(s_mem + (va)))
#define ARRET_US   150000u
#define NARRET     2048u                           /* fonctions différentes pendant un arrêt */
#define ARRET_PILE 1024u                           /* mots de la pile relus à chaque échantillon */
typedef struct { uint32_t va, ici, cours, vu, rang; } Arret;
static Arret s_arret[NARRET], s_arret_tri[NARRET];
static uint32_t s_arret_n, s_arret_numero, s_arret_image, s_arret_us;

static Arret *arret_case(uint32_t va) {
    uint32_t k = (va * 2654435761u) >> 21;
    for (uint32_t n = 0; n < NARRET; n++, k = (k + 1) & (NARRET - 1)) {
        if (s_arret[k].va == va) return &s_arret[k];
        if (!s_arret[k].va) { s_arret[k].va = va; return &s_arret[k]; }
    }
    return NULL;
}
/* Fonction traduite qui contient l'adresse (host_dispatch_table est triée par adresse). */
static uint32_t fonction_de(uint32_t va) {
    uint32_t lo = 0, hi = host_dispatch_count;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2;
        if (host_dispatch_table[mid].va <= va) lo = mid + 1; else hi = mid;
    }
    return lo ? host_dispatch_table[lo - 1].va : 0;
}
static void arret_note(uint32_t va, uint32_t esp, uint32_t us) {
    Arret *a = va ? arret_case(va) : NULL;
    uint32_t rang = 0;
    s_arret_numero++;
    s_arret_n++;
    s_arret_image = host_frame_count();
    s_arret_us = us;
    if (a) { a->ici++; a->cours++; a->vu = s_arret_numero; }
    if (esp < GUEST_STACK_LO || esp >= GUEST_STACK_HI) return;      /* pile du thread principal seulement */
    uint32_t debut = host_dispatch_table[0].va, fin = host_dispatch_table[host_dispatch_count - 1].va + 0x1000u;
    esp &= ~3u;
    uint32_t max = (GUEST_STACK_HI - esp) / 4u;
    if (max > ARRET_PILE) max = ARRET_PILE;
    for (uint32_t i = 0; i < max; i++) {
        uint32_t v = LIS32(esp + 4u * i);
        if (v < debut + 6u || v >= fin) continue;
        if (LIS8(v - 5) != 0xE8 && LIS8(v - 6) != 0xFF && LIS8(v - 2) != 0xFF && LIS8(v - 3) != 0xFF) continue;
        if (!(a = arret_case(fonction_de(v))) || a->vu == s_arret_numero) continue;
        a->vu = s_arret_numero;
        a->cours++;
        a->rang += ++rang;
    }
}
static int par_cours(const void *a, const void *b) {
    const Arret *x = a, *y = b;
    if (x->cours != y->cours) return x->cours > y->cours ? -1 : 1;
    return x->ici > y->ici ? -1 : x->ici < y->ici;
}
static void arret_fin(void) {
    static int ouvert;
    uint32_t n = 0;
    for (uint32_t k = 0; k < NARRET; k++)
        if (s_arret[k].va) s_arret_tri[n++] = s_arret[k];
    if (s_arret_n >= 20) {
        qsort(s_arret_tri, n, sizeof(Arret), par_cours);
        size_t len = (size_t)snprintf(s_buf, sizeof s_buf, "# arrêt après l'image %u : %u ms ou plus, %u échantillons\n",
                                      s_arret_image, s_arret_us / 1000u, s_arret_n);
        for (uint32_t i = 0; i < n && len < sizeof s_buf - 200; i++) {
            const Arret *a = &s_arret_tri[i];
            if (i >= 90 && a->ici * 100u < s_arret_n) continue;     /* au-delà : seulement les fonctions coûteuses */
            const char *name = a->va >= 0xFE000000u ? host_import_name_for(a->va) : NULL;
            len += (size_t)snprintf(s_buf + len, sizeof s_buf - len, "%08X ici %u en cours %u (%.0f %%) rang %.1f %s\n", a->va, a->ici,
                                    a->cours, 100.0 * a->cours / s_arret_n, (double)a->rang / a->cours, name ? name : "");
        }
        SceUID fd = sceIoOpen(JEU_VITA_DATA "/profil_arrets.txt",
                              SCE_O_WRONLY | SCE_O_CREAT | (ouvert ? SCE_O_APPEND : SCE_O_TRUNC), 0666);
        if (fd >= 0) { sceIoWrite(fd, s_buf, len); sceIoClose(fd); ouvert = 1; }
    }
    memset(s_arret, 0, sizeof s_arret);
    s_arret_n = 0;
}

static int sampler(SceSize args, void *argp) {
    (void)args;
    (void)argp;
    uint32_t rnd = 12345;
    SceUInt64 next = sceKernelGetProcessTimeWide() + 10000000u;
    for (;;) {
        rnd = rnd * 1664525u + 1013904223u;
        sceKernelDelayThread(500u + (rnd >> 22) % 1000u);
        uint32_t va = *(volatile const uint32_t *)(s_cpu + 376);
        int match = g_pes5_vs_draws > 100;
        uint64_t t0 = g_pes5_present_t;
        uint64_t duree = t0 ? sceKernelGetProcessTimeWide() - t0 : 0;
        int longue = match && duree > 40000u;
        if (match && duree > ARRET_US) arret_note(va, *(volatile const uint32_t *)(s_cpu + s_esp), (uint32_t)duree);
        else if (s_arret_n) arret_fin();
        s_all++;
        if (match) s_match++;
        if (longue) s_longue++;
        if (va) count(va, match, longue);
        else s_none++;
        if (sceKernelGetProcessTimeWide() >= next) {
            dump();
            next += 10000000u;
        }
    }
    return 0;
}

void host_profile_start(void *game_cpu) {
    s_cpu = game_cpu;
    s_mem = (uintptr_t)G2H(0);
    s_esp = (uint32_t)((const char *)&g_esp - (const char *)game_cpu);     /* appelé sur le thread du jeu */
    /* Plus prioritaire que le jeu (159) : l'échantillon tombe à l'heure prévue. */
    SceUID th = sceKernelCreateThread("pes5_profil", sampler, 64, 16 << 10, 0, 0, NULL);
    if (th >= 0 && sceKernelStartThread(th, 0, NULL) >= 0)
        host_log("Profileur : échantillonnage du thread du jeu (profil.txt toutes les 10 s)");
    else
        host_log("*** Profileur : thread impossible à créer");
}
#else
void host_profile_start(void *game_cpu) { (void)game_cpu; }
#endif
