/* Versions écrites à la main de petites fonctions très utilisées par le jeu (Vita).
 *
 * Le profil d'un match place en tête des fonctions de la bibliothèque C de Microsoft qui
 * passent par la pile x87 émulée : ces opérations sont lentes une fois traduites. Le code
 * traduit les appelle sous le nom host_native_<adresse> (voir native_functions.txt et
 * gen_recomp_cpu.py). Chaque version native respecte le même contrat que l'originale :
 * mêmes résultats, retour par « ret » (l'adresse de retour est retirée de la pile).
 *
 * Sur PC, PES5_NATIVE_TEST=1 compare ces fonctions à leur traduction, sur des valeurs
 * particulières et aléatoires (host_native_selftest). */
#include "host.h"

#include "host_native_jeu.h"
#include "host_os.h"

#include <math.h>

#define FP_TOP() g_fp_stack[g_fp_top & 7]

static inline void fp_push_(double v) {
    g_fp_top = (g_fp_top + 7) & 7;
    g_fp_stack[g_fp_top] = v;
}

/* _ftol2 : retire st(0), renvoie sa valeur tronquée vers zéro dans edx:eax. Hors limites et
 * NaN : 0x8000000000000000, comme fistp. */
void host_native_0089F498(void) {
    double v = FP_TOP();
    g_fp_top = (g_fp_top + 1) & 7;
    if (v > -2147483648.0 && v < 2147483648.0) {
        int32_t i = (int32_t)v;
        g_eax = (uint32_t)i;
        g_edx = (uint32_t)(i >> 31);
    } else {
        int64_t r = v > -9223372036854775808.0 && v < 9223372036854775808.0 ? (int64_t)v : INT64_MIN;
        if (v == -9223372036854775808.0) r = INT64_MIN;
        g_eax = (uint32_t)r;
        g_edx = (uint32_t)((uint64_t)r >> 32);
    }
    g_esp += 4;
}

/* floor : plus grand entier inférieur ou égal, signe de zéro conservé. */
static double fast_floor(double x) {
    if (x > -2147483648.0 && x < 2147483647.0) {
        int32_t i = (int32_t)x;
        if ((double)i > x) i--;
        return i ? (double)i : copysign(0.0, x);
    }
    return floor(x);
}

/* floor de la bibliothèque C : double sur la pile (cdecl), résultat dans st(0). */
void host_native_008A6FBD(void) {
    uint32_t w[2] = {MEM32(g_esp + 4), MEM32(g_esp + 8)};
    double x;
    memcpy(&x, w, 8);
    fp_push_(isfinite(x) ? fast_floor(x) : x);
    g_esp += 4;
}


/* ---- D3DX (versions SSE de d3dx8, émulées lentement une fois traduites) ----
 * Mêmes opérations, dans le même ordre, en simple précision : résultats identiques au bit
 * près à la traduction. Convention stdcall : trois arguments retirés avec l'adresse de
 * retour, eax = pointeur de sortie. */
static inline float fsign(float f, uint32_t m) { uint32_t u; memcpy(&u, &f, 4); u ^= m; memcpy(&f, &u, 4); return f; }

/* Les opérandes sont copiés d'un bloc depuis la mémoire du jeu (et non mot à mot par des
 * accès volatile, qui empêchaient GCC de regrouper les lectures : au profil de la Vita, ces
 * fonctions prenaient 7 % du match). La sortie peut être l'une des entrées : elle n'est
 * écrite qu'à la fin. */
#define LOADF(dst, va, n) memcpy((dst), G2H(va), 4u * (n))
#define STOREF(va, src, n) memcpy(G2H(va), (src), 4u * (n))

static void mat_mul_scalar(float *r, const float *a, const float *b) {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            float t = a[4 * i] * b[j];
            t = t + a[4 * i + 1] * b[4 + j];
            t = t + a[4 * i + 2] * b[8 + j];
            r[4 * i + j] = t + a[4 * i + 3] * b[12 + j];
        }
}

#if defined(__ARM_NEON__)
#include <arm_neon.h>
/* NEON : quatre colonnes à la fois. Sur le Cortex-A9, vmla.f32 arrondit le produit avant
 * l'addition (pas de multiplication-addition fusionnée) : mêmes opérations dans le même
 * ordre que la version scalaire. Seule différence possible : NEON remet à zéro les nombres
 * dénormalisés (moins de 1,2e-38). Vérifié au premier appel contre la version scalaire. */
static void mat_mul_neon(float *r, const float *a, const float *b) {
    float32x4_t b0 = vld1q_f32(b), b1 = vld1q_f32(b + 4), b2 = vld1q_f32(b + 8), b3 = vld1q_f32(b + 12);
    for (int i = 0; i < 4; i++) {
        float32x4_t t = vmulq_n_f32(b0, a[4 * i]);
        t = vmlaq_n_f32(t, b1, a[4 * i + 1]);
        t = vmlaq_n_f32(t, b2, a[4 * i + 2]);
        t = vmlaq_n_f32(t, b3, a[4 * i + 3]);
        vst1q_f32(r + 4 * i, t);
    }
}
static int s_neon = -1;              /* -1 : pas encore vérifié */
static void neon_check(void) {
    uint32_t s = 0x2468ACE1u;
    int bad = 0;
    for (int n = 0; n < 512 && !bad; n++) {
        float a[16], b[16], r1[16], r2[16];
        for (int i = 0; i < 16; i++) {
            s = s * 1664525u + 1013904223u; a[i] = (float)((int32_t)s >> 8) / 65536.0f;
            s = s * 1664525u + 1013904223u; b[i] = (float)((int32_t)s >> 8) / 1048576.0f;
        }
        mat_mul_scalar(r1, a, b);
        mat_mul_neon(r2, a, b);
        bad = memcmp(r1, r2, sizeof r1) != 0;
    }
    s_neon = !bad;
    host_log("D3DXMatrixMultiply : version NEON %s", bad ? "différente de la version scalaire : écartée" : "vérifiée");
}
#endif

/* D3DXMatrixMultiply(sortie, m1, m2) : ligne i = somme des m1[i][k] * ligne k de m2. */
void host_native_008C3CE0(void) {
    uint32_t out = MEM32(g_esp + 4), pa = MEM32(g_esp + 8), pb = MEM32(g_esp + 12);
    float a[16], b[16], r[16];
    LOADF(a, pa, 16);
    LOADF(b, pb, 16);
#if defined(__ARM_NEON__)
    if (s_neon < 0) neon_check();
    if (s_neon) mat_mul_neon(r, a, b);
    else
#endif
        mat_mul_scalar(r, a, b);
    STOREF(out, r, 16);
    g_eax = out;
    g_esp += 16;
}

/* D3DXVec3TransformNormal(sortie, v, m) : x, y, z seulement. */
void host_native_008C39E0(void) {
    uint32_t out = MEM32(g_esp + 4), pv = MEM32(g_esp + 8), pm = MEM32(g_esp + 12);
    float v[3], m[12], r[3];
    LOADF(v, pv, 3);
    LOADF(m, pm, 12);
    for (int j = 0; j < 3; j++) {
        float t = v[0] * m[j];
        t = t + v[1] * m[4 + j];
        r[j] = t + v[2] * m[8 + j];
    }
    STOREF(out, r, 3);
    g_eax = out;
    g_esp += 16;
}

/* Fonction SSE de d3dx8 en 0x8C3A90 (D3DXVec3Transform : vecteur à 3 composantes, sortie à 4) :
 * (x * ligne 0 + y * ligne 1) + (z * ligne 2 + ligne 3), dans cet ordre. */
void host_native_008C3A90(void) {
    uint32_t out = MEM32(g_esp + 4), pv = MEM32(g_esp + 8), pm = MEM32(g_esp + 12);
    float v[3], m[16], r[4];
    LOADF(v, pv, 3);
    LOADF(m, pm, 16);
    for (int j = 0; j < 4; j++) {
        float x = v[0] * m[j], y = v[1] * m[4 + j], z = v[2] * m[8 + j];
        r[j] = (x + y) + (z + m[12 + j]);
    }
    STOREF(out, r, 4);
    g_eax = out;
    g_esp += 16;
}

#if defined(NATIF_VEC4)
/* D3DXVec4Transform(sortie, v, m) : (x * ligne 0 + y * ligne 1) + (z * ligne 2 + w * ligne 3). */
void host_native_00407000(void) {
    uint32_t out = MEM32(g_esp + 4), pv = MEM32(g_esp + 8), pm = MEM32(g_esp + 12);
    float v[4], m[16], r[4];
    LOADF(v, pv, 4);
    LOADF(m, pm, 16);
    for (int j = 0; j < 4; j++) {
        float x = v[0] * m[j], y = v[1] * m[4 + j], z = v[2] * m[8 + j], w = v[3] * m[12 + j];
        r[j] = (x + y) + (z + w);
    }
    STOREF(out, r, 4);
    g_eax = out;
    g_esp += 16;
}
#endif

/* D3DXQuaternionMultiply(sortie, q1, q2) : masques de signe lus dans la mémoire du jeu,
 * comme le fait la version SSE. */
void host_native_008C4DF0(void) {
    uint32_t out = MEM32(g_esp + 4), pa = MEM32(g_esp + 8), pb = MEM32(g_esp + 12);
    float a[4], b[4], r[4];
    uint32_t mask[12];
    LOADF(a, pa, 4);
    LOADF(b, pb, 4);
    memcpy(mask, G2H(SIGNES_QUATERNION), sizeof mask);   /* trois masques de quatre mots */
    static const int S1[4] = {3, 2, 1, 0}, S2[4] = {2, 3, 0, 1}, S3[4] = {1, 0, 3, 2};
    for (int i = 0; i < 4; i++) {
        float t = b[3] * a[i];
        t = t + fsign(b[0], mask[8 + i]) * a[S1[i]];
        t = t + fsign(b[1], mask[4 + i]) * a[S2[i]];
        r[i] = t + fsign(b[2], mask[i]) * a[S3[i]];
    }
    STOREF(out, r, 4);
    g_eax = out;
    g_esp += 16;
}

/* Relais de d3dx8 : la bibliothèque choisit au démarrage la version de chaque fonction selon
 * le processeur (SSE, 3DNow!, x87) et y saute par une table (0xC3F840…). Une fois traduit,
 * chaque passage cherchait la cible dans la table de répartition (0,3 % du match pour un seul
 * relais). Si la table désigne la version SSE remplacée ici, elle est appelée directement ;
 * sinon, saut habituel vers la cible. Même pile : le relais est un saut, pas un appel. */
recomp_func_t recomp_lookup(uint32_t va);
recomp_func_t recomp_lookup_kernel(uint32_t va);
void recomp_icall_fail_log(uint32_t va);
static void d3dx_jump(uint32_t slot) {
    uint32_t va = MEM32(slot);
    recomp_func_t f = recomp_lookup(va);
    if (!f) f = recomp_lookup_kernel(va);
    if (!f) recomp_icall_fail_log(va);
    else f();
}
#define D3DX_RELAY(relay, slot, target_va, target_fn) \
    void host_native_##relay(void) { if (MEM32(slot) == (target_va)) target_fn(); else d3dx_jump(slot); }
#if defined(JEU_PES3)
D3DX_RELAY(004034F5, 0x8E8144u, 0x004070B0u, host_native_004070B0)
D3DX_RELAY(00404783, 0x8E8184u, 0x004081C0u, host_native_004081C0)
D3DX_RELAY(00402F09, 0x8E8150u, 0x00406DB0u, host_native_00406DB0)
D3DX_RELAY(00402EE3, 0x8E813Cu, 0x00406E60u, host_native_00406E60)
D3DX_RELAY(0040336C, 0x8E8140u, 0x00407000u, host_native_00407000)
#elif defined(JEU_PES4)
D3DX_RELAY(008FEA97, 0xACC99Cu, 0x00910260u, host_native_00910260)
D3DX_RELAY(008FFD2B, 0xACC9DCu, 0x00911370u, host_native_00911370)
D3DX_RELAY(008FE4AB, 0xACC9A8u, 0x0090FF60u, host_native_0090FF60)
D3DX_RELAY(008FE485, 0xACC994u, 0x00910010u, host_native_00910010)
D3DX_RELAY(008FE90E, 0xACC998u, 0x009101B0u, host_native_009101B0)
#else
D3DX_RELAY(008B24C3, 0xC3F86Cu, 0x008C3CE0u, host_native_008C3CE0)   /* D3DXMatrixMultiply */
D3DX_RELAY(008B3757, 0xC3F8ACu, 0x008C4DF0u, host_native_008C4DF0)   /* D3DXQuaternionMultiply */
D3DX_RELAY(008B1ED7, 0xC3F878u, 0x008C39E0u, host_native_008C39E0)   /* D3DXVec3TransformNormal */
D3DX_RELAY(008B1EB1, 0xC3F864u, 0x008C3A90u, host_native_008C3A90)   /* D3DXVec3Transform */
#endif

#if defined(NATIF_ENTIERS64)
/* ---- Entiers 64 bits (PES3, PES4) ----
 * Le jeu découpe ses vertex et ses textures à l'aide de rapports arrondis à n décimales, calculés
 * en 64 bits (sub_004661A0 et ses copies) : la puissance de 10 refaite en boucle et les divisions
 * de la bibliothèque C faisaient 8 % du code du jeu en match (profil sur PC). Les fonctions de la
 * bibliothèque retirent leurs quatre mots d'arguments ; celle du jeu est en cdecl. */
static inline uint64_t arg64(uint32_t a) { return (uint64_t)MEM32(a + 4) << 32 | MEM32(a); }
static inline void rend64(uint64_t v) { g_eax = (uint32_t)v; g_edx = (uint32_t)(v >> 32); }

/* __allmul : produit modulo 2^64 ; ecx = mot bas du second facteur, comme l'originale. */
void host_native_0043D330(void) {
    uint32_t e = g_esp;
    rend64(arg64(e + 4) * arg64(e + 12));
    g_ecx = MEM32(e + 12);
    g_esp = e + 20;
}
#if defined(NATIF_PES3)
/* sub_0045F660(base, exposant) : base^exposant modulo 2^64 (l'originale boucle sans fin pour 1). */
void host_native_0045F660(void) {
    uint64_t b = arg64(g_esp + 4), n = arg64(g_esp + 12), r = 1;
    if (n) g_ecx = 0;
    for (; n; n >>= 1, b *= b) if (n & 1) r *= b;
    rend64(r);
    g_esp += 4;
}
#endif
/* __aulldiv : quotient non signé (diviseur non nul : x86 s'arrêterait sur une exception). */
void host_native_008569A0(void) {
    uint32_t e = g_esp;
    uint64_t a = arg64(e + 4), d = arg64(e + 12);
    rend64(a >> 32 | d >> 32 ? a / d : (uint32_t)a / (uint32_t)d);
    g_esp = e + 20;
}
/* __aulldvrm : quotient dans edx:eax, reste dans ebx:ecx. */
void host_native_004481C0(void) {
    uint32_t e = g_esp;
    uint64_t a = arg64(e + 4), d = arg64(e + 12);
    uint64_t q = a >> 32 | d >> 32 ? a / d : (uint32_t)a / (uint32_t)d, r = a - q * d;
    rend64(q);
    g_ecx = (uint32_t)r;
    g_ebx = (uint32_t)(r >> 32);
    g_esp = e + 20;
}
#endif

/* ---- Conversions de textures au chargement (brefs arrêts du match) ----
 * Les textures du jeu sont stockées au format de la PS2 et converties par le thread du jeu
 * quand une scène change : ces deux fonctions faisaient 20 % du temps des images longues du
 * match (profil du 1er décembre 2026, docs/portage-vita.md). */

/* sub_0042F740 : remet en lignes une texture 8 bits stockée par blocs de 16 x 16.
 * Entrée : esi = largeur, ecx = hauteur ; pile (cdecl) : destination, source. Chaque bloc
 * est lu par groupes de 64 octets (2 lignes de 32 de la source) ; la table ORDRE_BLOCS
 * (2 x 64 octets, selon la parité du groupe) donne la place de chaque octet dans le bloc :
 * ligne (4 bits hauts, parmi les 4 lignes du groupe) et colonne (4 bits bas).
 * Sortie comme l'original : eax = groupes par bloc, ecx = blocs par ligne, edx = lignes de
 * blocs (ecx et edx inchangés s'il n'y a aucune ligne de blocs) ; ebx, ebp, esi, edi conservés. */
/* Temps passé dans les deux conversions (journal, avec la mémoire : host_native_report). */
static uint64_t s_tex_ticks[2], s_tex_octets[2];
static uint32_t s_tex_appels[2];
void host_native_report(void) {
    double f = 1000.0 / (double)host_os_perf_frequency();
    host_log("  [textures] conversions natives depuis le lancement : blocs 16 x 16 %u appels, %.0f Ko, %.1f ms ; "
             "palette %u appels, %.0f Ko, %.1f ms", s_tex_appels[0], (double)s_tex_octets[0] / 1024.0,
             (double)s_tex_ticks[0] * f, s_tex_appels[1], (double)s_tex_octets[1] / 1024.0, (double)s_tex_ticks[1] * f);
}

#if defined(NATIF_BLOCS)
void host_native_0042F740(void) {
    uint64_t t0 = host_os_perf_counter();
    int32_t W = (int32_t)g_esi, H = (int32_t)g_ecx;
    uint32_t dst = MEM32(g_esp + 4), src = MEM32(g_esp + 8);
    int32_t bw = (int32_t)((uint32_t)W + 15u) / 16, bh = (int32_t)((uint32_t)H + 15u) / 16;
    int32_t ng = H < 16 ? (int32_t)((uint32_t)H + 3u) / 4 : 4;
    /* Décalages des 64 octets d'un groupe, calculés une fois par appel : dans la source
     * (2 lignes de 32 octets, au pas 2 x largeur) et dans la destination (selon la table). */
    uint8_t T[128];
    uint32_t doff[2][64], soff[64];
    memcpy(T, G2H(ORDRE_BLOCS), sizeof T);
    for (uint32_t i = 0; i < 64; i++) {
        soff[i] = (i & 31u) + 2u * (i >> 5) * (uint32_t)W;
        for (int p = 0; p < 2; p++) doff[p][i] = (uint32_t)(T[p * 64 + i] >> 4) * (uint32_t)W + (T[p * 64 + i] & 15u);
    }
    for (int32_t by = 0; by < bh; by++)
        for (int32_t bx = 0; bx < bw; bx++)
            for (int32_t j = 0; j < ng; j++) {
                uint32_t srow = (uint32_t)by * 8u + 2u * (uint32_t)j, y0 = (uint32_t)by * 16u + 4u * (uint32_t)j;
                uint32_t x0 = (uint32_t)bx * 16u;
                /* Hôte 32 bits : l'arithmétique des pointeurs boucle sur 4 Go comme les adresses du jeu. */
                const uint8_t *s = (const uint8_t *)G2H(src + 2u * (srow * (uint32_t)W + x0));
                uint8_t *d = (uint8_t *)G2H(dst + x0 + y0 * (uint32_t)W);
                const uint32_t *o = doff[j & 1];
                for (uint32_t i = 0; i < 64; i++) d[o[i]] = s[soff[i]];
            }
    g_eax = (uint32_t)ng;
    if (bh > 0) { g_edx = (uint32_t)bh; g_ecx = bw > 0 ? (uint32_t)bw : 0; }
    else g_edx = 0;
    /* Comme la traduction (fonction sans cadre de pile) : ebp repart de g_seh_ebp. */
    g_ebp = g_seh_ebp;
    g_esp += 4;
    s_tex_appels[0]++;
    if (bw > 0 && bh > 0 && ng > 0) s_tex_octets[0] += (uint64_t)bw * (uint64_t)bh * 64u * (uint64_t)ng;
    s_tex_ticks[0] += host_os_perf_counter() - t0;
}
#endif

/* sub_0042C360 : convertit une texture 8 bits à palette en 32 bits.
 * Pile (cdecl) : rectangle verrouillé {pas, pixels}, source, largeur, lignes, pas de la
 * source, palette d'origine. La palette de 256 couleurs est préparée par la fonction
 * traduite sub_0042B9A0 (ordre PS2 des couleurs, alpha doublé) dans la pile, comme le fait
 * l'original ; seule la boucle de conversion est écrite ici. Registres et pile laissés comme
 * par l'original. */
void sub_0042B9A0(void);
void host_native_0042C360(void) {
    uint64_t t0 = host_os_perf_counter();
    uint32_t e = g_esp, esi0 = g_esi, edi0 = g_edi;
    MEM32(e - 0x404u) = esi0;                 /* push esi */
    MEM32(e - 0x408u) = edi0;                 /* push edi */
    g_esi = MEM32(e + 0x18u);                 /* palette d'origine */
    g_edx = e - 0x400u;                       /* palette convertie, dans la pile */
    g_esp = e - 0x40Cu;
    MEM32(g_esp) = RETOUR_PALETTE;            /* adresse de retour de l'appel */
    sub_0042B9A0();
    uint32_t lr = MEM32(e + 4u), src = MEM32(e + 8u), bits = MEM32(lr + 4u);
    int32_t w = (int32_t)MEM32(e + 0xCu), rows = (int32_t)MEM32(e + 0x10u);
    uint32_t eax = (uint32_t)rows;
    if (rows > 0) {
        MEM32(e - 0x40Cu) = g_ebx;            /* push ebx */
        MEM32(e - 0x410u) = g_ebp;            /* push ebp */
        uint32_t pal[256], spitch = MEM32(e + 0x14u);
        memcpy(pal, G2H(e - 0x400u), sizeof pal);
        for (int32_t r = 0; r < rows; r++) {
            const uint8_t *s = (const uint8_t *)G2H(src);
            uint8_t *d = (uint8_t *)G2H(bits);
            if (!((uintptr_t)d & 3u)) {
                uint32_t *d4 = (uint32_t *)d;
                for (int32_t x = 0; x < w; x++) d4[x] = pal[s[x]];
            } else {
                for (int32_t x = 0; x < w; x++) { uint32_t v = pal[s[x]]; memcpy(d + 4u * (uint32_t)x, &v, 4); }
            }
            src += spitch;
            bits += MEM32(lr);
        }
        eax = spitch;
        if (w > 0) s_tex_octets[1] += (uint64_t)w * (uint64_t)rows;
    }
    g_eax = eax; g_ecx = bits; g_edx = src;
    g_esi = esi0; g_edi = edi0;
    g_esp = e + 4u;
    s_tex_appels[1]++;
    s_tex_ticks[1] += host_os_perf_counter() - t0;
}

#if defined(NATIF_PALETTE)
/* sub_0041F400 : prépare une palette de 256 couleurs (esi : palette d'origine, edx : sortie).
 * Ordre PS2 des couleurs (table ORDRE_PALETTE), rouge et bleu échangés, alpha doublé (255 au plus). */
static inline uint32_t couleur_ps2(uint32_t c) {
    uint32_t a = c >> 24 << 1;
    return (a > 255u ? 255u : a) << 24 | (c & 0xFFu) << 16 | (c & 0xFF00u) | (c >> 16 & 0xFFu);
}
void host_native_0041F400(void) {
    uint32_t src[256], dst[256], c = 0;
    uint8_t ordre[256];
    memcpy(src, G2H(g_esi), sizeof src);
    memcpy(ordre, G2H(ORDRE_PALETTE), sizeof ordre);
    for (int i = 0; i < 256; i++) { c = src[ordre[i]]; dst[i] = couleur_ps2(c); }
    memcpy(G2H(g_edx), dst, sizeof dst);
    g_eax = dst[255];
    g_ecx = c;                                  /* l'original y laisse la dernière couleur lue */
    g_edx += 8u + sizeof dst;
    g_esp += 4u;
}
#endif /* NATIF_PALETTE */

#if defined(NATIF_PES3)
/* sub_0041FFA0 : convertit une texture à 16 couleurs (deux pixels par octet, poids faibles
 * d'abord) en 32 bits. Mêmes arguments que la conversion à 256 couleurs ; un nombre impair de
 * pixels est arrondi au nombre pair suivant, comme dans l'original. */
void host_native_0041FFA0(void) {
    uint64_t t0 = host_os_perf_counter();
    uint32_t e = g_esp, pal[16], paire[256][2];
    uint32_t lr = MEM32(e + 4u), src = MEM32(e + 8u), spitch = MEM32(e + 0x14u), bits = MEM32(lr + 4u);
    int32_t n = ((int32_t)MEM32(e + 0xCu) + 1) >> 1, rows = (int32_t)MEM32(e + 0x10u);
    memcpy(pal, G2H(MEM32(e + 0x18u)), sizeof pal);
    for (int i = 0; i < 16; i++) pal[i] = couleur_ps2(pal[i]);
    for (int i = 0; i < 256; i++) { paire[i][0] = pal[i & 15]; paire[i][1] = pal[i >> 4]; }
    for (int32_t y = 0; y < rows; y++) {
        const uint8_t *p = (const uint8_t *)G2H(src);
        uint8_t *d = (uint8_t *)G2H(bits);
        for (int32_t x = 0; x < n; x++) memcpy(d + 8u * (uint32_t)x, paire[p[x]], 8);
        src += spitch;
        bits += MEM32(lr);
    }
    g_eax = rows > 0 ? 0u : (uint32_t)rows;
    g_ecx = rows > 0 ? MEM32(lr) : pal[15];
    g_edx = (uint32_t)n;
    g_esp = e + 4u;
    if (rows > 0 && n > 0) s_tex_octets[1] += (uint64_t)n * (uint64_t)rows;
    s_tex_appels[1]++;
    s_tex_ticks[1] += host_os_perf_counter() - t0;
}

#endif /* NATIF_PES3 */

#if defined(NATIF_NOMS)
/* ---- Noms sur les maillots ----
 * À chaque joueur qui entre en scène, le jeu écrit son nom sur son maillot, lettre par lettre et
 * pour chaque taille de la texture (0x50F480) : 40 % du calcul des arrêts de 0,7 s du match (profil du
 * 22 décembre 2026). patch_c_pes3.py appelle ces deux fonctions à la place des boucles ; sur PC,
 * PES5_NATIVE_TEST=1 les compare à la traduction sur les vrais noms (host_noms_fin).
 * PES4 fait de même (sub_008D1700, sub_008D1B10, sub_008D1C10 ; patch_c_pes4.py), à deux détails près :
 * la palette est lue sur place, et une lettre de taille impaire est dessinée en entier. */
static inline int32_t moitie(int32_t v) { return v / 2; }           /* cdq ; sub ; sar 1 */

/* sub_00843DB0 : recopie une lettre en la tournant. Chaque pixel de la lettre (16 couleurs, 0 =
 * vide) passe par la matrice NOM_MATRICE, puis son alpha est réparti sur les quatre pixels voisins
 * de l'image 8 bits `dest`. e, b : esp et ebp de la fonction traduite à l'entrée de la boucle. */
static void lettre_tournee(uint32_t e, uint32_t b, uint8_t *dest) {
    uint32_t rect = MEM32(b + 0x1Cu);
    int32_t x0 = SMEM16(rect), y0 = SMEM16(rect + 2u), w = SMEM16(rect + 4u), h = SMEM16(rect + 6u);
    int32_t dx0 = SMEM16(b + 0xCu), dy0 = SMEM16(b + 0x10u), W = SMEM32(b + 0x14u), H = SMEM32(b + 0x18u);
    int32_t pas = moitie(SMEM32(e + 0x44u)), w2 = moitie(w), h2 = moitie(h);
    const uint8_t *tex = (const uint8_t *)G2H(MEM32(e + 0x4Cu));
    uint8_t alpha[16];
    float m[16];
#if defined(JEU_PES4)
    const uint32_t palette = MEM32(e + 0x2Cu);
    const int32_t fin_x = w - w2, fin_y = h - h2;
#else
    const uint32_t palette = e + 0x90u;
    const int32_t fin_x = w2, fin_y = h2;
#endif
    for (uint32_t i = 0; i < 16; i++) alpha[i] = MEM8(palette + 4u * i + 3u);
    LOADF(m, NOM_MATRICE, 16);
    for (int32_t cy = -h2; cy < fin_y; cy++) {
        float yx = (float)cy * m[4], yy = (float)cy * m[5];
        float zx = 0.0f * m[8] + 1.0f * m[12], zy = 0.0f * m[9] + 1.0f * m[13];
        int32_t ligne = (y0 + cy + h2) * pas;
        for (int32_t cx = -w2; cx < fin_x; cx++) {
            int32_t col = x0 + w2 + cx;
            uint8_t o = tex[ligne + moitie(col)];
            uint32_t idx = col % 2 ? o >> 4 : o & 15u;
            if (!idx) continue;
            double a = alpha[idx];
            float px = ((float)cx * m[0] + yx) + zx, py = ((float)cx * m[1] + yy) + zy;
            double fx = fast_floor(px), fy = fast_floor(py);
            int32_t ix = (int32_t)fx, iy = (int32_t)fy;
            double tx = RECOMP_FP_PC((double)px - fx), ty = RECOMP_FP_PC((double)py - fy);
            int32_t X0 = dx0 + ix + w2, Y0 = dy0 + iy + h2;
            for (int j = 0; j < 2; j++) {
                int32_t Y = Y0 + j;
                if (Y < 0 || Y >= H) continue;
                for (int i = 0; i < 2; i++) {
                    int32_t X = X0 + i;
                    if (X < 0 || X >= W) continue;
                    double v = i ? tx : RECOMP_FP_PC(1.0 - tx);
                    v = RECOMP_FP_PC(v * (j ? ty : RECOMP_FP_PC(1.0 - ty)));
                    v = RECOMP_FP_PC(v * a);
                    uint8_t *d = dest + (uint32_t)(Y * W + X);
                    v = RECOMP_FP_PC(v + (double)*d);
                    *d = v < 256.0 ? (uint8_t)(int32_t)v : 255u;
                }
            }
        }
    }
}
/* sub_00844120 : range l'image 8 bits (w x h) dans la texture à 16 couleurs, chaque pixel prenant
 * la première couleur de la palette au moins aussi opaque. e : esp après les quatre « push ». */
#if defined(JEU_PES4)
#define TEX_ARGS     (e + 0x20u)       /* destination, texture, image, largeur, hauteur */
#define TEX_PALETTE  MEM32(e + 0x18u)
#else
#define TEX_ARGS     (e + 0x5Cu)
#define TEX_PALETTE  (e + 0x18u)
#endif
static void image_en_16_couleurs(uint32_t e, uint8_t *dest) {
    const uint8_t *s = (const uint8_t *)G2H(MEM32(TEX_ARGS + 8u));
    int32_t w = SMEM32(TEX_ARGS + 12u), h = SMEM32(TEX_ARGS + 16u);
    const uint32_t palette = TEX_PALETTE;
    uint8_t rang[256];
    for (int v = 0, c = 0; v < 256; v++) {
        for (c = 0; c < 15 && MEM8(palette + 4u * (uint32_t)c + 3u) < v; c++) {}
        rang[v] = (uint8_t)c;
    }
    for (int32_t y = 0; y < h; y++, s += w) {
        uint8_t *d = dest + (uint32_t)(moitie(w) * y);
        int32_t x = 0;
        for (; x + 1 < w; x += 2) d[x >> 1] = (uint8_t)(rang[s[x]] | rang[s[x + 1]] << 4);
        if (x < w) d[x >> 1] = (uint8_t)((d[x >> 1] & 0xF0u) | rang[s[x]]);
    }
}
#if defined(__vita__)
int host_nom_lettre(uint32_t e, uint32_t b) { lettre_tournee(e, b, (uint8_t *)G2H(MEM32(b + 0x24u))); return 1; }
int host_nom_texture(uint32_t e) { image_en_16_couleurs(e, (uint8_t *)G2H(MEM32(TEX_ARGS))); return 1; }
void host_noms_fin(void) {}
#else
/* PC : la version native sert aussi ; en test, elle travaille sur une copie, la traduction fait le
 * vrai dessin, et host_noms_fin compare les deux à la sortie de la boucle. */
static struct { uint8_t *copie; const uint8_t *vrai; size_t n, place; int nature, appels[2], ecarts; } s_nom;
static uint8_t *nom_cible(uint32_t va, size_t n, int nature) {
    static int test = -1;
    if (test < 0) { const char *v = getenv("PES5_NATIVE_TEST"); test = v && *v == '1'; }
    s_nom.copie = NULL;
    if (!test) return (uint8_t *)G2H(va);
    static uint8_t *tampon;
    if (n > s_nom.place) { tampon = realloc(tampon, n); s_nom.place = n; }
    s_nom.copie = tampon; s_nom.vrai = (const uint8_t *)G2H(va); s_nom.n = n; s_nom.nature = nature;
    memcpy(tampon, s_nom.vrai, n);
    return tampon;
}
int host_nom_lettre(uint32_t e, uint32_t b) {
    lettre_tournee(e, b, nom_cible(MEM32(b + 0x24u), (size_t)MEM32(b + 0x14u) * MEM32(b + 0x18u), 0));
    return !s_nom.copie;
}
int host_nom_texture(uint32_t e) {
    image_en_16_couleurs(e, nom_cible(MEM32(TEX_ARGS), (size_t)(MEM32(TEX_ARGS + 12u) + 1u) / 2u * MEM32(TEX_ARGS + 16u), 1));
    return !s_nom.copie;
}
void host_noms_fin(void) {
    if (!s_nom.copie) return;
    size_t i = 0;
    while (i < s_nom.n && s_nom.copie[i] == s_nom.vrai[i]) i++;
    if (i < s_nom.n && s_nom.ecarts++ < 12)
        host_log("  noms des maillots, %s : écart à l'octet %u sur %u (traduit %02X, natif %02X)",
                 s_nom.nature ? "texture" : "lettre", (unsigned)i, (unsigned)s_nom.n, s_nom.vrai[i], s_nom.copie[i]);
    s_nom.copie = NULL;
    int t = ++s_nom.appels[s_nom.nature];
    if (s_nom.nature && t % 50 == 0)
        host_log("Noms des maillots : %d lettres et %d textures comparées, %d écart(s)", s_nom.appels[0], t, s_nom.ecarts);
}
#endif

#endif /* NATIF_NOMS */

#if defined(NATIF_PES3)
/* ---- Moteur 3D ----
 * sub_00416EB0 : une boîte est-elle hors champ ? eax : objet, avec les deux coins opposés de la
 * boîte en +4 et +0x10 (3 flottants chacun) ; argument (cdecl) : sa matrice. Les huit coins passent
 * par matrice x caméra (sub_00424BA0) puis sont divisés par w ; la boîte est hors champ si tous sont
 * du même côté d'un des plans x, y ou z = -1 ou 1. 8 % du code du jeu en match (22 décembre 2026). */
void sub_00424BA0(void);
void host_native_00416EB0(void) {
    uint32_t e = g_esp, obj = g_eax;
    float a[16], c[16], m[16], bo[2][3];
    g_esp = e - 0x200u;                         /* sous la pile de l'original */
    MEM32(g_esp) = 0x00416EC6u;                 /* adresse de retour de l'appel */
    sub_00424BA0();
    LOADF(c, g_eax, 16);
    LOADF(a, MEM32(e + 4u), 16);
#if defined(__ARM_NEON__)
    if (s_neon < 0) neon_check();
    if (s_neon) mat_mul_neon(m, a, c); else
#endif
    mat_mul_scalar(m, a, c);
    LOADF(bo[0], obj + 4u, 3);
    LOADF(bo[1], obj + 0x10u, 3);
    /* bit i : tous les coins vérifient x <= -1, x >= 1, y <= -1, y >= 1, z <= -1, z >= 1 (ou NaN) */
    uint32_t hors = 63u;
    static const uint8_t COIN[8] = {0, 1, 3, 2, 6, 7, 5, 4};        /* ordre de l'original : x, y, z */
    for (int k = 0; k < 8; k++) {
        float v[3] = {bo[COIN[k] & 1][0], bo[COIN[k] >> 1 & 1][1], bo[COIN[k] >> 2][2]}, r[4];
        for (int j = 0; j < 4; j++) r[j] = (v[0] * m[j] + v[1] * m[4 + j]) + (v[2] * m[8 + j] + 1.0f * m[12 + j]);
        double q = RECOMP_FP_PC(1.0 / (double)r[3]);
        float inv = (float)q;
        float x = (float)RECOMP_FP_PC((k ? (double)inv : q) * (double)r[0]);
        float y = (float)RECOMP_FP_PC((double)inv * (double)r[1]);
        float z = (float)RECOMP_FP_PC((double)inv * (double)r[2]);
        if (inv < 0.0f) { x = -x; y = -y; z = -z; }
        if (x > -1.0f) hors &= ~1u;
        if (x < 1.0f) hors &= ~2u;
        if (y > -1.0f) hors &= ~4u;
        if (y < 1.0f) hors &= ~8u;
        if (z > -1.0f) hors &= ~16u;
        if (z < 1.0f) hors &= ~32u;
    }
    g_eax = hors != 0;
    g_ecx = hors & 1u;                          /* comme l'original : verdicts des plans x */
    g_edx = hors >> 1 & 1u;
    g_esp = e + 4u;
}
#endif /* NATIF_PES3 */

#if defined(NATIF_MOTEUR3D)
/* ---- Moteur 3D : fonctions appelées pour chaque objet ou chaque sprite ----
 * Au profil d'un match en 16/9 (7 décembre 2026), le fil du jeu passe 4 à 5 % de son temps
 * dans chacune ; le 16/9 montre plus d'objets, donc les appelle plus souvent. */

/* sub_00426C00 : test de visibilité d'un objet, version SSE (le jeu la choisit en 0x426E90
 * et l'appelle par le pointeur 0xB12C24 ; ses appelants ne relisent pas les registres SSE).
 * Argument (cdecl) : l'objet, avec en +4 le nombre de coins (16 bits) et à partir de +8 les
 * coins (4 flottants chacun). Chaque coin passe par la matrice VIS_MATRICE (ligne x matrice) ;
 * pour x, y et z, le bit i du résultat vaut 1 si tous les coins sont du même côté hors du
 * plan (coordonnée < -w, ou > w). Mêmes opérations, dans le même ordre (diagonale d'abord),
 * en simple précision, avec les constantes du jeu (VIS_CONSTANTES, 64 octets) : résultat identique
 * à la traduction. Sortie comme l'original : eax = masque ; ecx = nombre de coins et edx = fin
 * des coins (sans coin : ecx = 0 et edx = septième mot de la matrice). */
void host_native_00426C00(void) {
    uint32_t e = g_esp, obj = MEM32(e + 4), n = MEM16(obj + 4);
    float m[16], c50[4], c60[4], col[4][4];
    uint32_t c70[4], m6[4], m7[4];
    LOADF(m, VIS_MATRICE, 16);
    LOADF(c50, VIS_CONSTANTES, 4);
    LOADF(c60, VIS_CONSTANTES + 0x10u, 4);
    memcpy(c70, G2H(VIS_CONSTANTES + 0x20u), 16);
    memcpy(m6, G2H(VIS_CONSTANTES + 0x30u), 16);
    memcpy(m7, m6, 16);
    for (int k = 0; k < 4; k++)
        for (int j = 0; j < 4; j++) col[k][j] = m[4 * ((j + k) & 3) + j];
    if (n) {
        const uint8_t *p = (const uint8_t *)G2H(obj + 8u);
        for (uint32_t i = 0; i < n; i++, p += 16) {
            float v[4], r[4];
            memcpy(v, p, 16);
            for (int j = 0; j < 4; j++) {
                float t = col[0][j] * v[j];
                t = t + col[1][j] * v[(j + 1) & 3];
                t = t + col[2][j] * v[(j + 2) & 3];
                r[j] = t + v[(j + 3) & 3] * col[3][j];
            }
            float w = r[3];
            for (int j = 0; j < 4; j++) {
                uint32_t u;
                float a;
                memcpy(&u, &r[j], 4);
                u &= c70[j];
                memcpy(&a, &u, 4);
                float bas = c60[j] * w, haut = c50[j] * w;
                if (bas <= a) m6[j] = 0;                    /* cmpnleps : vrai si non (bas <= a) */
                if (!(haut < a)) m7[j] = 0;                 /* cmpltps */
            }
        }
        g_ecx = n;
        g_edx = obj + 8u + 16u * n;
    } else {
        g_ecx = 0;
        g_edx = MEM32(VIS_MATRICE + 24u);                   /* dernier mot de la matrice lu par l'original */
    }
    uint32_t mask = 0;
    for (int j = 0; j < 4; j++) mask |= ((m6[j] | m7[j]) >> 31) << j;
    g_eax = mask;
    g_esp = e + 4u;
}

/* sub_004195F0 : décode un nombre en virgule fixe (coordonnées compactées des sprites et du
 * texte, par 0x419660 et 0x419690). Entrée : eax = n, esi = diviseur, [esp+4] = valeur.
 * q = (10^n x valeur + esi / 2) / esi ; st(0) reçoit reste(q / 10^n) / 10^n + quotient,
 * chaque entier lu comme non signé (fild, puis + 2^32 s'il est négatif), chaque opération
 * arrondie selon le mot de contrôle x87 (RECOMP_FP_PC). Les divisions sont faites en 32 bits :
 * edx vaut 0 avant chacune (la traduction passait par une division 64 bits). Sortie comme
 * l'original : eax = quotient, ecx = 10^n, edx = reste, [esp+4] = quotient. */
void host_native_004195F0(void) {
    uint32_t n = g_eax, d = g_esi, e = g_esp, p;
    if (n == 0) p = 1;
    else if (n == 1 || n >= 32) p = 0;      /* 2^32 tours de boucle, ou 10^n multiple de 2^32 */
    else { p = 10; for (uint32_t k = n - 1; k; k--) p *= 10; }
    uint32_t a = p * MEM32(e + 4u) + (d >> 1), q, q2, r2;
    if (d && p) {
        q = a / d;
        q2 = q / p;
        r2 = q % p;
    } else {                                /* division par zéro : même calcul que la traduction */
        volatile uint64_t va = a, vd = d, vp = p;
        q = (uint32_t)(va / vd);
        q2 = (uint32_t)((uint64_t)q / vp);
        r2 = (uint32_t)((uint64_t)q % vp);
    }
    MEM32(e + 4u) = q2;
    double un = (double)MEMF(DEUX_PUISSANCE_32);   /* 2^32 */
    double fr = (double)(int32_t)r2, fp = (double)(int32_t)p, fq = (double)(int32_t)q2;
    if ((int32_t)r2 < 0) fr = RECOMP_FP_PC(fr + un);
    if ((int32_t)p < 0) fp = RECOMP_FP_PC(fp + un);
    double t = RECOMP_FP_PC(fr / fp);
    if ((int32_t)q2 < 0) fq = RECOMP_FP_PC(fq + un);
    fp_push_(RECOMP_FP_PC(t + fq));
    g_eax = q2;
    g_ecx = p;
    g_edx = r2;
    g_esp = e + 4u;
}

#endif /* NATIF_MOTEUR3D */

#if defined(NATIF_PLACEMENT)
/* ---- Placement des joueurs ----
 * À chaque arrêt de jeu passé vite (faute, touche, corner, sortie de but), le jeu simule d'un coup jusqu'à
 * 1000 pas de match (sub_00745AA0, sub_00744530 et sub_00702640 de PES4 appellent sub_006C0F00 en
 * boucle) : les joueurs vont se placer pendant une seule image. Sur la Vita, chaque pas prenait 0,7 ms,
 * donc l'arrêt 0,7 s (profil_arrets.txt, 24 décembre 2026). 60 % du temps allait à des distances et à des
 * directions entre joueurs, réécrites ici ; le nombre de pas et les résultats ne changent pas. */

/* Partie entière d'un flottant comme _ftol2 (32 bits du bas). */
static __attribute__((noinline, cold)) uint32_t entier_large(double v) {
    int64_t r = v > -9223372036854775808.0 && v < 9223372036854775808.0 ? (int64_t)v : INT64_MIN;
    return (uint32_t)r;
}
/* L'instruction de conversion sature hors limites (ARM) ou rend 0x80000000 (PC) : un seul test entier
 * suffit, les comparaisons de flottants bloquent le Cortex-A9 plusieurs cycles. */
static inline uint32_t entier_f(float f) {
    int32_t i;
#if defined(__vita__)
    float t;
    __asm__("vcvt.s32.f32 %0, %1" : "=t"(t) : "t"(f));
    memcpy(&i, &t, 4);
#else
    i = __builtin_ia32_cvttss2si((__v4sf){f, 0.0f, 0.0f, 0.0f});
#endif
    return (uint32_t)i - 0x7FFFFFFFu > 1u ? (uint32_t)i : entier_large(f);
}
static inline uint32_t entier_d(double v) {
    return v > -2147483648.0 && v < 2147483648.0 ? (uint32_t)(int32_t)v : entier_large(v);
}
/* Entier de b - a, arrondi comme le x87 (simple précision imposée par Direct3D, ou double). Une valeur hors
 * de la plage des float donne le même entier que l'arrondi à exposant étendu : 0 ou 0x80000000_00000000. */
static inline uint32_t ecart(float b, float a, int simple) {
    return simple ? entier_f(b - a) : entier_d((double)b - (double)a);
}
static inline uint32_t distance2(uint32_t x1, uint32_t y1, uint32_t x2, uint32_t y2) {
    uint32_t dx = x1 - x2, dy = y1 - y2;
    return dx * dx + dy * dy;
}

/* sub_0068DDE0 : direction du vecteur (c, a) sur 16 bits, par une table d'arc tangente (257 mots). La
 * traduction complète, avec les registres laissés par l'original, sert aux valeurs immenses. */
static uint32_t direction_large(int32_t a, int32_t c, uint32_t *ecx, uint32_t *edx) {
    uint32_t o, d;
    if (c >= 0) {
        if (a >= 0) d = a > c;
        else { a = (int32_t)(0u - (uint32_t)a); d = (uint32_t)(a <= c) + 6u; }
    } else {
        c = (int32_t)(0u - (uint32_t)c);
        if (a >= 0) d = (uint32_t)(a <= c) + 2u;
        else { a = (int32_t)(0u - (uint32_t)a); d = (uint32_t)(a > c) + 4u; }
    }
    o = d;
    if (a > c) { d = (uint32_t)c; c = a; a = (int32_t)d; }
    if (c == 0) {
        if (a == 0) { *ecx = 0; *edx = d; return 0; }
        c = 1;
    }
    while (a > 0xFFFFFF) { a >>= 1; c >>= 1; }
    int64_t n = (int32_t)((uint32_t)a << 8);
    uint32_t q = (uint32_t)(n / c);
    *edx = (uint32_t)(n % c);
    *ecx = (uint32_t)c;
    uint32_t t = MEM16(TABLE_DIRECTION + 2u * q), s = (uint32_t)(int32_t)(int16_t)t;
    switch (o) {
    case 0: return s;
    case 1: *ecx = s; return 0x4000u - s;
    case 2: return s + 0x4000u;
    case 3: *edx = s; return 0x8000u - s;
    case 4: return s + 0x8000u;
    case 5: *ecx = s; return 0xC000u - s;
    case 6: return s + 0xC000u;
    default: return (0u - t) & 0xFFFFu;
    }
}
/* Même résultat pour des valeurs de moins de 65 536 : le quotient (256 au plus) est exact en simple
 * précision, bien plus rapide que la division entière, faite par logiciel sur le Cortex-A9. */
static inline uint32_t direction(uint32_t ua, uint32_t uc, const int16_t *table) {
    int32_t a = (int32_t)ua, c = (int32_t)uc;
    uint32_t na = a < 0 ? 0u - ua : ua, nc = c < 0 ? 0u - uc : uc, bas, haut, o, t;
    if ((na | nc) >= 0x10000u) { uint32_t e, d; return direction_large(a, c, &e, &d); }
    int plus = na > nc;
    if (plus) { bas = nc; haut = na; } else { bas = na; haut = nc; }
    if (!haut) return 0;
    if (c >= 0) o = a >= 0 ? (uint32_t)plus : 6u + (uint32_t)!plus;
    else o = a >= 0 ? 2u + (uint32_t)!plus : 4u + (uint32_t)plus;
    t = (uint32_t)(int32_t)table[(uint32_t)((float)(bas << 8) / (float)haut)];
    return (o & 1u ? (o + 1u) * 0x2000u - t : o * 0x2000u + t) & 0xFFFFu;
}
void host_native_005B5410(void) {                       /* (a, c), cdecl */
    uint32_t e = g_esp, ecx, edx;
    g_eax = direction_large(SMEM32(e + 4u), SMEM32(e + 8u), &ecx, &edx);
    g_ecx = ecx; g_edx = edx;
    g_esp = e + 4u;
}
/* sub_006B75E0 : direction de (x1, y1) vers (x2, y2), quatre flottants (cdecl). */
void host_native_00606860(void) {
    uint32_t e = g_esp, ecx, edx;
    const int simple = !(g_fp_control_word & 0x300u);
    uint32_t c = ecart(MEMF(e + 12u), MEMF(e + 4u), simple), a = 0u - ecart(MEMF(e + 16u), MEMF(e + 8u), simple);
    g_eax = direction_large((int32_t)a, (int32_t)c, &ecx, &edx);
    g_ecx = ecx; g_edx = edx;
    g_esp = e + 4u;
}
/* sub_006B7610 : carré de la distance entre deux points entiers (cdecl). */
void host_native_00643C40(void) {
    uint32_t e = g_esp, dx = MEM32(e + 4u) - MEM32(e + 12u), dy = MEM32(e + 8u) - MEM32(e + 16u);
    g_ecx = dx; g_edx = dx * dx;
    g_eax = dy * dy + dx * dx;
    g_esp = e + 4u;
}

/* sub_007471D0 : repères d'un joueur : direction et distance de sa cible (le ballon ou, en mode 2, le point
 * rendu par sub_006C01F0), des deux buts, puis de chaque autre joueur, et pour chaque équipe la liste
 * de ses joueurs du plus proche au plus lointain. En mode 0, les autres joueurs ne sont revus qu'un pas
 * sur 32. e : esp de la fonction traduite, après ses trois « push ». J : le joueur, ou sa copie en test.
 * Rend 0, sans rien écrire, si un numéro de joueur ou d'équipe sort de l'ordinaire. */
#define JOUEUR_TAILLE 0x278u
#define J16(o, v) do { uint16_t v_ = (uint16_t)(v); memcpy(J + (o), &v_, 2); } while (0)
#define J32(o, v) do { uint32_t v_ = (v); memcpy(J + (o), &v_, 4); } while (0)
static int joueur_reperes(uint32_t e, uint8_t *J) {
    const int simple = !(g_fp_control_word & 0x300u);
    const int16_t *table = (const int16_t *)G2H(TABLE_DIRECTION);
    uint32_t j = MEM32(e + 0x24u), mode = MEM8(e + 0x28u), id = MEM8(j), equipe = MEM8(j + 0x41u);
    float X = MEMF(j + 0x118u), Z = MEMF(j + 0x120u), cx, cz;
    int tous = mode != 0 || (MEM32(MEM32(MATCH_PAS) + 0x204u) & 31u) == (id & 31u);
    struct { float x, z; uint32_t id, place; } autre[22];
    int n = 0;
    if (tous)
        for (uint32_t t = 0; t < 2; t++) {
            uint32_t rang = 0;
            for (uint32_t k = 0, p = JOUEURS + (1u + 11u * t) * JOUEUR_TAILLE; k < 11; k++, p += JOUEUR_TAILLE) {
                if (!MEM8(MEM32(p + 4u) + 0x34u) || p == j) continue;
                uint32_t i = MEM8(p), q = MEM8(p + 0x41u);
                if (i > 22u || q > 1u) return 0;
                autre[n].x = MEMF(p + 0x118u); autre[n].z = MEMF(p + 0x120u);
                autre[n].id = i; autre[n].place = q * 11u + rang++;
                n++;
            }
        }
    uint32_t iX = entier_f(X), iZ = entier_f(Z);
    if (mode == 2u) { cx = MEMF(e + 0x14u); cz = MEMF(e + 0x10u); }
    else { uint32_t b = MEM32(BALLON); cx = MEMF(b + 0x10u); cz = MEMF(b + 0x18u); }
    uint32_t d = distance2(iX, iZ, entier_f(cx), entier_f(cz));
    double v = (double)(int32_t)d;
    if ((int32_t)d < 0) v = RECOMP_FP_PC(v + (double)MEMF(DEUX_PUISSANCE_32));
    v = sqrt((double)(float)v);
    J16(0x138u, direction(0u - ecart(cz, Z, simple), ecart(cx, X, simple), table));
    J32(0x13Cu, d);
    J32(0x238u, entier_d(RECOMP_FP_PC(v)));
    if (!tous && id != MEM8(MEM32(MATCH) + 2u * equipe + 0x5Bu)) return 1;

    double but = RECOMP_FP_PC((equipe ? -1.0 : 1.0) * (double)MEMF(LIGNE_DE_BUT));
    float b2 = (float)but, b1 = (float)-but;
    uint32_t vers0 = 0u - ecart(0.0f, Z, simple);
    J16(0x140u, direction(vers0, ecart(b1, X, simple), table));
    J32(0x144u, distance2(iX, iZ, entier_f(b1), 0));
    J16(0x148u, direction(vers0, ecart(b2, X, simple), table));
    J32(0x14Cu, distance2(iX, iZ, entier_f(b2), 0));
    if (!tous) return 1;

    uint8_t liste[22];
    uint32_t loin[23];
    memset(liste, 0xFF, sizeof liste);
    for (int k = 0; k < n; k++) {
        float x = autre[k].x, z = autre[k].z;
        uint32_t i = autre[k].id;
        liste[autre[k].place] = (uint8_t)i;
        J16(0x150u + 2u * i, direction(0u - ecart(z, Z, simple), ecart(x, X, simple), table));
        loin[i] = distance2(iX, iZ, entier_f(x), entier_f(z));
        J32(0x180u + 4u * i, loin[i]);
    }
    for (uint8_t *l = liste; l < liste + 22; l += 11) {
        int m = 0;
        uint32_t dist[11];
        while (m < 11 && l[m] != 0xFFu) { dist[m] = loin[l[m]]; m++; }
        for (int a = 0; a < m; a++) {                   /* même tri par échanges que l'original (égalités) */
            uint32_t da = dist[a];
            uint8_t ia = l[a];
            for (int b = a + 1; b < m; b++)
                if (da > dist[b]) {
                    uint32_t db = dist[b]; uint8_t ib = l[b];
                    dist[b] = da; l[b] = ia;
                    da = db; ia = ib;
                }
            l[a] = ia;
        }
    }
    memcpy(J + 0x1DCu, liste, 22);
    return 1;
}

/* sub_006DD710 : contacts entre joueurs, toutes les paires. Nombre de joueurs de suite, à partir de p et sur
 * n au plus, absents ou trop loin de celui de position `pos` (carré de la distance > 0x4840). */
static uint32_t joueurs_loin(uint32_t p, uint32_t pos, uint32_t n) {
    uint32_t x = entier_f(MEMF(pos)), z = entier_f(MEMF(pos + 8u)), k = 0;
    for (; k < n; k++, p += JOUEUR_TAILLE)
        if (MEM8(MEM32(p + 4u) + 0x34u) && MEM8(p + 0x95u) != 0xFFu &&
            distance2(x, z, entier_f(MEMF(p + 0x118u)), entier_f(MEMF(p + 0x120u))) <= 0x4840u) break;
    return k;
}

/* sub_0069BE60 : le trajet du ballon pendant ce pas, coupé en 128 points, contre un poteau, la barre, le
 * piquet de corner et un montant du filet. Rend 1 si la boîte du trajet, élargie de 2 unités, reste hors de
 * portée des quatre : aucun des 128 points ne peut les toucher et la boucle ne change rien. Sinon 0, et
 * la boucle traduite fait le calcul exact. */
static int hors_de_portee(float bas1, float haut1, float c1, float bas2, float haut2, float c2, float rayon2) {
    float d1 = bas1 - 2.0f > c1 ? bas1 - 2.0f - c1 : c1 > haut1 + 2.0f ? c1 - haut1 - 2.0f : 0.0f;
    float d2 = bas2 - 2.0f > c2 ? bas2 - 2.0f - c2 : c2 > haut2 + 2.0f ? c2 - haut2 - 2.0f : 0.0f;
    return d1 * d1 + d2 * d2 > rayon2 + 1.0f;
}
static int balle_libre(void) {
    uint32_t b = MEM32(BALLON);
    float bas[3], haut[3];
    for (uint32_t k = 0; k < 3; k++) {
        float u = MEMF(b + 0x10u + 4u * k), w = MEMF(b + 0x1Cu + 4u * k);
        if (!(fabsf(u) < 30000.0f && fabsf(w) < 30000.0f)) return 0;
        if (k != 1) {                                   /* x et z : valeurs absolues */
            int cote = (u < 0.0f) == (w < 0.0f);
            u = fabsf(u); w = fabsf(w);
            bas[k] = cote ? (u < w ? u : w) : 0.0f;
        } else bas[k] = u < w ? u : w;
        haut[k] = u < w ? w : u;
    }
    float r1 = MEMF(POTEAU_RAYON2), r3 = MEMF(PIQUET_RAYON2);
    return hors_de_portee(bas[0], haut[0], 13440.0f, bas[2], haut[2], 951.0f, r1) &&       /* poteau */
           hors_de_portee(bas[0], haut[0], 13440.0f, bas[1], haut[1], -640.0f, r1) &&      /* barre */
           hors_de_portee(bas[0], haut[0], 13465.0f, bas[2], haut[2], 8729.0f, r3) &&      /* piquet de corner */
           hors_de_portee(bas[0], haut[0], 14200.0f, bas[2], haut[2], 1112.0f, r1);        /* montant du filet */
}

#if defined(__vita__)
int host_joueur(uint32_t e) { return joueur_reperes(e, (uint8_t *)G2H(MEM32(e + 0x24u))); }
void host_joueur_fin(void) {}
uint32_t host_joueurs_loin(uint32_t p, uint32_t pos, uint32_t n) { return joueurs_loin(p, pos, n); }
void host_joueur_pres(uint32_t p) { (void)p; }
int host_balle_libre(void) { return balle_libre(); }
void host_balle_touche(void) {}
#else
/* PC : versions natives aussi ; avec PES5_NATIVE_TEST=1, la traduction fait tout le travail et chaque appel
 * réel est comparé : le joueur entier (632 octets), et l'absence de contact ou de poteau annoncée. */
static struct { uint8_t copie[JOUEUR_TAILLE]; uint32_t j, pres; int actif, balle, ecarts; unsigned n[3], sautes, libres, balles; } s_pl;
static int placement_test(void) {
    static int test = -1;
    if (test < 0) { const char *v = getenv("PES5_NATIVE_TEST"); test = v && *v == '1'; }
    return test;
}
static void placement_ecart(const char *quoi, uint32_t a, uint32_t b) {
    if (s_pl.ecarts++ < 12) host_log("  placement, %s : écart (%08X, %08X)", quoi, a, b);
}
int host_joueur(uint32_t e) {
    if (!placement_test()) return joueur_reperes(e, (uint8_t *)G2H(MEM32(e + 0x24u)));
    s_pl.j = MEM32(e + 0x24u);
    memcpy(s_pl.copie, G2H(s_pl.j), JOUEUR_TAILLE);
    s_pl.actif = joueur_reperes(e, s_pl.copie);
    uint32_t mode = MEM8(e + 0x28u);
    s_pl.n[mode < 2u ? mode : 2u]++;
    return 0;
}
void host_joueur_fin(void) {
    if (!s_pl.actif) return;
    s_pl.actif = 0;
    const uint8_t *vrai = (const uint8_t *)G2H(s_pl.j);
    for (uint32_t i = 0; i < JOUEUR_TAILLE; i++)
        if (vrai[i] != s_pl.copie[i]) { placement_ecart("repères du joueur, octet", s_pl.j, i); break; }
    unsigned t = s_pl.n[0] + s_pl.n[1] + s_pl.n[2];
    if (t >= 8192u && !(t & (t - 1u)))
        host_log("Placement : %u joueurs comparés (modes 0, 1, 2 : %u, %u, %u), %u paires éloignées, ballon libre %u fois"
                 " sur %u, %d écart(s)", t, s_pl.n[0], s_pl.n[1], s_pl.n[2], s_pl.sautes, s_pl.libres, s_pl.balles, s_pl.ecarts);
}
uint32_t host_joueurs_loin(uint32_t p, uint32_t pos, uint32_t n) {
    uint32_t k = joueurs_loin(p, pos, n);
    if (!placement_test()) return k;
    s_pl.pres = k ? p : 0;
    s_pl.sautes += k != 0;
    return 0;
}
void host_joueur_pres(uint32_t p) {
    if (s_pl.pres && s_pl.pres == p) placement_ecart("contact annoncé absent", p, 0);
}
int host_balle_libre(void) {
    int libre = balle_libre();
    if (!placement_test()) return libre;
    s_pl.balle = libre; s_pl.libres += (unsigned)libre; s_pl.balles++;
    return 0;
}
void host_balle_touche(void) {
    if (s_pl.balle) placement_ecart("poteau annoncé hors de portée", MEM32(MEM32(BALLON) + 0x10u), MEM32(MEM32(BALLON) + 0x18u));
    s_pl.balle = 0;
}
#endif
#endif /* NATIF_PLACEMENT */

#if !defined(__vita__)
void sub_0089F498(void);
void sub_008A6FBD(void);
void sub_008C3CE0(void);
void sub_008C39E0(void);
void sub_008C3A90(void);
void sub_008C4DF0(void);

static uint32_t s_rnd = 0x12345678u;
static uint32_t rnd32(void) { s_rnd = s_rnd * 1664525u + 1013904223u; return s_rnd ^ (s_rnd >> 15); }

static double test_value(int i) {
    static const double E[] = {0.0, -0.0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.5, 3.5, -0.25, -0.5, -0.75, -1.0, -1.5, -2.5, -3.5,
                               2147483647.0, 2147483647.5, 2147483648.0, -2147483648.0, -2147483648.5, -2147483649.0,
                               4294967296.5, 1e15, -1e15, 4503599627370495.5, 4503599627370496.0, 9.0e18, -9.0e18,
                               1e-300, -1e-300, 1e-45};
    int n = (int)(sizeof E / sizeof E[0]);
    if (i < n) return E[i];
    double m = (double)rnd32() / 4294967296.0;
    switch (rnd32() % 5) {
    case 0: return (m - 0.5) * 2.0;
    case 1: return (m - 0.5) * 2000.0;
    case 2: return (double)(int32_t)(rnd32() % 2001u) - 1000.0 + 0.5;
    case 3: return (m - 0.5) * 8.0e9;
    }
    return (m - 0.5) * 1.0e17;
}


/* Appelle une fonction stdcall à trois pointeurs (traduite ou native) sur des copies des
 * mêmes données ; renvoie 0 si les deux laissent la même mémoire et les mêmes registres. */
static int cmp_stdcall3(const char *name, void (*guest)(void), void (*native)(void), uint32_t base,
                        const uint32_t *init, uint32_t words, uint32_t a1, uint32_t a2, uint32_t a3) {
    uint32_t after[2][96], eax[2], esp[2];
    for (int k = 0; k < 2; k++) {
        for (uint32_t i = 0; i < words; i++) MEM32(base + 4u * i) = init[i];
        g_esp = base - 0x40u;
        MEM32(g_esp) = 0xFFFFFFF0u; MEM32(g_esp + 4) = a1; MEM32(g_esp + 8) = a2; MEM32(g_esp + 12) = a3;
        g_eax = 0x11111111u;
        (k ? native : guest)();
        for (uint32_t i = 0; i < words; i++) after[k][i] = MEM32(base + 4u * i);
        eax[k] = g_eax; esp[k] = g_esp;
    }
    if (!memcmp(after[0], after[1], 4u * words) && eax[0] == eax[1] && esp[0] == esp[1]) return 0;
    uint32_t i = 0;
    while (i < words && after[0][i] == after[1][i]) i++;
    host_log("  %s : écart au mot %u (traduit %08X, natif %08X), eax %08X/%08X, esp %08X/%08X", name, i,
             i < words ? after[0][i] : 0, i < words ? after[1][i] : 0, eax[0], eax[1], esp[0], esp[1]);
    return 1;
}

static uint32_t rnd_float_bits(void) {
    float f;
    switch (rnd32() % 4) {
    case 0: f = (float)((double)rnd32() / 4294967296.0 - 0.5) * 2.0f; break;
    case 1: f = (float)((double)rnd32() / 4294967296.0 - 0.5) * 2000.0f; break;
    case 2: f = (float)((int32_t)(rnd32() % 201u) - 100); break;
    default: f = (float)((double)rnd32() / 4294967296.0 - 0.5) * 1e-3f; break;
    }
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}

#if defined(NATIF_VEC4)
void sub_00407000(void);
#endif
#if defined(NATIF_ENTIERS64)
void sub_0043D330(void);
void sub_0045F660(void);
void sub_008569A0(void);
void sub_004481C0(void);
/* Entiers 64 bits : mêmes registres et mêmes arguments pour les deux versions. ecx n'est pas
 * comparé après __aulldiv, qui y laisse un calcul intermédiaire. */
static int test_entiers64(uint32_t e, int *n) {
    static const struct { const char *nom; void (*guest)(void), (*native)(void); int ecx; } F[] = {
        {"__allmul", sub_0043D330, host_native_0043D330, 1}, {"__aulldiv", sub_008569A0, host_native_008569A0, 0},
        {"__aulldvrm", sub_004481C0, host_native_004481C0, 1},
#if defined(NATIF_PES3)
        {"puissance", sub_0045F660, host_native_0045F660, 1},
#endif
    };
    int bad = 0;
    for (int it = 0; it < 50000 && bad < 12; it++) {
        uint32_t in[7], arg[4];
        for (int k = 0; k < 7; k++) in[k] = rnd32();
        for (int k = 0; k < 4; k++) arg[k] = rnd32() >> (rnd32() % 4u == 0 ? rnd32() % 32u : 0);
        if (it % 2) arg[1] = 0;                     /* souvent sur 32 bits, comme dans le jeu */
        if (it % 3) arg[3] = 0;
        for (int f = 0; f < (int)(sizeof F / sizeof F[0]); f++, (*n)++) {
            uint32_t w[4] = {arg[0], arg[1], arg[2], arg[3]}, r[2][8];
            if (f == 3) { w[2] = rnd32() % 24u; w[3] = 0; if (w[2] == 1) w[2] = 2; if (it % 4) { w[0] = 10; w[1] = 0; } }
            if ((f == 1 || f == 2) && !(w[2] | w[3])) w[2] = 1;
            for (int k = 0; k < 2; k++) {
                g_eax = in[0]; g_ecx = in[1]; g_edx = in[2]; g_ebx = in[3]; g_esi = in[4]; g_edi = in[5]; g_ebp = g_seh_ebp = in[6];
                g_esp = e; MEM32(e) = 0xFFFFFFF0u;
                for (uint32_t i = 0; i < 4; i++) MEM32(e + 4 + 4 * i) = w[i];
                (k ? F[f].native : F[f].guest)();
                uint32_t v[8] = {g_eax, g_edx, F[f].ecx ? g_ecx : 0, g_ebx, g_esi, g_edi, g_ebp, g_esp};
                memcpy(r[k], v, sizeof v);
            }
            if (!memcmp(r[0], r[1], sizeof r[0])) continue;
            bad++;
            host_log("  %s(%08X%08X, %08X%08X) : eax edx ecx ebx esi edi ebp esp traduit %08X %08X %08X %08X %08X %08X %08X %08X,"
                     " natif %08X %08X %08X %08X %08X %08X %08X %08X", F[f].nom, w[1], w[0], w[3], w[2],
                     r[0][0], r[0][1], r[0][2], r[0][3], r[0][4], r[0][5], r[0][6], r[0][7],
                     r[1][0], r[1][1], r[1][2], r[1][3], r[1][4], r[1][5], r[1][6], r[1][7]);
        }
    }
    return bad;
}
#endif

/* cas comparés par tour de test_d3dx */
#if defined(NATIF_VEC4)
#define N_D3DX 13
#else
#define N_D3DX 11
#endif
static int test_d3dx(uint32_t base) {
    int bad = 0;
    uint32_t init[96];
    for (int it = 0; it < 20000 && bad < 12; it++) {
        for (int i = 0; i < 96; i++) init[i] = rnd_float_bits();
        /* zones : A = base, B = base + 0x40, C = base + 0x80 (alignées sur 16), D = base + 0x104 (non alignée) */
        uint32_t A = base, B = base + 0x40, C = base + 0x80, Dm = base + 0x104;
        bad += cmp_stdcall3("D3DXMatrixMultiply", sub_008C3CE0, host_native_008C3CE0, base, init, 96, C, A, B);
        bad += cmp_stdcall3("D3DXMatrixMultiply (sortie = m1)", sub_008C3CE0, host_native_008C3CE0, base, init, 96, A, A, B);
        bad += cmp_stdcall3("D3DXMatrixMultiply (sortie = m2)", sub_008C3CE0, host_native_008C3CE0, base, init, 96, B, A, B);
        bad += cmp_stdcall3("D3DXVec3TransformNormal", sub_008C39E0, host_native_008C39E0, base, init, 96, C, A, B);
        bad += cmp_stdcall3("D3DXVec3TransformNormal (non alignée)", sub_008C39E0, host_native_008C39E0, base, init, 96, C, A, Dm);
        bad += cmp_stdcall3("D3DXVec3TransformNormal (sortie = v)", sub_008C39E0, host_native_008C39E0, base, init, 96, A, A, B);
        bad += cmp_stdcall3("D3DXVec3Transform", sub_008C3A90, host_native_008C3A90, base, init, 96, C, A, B);
        bad += cmp_stdcall3("D3DXVec3Transform (non alignée)", sub_008C3A90, host_native_008C3A90, base, init, 96, C, A, Dm);
        bad += cmp_stdcall3("D3DXVec3Transform (sortie = v)", sub_008C3A90, host_native_008C3A90, base, init, 96, A, A, B);
#if defined(NATIF_VEC4)
        bad += cmp_stdcall3("D3DXVec4Transform", sub_00407000, host_native_00407000, base, init, 96, C, A, B);
        bad += cmp_stdcall3("D3DXVec4Transform (non alignée, sortie = v)", sub_00407000, host_native_00407000, base, init, 96, A, A, Dm);
#endif
        bad += cmp_stdcall3("D3DXQuaternionMultiply", sub_008C4DF0, host_native_008C4DF0, base, init, 96, C, A, B);
        bad += cmp_stdcall3("D3DXQuaternionMultiply (sortie = q2)", sub_008C4DF0, host_native_008C4DF0, base, init, 96, B, A, B);
    }
    return bad;
}

/* Conversions de textures : chaque version (traduite, native) part des mêmes registres et du
 * même contenu d'une zone de 48 Ko (pile, arguments, données) ; on compare ensuite toute la
 * zone et les registres. Zone : pile en +0x700, rectangle verrouillé en +0x1000, palette
 * d'origine en +0x1100, source en +0x2000, destination en +0x4000. Les octets de
 * [libre_de, libre_a) sont ignorés : variables temporaires que la traduction laisse sous la
 * pile, et que la version native n'écrit pas (personne ne les relit). */
void sub_0042C360(void);
#define TZ 0xC000u
static uint8_t s_tz_init[TZ], s_tz_after[2][TZ];
static int cmp_tex(const char *name, void (*guest)(void), void (*native)(void), uint32_t z, const uint32_t in[7],
                   uint32_t libre_de, uint32_t libre_a) {
    uint32_t out[2][8];
    for (int k = 0; k < 2; k++) {
        memcpy(G2H(z), s_tz_init, TZ);
        g_eax = in[0]; g_ecx = in[1]; g_edx = in[2]; g_ebx = in[3]; g_esi = in[4]; g_edi = in[5]; g_ebp = g_seh_ebp = in[6];
        g_esp = z + 0x700u;
        (k ? native : guest)();
        memcpy(s_tz_after[k], G2H(z), TZ);
        memset(s_tz_after[k] + libre_de, 0, libre_a - libre_de);
        uint32_t r[8] = { g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi, g_ebp, g_esp };
        memcpy(out[k], r, sizeof r);
    }
    if (!memcmp(s_tz_after[0], s_tz_after[1], TZ) && !memcmp(out[0], out[1], sizeof out[0])) return 0;
    uint32_t i = 0;
    while (i < TZ && s_tz_after[0][i] == s_tz_after[1][i]) i++;
    host_log("  %s : écart à l'octet 0x%X de la zone (traduit %02X, natif %02X) ; registres eax ecx edx ebx esi edi ebp esp :"
             " traduit %08X %08X %08X %08X %08X %08X %08X %08X, natif %08X %08X %08X %08X %08X %08X %08X %08X", name, i,
             i < TZ ? s_tz_after[0][i] : 0, i < TZ ? s_tz_after[1][i] : 0,
             out[0][0], out[0][1], out[0][2], out[0][3], out[0][4], out[0][5], out[0][6], out[0][7],
             out[1][0], out[1][1], out[1][2], out[1][3], out[1][4], out[1][5], out[1][6], out[1][7]);
    return 1;
}
void sub_0042F740(void);
void sub_0041F400(void);
void sub_0041FFA0(void);
static int test_textures(uint32_t z, int *n) {
    int bad = 0;
    for (int it = 0; it < 3000 && bad < 12; it++) {
        for (uint32_t i = 0; i < TZ; i += 4) { uint32_t v = rnd32(); memcpy(s_tz_init + i, &v, 4); }
        uint32_t in[7];
        for (int k = 0; k < 7; k++) in[k] = rnd32();
        uint32_t *args = (uint32_t *)(s_tz_init + 0x700);
        args[0] = 0xFFFFFFF0u;                              /* adresse de retour */
        /* sub_0042F740 : largeur et hauteur de 1 à 64, souvent des multiples de 16 ;
         * parfois nulles ou négatives (aucun bloc). */
        uint32_t r = rnd32();
        int32_t W = (r & 3) ? (int32_t)(16u * (1u + (r >> 2) % 4u)) : (int32_t)(1u + (r >> 2) % 64u);
        int32_t H = (int32_t)(1u + (r >> 10) % 64u);
        if (it % 97 == 0) W = -(int32_t)(r % 20u);
        if (it % 89 == 0) H = -(int32_t)(r % 20u);
        in[4] = (uint32_t)W; in[1] = (uint32_t)H;
        args[1] = z + 0x4000u; args[2] = z + 0x2000u;
#if defined(NATIF_BLOCS)
        bad += cmp_tex("sub_0042F740 (texture par blocs de 16 x 16)", sub_0042F740, host_native_0042F740, z, in,
                       0x700u - 0x40u, 0x700u);
        (*n)++;
#endif
        /* sub_0042C360 : largeur de 0 à 64, 0 à 16 lignes, pas de la destination >= 4 x largeur. */
        r = rnd32();
        int32_t w = (int32_t)(r % 65u), rows = (int32_t)((r >> 8) % 17u);
        if (it % 61 == 0) rows = -(int32_t)(r % 5u);
        uint32_t dpitch = 4u * (uint32_t)(w > 0 ? w : 0) + 4u * ((r >> 16) % 5u), spitch = (uint32_t)(w > 0 ? w : 0) + (r >> 20) % 9u;
        uint32_t *lr = (uint32_t *)(s_tz_init + 0x1000);
        lr[0] = dpitch; lr[1] = z + 0x4000u + (it % 7 == 0 ? 1u + (r >> 24) % 3u : 0u);   /* parfois non alignée */
        args[1] = z + 0x1000u; args[2] = z + 0x2000u; args[3] = (uint32_t)w; args[4] = (uint32_t)rows;
        args[5] = spitch; args[6] = z + 0x1100u;
#if defined(NATIF_PALETTE)
        /* La palette est native elle aussi : ses quatre « push » (16 octets sous la pile) manquent. */
        const uint32_t libre_de = 0x700u - 0x41Cu, libre_a = 0x700u - 0x40Cu;
#else
        const uint32_t libre_de = 0, libre_a = 0;
#endif
        bad += cmp_tex("sub_0042C360 (texture à palette)", sub_0042C360, host_native_0042C360, z, in, libre_de, libre_a);
        (*n)++;
#if defined(NATIF_PES3)
        /* sub_0041FFA0 : mêmes arguments, deux pixels par octet. */
        bad += cmp_tex("sub_0041FFA0 (texture à 16 couleurs)", sub_0041FFA0, host_native_0041FFA0, z, in, 0u, 0x700u);
        (*n)++;
#endif
#if defined(NATIF_PALETTE)
        in[2] = z + 0x4000u; in[4] = z + 0x2000u;
        bad += cmp_tex("sub_0041F400 (palette)", sub_0041F400, host_native_0041F400, z, in, 0x700u - 0x20u, 0x700u);
        (*n)++;
#endif
    }
    return bad;
}

/* Moteur 3D : chaque version part des mêmes registres et de la même mémoire ; on compare les
 * registres, la pile x87 (sommet et valeur du dessus, au bit près) et le mot sous la pile. */
typedef struct { uint32_t r[8], arg; int top; double st0; } Etat3d;
static void etat3d(Etat3d *s, uint32_t e) {
    uint32_t r[8] = { g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi, g_ebp, g_esp };
    memcpy(s->r, r, sizeof r);
    s->arg = MEM32(e + 4u);
    s->top = (int)g_fp_top;
    s->st0 = FP_TOP();
}
static int cmp3d(const char *name, void (*guest)(void), void (*native)(void), uint32_t e, const uint32_t in[8],
                 const uint8_t *zone, uint32_t za, uint32_t zn) {
    Etat3d s[2];
    for (int k = 0; k < 2; k++) {
        if (zn) memcpy(G2H(za), zone, zn);
        g_eax = in[0]; g_ecx = in[1]; g_edx = in[2]; g_ebx = in[3]; g_esi = in[4]; g_edi = in[5]; g_ebp = g_seh_ebp = in[6];
        g_esp = e;
        MEM32(e) = 0xFFFFFFF0u;
        MEM32(e + 4u) = in[7];
        g_fp_top = 3;
        (k ? native : guest)();
        etat3d(&s[k], e);
    }
    if (!memcmp(s[0].r, s[1].r, sizeof s[0].r) && s[0].arg == s[1].arg && s[0].top == s[1].top &&
        !memcmp(&s[0].st0, &s[1].st0, 8))
        return 0;
    host_log("  %s : registres eax ecx edx ebx esi edi ebp esp traduit %08X %08X %08X %08X %08X %08X %08X %08X,"
             " natif %08X %08X %08X %08X %08X %08X %08X %08X ; [esp+4] %08X/%08X ; x87 %d/%d %.17g/%.17g", name,
             s[0].r[0], s[0].r[1], s[0].r[2], s[0].r[3], s[0].r[4], s[0].r[5], s[0].r[6], s[0].r[7],
             s[1].r[0], s[1].r[1], s[1].r[2], s[1].r[3], s[1].r[4], s[1].r[5], s[1].r[6], s[1].r[7],
             s[0].arg, s[1].arg, s[0].top, s[1].top, s[0].st0, s[1].st0);
    return 1;
}
#if defined(NATIF_PES3)
void sub_00416EB0(void);
/* Test de visibilité : caméra (0xCC7B80, remise ensuite), matrice de l'objet et boîte au hasard. Une
 * fois sur deux, valeurs proches de 1 : les deux verdicts sont alors fréquents. */
static int test_visibilite(uint32_t z, int *n) {
    int bad = 0;
    uint8_t mat0[64], zone[0x80], refaire = MEM8(0xCC7C92u);
    uint32_t cw0 = g_fp_control_word;
    memcpy(mat0, G2H(0xCC7B80u), 64);
    MEM8(0xCC7C92u) = 0;                                /* caméra à jour : pas de recalcul */
    for (int it = 0; it < 60000 && bad < 12; it++) {
        uint32_t in[8];
        for (int k = 0; k < 8; k++) in[k] = rnd32();
        for (uint32_t k = 0; k < 16 + sizeof zone / 4; k++) {
            uint32_t u = rnd_float_bits();
            if (it & 1) { float f = (float)((int32_t)rnd32() >> 8) / 4194304.0f; memcpy(&u, &f, 4); }
            if (k < 16) MEM32(0xCC7B80u + 4u * k) = u; else memcpy(zone + 4u * (k - 16u), &u, 4);
        }
        if (it % 11 == 0) MEM32(0xCC7B80u + 4u * (rnd32() % 16u)) = it % 2 ? 0x7FC00000u : 0u;
        in[0] = z + 0x100u; in[7] = z + 0x120u;
        g_fp_control_word = it & 2 ? 0x027Fu : 0x007Fu;
        bad += cmp3d("sub_00416EB0 (visibilité)", sub_00416EB0, host_native_00416EB0, z, in, zone, z + 0x100u, sizeof zone);
        (*n)++;
    }
    g_fp_control_word = cw0;
    memcpy(G2H(0xCC7B80u), mat0, 64);
    MEM8(0xCC7C92u) = refaire;
    return bad;
}
#endif
#if defined(NATIF_MOTEUR3D)
void sub_00426C00(void);
void sub_004195F0(void);
static int test_moteur3d(uint32_t z, int *n) {
    int bad = 0;
    uint8_t mat0[64], zone[0x120];
    uint32_t cw0 = g_fp_control_word;
    memcpy(mat0, G2H(VIS_MATRICE), 64);                   /* matrice du jeu : remise ensuite */
    for (int it = 0; it < 30000 && bad < 12; it++) {
        uint32_t in[8];
        for (int k = 0; k < 8; k++) in[k] = rnd32();
        /* Test de visibilité : matrice et coins au hasard ; objet en z + 0x100, 0 à 12 coins. */
        for (int k = 0; k < 16; k++) { uint32_t u = rnd_float_bits(); memcpy(G2H(VIS_MATRICE + 4u * (uint32_t)k), &u, 4); }
        if (it % 11 == 0) MEM32(VIS_MATRICE + 4u * (rnd32() % 16u)) = it & 1 ? 0x7FC00000u : 0u;   /* NaN, zéro */
        for (uint32_t i = 0; i < sizeof zone; i += 4) { uint32_t u = rnd_float_bits(); memcpy(zone + i, &u, 4); }
        uint16_t nc = (uint16_t)(it % 7 == 0 ? 0 : 1 + rnd32() % 12u);
        memcpy(zone + 4, &nc, 2);
        in[7] = z + 0x100u;
        bad += cmp3d("sub_00426C00 (visibilité)", sub_00426C00, host_native_00426C00, z, in, zone, z + 0x100u, sizeof zone);
        (*n)++;
        /* Décodage en virgule fixe : n surtout 5 (les deux appelants), diviseur non nul. */
        uint32_t r = rnd32();
        in[0] = r % 4u == 0 ? (r >> 2) % 10u : 5u;
        if (in[0] == 1) in[0] = 2;
        in[4] = r % 3u == 0 ? 1u + rnd32() % 1000u : (rnd32() | 1u);
        in[7] = r % 5u == 0 ? rnd32() : rnd32() % 1024u;
        g_fp_control_word = it & 1 ? 0x027Fu : 0x007Fu;
        bad += cmp3d("sub_004195F0 (virgule fixe)", sub_004195F0, host_native_004195F0, z, in, NULL, 0, 0);
        (*n)++;
    }
    g_fp_control_word = cw0;
    memcpy(G2H(VIS_MATRICE), mat0, 64);
    return bad;
}
#endif

#if defined(NATIF_PLACEMENT)
void sub_005B5410(void);
void sub_00606860(void);
void sub_00643C40(void);
static int test_placement(uint32_t z, int *n) {
    int bad = 0;
    uint32_t cw0 = g_fp_control_word;
    const int16_t *table = (const int16_t *)G2H(TABLE_DIRECTION);
    for (int it = 0; it < 300000 && bad < 12; it++) {
        uint32_t in[8], a[4], f[4];
        for (int k = 0; k < 8; k++) in[k] = rnd32();
        for (int k = 0; k < 4; k++) {                   /* du terrain aux valeurs immenses, zéros compris */
            float t = (float)((int32_t)rnd32() >> (k & 1 ? 17 : 16)) + (float)(rnd32() % 1024u) / 1024.0f;
            a[k] = it % 9 == 0 ? rnd32() : (uint32_t)((int32_t)rnd32() >> (it % 3 ? 17 : 4 + it % 28));
            if (it % 13 == k) a[k] = 0;
            memcpy(&f[k], &t, 4);
            if (it % 17 == k) f[k] = rnd_float_bits();
        }
        if (it % 19 == 0) { a[1] = a[0]; f[2] = f[0]; }
        if (it % 23 == 0) { a[1] = 0u - a[0]; f[3] = f[1]; }
        g_fp_control_word = it & 1 ? 0x027Fu : 0x007Fu;
        in[7] = a[0];
        bad += cmp3d("sub_005B5410 (direction)", sub_005B5410, host_native_005B5410, z, in, (uint8_t *)&a[1], z + 8u, 12u);
        bad += cmp3d("sub_00643C40 (distance)", sub_00643C40, host_native_00643C40, z, in, (uint8_t *)&a[1], z + 8u, 12u);
        in[7] = f[0];
        bad += cmp3d("sub_00606860 (direction, flottants)", sub_00606860, host_native_00606860, z, in, (uint8_t *)&f[1], z + 8u, 12u);
        uint32_t ecx, edx, r = direction_large((int32_t)a[0], (int32_t)a[1], &ecx, &edx);
        if ((uint16_t)direction(a[0], a[1], table) != (uint16_t)r) {
            bad++;
            host_log("  direction rapide(%d, %d) : %04X au lieu de %08X", (int32_t)a[0], (int32_t)a[1], direction(a[0], a[1], table), r);
        }
        *n += 4;
    }
    g_fp_control_word = cw0;
    return bad;
}
#endif

void host_native_selftest(void) {
    uint32_t esp0 = g_esp, eax0 = g_eax, ecx0 = g_ecx, edx0 = g_edx, ebx0 = g_ebx, esi0 = g_esi, edi0 = g_edi;
    uint32_t ebp0 = g_ebp, seh0 = g_seh_ebp;
    int top0 = g_fp_top, bad = 0;
    double st0[8];
    memcpy(st0, g_fp_stack, sizeof st0);
    uint32_t base = (esp0 - 0x2000u) & ~15u;
    const int N = 400000;
    for (int i = 0; i < N && bad < 12; i++) {
        double v = test_value(i);
        /* _ftol2 */
        uint32_t ga, gd, na, nd;
        g_fp_top = 3; g_fp_stack[3] = v; g_esp = base - 4; MEM32(g_esp) = 0xFFFFFFF0u;
        sub_0089F498();
        ga = g_eax; gd = g_edx;
        int gtop = g_fp_top; uint32_t gesp = g_esp;
        g_fp_top = 3; g_fp_stack[3] = v; g_esp = base - 4;
        host_native_0089F498();
        na = g_eax; nd = g_edx;
        if (ga != na || gd != nd || gtop != g_fp_top || gesp != g_esp) {
            bad++;
            host_log("  _ftol2(%.17g) : traduit %08X%08X, natif %08X%08X (pile %d/%d, esp %08X/%08X)", v, gd, ga, nd, na,
                     gtop, (int)g_fp_top, gesp, g_esp);
        }
        /* floor */
        uint32_t w[2];
        memcpy(w, &v, 8);
        g_fp_top = 3; g_esp = base - 16;
        MEM32(g_esp) = 0xFFFFFFF0u; MEM32(g_esp + 4) = w[0]; MEM32(g_esp + 8) = w[1];
        sub_008A6FBD();
        double gr = FP_TOP();
        gtop = g_fp_top; gesp = g_esp;
        g_fp_top = 3; g_esp = base - 16;
        MEM32(g_esp) = 0xFFFFFFF0u; MEM32(g_esp + 4) = w[0]; MEM32(g_esp + 8) = w[1];
        host_native_008A6FBD();
        double nr = FP_TOP();
        if (memcmp(&gr, &nr, 8) || gtop != g_fp_top || gesp != g_esp) {
            bad++;
            host_log("  floor(%.17g) : traduit %.17g, natif %.17g (pile %d/%d, esp %08X/%08X)", v, gr, nr, gtop,
                     (int)g_fp_top, gesp, g_esp);
        }
    }
    int bad_d3dx = test_d3dx((esp0 - 0x6000u) & ~15u);
    int n_tex = 0, bad_tex = test_textures((esp0 - 0x14000u) & ~15u, &n_tex);
    host_log("Conversions de textures : %d appels comparés, %d écart(s)", n_tex, bad_tex);
#if defined(NATIF_ENTIERS64)
    int n_64 = 0, bad_64 = test_entiers64((esp0 - 0x18000u) & ~15u, &n_64);
    host_log("Entiers 64 bits : %d appels comparés, %d écart(s)", n_64, bad_64);
#endif
#if defined(NATIF_PES3)
    int n_v = 0, bad_v = test_visibilite((esp0 - 0x18000u) & ~15u, &n_v);
    host_log("Moteur 3D (visibilité) : %d appels comparés, %d écart(s)", n_v, bad_v);
#endif
#if defined(NATIF_MOTEUR3D)
    int n_3d = 0, bad_3d = test_moteur3d((esp0 - 0x18000u) & ~15u, &n_3d);
    host_log("Moteur 3D (visibilité, virgule fixe) : %d appels comparés, %d écart(s)", n_3d, bad_3d);
#endif
#if defined(NATIF_PLACEMENT)
    int n_pl = 0, bad_pl = test_placement((esp0 - 0x18000u) & ~15u, &n_pl);
    host_log("Placement (directions, distances) : %d appels comparés, %d écart(s)", n_pl, bad_pl);
#endif
    memcpy(g_fp_stack, st0, sizeof st0);
    g_fp_top = top0; g_esp = esp0; g_eax = eax0; g_ecx = ecx0; g_edx = edx0; g_ebx = ebx0; g_esi = esi0; g_edi = edi0;
    g_ebp = ebp0; g_seh_ebp = seh0;
    host_log("Fonctions natives : %d valeurs comparées, %d écart(s) ; D3DX : %d appels comparés, %d écart(s)", N, bad, 20000 * N_D3DX, bad_d3dx);
}
#endif
