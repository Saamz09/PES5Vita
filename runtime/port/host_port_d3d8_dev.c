/* Périphérique Direct3D 8 de la couche portable, au-dessus d'OpenGL (vitaGL sur la Vita,
 * OpenGL du PC pour la mise au point).
 *
 * Deux côtés :
 *   - le thread du jeu appelle les méthodes de Direct3D. Il tient son exemplaire de l'état
 *     du périphérique (D), répond aux lectures (Get…) et inscrit chaque changement d'état
 *     et chaque dessin dans une file de commandes, avec une copie de ce que le jeu peut
 *     réécrire juste après l'appel (sommets, indices, pixels, constantes) ;
 *   - le fil de rendu vide la file et fait seul tous les appels à OpenGL, avec son propre
 *     exemplaire de l'état (R). Il tourne sur un autre cœur ; le jeu a au plus une image
 *     d'avance sur lui.
 * PES5_RENDU=direct (PC) ou un fichier rendu_direct.txt à côté du journal (Vita) exécutent
 * chaque commande aussitôt dans le thread du jeu, sans fil de rendu (pour comparer).
 *
 * Conventions de dessin :
 *   - tout est dessiné dans des images hors écran (FBO), tampon arrière compris ; Present
 *     l'étire sur l'écran en gardant ses proportions ;
 *   - dans toutes les images (textures chargées, cibles de rendu, tampon arrière), la
 *     rangée 0 est le HAUT au sens de Direct3D : une seule règle d'orientation. Pour cela,
 *     le y est retourné entre Direct3D et OpenGL, ce qui inverse aussi le sens des faces ;
 *   - sommets déjà transformés (XYZRHW) : convertis en coordonnées de découpage par le
 *     processeur, avec le décalage d'un demi-pixel de Direct3D ;
 *   - sommets 3D (XYZ) : matrices de Direct3D (lues transposées par glLoadMatrixf), plus
 *     une correction (profondeur 0..1 -> -1..1, retournement, demi-pixel) ;
 *   - étages de texture -> combineurs d'OpenGL (GL_COMBINE) ou programme de pixels généré
 *     (avec un shader de sommets) ; états de rendu -> OpenGL.
 * Pas encore : shaders de pixels, éclairage fixe, matrices de texture, volumes et cubes,
 * blocs d'état. Chaque méthode manquante se signale une fois. */
#include "host_port.h"
#include "host_gl.h"

#include "host_port_d3d8_shader.h"

#include <math.h>
#include <strings.h>

#define D3D_OK_ 0u
#define D3DERR_INVALIDCALL_ 0x8876086Cu
#define D3DERR_NOTAVAILABLE_ 0x8876086Au
#define D3DERR_NOTFOUND_ 0x88760866u

extern const HostShim gen_stubs_IDirect3DDevice8[], gen_stubs_IDirect3DTexture8[], gen_stubs_IDirect3DSurface8[],
    gen_stubs_IDirect3DVertexBuffer8[], gen_stubs_IDirect3DIndexBuffer8[];
extern const int gen_stubs_IDirect3DDevice8_count, gen_stubs_IDirect3DTexture8_count, gen_stubs_IDirect3DSurface8_count,
    gen_stubs_IDirect3DVertexBuffer8_count, gen_stubs_IDirect3DIndexBuffer8_count;

void host_port_d3d8_fill_caps(uint32_t p, uint32_t adapter);
uint32_t host_port_d3d8_object(void);

const HostShim host_port_d3d8_dev_shims[1] = { {"", NULL} };
const size_t host_port_d3d8_dev_shim_count = 0;

#define LOAD(x) __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define STORE(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)

/* Message unique : appelé des deux côtés. */
static HostLock *s_once_lock;
static void once(const char *what) {
    static const char *seen[128];
    static int n;
    int k = __atomic_load_n(&n, __ATOMIC_ACQUIRE);
    for (int i = 0; i < k; i++) if (seen[i] == what) return;
    if (s_once_lock) host_lock_enter(s_once_lock);
    int dup = 0;
    for (int i = 0; i < n; i++) if (seen[i] == what) dup = 1;
    if (!dup && n < 128) { seen[n] = what; __atomic_store_n(&n, n + 1, __ATOMIC_RELEASE); }
    if (s_once_lock) host_lock_leave(s_once_lock);
    if (!dup) host_log("  Direct3D : %s", what);
}

static float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

/* ===================== Ressources =====================
 * Une case par ressource, partagée par les deux côtés. Le thread du jeu remplit les
 * champs de description à la création ; le fil de rendu tient les objets OpenGL. Une
 * case libérée par le jeu n'est rendue (kind = 0) que par le fil de rendu, une fois ses
 * objets OpenGL détruits. */

enum { RK_TEX = 1, RK_SURF, RK_VB, RK_IB };
typedef struct {
    int kind, refs;
    uint32_t obj;                      /* objet COM dans la mémoire du jeu */
    uint32_t w, h, levels, fmt, pool, usage;
    uint32_t shadow[16];               /* RK_TEX : copie de chaque niveau dans la mémoire du jeu (LockRect) */
    int surf[16];                      /* RK_TEX : surfaces des niveaux */
    int owner, level;                  /* RK_SURF : texture propriétaire (0 = aucune) et niveau */
    int depth;                         /* RK_SURF : surface de profondeur */
    int ecran;                         /* tampon arrière ou sa profondeur : taille de l'écran en 16/9 */
    uint32_t data, size, fvf;          /* RK_VB / RK_IB : contenu dans la mémoire du jeu */
    uint32_t lk_lo, lk_hi;             /* RK_VB / RK_IB : zone verrouillée depuis le dernier envoi */
    uint32_t uploaded, relocked;       /* RK_TEX : niveaux envoyés ; niveaux reverrouillés ensuite */
    /* fil de rendu */
    uint32_t pw, ph;                   /* taille réelle en pixels, si ce n'est pas w x h (0 = w x h) */
    int image;                         /* RK_TEX : image fixe plein écran (16/9 : gardée en 4:3) */
    uint8_t *mini;                     /* RK_TEX : miniature floue RGBA (mw x mh) des grandes images, voir faire_mini */
    uint32_t mw, mh;
    GLuint flou;                       /* RK_TEX : la miniature côté OpenGL (créée au premier besoin) */
    GLuint gl;                         /* RK_TEX : texture GL */
    GLuint rb;                         /* RK_SURF profondeur : renderbuffer */
    GLuint buf;                        /* RK_VB / RK_IB : copie pour le processeur graphique */
    int dirty;                         /* RK_VB / RK_IB : contenu changé depuis la dernière liaison */
    uint32_t s_min, s_mag, s_au, s_av; /* RK_TEX : échantillonnage appliqué (cache) */
    int mini_brute;                    /* RK_TEX : miniature pas encore floutée */
} Res;

#define MAX_RES 4096
static Res s_res[MAX_RES];
static HostShim *s_tbl_dev, *s_tbl_tex, *s_tbl_surf, *s_tbl_vb, *s_tbl_ib;

#define RES_OF(obj) (&s_res[MEM32((obj) + 4)])
#define IDX_OF(obj) ((int)MEM32((obj) + 4))

static void render_flush(void);
static int res_new(int kind) {
    static int next = 1;
    for (int attempt = 0; attempt < 2; attempt++) {
        for (int k = 0; k < MAX_RES - 1; k++) {
            int i = 1 + (next - 1 + k) % (MAX_RES - 1);
            if (__atomic_load_n(&s_res[i].kind, __ATOMIC_ACQUIRE)) continue;
            memset(&s_res[i], 0, sizeof s_res[i]);
            s_res[i].kind = kind;
            s_res[i].refs = 1;
            next = i + 1;
            const char *iface = kind == RK_TEX ? "IDirect3DTexture8" : kind == RK_SURF ? "IDirect3DSurface8"
                              : kind == RK_VB ? "IDirect3DVertexBuffer8" : "IDirect3DIndexBuffer8";
            HostShim *tbl = kind == RK_TEX ? s_tbl_tex : kind == RK_SURF ? s_tbl_surf : kind == RK_VB ? s_tbl_vb : s_tbl_ib;
            int n = kind == RK_TEX ? gen_stubs_IDirect3DTexture8_count : kind == RK_SURF ? gen_stubs_IDirect3DSurface8_count
                  : kind == RK_VB ? gen_stubs_IDirect3DVertexBuffer8_count : gen_stubs_IDirect3DIndexBuffer8_count;
            s_res[i].obj = host_com_object(iface, tbl, n, 4);
            MEM32(s_res[i].obj + 4) = (uint32_t)i;
            return i;
        }
        render_flush();                 /* des cases attendent peut-être le fil de rendu */
    }
    host_fatal("Direct3D : trop de ressources");
}

/* ---- formats ---- */
enum { F_A8R8G8B8 = 21, F_X8R8G8B8 = 22, F_R5G6B5 = 23, F_X1R5G5B5 = 24, F_A1R5G5B5 = 25, F_A4R4G4B4 = 26, F_A8 = 28,
       F_L8 = 50, F_A8L8 = 51, F_D24S8 = 75, F_D24X8 = 77, F_D16 = 80, F_INDEX16 = 101, F_INDEX32 = 102 };
#define FCC(a, b, c, d) ((uint32_t)(a) | (uint32_t)(b) << 8 | (uint32_t)(c) << 16 | (uint32_t)(d) << 24)
static int fmt_dxt(uint32_t f) { return f == FCC('D','X','T','1') ? 1 : f == FCC('D','X','T','3') ? 3 : f == FCC('D','X','T','5') ? 5 : 0; }
static uint32_t fmt_bpp(uint32_t f) {
    switch (f) {
    case F_A8R8G8B8: case F_X8R8G8B8: return 4;
    case F_A8: case F_L8: return 1;
    default: return 2;
    }
}
static uint32_t dim(uint32_t d, uint32_t l) { d >>= l; return d ? d : 1; }
static uint32_t level_pitch(const Res *t, uint32_t l) {
    uint32_t w = dim(t->w, l);
    int dxt = fmt_dxt(t->fmt);
    return dxt ? ((w + 3) / 4) * (dxt == 1 ? 8u : 16u) : w * fmt_bpp(t->fmt);
}
static uint32_t level_rows(const Res *t, uint32_t l) {
    uint32_t h = dim(t->h, l);
    return fmt_dxt(t->fmt) ? (h + 3) / 4 : h;
}

/* ===================== Shaders de sommets (description) =====================
 * Les shaders du jeu sont traduits à leur création, dans le thread du jeu
 * (host_port_d3d8_shader.c), et compilés par le fil de rendu au premier dessin. */
#define MAX_SHADERS 256
typedef struct {
    uint32_t *decl, *code;
    HvsInfo info;
    char *src;
    GLuint obj;                        /* fil de rendu */
    int bad;
} VsEntry;
static VsEntry *s_vs[MAX_SHADERS];
static int s_nvs, s_nps;

/* ===================== État du périphérique ===================== */

#define NSTAGES 8
typedef struct {
    uint32_t rs[256];                  /* états de rendu */
    uint32_t tss[NSTAGES][32];         /* états des étages de texture */
    int tex[NSTAGES];                  /* textures liées (n° de ressource, 0 = aucune) */
    uint32_t vs;                       /* shader de sommets courant (FVF ou poignée impaire) */
    uint32_t ps;
    float world[16], view[16], proj[16];
    struct { uint32_t x, y, w, h; float minz, maxz; } vp;
    int rt, ds;                        /* cible de rendu et profondeur (surfaces) */
    int bb_tex, bb_surf, auto_ds;      /* tampon arrière (texture + surface) et profondeur automatique */
    uint32_t bb_w, bb_h;
    int stream_vb; uint32_t stream_stride;
    int svb[16]; uint32_t sstride[16]; /* flux de sommets (shaders) ; svb[0] = stream_vb */
    uint32_t vsc_gen;                  /* incrémenté à chaque changement de constante */
    int ib; uint32_t base_vertex;
    float vsc[96 * 4];
    int rt_dirty;
    int ecran;                         /* cible plein écran : tampon arrière ou texture de scène du jeu */
    int large;                         /* image en cours en 16/9 */
    uint32_t frames;                   /* images présentées */
} Dev;

static Dev D;                          /* thread du jeu */
static Dev R;                          /* fil de rendu */
static uint32_t s_dev_obj;             /* objet IDirect3DDevice8 */
static uint8_t s_material[68];
static int s_screen_w, s_screen_h, s_units;   /* écrits par le fil de rendu à son démarrage */
static GLuint s_white;                 /* texture blanche 1x1 (étage sans texture) */
static uint32_t s_last_ms;

uint32_t host_frame_count(void) { return D.frames; }

/* ---- Format 16/9 ----
 * Le jeu ne connaît que le 4:3 : il dessine chaque image (menus compris) dans une texture de
 * scène, puis la pose sur le tampon arrière avec un rectangle plein écran. En 16/9, la même
 * scène est dessinée dans une zone plus large : l'image 4:3 d'origine occupe le centre, sans
 * déformation, et ce qui dépassait de chaque côté devient visible. Les éléments 2D (score,
 * radar, noms, repères des joueurs) gardent donc leur place et leurs proportions ; ceux qui
 * couvrent toute la largeur (fondus, voiles, pose de la scène) sont étirés jusqu'aux bords.
 * Cas particuliers des dessins 2D (convert) : images fixes plein écran, bandeaux collés au
 * bord de l'image 4:3, texte défilant du bas des menus.
 * - s_wide : facteur d'élargissement, (largeur / hauteur de l'écran) / (4/3) ; 0 = format 4:3 partout ;
 * - g_pes5_largeur : le même pour le test « hors champ » du jeu (patch_c.py), 1 en 4:3 ;
 * - cibles plein écran : le tampon arrière, qui a la taille de l'écran, et les textures de
 *   scène, reconnues à leur surface de profondeur (JEU_PROFONDEUR). */
static float s_wide;
extern volatile double g_pes5_largeur;      /* host_runtime.c */
extern volatile uint32_t g_pes5_decoupe;    /* host_runtime.c, voir convert */
/* Variables du jeu lues ici. JEU_TRANCHES : tranches de 1/60 s comptées pour la dernière image, avec
 * leur cumul et le mode demandé (0 = automatique, n = n tranches par image, « strict »).
 * JEU_PARTIE : vrai quand le jeu est lancé (dès sa deuxième image). CAMERA_A_REFAIRE : matrices de la
 * caméra à recalculer. JEU_PROFONDEUR : surface de profondeur de la scène, que PES4 et PES5 dessinent
 * dans une texture (PES3 dessine droit sur le tampon arrière). JEU_VITESSE, JEU_VITESSE_REF,
 * JEU_DEMANDEES : conditions de la boucle du jeu pour sauter des images (vitesse égale à sa valeur
 * de référence, au plus une tranche demandée). */
#if defined(JEU_PES5)                       /* sub_00410930, sub_00401BB0, sub_0042DCA0 */
#define JEU_TRANCHES       MEM32(0xE953CC)
#define JEU_TRANCHES_TOTAL MEM32(0xE953C8)
#define JEU_TRANCHES_MODE  MEM32(0xE953C0)
#define JEU_PARTIE         MEM32(0xB0E1D8)
#define CAMERA_A_REFAIRE   0xE97FD0u
#define JEU_PROFONDEUR     0xE95468u
#define JEU_VITESSE        0xE95404u
#define JEU_VITESSE_REF    0xAF8804u
#define JEU_DEMANDEES      0xE953B0u
#elif defined(JEU_PES4)                     /* sub_0042E120, sub_004019D0, sub_0091E870 */
#define JEU_TRANCHES       MEM32(0x215D70C)
#define JEU_TRANCHES_TOTAL MEM32(0x215D708)
#define JEU_TRANCHES_MODE  MEM32(0x215D700)
#define JEU_PARTIE         (MEM8(0xC1A92C) == 1)    /* état de la boucle principale */
#define CAMERA_A_REFAIRE   0x23816C2u
#define JEU_PROFONDEUR     0x215DCE8u
#define JEU_VITESSE        0x215DCC0u
#define JEU_VITESSE_REF    0x9A563Cu
#define JEU_DEMANDEES      0x215DCACu
#else                                       /* sub_00428AE0, sub_00402150, sub_004259C0 */
#define JEU_TRANCHES       MEM32(0xCC7E6C)
#define JEU_TRANCHES_TOTAL MEM32(0xCC7E68)
#define JEU_TRANCHES_MODE  MEM32(0xCC7E60)
#define JEU_PARTIE         (MEM8(0xACC7F0) == 1)    /* état de la boucle principale */
#define CAMERA_A_REFAIRE   0xCC7C92u
#endif

static const float IDENT[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

static void defaults(Dev *S) {
    memset(S->rs, 0, sizeof S->rs);
    S->rs[7] = 1; S->rs[8] = 3; S->rs[9] = 2; S->rs[14] = 1; S->rs[16] = 1; S->rs[19] = 2; S->rs[20] = 1; S->rs[22] = 3;
    S->rs[23] = 4; S->rs[25] = 8; S->rs[37] = 0x3F800000u; S->rs[38] = 0x3F800000u; S->rs[53] = S->rs[54] = S->rs[55] = 1;
    S->rs[56] = 8; S->rs[58] = S->rs[59] = 0xFFFFFFFFu; S->rs[60] = 0xFFFFFFFFu; S->rs[137] = 1; S->rs[141] = 1;
    S->rs[168] = 0xF; S->rs[171] = 1;
    for (int s = 0; s < NSTAGES; s++) {
        uint32_t *t = S->tss[s];
        memset(t, 0, 32 * 4);
        t[1] = s == 0 ? 4 : 1; t[2] = 2; t[3] = 1; t[4] = s == 0 ? 2 : 1; t[5] = 2; t[6] = 1;
        t[11] = (uint32_t)s; t[13] = t[14] = t[25] = 1; t[16] = t[17] = 1; t[18] = 0; t[21] = 1;
        t[26] = t[27] = t[28] = 1;
        S->tex[s] = 0;
    }
    memcpy(S->world, IDENT, 64); memcpy(S->view, IDENT, 64); memcpy(S->proj, IDENT, 64);
}

/* Arrondis sans la libm : lroundf, floorf et ceilf y tirent un objet que vita-elf-create
 * ne sait pas traiter (il s'arrête sans message). Valeurs bien plus petites que 2^31. */
static long arrondi(float x) { return (long)(x >= 0.0f ? x + 0.5f : x - 0.5f); }
static int plancher(float x) { int i = (int)x; return (float)i > x ? i - 1 : i; }
static int plafond(float x) { int i = (int)x; return (float)i < x ? i + 1 : i; }

/* Taille réelle d'une surface (fil de rendu) : celle de l'écran pour le tampon arrière en 16/9. */
static void phys_size(int s, uint32_t *w, uint32_t *h) {
    const Res *r = &s_res[s], *t = r->owner ? &s_res[r->owner] : r;
    if (t->pw) { *w = t->pw; *h = t->ph; return; }
    *w = r->owner ? dim(t->w, (uint32_t)r->level) : r->w;
    *h = r->owner ? dim(t->h, (uint32_t)r->level) : r->h;
}

static int surf_size(int s, uint32_t *w, uint32_t *h) {
    Res *r = &s_res[s];
    if (r->owner) { Res *t = &s_res[r->owner]; *w = dim(t->w, (uint32_t)r->level); *h = dim(t->h, (uint32_t)r->level); }
    else { *w = r->w; *h = r->h; }
    return 1;
}

/* ===================== File de commandes =====================
 * Anneau d'octets : en-tête (n° de commande, nombre d'arguments, taille totale), arguments
 * de 32 bits, puis les données copiées. Les données de 64 Ko et plus (pixels d'une
 * texture) vont dans un bloc à part, pris dans le tas du jeu et rendu par le fil de rendu.
 * Positions : compteurs croissants de 32 bits (modulo la taille, une puissance de 2). */

#define RING_BYTES (2u << 20)
#define SIDE_MIN (64u << 10)
#define SIDE_CAP (24u << 20)           /* blocs à part en attente, au plus */
#define WAKE_BYTES (64u << 10)         /* réveil du fil de rendu après autant de commandes */
#define RENDER_STACK (4u << 20)        /* le compilateur de shaders de la Vita tourne dans ce thread */

enum {
    C_WRAP = 1,
    /* changements d'état : appliqués à D par le jeu, puis à R par le fil de rendu */
    C_RS, C_TSS, C_TEX, C_XFORM, C_VP, C_VS, C_VSC, C_STREAM, C_INDICES, C_PS, C_RT, C_LARGE, C_RESET,
    /* fil de rendu seulement */
    C_CLEAR, C_DRAW_FVF, C_VS_ARRAYS, C_VS_INDEXED, C_VS_UP, C_VS_INDEXED_UP,
    C_TEX_NEW, C_DEPTH_NEW, C_BUF_NEW, C_TEX_UPLOAD, C_BUF_UPDATE, C_TEX_FREE, C_SURF_FREE, C_BUF_FREE,
    C_PRESENT,
};
#define C_LAST_STATE C_RESET

typedef struct { uint32_t op, size; } CmdHdr;    /* op : n° | arguments << 8 | bloc à part << 16 */

/* Synchronisation (24 novembre 2026). Sur ARM, chaque accès __ATOMIC_SEQ_CST coûte une ou
 * deux barrières « dmb » (attente des écritures en cours) : il y en avait quatre par commande
 * côté jeu et deux côté rendu, soit environ 12 % du temps du thread du jeu en match d'après
 * le profileur. Désormais :
 * - le jeu publie sa position d'écriture (s_wpos, en mode « release » : les octets des
 *   commandes sont visibles avant elle) par paquets d'au moins PUBLISH_BYTES, tout de suite
 *   pour une commande urgente (Present), et avant toute attente du fil de rendu ;
 * - il garde la dernière position de lecture connue (s_rpos_seen, plus ancienne que la vraie,
 *   donc prudente) et ne relit s_rpos (« acquire ») que si l'anneau semble plein ;
 * - le fil de rendu publie s_rpos (« release », après avoir lu les commandes) toutes les 32
 *   commandes et à la fin de chaque paquet ;
 * - le réveil du fil de rendu garde une barrière complète (échange de type Dekker avec
 *   s_render_sleeping), mais seulement aux publications. */
#define PUBLISH_BYTES (4u << 10)
#define ACQ(x) __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define REL(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)

static uint8_t *s_ring;
static uint32_t s_wcur;                /* jeu : fin de ce qui est écrit */
static uint32_t s_wpub;                /* jeu : dernière position publiée dans s_wpos */
static uint32_t s_rpos_seen;           /* jeu : dernière position de lecture connue */
static uint32_t s_wpos, s_rpos;        /* publiés : écrit par le jeu, lu par le fil de rendu */
static uint32_t s_woken_at;
static uint32_t s_side_out;            /* octets en blocs à part pas encore lus */
static uint32_t s_done_frames;         /* dernière image présentée par le fil de rendu */
static int s_threaded, s_render_sleeping, s_front_waiting, s_init_state;
static uint32_t s_render_tid, s_front_tid;
static HostEvent *s_ev_work, *s_ev_front;

/* Statistiques du fil de rendu (cumuls, en unités de host_os_perf_counter). */
enum { ST_DRAW, ST_CLEAR, ST_TEX, ST_PRESENT, ST_SWAP, ST_IDLE, ST_VS_DRAWS, ST_UPLOAD, ST_TEX_N, ST_TEX_KO, ST_TEX_CONV, ST_N };
static uint64_t s_st[ST_N];
static void st_add(int k, uint64_t v) { __atomic_fetch_add(&s_st[k], v, __ATOMIC_RELAXED); }
static uint64_t s_front_rec, s_front_wait;     /* jeu : enregistrement des dessins, attentes du rendu */

/* Rend visibles au fil de rendu les commandes écrites par le jeu. */
static void cmd_publish(void) {
    if (s_wcur != s_wpub) { REL(s_wpos, s_wcur); s_wpub = s_wcur; }
}

/* Le jeu attend que le fil de rendu ait avancé (après avoir publié ses commandes). */
#define WAIT_RENDER(cond) do { \
    if (!(cond)) { \
        cmd_publish(); \
        uint64_t t0_ = host_os_perf_counter(); \
        while (!(cond)) { \
            STORE(s_front_waiting, 1); \
            if (!(cond)) { host_os_event_signal(s_ev_work); host_os_event_wait(s_ev_front, 10); } \
            STORE(s_front_waiting, 0); \
        } \
        s_front_wait += host_os_perf_counter() - t0_; \
    } \
} while (0)

static void check_thread(void) {
    static int warned;
    if (!warned && host_os_thread_id() != s_front_tid) {
        warned = 1;
        host_log("  *** Direct3D : appelé par un autre thread que celui qui a créé le périphérique");
    }
}

static uint32_t side_alloc(uint32_t n) {
    WAIT_RENDER(LOAD(s_side_out) == 0 || LOAD(s_side_out) + n <= SIDE_CAP);
    __atomic_fetch_add(&s_side_out, n, __ATOMIC_SEQ_CST);
    return host_alloc(n, 0);
}

/* Réserve une commande : renvoie où copier ses données (pbytes octets) ; *args reçoit
 * l'emplacement des nargs arguments. À terminer par cmd_end. */
static uint8_t *cmd_begin(uint32_t op, uint32_t nargs, uint32_t pbytes, uint32_t **args) {
    uint32_t side = pbytes >= SIDE_MIN;
    uint32_t g = side ? side_alloc(pbytes) : 0;
    uint32_t body = (8u + 4u * nargs + 7u) & ~7u;
    uint32_t total = body + (side ? 8u : (pbytes + 7u) & ~7u);
    uint32_t off = s_wcur & (RING_BYTES - 1), pad = off + total > RING_BYTES ? RING_BYTES - off : 0;
    if (RING_BYTES - (s_wcur - s_rpos_seen) < pad + total)
        WAIT_RENDER(RING_BYTES - (s_wcur - (s_rpos_seen = ACQ(s_rpos))) >= pad + total);
    if (pad) {
        CmdHdr *w = (CmdHdr *)(s_ring + off);
        w->op = C_WRAP;
        w->size = pad;
        s_wcur += pad;
        off = 0;
    }
    uint8_t *e = s_ring + off;
    CmdHdr *h = (CmdHdr *)e;
    h->op = op | nargs << 8 | side << 16;
    h->size = total;
    *args = (uint32_t *)(e + 8);
    uint8_t *pay = e + body;
    if (side) { ((uint32_t *)pay)[0] = g; ((uint32_t *)pay)[1] = pbytes; pay = (uint8_t *)G2H(g); }
    s_wcur += total;
    return pay;
}

static void run_pending(void);
static void cmd_end(int urgent) {
    if (!s_threaded) { s_wpos = s_wpub = s_wcur; run_pending(); return; }
    if (!urgent && s_wcur - s_wpub < PUBLISH_BYTES) return;
    cmd_publish();
    /* Le fil de rendu écrit s_render_sleeping puis relit s_wpos ; le jeu écrit s_wpos puis
     * relit s_render_sleeping : la barrière complète garantit qu'au moins l'un voit l'autre. */
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if ((urgent || s_wcur - s_woken_at >= WAKE_BYTES) && __atomic_load_n(&s_render_sleeping, __ATOMIC_RELAXED)) {
        s_woken_at = s_wcur;
        host_os_event_signal(s_ev_work);
    }
}

static void put1(uint32_t op, uint32_t x) {
    uint32_t *a;
    cmd_begin(op, 1, 0, &a);
    a[0] = x;
    cmd_end(0);
}

/* Attend que le fil de rendu ait tout lu. */
static void render_flush(void) {
    if (!s_threaded) return;
    cmd_publish();
    host_os_event_signal(s_ev_work);
    WAIT_RENDER(LOAD(s_rpos) == s_wcur);
}

/* ---- changements d'état, appliqués à l'un ou l'autre exemplaire ---- */

static float *xform_slot(Dev *S, uint32_t state) {
    switch (state) { case 2: return S->view; case 3: return S->proj; case 256: return S->world; }
    return NULL;                                                /* matrices de texture, autres mondes : plus tard */
}

static void st_set_vs(Dev *S, uint32_t h) {
    S->vs = h;
    if (!(h & 1u)) return;
    int id = ((int)h - 3) / 2;
    VsEntry *v = id >= 0 && id < __atomic_load_n(&s_nvs, __ATOMIC_ACQUIRE) ? s_vs[id] : NULL;
    if (v && v->info.ndecl) {
        for (int i = 0; i < v->info.ndecl; i++) memcpy(S->vsc + 4 * v->info.decl[i].reg, v->info.decl[i].v, 16);
        S->vsc_gen++;
    }
}

static void st_set_rt(Dev *S, int rt, int ds, int ecran) {
    if (rt) S->rt = rt;
    S->ds = ds;
    S->ecran = ecran;
    S->rt_dirty = 1;
    uint32_t w, h;
    surf_size(S->rt, &w, &h);
    S->vp.x = S->vp.y = 0; S->vp.w = w; S->vp.h = h; S->vp.minz = 0; S->vp.maxz = 1;
}

static void apply(Dev *S, uint32_t op, const uint32_t *a, const uint8_t *p) {
    switch (op) {
    case C_RS: S->rs[a[0]] = a[1]; break;
    case C_TSS: S->tss[a[0]][a[1]] = a[2]; break;
    case C_TEX: S->tex[a[0]] = (int)a[1]; break;
    case C_XFORM: memcpy(xform_slot(S, a[0]), p, 64); break;
    case C_VP:
        S->vp.x = a[0]; S->vp.y = a[1]; S->vp.w = a[2]; S->vp.h = a[3]; S->vp.minz = u2f(a[4]); S->vp.maxz = u2f(a[5]);
        break;
    case C_VS: st_set_vs(S, a[0]); break;
    case C_VSC: memcpy(S->vsc + 4 * a[0], p, 16 * a[1]); S->vsc_gen++; break;
    case C_STREAM:
        S->svb[a[0]] = (int)a[1]; S->sstride[a[0]] = a[2];
        if (a[0] == 0) { S->stream_vb = (int)a[1]; S->stream_stride = a[2]; }
        break;
    case C_INDICES: S->ib = (int)a[0]; S->base_vertex = a[1]; break;
    case C_PS: S->ps = a[0]; break;
    case C_RT: st_set_rt(S, (int)a[0], (int)a[1], (int)a[2]); break;
    case C_LARGE: S->large = (int)a[0]; break;
    case C_RESET: S->rt = S->bb_surf; S->ds = S->auto_ds; S->ecran = 1; S->rt_dirty = 1; break;
    }
}

/* Côté jeu : applique à D et inscrit pour R. */
static void put_state(uint32_t op, uint32_t nargs, const uint32_t *args, const void *pay, uint32_t pbytes) {
    uint32_t *a;
    uint8_t *p = cmd_begin(op, nargs, pbytes, &a);
    for (uint32_t i = 0; i < nargs; i++) a[i] = args[i];
    if (pbytes) memcpy(p, pay, pbytes);
    apply(&D, op, a, p);
    cmd_end(0);
}

/* ---- Blocs d'états (BeginStateBlock … EndStateBlock, ApplyStateBlock) ----
 * Entre Begin et End, les réglages sont rangés dans un bloc sans toucher à l'état en cours ;
 * Apply les rejoue dans l'ordre. PES3 règle ainsi tous ses modes de dessin ; PES5 n'en utilise
 * pas. Comme dans Direct3D 8, un bloc garde une référence sur ses textures et ses tampons. */
#define MAX_BLOCS 1024
typedef struct { uint32_t op, nargs, pbytes; } BlocHdr;      /* suivi des arguments, puis des données */
typedef struct { uint8_t *data; uint32_t n, cap; int pris; } Bloc;
static Bloc s_blocs[MAX_BLOCS + 1];                          /* poignée = n° de case, à partir de 1 */
static int s_enreg;                                          /* bloc en cours d'enregistrement, 0 = aucun */

static void ref_bloc(uint32_t op, const uint32_t *a, int d);

/* Réglage identique à celui déjà en place ? */
static inline int deja(uint32_t op, const uint32_t *a, const void *pay, uint32_t pbytes) {
    switch (op) {
    case C_RS: return D.rs[a[0]] == a[1];
    case C_TSS: return D.tss[a[0]][a[1]] == a[2];
    case C_TEX: return (uint32_t)D.tex[a[0]] == a[1];
    case C_XFORM: return !memcmp(xform_slot(&D, a[0]), pay, 64);
    case C_VSC: return !memcmp(D.vsc + 4 * a[0], pay, pbytes);
    case C_STREAM: return (uint32_t)D.svb[a[0]] == a[1] && D.sstride[a[0]] == a[2];
    case C_INDICES: return (uint32_t)D.ib == a[0] && D.base_vertex == a[1];
    case C_PS: return D.ps == a[0];
    default: return 0;
    }
}

/* Réglage demandé par le jeu : rangé dans le bloc en cours, ou appliqué s'il change quelque chose.
 * Les réglages déjà en place ne sont pas renvoyés au fil de rendu : D reflète tout ce qui a été
 * inscrit (apply), et le jeu renvoie souvent les mêmes valeurs à chaque modèle (brouillard,
 * lumières, matrices). Au profil d'un match de PES5, ces appels prenaient près de 7 % du fil du jeu. */
static inline void change_state(uint32_t op, uint32_t nargs, const uint32_t *a, const void *pay, uint32_t pbytes) {
    if (s_enreg) {
        Bloc *b = &s_blocs[s_enreg];
        uint32_t t = (uint32_t)sizeof(BlocHdr) + 4 * nargs + pbytes;
        if (b->n + t > b->cap) { b->cap = (b->n + t) * 2; b->data = realloc(b->data, b->cap); }
        BlocHdr h = { op, nargs, pbytes };
        memcpy(b->data + b->n, &h, sizeof h);
        memcpy(b->data + b->n + sizeof h, a, 4 * nargs);
        if (pbytes) memcpy(b->data + b->n + sizeof h + 4 * nargs, pay, pbytes);
        b->n += t;
        ref_bloc(op, a, 1);
    } else if (!deja(op, a, pay, pbytes)) put_state(op, nargs, a, pay, pbytes);
}

/* Réglage suivant d'un bloc (NULL à la fin) : toutes les tailles sont des multiples de 4. */
static const BlocHdr *suivant(const Bloc *b, uint32_t *pos) {
    if (*pos >= b->n) return NULL;
    const BlocHdr *h = (const BlocHdr *)(b->data + *pos);
    *pos += (uint32_t)sizeof *h + 4 * h->nargs + h->pbytes;
    return h;
}

/* =====================================================================================
 * Fil de rendu : tout ce qui suit jusqu'à « Méthodes » n'est appelé que par lui.
 * ===================================================================================== */

static uint8_t *s_scratch;
static size_t s_scratch_cap;
static uint8_t *scratch(size_t n) {
    if (n > s_scratch_cap) { free(s_scratch); s_scratch = malloc(n); s_scratch_cap = n; }
    return s_scratch;
}

/* Pixels Direct3D -> RGBA 8 bits (ordre des octets d'OpenGL). */
static void to_rgba(uint32_t fmt, const uint8_t *s, uint8_t *d, uint32_t n) {
    if (fmt == F_A8R8G8B8) {                    /* le plus courant : un mot à la fois */
        const uint32_t *restrict a = (const uint32_t *)s;
        uint32_t *restrict b = (uint32_t *)d;
        for (uint32_t i = 0; i < n; i++) b[i] = (a[i] & 0xFF00FF00u) | (a[i] >> 16 & 0xFFu) | (a[i] & 0xFFu) << 16;
        return;
    }
    for (uint32_t i = 0; i < n; i++, d += 4) {
        uint32_t v;
        switch (fmt) {
        case F_X8R8G8B8: d[0] = s[4 * i + 2]; d[1] = s[4 * i + 1]; d[2] = s[4 * i]; d[3] = 255; break;
        case F_A1R5G5B5: case F_X1R5G5B5:
            v = (uint32_t)s[2 * i] | (uint32_t)s[2 * i + 1] << 8;
            d[0] = (uint8_t)((v >> 10 & 31) * 255 / 31); d[1] = (uint8_t)((v >> 5 & 31) * 255 / 31); d[2] = (uint8_t)((v & 31) * 255 / 31);
            d[3] = fmt == F_X1R5G5B5 || (v & 0x8000u) ? 255 : 0;
            break;
        case F_A4R4G4B4:
            v = (uint32_t)s[2 * i] | (uint32_t)s[2 * i + 1] << 8;
            d[0] = (uint8_t)((v >> 8 & 15) * 17); d[1] = (uint8_t)((v >> 4 & 15) * 17); d[2] = (uint8_t)((v & 15) * 17);
            d[3] = (uint8_t)((v >> 12) * 17);
            break;
        case F_A8: d[0] = d[1] = d[2] = 0; d[3] = s[i]; break;
        case F_L8: d[0] = d[1] = d[2] = s[i]; d[3] = 255; break;
        case F_A8L8: d[0] = d[1] = d[2] = s[2 * i]; d[3] = s[2 * i + 1]; break;
        default: d[0] = d[1] = d[2] = d[3] = 255; break;
        }
    }
}

/* Miniature floue d'une grande image (un seul niveau, au moins 256 x 256, pixels 8 bits par
 * canal) : 64 pixels de large, moyenne de chaque bloc. Sert aux côtés des images fixes plein écran
 * en 16/9 (bandes_image), qui la floute au premier besoin (flouter_mini). */
static void faire_mini(Res *t, const uint8_t *rgba, uint32_t w, uint32_t h) {
    free(t->mini); t->mini = NULL;
    if (t->flou) { glDeleteTextures(1, &t->flou); t->flou = 0; }
    if (t->levels != 1 || w < 256 || h < 256 || (t->usage & 1u) || (t->fmt != F_A8R8G8B8 && t->fmt != F_X8R8G8B8)) return;
    uint32_t mw = 64, mh = h * 64u / w, bw = w / mw, bh;
    if (mh < 4) mh = 4;
    bh = h / mh;
    uint32_t n = bw * bh;
    uint8_t *m = n <= 256 ? malloc((size_t)mw * mh * 4) : NULL;     /* au-delà, les sommes débordent */
    if (!m) return;
    /* Deux canaux à la fois, et aucune division par pixel : le Cortex-A9 n'en a pas de matérielle. */
    for (uint32_t y = 0; y < mh; y++)
        for (uint32_t x = 0; x < mw; x++) {
            uint32_t rb = 0, va = 0;
            for (uint32_t j = 0; j < bh; j++) {
                const uint32_t *l = (const uint32_t *)rgba + (size_t)(y * bh + j) * w + x * bw;
                for (uint32_t i = 0; i < bw; i++) { rb += l[i] & 0x00FF00FFu; va += l[i] >> 8 & 0x00FF00FFu; }
            }
            uint8_t *d = m + (y * mw + x) * 4;
            d[0] = (uint8_t)((rb & 0xFFFFu) / n); d[2] = (uint8_t)((rb >> 16) / n);
            d[1] = (uint8_t)((va & 0xFFFFu) / n); d[3] = (uint8_t)((va >> 16) / n);
        }
    t->mini = m; t->mw = mw; t->mh = mh; t->mini_brute = 1;
}

/* Quatre flous 3 x 3. */
static void flouter_mini(Res *t) {
    uint32_t mw = t->mw, mh = t->mh;
    uint8_t *m = t->mini, *b = malloc((size_t)mw * mh * 4);
    t->mini_brute = 0;
    if (!b) return;
    for (int passe = 0; passe < 4; passe++) {
        for (uint32_t y = 0; y < mh; y++)
            for (uint32_t x = 0; x < mw; x++)
                for (int c = 0; c < 4; c++) {
                    uint32_t sum = 0, n = 0;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++) {
                            int yy = (int)y + dy, xx = (int)x + dx;
                            if (yy < 0 || xx < 0 || yy >= (int)mh || xx >= (int)mw) continue;
                            sum += m[((uint32_t)yy * mw + (uint32_t)xx) * 4 + (uint32_t)c]; n++;
                        }
                    b[(y * mw + x) * 4 + (uint32_t)c] = (uint8_t)(sum / n);
                }
        memcpy(m, b, (size_t)mw * mh * 4);
    }
    free(b);
}

/* ---- Mesures de la puce graphique (fichier « mesure_gpu.txt » dans le dossier de données de la Vita,
 * ou PES5_MESURE_GPU=1 sur PC, pour vérifier que la mesure n'abîme pas l'image) ----
 * Une image sur 20 est dessinée avec l'un des réglages ci-dessous, puce au repos au départ, puis on
 * attend la fin de ses dessins : les réglages sont ainsi comparés sur les mêmes scènes. Coûte de
 * petits à-coups, d'où le fichier. */
enum { E_ACTUEL, E_REJET, E_SOMMETS, E_N };
static const char *const E_NOM[E_N + 1] = {"actuel", "avec rejet alpha", "sommets seuls", "copie à l'écran"};
static int s_essai;                             /* réglage de l'image en cours */
static struct { uint64_t t; uint32_t n; } s_puce[E_N + 1];
static int s_zone_mesure;                       /* E_SOMMETS : découpe déjà en place */
static int mesure_gpu(void) {
#if defined(__vita__)
    static int oui = -1;
    if (oui < 0) {
        char path[512];
        host_os_data_path("mesure_gpu.txt", path, sizeof path);
        oui = host_os_stat(path, NULL, NULL) == 0;
    }
    return oui;
#else
    static int oui = -1;
    if (oui < 0) oui = getenv("PES5_MESURE_GPU") != NULL;
    return oui;
#endif
}

static void upload_level(Res *t, uint32_t l, const uint8_t *src) {
    uint32_t w = dim(t->w, l), h = dim(t->h, l);
    st_add(ST_TEX_N, 1);
    st_add(ST_TEX_KO, (uint64_t)level_pitch(t, l) * level_rows(t, l));
    glBindTexture(GL_TEXTURE_2D, t->gl);
    int dxt = fmt_dxt(t->fmt);
    if (dxt) {
        GLenum gf = dxt == 1 ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT : dxt == 3 ? GL_COMPRESSED_RGBA_S3TC_DXT3_EXT
                                                                          : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
        glCompressedTexImage2D(GL_TEXTURE_2D, (GLint)l, gf, (GLsizei)w, (GLsizei)h, 0,
                               (GLsizei)(level_pitch(t, l) * level_rows(t, l)), src);
    } else if (t->fmt == F_R5G6B5) {
        glTexImage2D(GL_TEXTURE_2D, (GLint)l, GL_RGB, (GLsizei)w, (GLsizei)h, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, src);
    } else {
        uint64_t t0 = host_os_perf_counter();
        uint8_t *rgba = scratch((size_t)w * h * 4);
        to_rgba(t->fmt, src, rgba, w * h);
        if (l == 0 && s_wide != 0.0f) faire_mini(t, rgba, w, h);
        st_add(ST_TEX_CONV, host_os_perf_counter() - t0);
        glBindTexture(GL_TEXTURE_2D, t->gl);
        glTexImage2D(GL_TEXTURE_2D, (GLint)l, GL_RGBA, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
}

/* ===================== Cibles de rendu (FBO) ===================== */

static struct { GLuint color, ds_rb, fbo, own_rb; uint32_t w, h; } s_fbo[64];
static int s_nfbo;

static GLuint fbo_for(GLuint color, uint32_t w, uint32_t h, int ds) {
    GLuint rb = 0;
    if (ds) {
        uint32_t dw, dh;
        phys_size(ds, &dw, &dh);
        rb = s_res[ds].rb;
        if (dw != w || dh != h) rb = 0xFFFFFFFFu;               /* tailles différentes : profondeur propre */
    }
    for (int i = 0; i < s_nfbo; i++)
        if (s_fbo[i].color == color && s_fbo[i].ds_rb == rb) return s_fbo[i].fbo;
    if (s_nfbo == 64) { glDeleteFramebuffers(1, &s_fbo[0].fbo); memmove(s_fbo, s_fbo + 1, sizeof s_fbo[0] * 63); s_nfbo--; }
    GLuint fbo, own = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    if (rb == 0xFFFFFFFFu) {
        glGenRenderbuffers(1, &own);
        glBindRenderbuffer(GL_RENDERBUFFER, own);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, (GLsizei)w, (GLsizei)h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, own);
    } else if (rb) {
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rb);
    }
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) host_log("  Direct3D : image hors écran incomplète (0x%X), %ux%u", st, w, h);
    s_fbo[s_nfbo].color = color; s_fbo[s_nfbo].ds_rb = rb; s_fbo[s_nfbo].fbo = fbo; s_fbo[s_nfbo].own_rb = own;
    s_fbo[s_nfbo].w = w; s_fbo[s_nfbo].h = h;
    s_nfbo++;
    return fbo;
}

static void forget_fbos(GLuint color) {
    for (int i = 0; i < s_nfbo;) {
        if (s_fbo[i].color == color) {
            glDeleteFramebuffers(1, &s_fbo[i].fbo);
            if (s_fbo[i].own_rb) glDeleteRenderbuffers(1, &s_fbo[i].own_rb);
            s_fbo[i] = s_fbo[--s_nfbo];
        } else i++;
    }
}

static uint32_t s_rt_w, s_rt_h;               /* taille vue par le jeu */
static uint32_t s_rt_pw, s_rt_ph;             /* taille réelle */
static int s_rt_has_depth;

static void bind_target(void) {
    if (!R.rt_dirty) return;
    R.rt_dirty = 0;
    Res *s = &s_res[R.rt];
    GLuint color = s->owner ? s_res[s->owner].gl : 0;
    surf_size(R.rt, &s_rt_w, &s_rt_h);
    phys_size(R.rt, &s_rt_pw, &s_rt_ph);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_for(color, s_rt_pw, s_rt_ph, R.ds));
    s_rt_has_depth = R.ds != 0;
}

/* Zone d'affichage réelle (pixels de la cible) d'une zone du jeu, et facteur à appliquer aux
 * abscisses de découpage. Image large : une zone pleine largeur couvre toute la cible et les
 * abscisses sont resserrées ; sinon la zone est simplement replacée (au centre pour le 4:3
 * sur le tampon d'écran). `etire` : dessin à étirer sur toute la largeur. */
typedef struct { GLint x, y; GLsizei w, h; float kx; } Zone;
static int s_etire;
static Zone zone_of(uint32_t vx, uint32_t vy, uint32_t vw, uint32_t vh) {
    Zone z = { (GLint)vx, (GLint)vy, (GLsizei)vw, (GLsizei)vh, 1.0f };
    if (s_wide == 0.0f || !R.ecran) return z;
    float pw = (float)s_rt_pw, ph = (float)s_rt_ph, w = (float)s_rt_w, h = (float)s_rt_h;
    float k = R.large || s_res[s_res[R.rt].owner].ecran ? 1.0f / s_wide : 1.0f;
    z.y = (GLint)arrondi((float)vy / h * ph);
    z.h = (GLsizei)(arrondi((float)(vy + vh) / h * ph) - z.y);
    if (R.large && vx == 0 && vw == s_rt_w) {
        z.x = 0; z.w = (GLsizei)s_rt_pw;
        z.kx = s_etire ? 1.0f : k;
    } else {
        float x0 = ((2.0f * (float)vx / w - 1.0f) * k + 1.0f) * 0.5f * pw;
        float x1 = ((2.0f * (float)(vx + vw) / w - 1.0f) * k + 1.0f) * 0.5f * pw;
        z.x = (GLint)arrondi(x0);
        z.w = (GLsizei)(arrondi(x1) - z.x);
    }
    return z;
}

/* ===================== Application des états ===================== */

static GLenum gl_cmp(uint32_t c) { return c >= 1 && c <= 8 ? (GLenum)(GL_NEVER + c - 1) : GL_ALWAYS; }
static GLenum gl_blend(uint32_t b) {
    switch (b) {
    case 1: return GL_ZERO; case 2: return GL_ONE; case 3: return GL_SRC_COLOR; case 4: return GL_ONE_MINUS_SRC_COLOR;
    case 5: return GL_SRC_ALPHA; case 6: return GL_ONE_MINUS_SRC_ALPHA; case 7: return GL_DST_ALPHA;
    case 8: return GL_ONE_MINUS_DST_ALPHA; case 9: return GL_DST_COLOR; case 10: return GL_ONE_MINUS_DST_COLOR;
    case 11: return GL_SRC_ALPHA_SATURATE;
    }
    return GL_ONE;
}
static GLenum gl_stencil_op(uint32_t o) {
    switch (o) {
    case 2: return GL_ZERO; case 3: return GL_REPLACE; case 4: case 7: return GL_INCR; case 5: case 8: return GL_DECR;
    case 6: return GL_INVERT;
    }
    return GL_KEEP;
}

static void color4(uint32_t argb, float *c) {
    c[0] = (float)(argb >> 16 & 255) / 255.0f; c[1] = (float)(argb >> 8 & 255) / 255.0f;
    c[2] = (float)(argb & 255) / 255.0f; c[3] = (float)(argb >> 24) / 255.0f;
}

static int s_stage_has_tex;        /* étage en cours : a-t-il une texture ? */

static void combine_arg(GLenum src_n, GLenum op_n, uint32_t arg, int alpha, int stage) {
    GLenum src;
    switch (arg & 0xFu) {
    case 1: src = stage ? GL_PREVIOUS : GL_PRIMARY_COLOR; break;   /* CURRENT */
    case 2: src = s_stage_has_tex ? GL_TEXTURE : stage ? GL_PREVIOUS : GL_PRIMARY_COLOR; break;   /* sans texture : couleur courante */
    case 3: src = GL_CONSTANT; break;                               /* TFACTOR */
    default: src = GL_PRIMARY_COLOR; break;                         /* DIFFUSE, SPECULAR, TEMP */
    }
    int comp = (arg & 0x10u) != 0, rep = alpha || (arg & 0x20u) != 0;
    glTexEnvi(GL_TEXTURE_ENV, src_n, (GLint)src);
    glTexEnvi(GL_TEXTURE_ENV, op_n, (GLint)(rep ? (comp ? GL_ONE_MINUS_SRC_ALPHA : GL_SRC_ALPHA)
                                                : (comp ? GL_ONE_MINUS_SRC_COLOR : GL_SRC_COLOR)));
}

/* Un étage de Direct3D -> combineur GL (couleur ou alpha). */
static void combine(int alpha, int stage, uint32_t op, uint32_t a1, uint32_t a2, uint32_t a0) {
    GLenum which = alpha ? GL_COMBINE_ALPHA : GL_COMBINE_RGB;
    GLenum s0 = alpha ? GL_SRC0_ALPHA : GL_SRC0_RGB, s1 = alpha ? GL_SRC1_ALPHA : GL_SRC1_RGB, s2 = alpha ? GL_SRC2_ALPHA : GL_SRC2_RGB;
    GLenum o0 = alpha ? GL_OPERAND0_ALPHA : GL_OPERAND0_RGB, o1 = alpha ? GL_OPERAND1_ALPHA : GL_OPERAND1_RGB;
    GLenum o2 = alpha ? GL_OPERAND2_ALPHA : GL_OPERAND2_RGB;
    GLenum scale = alpha ? GL_ALPHA_SCALE : GL_RGB_SCALE;
    GLenum mode = GL_MODULATE;
    float sc = 1.0f;
    uint32_t x1 = a1, x2 = a2, x3 = 0xFFFFFFFFu;               /* x3 : troisième argument (interpolation) */
    switch (op) {
    case 1: mode = GL_REPLACE; x1 = 1; break;                   /* DISABLE (alpha) : courant */
    case 2: mode = GL_REPLACE; break;                           /* SELECTARG1 */
    case 3: mode = GL_REPLACE; x1 = a2; break;                  /* SELECTARG2 */
    case 4: break;                                              /* MODULATE */
    case 5: sc = 2.0f; break;                                   /* MODULATE2X */
    case 6: sc = 4.0f; break;                                   /* MODULATE4X */
    case 7: mode = GL_ADD; break;
    case 8: mode = GL_ADD_SIGNED; break;
    case 9: mode = GL_ADD_SIGNED; sc = 2.0f; break;
    case 10: mode = GL_SUBTRACT; break;
    case 12: mode = GL_INTERPOLATE; x3 = 0x20u | 0; break;      /* BLENDDIFFUSEALPHA */
    case 13: mode = GL_INTERPOLATE; x3 = 0x20u | 2; break;      /* BLENDTEXTUREALPHA */
    case 14: mode = GL_INTERPOLATE; x3 = 0x20u | 3; break;      /* BLENDFACTORALPHA */
    case 16: mode = GL_INTERPOLATE; x3 = 0x20u | 1; break;      /* BLENDCURRENTALPHA */
    case 24: mode = alpha ? GL_MODULATE : GL_DOT3_RGB; break;   /* DOTPRODUCT3 */
    case 26: mode = GL_INTERPOLATE; x1 = a1; x2 = a2; x3 = a0; break;   /* LERP */
    default: once("opération d'étage de texture remplacée par MODULATE"); break;
    }
    glTexEnvi(GL_TEXTURE_ENV, which, (GLint)mode);
    combine_arg(s0, o0, x1, alpha, stage);
    if (mode != GL_REPLACE) combine_arg(s1, o1, x2, alpha, stage);
    if (mode == GL_INTERPOLATE) combine_arg(s2, o2, x3, alpha, stage);
    glTexEnvf(GL_TEXTURE_ENV, scale, sc);
}

static void apply_sampler(int s, Res *t) {
    const uint32_t *ts = R.tss[s];
    int mip = ts[18] != 0 && t->levels > 1;
    GLenum mag = ts[16] == 1 ? GL_NEAREST : GL_LINEAR;
    GLenum min;
    if (!mip) min = ts[17] == 1 ? GL_NEAREST : GL_LINEAR;
    else min = ts[17] == 1 ? (ts[18] == 1 ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_LINEAR)
                           : (ts[18] == 1 ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
    GLenum au = ts[13] == 1 ? GL_REPEAT : ts[13] == 2 ? GL_MIRRORED_REPEAT : GL_CLAMP_TO_EDGE;
    GLenum av = ts[14] == 1 ? GL_REPEAT : ts[14] == 2 ? GL_MIRRORED_REPEAT : GL_CLAMP_TO_EDGE;
    if (t->s_min != min) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (GLint)min); t->s_min = min; }
    if (t->s_mag != mag) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (GLint)mag); t->s_mag = mag; }
    if (t->s_au != au) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (GLint)au); t->s_au = au; }
    if (t->s_av != av) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (GLint)av); t->s_av = av; }
}

/* Lie une texture à l'unité active, avec ses réglages. */
static void lier_texture(int s, Res *t) {
    glBindTexture(GL_TEXTURE_2D, t->gl);
    apply_sampler(s, t);
}

static int s_in_program;

/* Dernier état envoyé à OpenGL : un match fait des centaines de dessins par image, presque
 * tous avec les mêmes réglages, et chaque appel a un coût sur la Vita. */
static struct {
    uint32_t key[12];
    int valid;
} s_gc;
static void gc_reset(void) { s_gc.valid = 0; }

/* États communs aux deux chemins de dessin. */
static void apply_raster(void) {
    bind_target();
    const uint32_t *rs = R.rs;
    int depth = rs[7] && s_rt_has_depth, stencil = rs[52] && s_rt_has_depth;
    uint32_t sb = rs[19], db = rs[20];
    if (sb == 12) { sb = 5; db = 6; } else if (sb == 13) { sb = 6; db = 5; }
    uint32_t k[12] = {
        (uint32_t)depth | (uint32_t)(rs[14] && s_rt_has_depth) << 1 | (uint32_t)(rs[15] != 0) << 2 |
            (uint32_t)(rs[27] != 0) << 3 | (uint32_t)stencil << 4 | (rs[168] & 15u) << 5 | (rs[9] == 1) << 9,
        depth ? rs[23] : 0, rs[22], rs[15] ? rs[25] : 0, rs[15] ? rs[24] : 0,
        rs[27] ? sb | db << 8 | rs[171] << 16 : 0,
        stencil ? rs[56] : 0, stencil ? rs[57] : 0, stencil ? rs[58] : 0,
        stencil ? rs[53] | rs[54] << 8 | rs[55] << 16 : 0, stencil ? rs[59] : 0, 0};
    if (s_gc.valid && !memcmp(s_gc.key, k, sizeof k)) return;
    memcpy(s_gc.key, k, sizeof k);
    s_gc.valid = 1;
    if (depth) {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(gl_cmp(rs[23]));
    } else glDisable(GL_DEPTH_TEST);
    glDepthMask(rs[14] && s_rt_has_depth ? GL_TRUE : GL_FALSE);
    if (rs[22] == 1) glDisable(GL_CULL_FACE);
    else { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glFrontFace(rs[22] == 2 ? GL_CW : GL_CCW); }
    if (rs[15]) { glEnable(GL_ALPHA_TEST); glAlphaFunc(gl_cmp(rs[25]), (float)(rs[24] & 255) / 255.0f); }
    else glDisable(GL_ALPHA_TEST);
    if (rs[27]) {
        glEnable(GL_BLEND);
        glBlendFunc(gl_blend(sb), gl_blend(db));
        GLenum eq = rs[171] == 2 ? GL_FUNC_SUBTRACT : rs[171] == 3 ? GL_FUNC_REVERSE_SUBTRACT : rs[171] == 4 ? GL_MIN
                  : rs[171] == 5 ? GL_MAX : GL_FUNC_ADD;
        glBlendEquation(eq);
    } else glDisable(GL_BLEND);
    if (stencil) {
        glEnable(GL_STENCIL_TEST);
        glStencilFunc(gl_cmp(rs[56]), (GLint)rs[57], rs[58]);
        glStencilOp(gl_stencil_op(rs[53]), gl_stencil_op(rs[54]), gl_stencil_op(rs[55]));
        glStencilMask(rs[59]);
    } else glDisable(GL_STENCIL_TEST);
    uint32_t cw = rs[168];
    glColorMask((cw & 1) != 0, (cw & 2) != 0, (cw & 4) != 0, (cw & 8) != 0);
    glShadeModel(rs[9] == 1 ? GL_FLAT : GL_SMOOTH);
}

/* Applique tous les états (simple et sûr ; à optimiser si le profilage le demande). */
static int apply_states(void) {
    apply_raster();
    const uint32_t *rs = R.rs;
    if (R.ps) once("shader de pixels demandé : dessin avec les étages fixes (pas encore traduit)");

    /* étages de texture */
    float tf[4];
    color4(rs[60], tf);
    int active = 0;
    for (int s = 0; s < s_units; s++) {
        glActiveTexture(GL_TEXTURE0 + (GLenum)s);
        if (active == s && R.tss[s][1] != 1) {
            Res *t = R.tex[s] ? &s_res[R.tex[s]] : NULL;
            glEnable(GL_TEXTURE_2D);
            if (t && t->kind == RK_TEX) lier_texture(s, t);
            else glBindTexture(GL_TEXTURE_2D, s_white);
            s_stage_has_tex = t && t->kind == RK_TEX;
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
            glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, tf);
            const uint32_t *ts = R.tss[s];
            combine(0, s, ts[1], ts[2], ts[3], ts[26]);
            combine(1, s, ts[4] == 1 ? 2 : ts[4], ts[4] == 1 ? 1 : ts[5], ts[6], ts[27]);
            active++;
        } else {
            glDisable(GL_TEXTURE_2D);
        }
    }
    glActiveTexture(GL_TEXTURE0);
    return active;
}

static void apply_fog(int rhw) {
    const uint32_t *rs = R.rs;
    uint32_t mode = rs[35] ? rs[35] : rs[140];
    if (!rs[28] || rhw || !mode) { glDisable(GL_FOG); return; }
    glEnable(GL_FOG);
    float c[4];
    color4(rs[34], c);
    glFogfv(GL_FOG_COLOR, c);
    if (mode == 3) {
        glFogi(GL_FOG_MODE, GL_LINEAR);
        glFogf(GL_FOG_START, u2f(rs[36]));
        glFogf(GL_FOG_END, u2f(rs[37]));
    } else {
        glFogi(GL_FOG_MODE, mode == 1 ? GL_EXP : GL_EXP2);
        glFogf(GL_FOG_DENSITY, u2f(rs[38]));
    }
}

/* ===================== Sommets ===================== */

static float *s_pos;
static uint8_t *s_col;
static float *s_tc[4];
static uint32_t s_vcap;

static void grow(uint32_t nv) {
    if (nv <= s_vcap) return;
    s_vcap = nv + 1024;
    s_pos = realloc(s_pos, s_vcap * 16);
    s_col = realloc(s_col, s_vcap * 4);
    for (int i = 0; i < 4; i++) s_tc[i] = realloc(s_tc[i], s_vcap * 8);
}

typedef struct { int rhw, has_col, ntex; uint32_t pos_off, col_off, tc_off[8]; } FvfLayout;

static void fvf_layout(uint32_t fvf, FvfLayout *L) {
    memset(L, 0, sizeof *L);
    uint32_t pos = fvf & 0x00Eu, off = 0;
    L->rhw = pos == 0x004u;
    off = L->rhw ? 16 : 12;
    if (pos >= 0x006u) off += 4 * ((pos - 0x004u) / 2);
    if (fvf & 0x010u) off += 12;                                /* normale */
    if (fvf & 0x020u) off += 4;                                 /* taille de point */
    if (fvf & 0x040u) { L->has_col = 1; L->col_off = off; off += 4; }
    if (fvf & 0x080u) off += 4;                                 /* spéculaire */
    L->ntex = (int)((fvf >> 8) & 0xFu);
    for (int t = 0; t < L->ntex && t < 8; t++) {
        uint32_t code = (fvf >> (16 + 2 * t)) & 3u;
        L->tc_off[t] = off;
        off += code == 0 ? 8 : code == 1 ? 12 : code == 2 ? 16 : 4;
    }
}

/* Dessins 2D (sommets déjà transformés) d'une image 16/9 sur une cible plein écran :
 * - couvrant toute la largeur (fondu, voile, pose de la scène) : étirés jusqu'aux bords (s_etire) ;
 * - image fixe plein écran (logo Konami, écran titre) : gardée en 4:3 au centre, sans
 *   déformation ; les côtés prolongent sa colonne de bord (bandes_image). Reconnue à sa
 *   texture (au moins 256 x 256, pas une cible de rendu) posée exactement sur tout l'écran ;
 *   les dessins suivants de la même texture sur toute la largeur suivent (bande du logo) ;
 * - bandeau (au moins 1/8 de la largeur, 3 fois plus large que haut) qui touche ou dépasse
 *   d'au plus 64 un bord de l'image 4:3 (titre des menus, barre des noms des équipes) : ce bord
 *   rejoint celui de l'écran ;
 * - texte défilant du bas des menus (g_pes5_decoupe) : découpé au bord de l'image 4:3, comme à
 *   l'origine (s_coupe, appliqué par ex_draw_fvf) ;
 * - dans un menu (peu de dessins 3D), élément entièrement hors de l'image 4:3 : le jeu l'a rangé là
 *   pour le cacher, il n'est pas dessiné (s_cache). Pendant une scène 3D, c'est un repère ou un nom
 *   de joueur, à sa place dans l'image élargie. */
#define DESSINS_SCENE 100u                    /* au moins autant de dessins par shader : scène 3D */
static uint32_t s_dessins_3d, s_dessins_3d_prec;   /* image en cours, image précédente */
static int s_image, s_coupe, s_cache;
static Res *s_img_t;
static float s_img_lo, s_img_hi, s_img_dx;
static float *s_vx, *s_vy, *s_vu;             /* image fixe : x, y du jeu et u d'origine des sommets */
static uint8_t *s_vc;                         /* image fixe : couleurs d'origine des sommets */
static uint32_t s_vxcap;

/* Convertit `count` sommets copiés par le jeu (pas `stride`). */
static void convert(const FvfLayout *L, const uint8_t *base, uint32_t stride, uint32_t count) {
    grow(count);
    float w2 = 2.0f / (float)s_rt_w, h2 = 2.0f / (float)s_rt_h, W = (float)s_rt_w, H = (float)s_rt_h;
    float lo = 1e9f, hi = -1e9f, ylo = 1e9f, yhi = -1e9f;
    int bord_g = 0, bord_d = 0;
    s_etire = s_image = s_cache = 0;
    if (L->rhw && R.large && R.ecran && count) {
        for (uint32_t i = 0; i < count; i++) {
            float q[2];
            memcpy(q, base + (size_t)i * stride, 8);
            if (q[0] < lo) lo = q[0];
            if (q[0] > hi) hi = q[0];
            if (q[1] < ylo) ylo = q[1];
            if (q[1] > yhi) yhi = q[1];
        }
        s_cache = (hi <= 0.0f || lo >= W) && s_dessins_3d < DESSINS_SCENE && s_dessins_3d_prec < DESSINS_SCENE;
        if (s_cache) return;
        Res *t = R.tex[0] && s_res[R.tex[0]].kind == RK_TEX ? &s_res[R.tex[0]] : NULL;
        int pleine = fabsf(lo) < 0.01f && fabsf(hi - W) < 0.01f;
        if (t && !(t->usage & 1u) && t->w >= 256 && t->h >= 256 && pleine && fabsf(ylo) < 0.01f && fabsf(yhi - H) < 0.01f)
            t->image = 1;
        s_image = t && t->image && pleine;
        s_etire = !s_image && lo <= 1.0f && hi >= W - 1.0f;
        if (!s_etire && !s_image && hi - lo >= W / 8.0f && hi - lo >= 3.0f * (yhi - ylo)) {
            bord_g = lo >= -64.0f && lo <= 1.0f;
            bord_d = hi <= W + 64.0f && hi >= W - 1.0f;
        }
        if (s_image) {
            if (s_vxcap < count) {
                s_vxcap = count;
                s_vx = realloc(s_vx, count * sizeof *s_vx);
                s_vy = realloc(s_vy, count * sizeof *s_vy);
                s_vu = realloc(s_vu, 4 * count * sizeof *s_vu);
                s_vc = realloc(s_vc, 4 * count);
            }
            s_img_t = t; s_img_lo = lo; s_img_hi = hi;
        }
    }
    Zone z = zone_of(0, 0, s_rt_w, s_rt_h);
    int tel_quel = z.kx == 1.0f && z.w == (GLsizei)s_rt_w && z.h == (GLsizei)s_rt_h;
    float dx = 1.0f / (float)z.w, dy = 1.0f / (float)z.h;     /* demi-pixel de Direct3D, en pixels réels */
    s_img_dx = dx;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *v = base + (size_t)i * stride;
        float p[4];
        memcpy(p, v, 16);
        float *o = s_pos + 4 * i;
        if (L->rhw) {
            float w = p[3] != 0.0f ? 1.0f / p[3] : 1.0f;
            if (tel_quel) {
                o[0] = ((p[0] + 0.5f) * w2 - 1.0f) * w;
                o[1] = ((p[1] + 0.5f) * h2 - 1.0f) * w;
            } else {
                o[0] = ((p[0] * w2 - 1.0f) * z.kx + dx) * w;
                o[1] = (p[1] * h2 - 1.0f + dy) * w;
                if (bord_g && p[0] <= lo + 0.5f) o[0] = -w;
                if (bord_d && p[0] >= hi - 0.5f) o[0] = w;
            }
            if (s_image) { s_vx[i] = p[0]; s_vy[i] = p[1]; }
            o[2] = (p[2] * 2.0f - 1.0f) * w;
            o[3] = w;
        } else {
            o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; o[3] = 1.0f;
        }
        uint8_t *c = s_col + 4 * i;
        if (L->has_col) { const uint8_t *s = v + L->col_off; c[0] = s[2]; c[1] = s[1]; c[2] = s[0]; c[3] = s[3]; }
        else c[0] = c[1] = c[2] = c[3] = 255;
        for (int t = 0; t < L->ntex && t < 4; t++) memcpy(s_tc[t] + 2 * i, v + L->tc_off[t], 8);
    }
}

static int prim_mode(uint32_t type, uint32_t n, GLenum *mode) {
    switch (type) {
    case 1: *mode = GL_POINTS; return (int)n;
    case 2: *mode = GL_LINES; return (int)(2 * n);
    case 3: *mode = GL_LINE_STRIP; return (int)(n + 1);
    case 4: *mode = GL_TRIANGLES; return (int)(3 * n);
    case 5: *mode = GL_TRIANGLE_STRIP; return (int)(n + 2);
    case 6: *mode = GL_TRIANGLE_FAN; return (int)(n + 2);
    }
    return 0;
}

/* Matrices et zone d'affichage pour un dessin. */
static int s_vp_valid;
static void set_transform(int rhw) {
    s_vp_valid = 0;
    glMatrixMode(GL_PROJECTION);
    if (rhw) {
        Zone z = zone_of(0, 0, s_rt_w, s_rt_h);
        glLoadIdentity();
        glViewport(z.x, z.y, z.w, z.h);
        HOST_DEPTH_RANGE(0.0f, 1.0f);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        return;
    }
    /* x' = kx x + w/W, y' = -y + w/H, z' = 2z - w, w' = w (correction Direct3D -> OpenGL) */
    s_etire = 0;
    Zone z = zone_of(R.vp.x, R.vp.y, R.vp.w, R.vp.h);
    float fix[16] = {z.kx, 0, 0, 0, 0, -1, 0, 0, 0, 0, 2, 0, 1.0f / (float)z.w, 1.0f / (float)z.h, -1, 1};
    glLoadMatrixf(fix);
    glMultMatrixf(R.proj);
    glViewport(z.x, z.y, z.w, z.h);
    HOST_DEPTH_RANGE(R.vp.minz, R.vp.maxz);
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(R.view);
    glMultMatrixf(R.world);
}

/* Dessin commun : sommets déjà convertis (count), indices éventuels. */
static void leave_programmable(void);
static void submit(const FvfLayout *L, GLenum mode, uint32_t nverts, const uint16_t *idx, uint32_t nidx) {
    leave_programmable();
    int units = apply_states();
    apply_fog(L->rhw);
    set_transform(L->rhw);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(4, GL_FLOAT, 0, s_pos);
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, s_col);
    for (int u = 0; u < s_units; u++) {
        glClientActiveTexture(GL_TEXTURE0 + (GLenum)u);
        int set = (int)(R.tss[u][11] & 7u);
        if (u < units && set < L->ntex && set < 4) {
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexCoordPointer(2, GL_FLOAT, 0, s_tc[set]);
        } else {
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        }
    }
    glClientActiveTexture(GL_TEXTURE0);
    if (idx) glDrawElements(mode, (GLsizei)nidx, GL_UNSIGNED_SHORT, idx);
    else glDrawArrays(mode, 0, (GLsizei)nverts);
}

/* Couleur unie (à 20 près par canal) dans la colonne u de la miniature, lignes v0 à v1 ? */
static int colonne_unie(const Res *t, float u, float v0, float v1) {
    int c = (int)plancher(u * (float)t->mw), r0 = (int)plancher(v0 * (float)t->mh), r1 = (int)plafond(v1 * (float)t->mh) - 1;
    int mw = (int)t->mw, mh = (int)t->mh;
    c = c < 0 ? 0 : c >= mw ? mw - 1 : c;
    r0 = r0 < 0 ? 0 : r0 >= mh ? mh - 1 : r0;
    r1 = r1 < r0 ? r0 : r1 >= mh ? mh - 1 : r1;
    int lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0};
    for (int r = r0; r <= r1; r++)
        for (int k = 0; k < 3; k++) {
            int v = t->mini[((size_t)r * (size_t)mw + (size_t)c) * 4 + (size_t)k];
            if (v < lo[k]) lo[k] = v;
            if (v > hi[k]) hi[k] = v;
        }
    return hi[0] - lo[0] <= 20 && hi[1] - lo[1] <= 20 && hi[2] - lo[2] <= 20;
}

/* Côtés d'une image fixe plein écran gardée en 4:3 (convert). Chaque côté reprend le dessin,
 * du bord de l'écran au bord de l'image :
 * - bord de l'image uni (le blanc du logo Konami) : sa colonne de bord est prolongée ;
 * - sinon (écran titre) : la miniature floue de l'image, étirée sur tout l'écran et assombrie,
 *   comme une image 4:3 à la télévision. Sans miniature, la colonne de bord est prolongée. */
static void bandes_image(const FvfLayout *L, GLenum mode, uint32_t n, const uint16_t *idx, uint32_t nidx) {
    Res *t = s_img_t;
    float k = 1.0f / s_wide, part = (1.0f - k) * 0.5f;
    int nt = L->ntex < 4 ? L->ntex : 4, set = (int)(R.tss[0][11] & 7u);
    if (set >= nt) set = 0;
    for (uint32_t i = 0; i < n; i++) {
        for (int u = 0; u < nt; u++) s_vu[4 * i + (uint32_t)u] = s_tc[u][2 * i];
        memcpy(s_vc + 4 * i, s_col + 4 * i, 4);
    }
    for (int cote = 0; cote < 2; cote++) {
        float bord = cote ? s_img_hi : s_img_lo, autre = cote ? s_img_lo : s_img_hi, ecran = cote ? 1.0f : -1.0f;
        float ub = 0.0f, v0 = 1e9f, v1 = -1e9f;
        if (nt) for (uint32_t m = 0; m < n; m++)
            if (fabsf(s_vx[m] - bord) < 0.5f) {
                float v = s_tc[set][2 * m + 1];
                ub = s_vu[4 * m + (uint32_t)set];
                if (v < v0) v0 = v;
                if (v > v1) v1 = v;
            }
        int flou = nt && t->mini && !colonne_unie(t, ub, v0, v1);
        if (flou && t->mini_brute) flouter_mini(t);
        if (flou && !t->flou) {
            glGenTextures(1, &t->flou);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, t->flou);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)t->mw, (GLsizei)t->mh, 0, GL_RGBA, GL_UNSIGNED_BYTE, t->mini);
        }
        for (uint32_t i = 0; i < n; i++) {
            float *o = s_pos + 4 * i;
            int ext = fabsf(s_vx[i] - bord) < 0.5f;
            o[0] = (ext ? ecran : ecran * k + s_img_dx) * o[3];
            uint32_t jb = i, ja = i;                  /* sommets des deux bords à la même hauteur */
            for (uint32_t m = 0; m < n; m++) {
                if (fabsf(s_vy[m] - s_vy[i]) >= 0.5f) continue;
                if (fabsf(s_vx[m] - bord) < 0.5f) jb = m;
                if (fabsf(s_vx[m] - autre) < 0.5f) ja = m;
            }
            for (int u = 0; u < nt; u++) {
                float a = s_vu[4 * jb + (uint32_t)u], b = s_vu[4 * ja + (uint32_t)u];
                s_tc[u][2 * i] = flou && !ext ? a + (b - a) * part : a;
            }
            uint8_t *c = s_col + 4 * i;
            memcpy(c, s_vc + 4 * i, 4);
            if (flou) for (int q = 0; q < 3; q++) c[q] = (uint8_t)(c[q] * 9u / 16u);
        }
        if (flou) { glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, t->flou); }
        if (idx) glDrawElements(mode, (GLsizei)nidx, GL_UNSIGNED_SHORT, idx);
        else glDrawArrays(mode, 0, (GLsizei)n);
        if (flou) glBindTexture(GL_TEXTURE_2D, t->gl);
    }
}

/* Dessin du pipeline fixe. Données : indices 16 bits rebasés (s'il y en a, complétés à
 * 8 octets), puis les sommets. a : type, primitives, pas, sommets, indices, texte à découper
 * au bord de l'image 4:3 (g_pes5_decoupe). */
static void ex_draw_fvf(const uint32_t *a, const uint8_t *pay) {
    uint32_t stride = a[2], nverts = a[3], nidx = a[4];
    GLenum mode;
    if (prim_mode(a[0], a[1], &mode) <= 0) return;
    FvfLayout L;
    fvf_layout(R.vs, &L);
    bind_target();
    const uint16_t *idx = nidx ? (const uint16_t *)pay : NULL;
    convert(&L, pay + ((nidx * 2u + 7u) & ~7u), stride, nverts);
    if (s_cache) return;
    s_coupe = a[5] && L.rhw && R.large && R.ecran;
    if (s_coupe) {                                    /* bord de l'image 4:3, en pixels réels */
        float k = 1.0f / s_wide, pw = (float)s_rt_pw;
        GLint x = (GLint)arrondi((1.0f - k) * 0.5f * pw);
        glEnable(GL_SCISSOR_TEST);
        glScissor(x, 0, (GLsizei)arrondi(k * pw), (GLsizei)s_rt_ph);
    }
    submit(&L, mode, nverts, idx, nidx);
    if (s_coupe) { glDisable(GL_SCISSOR_TEST); s_zone_mesure = 0; }
    if (s_image) bandes_image(&L, mode, nverts, idx, nidx);
}

/* ===================== Captures (PES5_SHOTS ou fichier « captures ») ===================== */

static void capture(uint32_t frame) {
    uint32_t w, h;
    phys_size(R.bb_surf, &w, &h);
    uint8_t *px = malloc((size_t)w * h * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_for(s_res[R.bb_tex].gl, w, h, R.auto_ds));
    glReadPixels(0, 0, (GLsizei)w, (GLsizei)h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    char name[64], path[512];
    snprintf(name, sizeof name, "capture_%05u.bmp", frame);
    host_os_data_path(name, path, sizeof path);
    intptr_t f = host_os_open(path, HOST_OPEN_WRITE | HOST_OPEN_CREATE | HOST_OPEN_TRUNC);
    if (f >= 0) {
        uint8_t hdr[54] = {'B', 'M'};
        uint32_t size = w * h * 4;
        *(uint32_t *)(hdr + 2) = 54 + size; *(uint32_t *)(hdr + 10) = 54; *(uint32_t *)(hdr + 14) = 40;
        *(int32_t *)(hdr + 18) = (int32_t)w; *(int32_t *)(hdr + 22) = -(int32_t)h;   /* rangée 0 = haut */
        *(uint16_t *)(hdr + 26) = 1; *(uint16_t *)(hdr + 28) = 32;
        host_os_write(f, hdr, 54);
        for (uint32_t i = 0; i < w * h; i++) { uint8_t t = px[4 * i]; px[4 * i] = px[4 * i + 2]; px[4 * i + 2] = t; }
        host_os_write(f, px, size);
        host_os_close(f);
        host_log("  capture de l'image %u -> %s", frame, path);
    }
    free(px);
    R.rt_dirty = 1;
}

/* ===================== Présentation ===================== */

static void present_to_screen(int mesuree) {
    leave_programmable();
    gc_reset();
    s_vp_valid = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, s_screen_w, s_screen_h);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE); glDisable(GL_FOG); glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    for (int s = 1; s < s_units; s++) { glActiveTexture(GL_TEXTURE0 + (GLenum)s); glDisable(GL_TEXTURE_2D); }
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_2D);
    Res *bb = &s_res[R.bb_tex];
    glBindTexture(GL_TEXTURE_2D, bb->gl);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); bb->s_min = GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); bb->s_mag = GL_LINEAR;
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    uint32_t bw, bh;
    phys_size(R.bb_surf, &bw, &bh);
    float sx = (float)s_screen_w / (float)bw, sy = (float)s_screen_h / (float)bh;
    float k = sx < sy ? sx : sy;
    float hw = (float)bw * k / (float)s_screen_w, hh = (float)bh * k / (float)s_screen_h;
    float pos[16] = {-hw, hh, 0, 1, hw, hh, 0, 1, -hw, -hh, 0, 1, hw, -hh, 0, 1};
    float tc[8] = {0, 0, 1, 0, 0, 1, 1, 1};                      /* rangée 0 (haut) en haut de l'écran */
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(4, GL_FLOAT, 0, pos);
    glDisableClientState(GL_COLOR_ARRAY);
    glColor4f(1, 1, 1, 1);
    glClientActiveTexture(GL_TEXTURE0);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexCoordPointer(2, GL_FLOAT, 0, tc);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    uint64_t t0 = host_os_perf_counter();
    if (mesuree) {
        glFinish();
        uint64_t t1 = host_os_perf_counter();
        __atomic_fetch_add(&s_puce[E_N].t, t1 - t0, __ATOMIC_RELAXED);
        __atomic_fetch_add(&s_puce[E_N].n, 1, __ATOMIC_RELAXED);
        t0 = t1;
    }
    host_os_gfx_swap();
    st_add(ST_SWAP, host_os_perf_counter() - t0);
    R.rt_dirty = 1;
}

static void ex_present(uint32_t frame, uint32_t shot) {
    s_dessins_3d_prec = s_dessins_3d;
    s_dessins_3d = 0;
    if (shot) capture(frame);
    if (mesure_gpu() && frame % 20 == 0) {
        uint64_t t0 = host_os_perf_counter();
        glFinish();
        __atomic_fetch_add(&s_puce[s_essai].t, host_os_perf_counter() - t0, __ATOMIC_RELAXED);
        __atomic_fetch_add(&s_puce[s_essai].n, 1, __ATOMIC_RELAXED);
    }
    s_essai = E_ACTUEL;
    present_to_screen(mesure_gpu() && frame % 20 == 0);
    if (mesure_gpu() && frame % 20 == 19) {     /* réglage de l'image suivante */
        glFinish();
        s_essai = (int)((frame + 1) / 20 % E_N);
        s_zone_mesure = 0;
        gc_reset();
    }
    R.frames = frame;
    STORE(s_done_frames, frame);
}

/* ===================== Effacement ===================== */

/* Zone d'effacement : une zone pleine largeur efface aussi les côtés ajoutés par le 16/9. */
static void scissor_zone(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    s_etire = 0;
    Zone z = zone_of(x, y, w, h);
    if (s_wide != 0.0f && R.ecran && x == 0 && w == s_rt_w) { z.x = 0; z.w = (GLsizei)s_rt_pw; }
    if (s_essai == E_SOMMETS && R.ecran) { z.x = z.y = 0; z.w = z.h = 8; }
    /* Sur la Vita, vitaGL applique une découpe en dessinant sur tout l'écran : rien à découper, rien à faire. */
    if (z.x <= 0 && z.y <= 0 && z.x + z.w >= (GLsizei)s_rt_pw && z.y + z.h >= (GLsizei)s_rt_ph) { glDisable(GL_SCISSOR_TEST); return; }
    glEnable(GL_SCISSOR_TEST);
    glScissor(z.x, z.y, z.w, z.h);
}

/* a : nombre de rectangles, drapeaux, couleur, profondeur, stencil ; données : rectangles. */
static void ex_clear(const uint32_t *a, const uint8_t *rects) {
    leave_programmable();
    uint32_t count = a[0], flags = a[1], color = a[2], stencil = a[4];
    float z = u2f(a[3]);
    bind_target();
    GLbitfield bits = 0;
    if (flags & 1u) { float c[4]; color4(color, c); glClearColor(c[0], c[1], c[2], c[3]); bits |= GL_COLOR_BUFFER_BIT; }
    if ((flags & 2u) && s_rt_has_depth) { HOST_CLEAR_DEPTH(z); bits |= GL_DEPTH_BUFFER_BIT; }
    if ((flags & 4u) && s_rt_has_depth) { glClearStencil((GLint)stencil); bits |= GL_STENCIL_BUFFER_BIT; }
    if (!bits) return;
    gc_reset();
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glStencilMask(0xFFFFFFFFu);
    s_zone_mesure = 0;
    if (count) {
        for (uint32_t i = 0; i < count; i++) {
            int32_t r[4];
            memcpy(r, rects + 16 * i, 16);
            if (r[0] <= 0 && r[2] >= (int32_t)s_rt_w) { r[0] = 0; r[2] = (int32_t)s_rt_w; }
            scissor_zone((uint32_t)r[0], (uint32_t)r[1], (uint32_t)(r[2] - r[0]), (uint32_t)(r[3] - r[1]));
            glClear(bits);
        }
    } else {
        scissor_zone(R.vp.x, R.vp.y, R.vp.w, R.vp.h);
        glClear(bits);
    }
    glDisable(GL_SCISSOR_TEST);
}

/* ===================== Shaders de sommets (programmes) =====================
 * Un programme = un shader de sommets + un programme de pixels, celui-ci dépendant des
 * étages de texture, du test alpha, du brouillard et du spéculaire. */
#define MAX_FS 128
#define MAX_PROGS 512
typedef struct { HfsKey key; GLuint obj; } FsEntry;
typedef struct {
    int vs, fs;
    GLuint prog;
    GLint u_c, u_hfix, u_tf, u_fogc, u_aref, attr[HVS_MAX_ATTR];
    uint32_t cgen;
    float hfix[4], tf[4], fogc[4], aref;
} Prog;
static FsEntry s_fs[MAX_FS];
static int s_nfs;
static Prog s_prog[MAX_PROGS];
static int s_nprog;
static uint32_t s_attr_on;
static GLuint s_cur_prog;
static struct { const void *prog; uint32_t base; GLuint buf[16]; uint32_t stride[16]; } s_attr_memo;

#if defined(__vita__)
#include <vitashark.h>
static void shark_message(const char *msg, shark_log_level level, int line) {
    if (level == SHARK_LOG_ERROR) host_log("  compilateur de shaders, ligne %d : %s", line, msg);
}
#define SHADER_KIND(frag) ((frag) ? GL_CG_FRAGMENT_SHADER_EXT : GL_CG_VERTEX_SHADER_EXT)
#else
#define SHADER_KIND(frag) ((frag) ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER)
#endif

static GLuint compile_shader(int frag, const char *src, const char *what) {
#if defined(__vita__)
    static int hooked;
    if (!hooked++) shark_install_log_cb(shark_message);
#endif
    GLuint s = glCreateShader(SHADER_KIND(frag));
    GLint len = (GLint)strlen(src), ok = 0;
    glShaderSource(s, 1, &src, &len);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (ok) return s;
    host_log("  *** Direct3D : échec de compilation (%s) :", what);
#if !defined(__vita__)
    char log[2048] = "";
    glGetShaderInfoLog(s, sizeof log, NULL, log);
    host_log("%s", log);
#endif
    host_log("%s", src);
    return 0;
}

static int fs_lookup(const HfsKey *k) {
    for (int i = 0; i < s_nfs; i++) if (!memcmp(&s_fs[i].key, k, sizeof *k)) return i;
    if (s_nfs == MAX_FS) { once("trop de programmes de pixels"); return -1; }
    static char src[8192];
    /* Vita : calculs en 16 bits ; si le compilateur les refuse, retour à une forme plus simple
     * puis au 32 bits, pour tous les programmes suivants (voir hfs_generate). */
#if defined(__vita__)
    static int precision;
#else
    static int precision = 2;
#endif
    GLuint obj;
    for (;; precision++) {
        hfs_generate(k, precision, src, sizeof src);
        obj = compile_shader(1, src, "programme de pixels");
        if (obj || precision == 2) break;
        host_log("  programmes de pixels : précision %d refusée, essai de la suivante", precision);
    }
    if (!obj) return -1;
    s_fs[s_nfs].key = *k;
    s_fs[s_nfs].obj = obj;
    return s_nfs++;
}

static Prog *prog_lookup(int vs, int fs) {
    static Prog *last;
    if (last && last->vs == vs && last->fs == fs) return last;
    for (int i = 0; i < s_nprog; i++)
        if (s_prog[i].vs == vs && s_prog[i].fs == fs) return last = &s_prog[i];
    VsEntry *v = s_vs[vs];
    if (s_nprog == MAX_PROGS) { once("trop de programmes de shaders"); return NULL; }
    if (!v->obj && !(v->obj = compile_shader(0, v->src, "shader de sommets"))) { v->bad = 1; return NULL; }
    GLuint pr = glCreateProgram();
    glAttachShader(pr, v->obj);
    glAttachShader(pr, s_fs[fs].obj);
    glLinkProgram(pr);
    GLint ok = 0;
    glGetProgramiv(pr, GL_LINK_STATUS, &ok);
    if (!ok) {
        host_log("  *** Direct3D : échec d'assemblage du programme (shader %d, pixels %d)", vs, fs);
#if !defined(__vita__)
        char log[2048] = "";
        glGetProgramInfoLog(pr, sizeof log, NULL, log);
        host_log("%s", log);
#endif
        v->bad = 1;
        return NULL;
    }
    Prog *p = &s_prog[s_nprog++];
    memset(p, 0, sizeof *p);
    p->vs = vs; p->fs = fs; p->prog = pr;
    p->cgen = 0xFFFFFFFFu; p->aref = -1.0f; p->hfix[0] = -1.0f; p->tf[0] = -1.0f; p->fogc[0] = -1.0f;
    p->u_c = glGetUniformLocation(pr, "c");
    p->u_hfix = glGetUniformLocation(pr, "hfix");
    p->u_tf = glGetUniformLocation(pr, "tf");
    p->u_fogc = glGetUniformLocation(pr, "fogc");
    p->u_aref = glGetUniformLocation(pr, "aref");
    for (int r = 0; r < HVS_MAX_ATTR; r++) {
        char name[8];
        snprintf(name, sizeof name, "v%d", r);
        p->attr[r] = v->info.attr[r].present && v->info.attr[r].used ? glGetAttribLocation(pr, name) : -1;
    }
    glUseProgram(pr);
    s_cur_prog = pr;
    for (int s = 0; s < s_fs[fs].key.nstages; s++) {
        char name[8];
        snprintf(name, sizeof name, "t%d", s);
        GLint u = s_fs[fs].key.s[s].has_tex ? glGetUniformLocation(pr, name) : -1;
        if (u != -1) glUniform1i(u, s);
    }
    return last = p;
}

/* Passe aux dessins par shader. Un pilote de PC recopie tous les tableaux actifs jusqu'au plus grand indice
 * du dessin : ceux du dernier dessin sans shader, plus courts, seraient lus au-delà de leur fin. vitaGL les
 * tient à part et ne les lit pas. */
static void enter_programmable(void) {
    if (s_in_program) return;
    s_in_program = 1;
#if !defined(__vita__)
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    for (int u = 0; u < s_units; u++) {
        glClientActiveTexture(GL_TEXTURE0 + (GLenum)u);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    }
    glClientActiveTexture(GL_TEXTURE0);
#endif
}

/* Revient au pipeline fixe (dessins sans shader, présentation à l'écran). */
static void leave_programmable(void) {
    if (!s_in_program) return;
    s_in_program = 0;
    s_cur_prog = 0;
    s_attr_memo.prog = NULL;
    glUseProgram(0);
    for (int i = 0; i < 16; i++) if (s_attr_on >> i & 1u) glDisableVertexAttribArray((GLuint)i);
    s_attr_on = 0;
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

/* Lie un tampon pour un dessin. Son contenu est envoyé à chaque Unlock du jeu
 * (ex_buf_update) ; dirty dit qu'il a changé depuis la dernière liaison. */
static void sync_buffer(Res *b, GLenum target) {
    glBindBuffer(target, b->buf);
    b->dirty = 0;
}

/* Diagnostic : PES5_VS_SKIP="6001:5,6002:7+9,6003:all" n'exécute pas, à l'image indiquée,
 * les dessins faits avec ces shaders (poignées en hexadécimal). */
static int vs_skipped(void) {
    static const char *plan;
    static int init;
    if (!init) { init = 1; plan = getenv("PES5_VS_SKIP"); }
    if (!plan) return 0;
    uint32_t frame = R.frames + 1;
    for (const char *c = plan; *c;) {
        char *e;
        uint32_t f = (uint32_t)strtoul(c, &e, 10);
        c = e;
        if (*c == ':') c++;
        while (*c && *c != ',') {
            if (!strncmp(c, "all", 3)) { if (f == frame) return 1; c += 3; }
            else {
                uint32_t h = (uint32_t)strtoul(c, &e, 16);
                if (e == c) break;
                if (f == frame && h == R.vs) return 1;
                c = e;
            }
            if (*c == '+') c++;
        }
        if (*c == ',') c++;
    }
    return 0;
}

/* Le test alpha oblige la puce de la Vita à attendre chaque pixel avant de décider de sa profondeur.
 * Quand il n'écarte que des pixels d'alpha nul, mélangés par leur alpha (donc invisibles de toute
 * façon), on s'en passe. Reste ce que ces pixels écriraient ailleurs :
 * - la profondeur : rien si elle n'est pas écrite. L'herbe (texture à 4 niveaux) et l'éclairage du
 *   terrain (alpha multiplié par le facteur de texture), dessinés avec le test « toujours », réécrivent
 *   celle du sol : 83 % des pixels écartés dans PES3, aucun écart sur 58 images. Les petits motifs
 *   posés au sol, eux, passeraient devant d'autres objets : ils gardent leur test ;
 * - le stencil : les ombres y mettent 1 pour ne pas se superposer, et tous les autres dessins de PES3
 *   le remettent à 0. Les couches de la pelouse passent avant les ombres : il est déjà à 0.
 * PES5_BILAN compte les pixels où ce serait faux. */
static int rejet_inutile(const uint32_t *rs) {
    uint32_t sb = rs[19], db = rs[20];
    int sol = rs[23] == 8 && (R.tss[0][6] == 3 || (R.tex[0] && s_res[R.tex[0]].levels == 4));
    if (sb == 12) { sb = 5; db = 6; }
    int stencil = !rs[52] || (rs[56] == 8 && (rs[55] == 1 || rs[55] == 2));     /* 1 : garder, 2 : zéro */
    return rs[27] && sb == 5 && db == 6 && rs[171] <= 1 && !(rs[24] & 255u) && (rs[25] == 5 || rs[25] == 6) && stencil &&
           (!rs[14] || !rs[7] || sol) && s_essai != E_REJET;
}

static Prog *vs_begin(VsEntry **out) {
    if (vs_skipped()) return NULL;
    int id = ((int)R.vs - 3) / 2;
    VsEntry *v = id >= 0 && id < __atomic_load_n(&s_nvs, __ATOMIC_ACQUIRE) ? s_vs[id] : NULL;
    if (!v || v->bad) { once("dessin avec un shader de sommets inconnu ou non traduit (ignoré)"); return NULL; }
    if (R.ps) once("shader de pixels demandé : étages de texture utilisés à la place");
    const uint32_t *rs = R.rs;
    HfsKey k;
    memset(&k, 0, sizeof k);
    for (int s = 0; s < HFS_MAX_STAGES && R.tss[s][1] != 1; s++) {
        const uint32_t *t = R.tss[s];
        HfsStage *o = &k.s[k.nstages++];
        o->cop = (uint8_t)t[1]; o->c1 = (uint8_t)t[2]; o->c2 = (uint8_t)t[3]; o->c0 = (uint8_t)t[26];
        o->aop = (uint8_t)t[4]; o->a1 = (uint8_t)t[5]; o->a2 = (uint8_t)t[6]; o->a0 = (uint8_t)t[27];
        o->result = (uint8_t)t[28];
        o->tci = (uint8_t)(t[11] & 7u);
        o->has_tex = R.tex[s] && s_res[R.tex[s]].kind == RK_TEX;
    }
    k.atest = rs[15] && rs[25] != 8 && !rejet_inutile(rs) ? (uint8_t)rs[25] : 0;
    k.fog = rs[28] && v->info.writes_fog;
    k.spec = rs[29] && v->info.writes_d1;
    if (rs[28] && rs[35]) once("brouillard par pixel avec un shader de sommets : brouillard par sommet utilisé");
    int fs = fs_lookup(&k);
    if (fs < 0) return NULL;
    Prog *p = prog_lookup(id, fs);
    if (!p) return NULL;
    apply_raster();
    if (s_cur_prog != p->prog) { glUseProgram(p->prog); s_cur_prog = p->prog; }
    enter_programmable();
    static struct { Zone z; float minz, maxz; } last_vp;
    s_etire = 0;
    Zone z = zone_of(R.vp.x, R.vp.y, R.vp.w, R.vp.h);
    if (!s_vp_valid || memcmp(&last_vp.z, &z, sizeof z) || last_vp.minz != R.vp.minz || last_vp.maxz != R.vp.maxz) {
        last_vp.z = z; last_vp.minz = R.vp.minz; last_vp.maxz = R.vp.maxz;
        s_vp_valid = 1;
        glViewport(z.x, z.y, z.w, z.h);
        HOST_DEPTH_RANGE(R.vp.minz, R.vp.maxz);
    }
    for (int s = 0; s < k.nstages; s++) {
        if (!k.s[s].has_tex) continue;
        Res *t = &s_res[R.tex[s]];
        glActiveTexture(GL_TEXTURE0 + (GLenum)s);
        lier_texture(s, t);
    }
    glActiveTexture(GL_TEXTURE0);

    if (p->cgen != R.vsc_gen) {
        glUniform4fv(p->u_c, v->info.nconst, R.vsc);
        p->cgen = R.vsc_gen;
    }
    float hf[4] = { 1.0f / (float)z.w, 1.0f / (float)z.h, z.kx, 0.0f }, tf[4], fc[4], ar = (float)(rs[24] & 255u) / 255.0f;
    color4(rs[60], tf);
    color4(rs[34], fc);
    if (memcmp(p->hfix, hf, 16)) { glUniform4fv(p->u_hfix, 1, hf); memcpy(p->hfix, hf, 16); }
    if (p->u_tf != -1 && memcmp(p->tf, tf, 16)) { glUniform4fv(p->u_tf, 1, tf); memcpy(p->tf, tf, 16); }
    if (p->u_fogc != -1 && memcmp(p->fogc, fc, 16)) { glUniform4fv(p->u_fogc, 1, fc); memcpy(p->fogc, fc, 16); }
    if (p->u_aref != -1 && p->aref != ar) { glUniform1f(p->u_aref, ar); p->aref = ar; }
    *out = v;
    st_add(ST_VS_DRAWS, 1);
    s_dessins_3d++;
    return p;
}

/* Lie les entrées du shader. up : sommets copiés par le jeu (flux 0), sinon les tampons. */
static int vs_bind_attrs(const Prog *p, const VsEntry *v, uint32_t base_vertex, const uint8_t *up, uint32_t up_stride) {
    if (!up && s_attr_memo.prog == p && s_attr_memo.base == base_vertex) {
        int same = 1;                               /* mêmes tampons qu'au dessin précédent ? */
        for (int r = 0; r < HVS_MAX_ATTR && same; r++) {
            const HvsAttr *a = &v->info.attr[r];
            if (!a->present || !a->used || p->attr[r] < 0) continue;
            Res *b = &s_res[R.svb[a->stream]];
            same = R.svb[a->stream] && !b->dirty && b->buf == s_attr_memo.buf[a->stream] &&
                   R.sstride[a->stream] == s_attr_memo.stride[a->stream];
        }
        if (same) return 1;
    }
    s_attr_memo.prog = NULL;
    uint32_t want = 0;
    for (int r = 0; r < HVS_MAX_ATTR; r++) {
        const HvsAttr *a = &v->info.attr[r];
        GLint loc = p->attr[r];
        if (!a->present || !a->used || loc < 0) continue;
        static const struct { GLint n; GLenum type; GLboolean norm; } F[8] = {
            {1, GL_FLOAT, 0}, {2, GL_FLOAT, 0}, {3, GL_FLOAT, 0}, {4, GL_FLOAT, 0},
            {4, GL_UNSIGNED_BYTE, 1}, {4, GL_UNSIGNED_BYTE, 0}, {2, GL_SHORT, 0}, {4, GL_SHORT, 0}};
        uint32_t stride;
        const void *ptr;
        if (up) {
            stride = up_stride;
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            ptr = up + a->offset + (size_t)base_vertex * stride;
        } else {
            int vb = R.svb[a->stream];
            if (!vb) { once("flux de sommets non défini pour un shader (dessin ignoré)"); return 0; }
            stride = R.sstride[a->stream];
            sync_buffer(&s_res[vb], GL_ARRAY_BUFFER);
            ptr = (const void *)(uintptr_t)(a->offset + base_vertex * stride);
        }
        glVertexAttribPointer((GLuint)loc, F[a->type].n, F[a->type].type, F[a->type].norm, (GLsizei)stride, ptr);
        want |= 1u << loc;
    }
    uint32_t diff = want ^ s_attr_on;
    for (int i = 0; i < 16; i++) {
        if (!(diff >> i & 1u)) continue;
        if (want >> i & 1u) glEnableVertexAttribArray((GLuint)i);
        else glDisableVertexAttribArray((GLuint)i);
    }
    s_attr_on = want;
    if (!up) {
        s_attr_memo.prog = p;
        s_attr_memo.base = base_vertex;
        for (int k = 0; k < 16; k++) {
            s_attr_memo.buf[k] = R.svb[k] ? s_res[R.svb[k]].buf : 0;
            s_attr_memo.stride[k] = R.sstride[k];
        }
    }
    return 1;
}

static void vs_draw_arrays(uint32_t type, uint32_t n, uint32_t start, const uint8_t *up, uint32_t up_stride) {
    GLenum mode;
    int count = prim_mode(type, n, &mode);
    VsEntry *v;
    Prog *p;
    if (count <= 0 || !(p = vs_begin(&v))) return;
    if (vs_bind_attrs(p, v, 0, up, up_stride)) glDrawArrays(mode, (GLint)start, (GLsizei)count);
}

static void vs_draw_indexed(uint32_t type, uint32_t n, uint32_t start, uint32_t base_vertex) {
    GLenum mode;
    int count = prim_mode(type, n, &mode);
    VsEntry *v;
    Prog *p;
    if (count <= 0 || !R.ib || !(p = vs_begin(&v))) return;
    if (!vs_bind_attrs(p, v, base_vertex, NULL, 0)) return;
    Res *ib = &s_res[R.ib];
    sync_buffer(ib, GL_ELEMENT_ARRAY_BUFFER);
    int i32 = ib->fmt == F_INDEX32;
    glDrawElements(mode, (GLsizei)count, i32 ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT,
                   (const void *)(uintptr_t)(start * (i32 ? 4u : 2u)));
}

/* a : type, primitives, indices 32 bits ?, pas ; données : indices rebasés (complétés à
 * 8 octets), puis les sommets. */
static void vs_draw_indexed_up(const uint32_t *a, const uint8_t *pay) {
    GLenum mode;
    int count = prim_mode(a[0], a[1], &mode);
    int i32 = (int)a[2];
    VsEntry *v;
    Prog *p;
    if (count <= 0 || !(p = vs_begin(&v))) return;
    uint32_t ib = ((uint32_t)count * (i32 ? 4u : 2u) + 7u) & ~7u;
    if (!vs_bind_attrs(p, v, 0, pay + ib, a[3])) return;
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glDrawElements(mode, (GLsizei)count, i32 ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT, pay);
}

/* ===================== Ressources (côté OpenGL) ===================== */

static void ex_tex_new(int i) {
    Res *t = &s_res[i];
    glGenTextures(1, &t->gl);
    glBindTexture(GL_TEXTURE_2D, t->gl);
#if !defined(__vita__)
    /* Direct3D accepte une chaîne de niveaux incomplète (4 niveaux pour la pelouse) ; pour
     * OpenGL, il faut le dire, sinon la texture est incomplète et se lit en noir. */
    glTexParameteri(GL_TEXTURE_2D, 0x813D /* GL_TEXTURE_MAX_LEVEL */, t->levels ? (GLint)t->levels - 1 : 1000);
#endif
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); t->s_min = GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); t->s_mag = GL_LINEAR;
    t->s_au = t->s_av = GL_REPEAT;
    if (t->usage & 1u) {                                        /* cible de rendu */
        if (t->ecran && s_wide != 0.0f) { t->pw = (uint32_t)s_screen_w; t->ph = (uint32_t)s_screen_h; }
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)(t->pw ? t->pw : t->w), (GLsizei)(t->pw ? t->ph : t->h), 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        t->s_au = t->s_av = GL_CLAMP_TO_EDGE;
    }
}

static void ex_depth_new(int i) {
    Res *s = &s_res[i];
    glGenRenderbuffers(1, &s->rb);
    glBindRenderbuffer(GL_RENDERBUFFER, s->rb);
    if (s->ecran && s_wide != 0.0f) { s->pw = (uint32_t)s_screen_w; s->ph = (uint32_t)s_screen_h; }
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, (GLsizei)(s->pw ? s->pw : s->w), (GLsizei)(s->pw ? s->ph : s->h));
}

static GLenum buf_target(const Res *b) { return b->kind == RK_IB ? GL_ELEMENT_ARRAY_BUFFER : GL_ARRAY_BUFFER; }

static void ex_buf_new(int i) {
    Res *b = &s_res[i];
    GLenum tg = buf_target(b);
    glGenBuffers(1, &b->buf);
    glBindBuffer(tg, b->buf);
    glBufferData(tg, (GLsizeiptr)(b->size ? b->size : 4u), NULL, GL_STATIC_DRAW);
    glBindBuffer(tg, 0);
    b->dirty = 1;
}

/* a : ressource, décalage, octets ; données : le contenu écrit par le jeu. */
static void ex_buf_update(const uint32_t *a, const uint8_t *pay) {
    Res *b = &s_res[a[0]];
    GLenum tg = buf_target(b);
    glBindBuffer(tg, b->buf);
    glBufferSubData(tg, (GLintptr)a[1], (GLsizeiptr)a[2], pay);
    glBindBuffer(tg, 0);
    b->dirty = 1;
    st_add(ST_UPLOAD, a[2]);
}

static void ex_tex_free(int ti) {
    Res *t = &s_res[ti];
    for (int s = 0; s < NSTAGES; s++) if (R.tex[s] == ti) R.tex[s] = 0;
    forget_fbos(t->gl);
    glDeleteTextures(1, &t->gl);
    free(t->mini); t->mini = NULL;
    if (t->flou) { glDeleteTextures(1, &t->flou); t->flou = 0; }
    for (int l = 0; l < 16; l++) if (t->surf[l]) __atomic_store_n(&s_res[t->surf[l]].kind, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&t->kind, 0, __ATOMIC_RELEASE);
}

static void ex_surf_free(int i) {
    Res *s = &s_res[i];
    if (s->rb) glDeleteRenderbuffers(1, &s->rb);
    if (R.ds == i) { R.ds = 0; R.rt_dirty = 1; }
    __atomic_store_n(&s->kind, 0, __ATOMIC_RELEASE);
}

static void ex_buf_free(int i) {
    Res *b = &s_res[i];
    if (R.stream_vb == i) R.stream_vb = 0;
    for (int k = 0; k < 16; k++) if (R.svb[k] == i) R.svb[k] = 0;
    if (R.ib == i) R.ib = 0;
    if (b->buf) glDeleteBuffers(1, &b->buf);
    s_attr_memo.prog = NULL;
    __atomic_store_n(&b->kind, 0, __ATOMIC_RELEASE);
}

/* ===================== Bilan des pixels d'une image (PC) ===================== */

#if !defined(__vita__)
/* Diagnostic : PES5_BILAN="9000,9500" note, pour ces images, les pixels remplis, les sommets et les
 * changements de cible, regroupés par réglages : c'est ce que paie la puce graphique de la Vita. */
typedef struct { uint32_t cible_w, cible_h, ecran, shader, melange, atest, ecrit_z, etages, tw, th, niveaux, mip, alpha; } BilanCle;
static struct { BilanCle c; uint32_t dessins, sommets; uint64_t pixels, couverts, nuls, recul, avance, ombre; } s_bilan[256];
static int s_nbilan, s_bilan_cibles, s_bilan_rt;
static int bilan_voulu(void) {
    static const char *plan;
    static int init;
    if (!init) { init = 1; plan = getenv("PES5_BILAN"); }
    for (const char *c = plan; c && *c; c = strchr(c, ',') ? strchr(c, ',') + 1 : NULL)
        if ((uint32_t)strtoul(c, NULL, 10) == R.frames + 1) return 1;
    return 0;
}
static void dessine(uint32_t op, const uint32_t *a, const uint8_t *p) {
    switch (op) {
    case C_DRAW_FVF: ex_draw_fvf(a, p); break;
    case C_VS_ARRAYS: vs_draw_arrays(a[0], a[1], a[2], NULL, 0); break;
    case C_VS_INDEXED: vs_draw_indexed(a[0], a[1], a[2], a[3]); break;
    case C_VS_UP: vs_draw_arrays(a[0], a[1], 0, p, a[2]); break;
    case C_VS_INDEXED_UP: vs_draw_indexed_up(a, p); break;
    }
}
/* PES5_COMPARE=n ou n@image (première image comparée) : une image sur 50 est dessinée deux fois, avec les réglages normaux puis, dans une
 * image à part, avec le réglage n de la mesure (E_...) ; l'écart entre les deux est noté. La
 * comparaison porte sur la première cible plein écran de l'image, celle de la scène. */
static int s_compare_n, s_compare_dessins, s_compare_rt;
static GLuint s_compare_fbo, s_compare_src;
static uint32_t s_compare_w, s_compare_h;
static int compare_voulu(void) {
    static int init;
    static uint32_t debut;
    if (!init) {
        const char *v = getenv("PES5_COMPARE"), *d = v ? strchr(v, '@') : NULL;
        init = 1; s_compare_n = v ? atoi(v) : 0; debut = d ? (uint32_t)strtoul(d + 1, NULL, 10) : 0;
    }
    return s_compare_n > 0 && s_compare_n < E_N && R.frames + 1 >= debut && (R.frames + 1) % 50 == 0;
}
static void compare_dessin(uint32_t op, const uint32_t *a, const uint8_t *p) {
    bind_target();
    if (!R.ecran || (s_compare_dessins && R.rt != s_compare_rt)) return;
    if (!s_compare_dessins) {
        s_compare_rt = R.rt;
        s_compare_src = fbo_for(s_res[s_res[R.rt].owner].gl, s_rt_pw, s_rt_ph, R.ds);
        s_compare_w = s_rt_pw; s_compare_h = s_rt_ph;
    }
    if (!s_compare_fbo) {
        GLuint tex, rb;
        glGenTextures(1, &tex);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)s_rt_pw, (GLsizei)s_rt_ph, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glGenRenderbuffers(1, &rb);
        glBindRenderbuffer(GL_RENDERBUFFER, rb);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, (GLsizei)s_rt_pw, (GLsizei)s_rt_ph);
        glGenFramebuffers(1, &s_compare_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, s_compare_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rb);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s_compare_fbo);
    s_essai = s_compare_n;
    if (op == C_CLEAR) ex_clear(a, p); else dessine(op, a, p);
    s_essai = E_ACTUEL;
    s_compare_dessins++;
    R.rt_dirty = 1;
}
static void compare_ecrit(void) {
    uint32_t w = s_compare_w, h = s_compare_h, n1 = 0, n2 = 0, pire = 0;
    if (!s_compare_dessins) return;
    uint8_t *x = malloc((size_t)w * h * 4), *y = malloc((size_t)w * h * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, s_compare_src);
    glReadPixels(0, 0, (GLsizei)w, (GLsizei)h, GL_RGBA, GL_UNSIGNED_BYTE, x);
    glBindFramebuffer(GL_FRAMEBUFFER, s_compare_fbo);
    glReadPixels(0, 0, (GLsizei)w, (GLsizei)h, GL_RGBA, GL_UNSIGNED_BYTE, y);
    for (uint32_t i = 0; i < w * h; i++) {
        uint32_t e = 0;
        for (int k = 0; k < 3; k++) { uint32_t d = (uint32_t)abs(x[4 * i + k] - y[4 * i + k]); if (d > e) e = d; }
        n1 += e == 1; n2 += e > 1;
        if (e > pire) pire = e;
    }
    host_log("  comparaison, image %u : %d dessins ; « %s » : %u pixels à 1 près, %u au-delà, écart maximal %u",
             R.frames + 1, s_compare_dessins, E_NOM[s_compare_n], n1, n2, pire);
    free(x); free(y);
    s_compare_dessins = 0;
    R.rt_dirty = 1;
}
static GLuint bilan_compte(uint32_t op, const uint32_t *a, const uint8_t *p) {
    static GLuint q;
    GLuint px = 0;
    if (!q) glGenQueries(1, &q);
    glBeginQuery(0x8914 /* GL_SAMPLES_PASSED */, q);
    dessine(op, a, p);
    glEndQuery(0x8914);
    glGetQueryObjectuiv(q, 0x8866 /* GL_QUERY_RESULT */, &px);
    return px;
}
/* Deux passes : sans test alpha ni écriture (pixels calculés), puis le vrai dessin (pixels gardés). */
static void bilan_dessin(uint32_t op, const uint32_t *a, const uint8_t *p) {
    uint32_t t = R.rs[15], z = R.rs[14], m = R.rs[168], st = R.rs[52];
    R.rs[15] = R.rs[14] = R.rs[168] = R.rs[52] = 0;
    GLuint couverts = bilan_compte(op, a, p);
    R.rs[15] = t; R.rs[14] = z; R.rs[168] = m; R.rs[52] = st;
    /* Test alpha enlevé par rejet_inutile : combien des pixels d'alpha nul changeraient la profondeur
     * de plus de 64 pas, vers le fond (recul) ou vers l'avant ? */
    GLuint nuls = 0, recul = 0, avance = 0, ombre = 0;
    if (op != C_DRAW_FVF && R.rs[15] && rejet_inutile(R.rs)) {
        uint32_t f = R.rs[23], g = R.rs[25], sf = R.rs[56], sr = R.rs[57], sp = R.rs[55];
        R.rs[25] = 3; R.rs[14] = R.rs[168] = 0;                 /* alpha == 0, rien d'écrit */
        R.rs[55] = 1; R.rs[56] = 6; R.rs[57] = 0;               /* où le stencil n'est pas déjà à 0 */
        if (st) { R.rs[23] = 8; ombre = bilan_compte(op, a, p); }
        R.rs[52] = 0;
        glEnable(0x8037 /* GL_POLYGON_OFFSET_FILL */);
        R.rs[23] = 8; nuls = bilan_compte(op, a, p);
        R.rs[23] = 5; glPolygonOffset(0.0f, -64.0f); recul = bilan_compte(op, a, p);
        R.rs[23] = 2; glPolygonOffset(0.0f, 64.0f); avance = bilan_compte(op, a, p);
        glDisable(0x8037);
        R.rs[25] = g; R.rs[14] = z; R.rs[168] = m; R.rs[23] = f; R.rs[52] = st; R.rs[56] = sf; R.rs[57] = sr; R.rs[55] = sp;
        if (!z || !R.rs[7]) recul = avance = 0;
    }
    GLuint px = bilan_compte(op, a, p);
    BilanCle c;
    memset(&c, 0, sizeof c);
    c.cible_w = s_rt_pw; c.cible_h = s_rt_ph; c.ecran = (uint32_t)R.ecran; c.shader = op == C_DRAW_FVF ? 0 : R.vs;
    c.melange = R.rs[27] ? R.rs[19] << 4 | R.rs[20] : 0; c.atest = R.rs[15] ? R.rs[25] << 8 | (R.rs[24] & 255u) : 0;
    c.ecrit_z = R.rs[14] ? R.rs[7] ? R.rs[23] : 9u : 0; c.alpha = R.tss[0][4] << 16 | R.tss[0][5] << 8 | R.tss[0][6];
    while (c.etages < NSTAGES && R.tss[c.etages][1] != 1) c.etages++;
    if (R.tex[0]) { const Res *t = &s_res[R.tex[0]]; c.tw = t->w; c.th = t->h; c.niveaux = t->levels; c.mip = R.tss[0][18]; }
    int i = 0;
    while (i < s_nbilan && memcmp(&s_bilan[i].c, &c, sizeof c)) i++;
    if (i == 256) return;
    if (i == s_nbilan) { memset(&s_bilan[i], 0, sizeof s_bilan[i]); s_bilan[i].c = c; s_nbilan++; }
    GLenum mode;
    s_bilan[i].dessins++; s_bilan[i].pixels += px; s_bilan[i].couverts += couverts; s_bilan[i].nuls += nuls; s_bilan[i].ombre += ombre; s_bilan[i].recul += recul; s_bilan[i].avance += avance; s_bilan[i].sommets += (uint32_t)prim_mode(a[0], a[1], &mode);
    if (s_bilan_rt != R.rt) { s_bilan_cibles++; s_bilan_rt = R.rt; }
}
static void bilan_ecrit(void) {
    uint64_t px = 0, som = 0, cv = 0, nu = 0, rc = 0, av = 0, om = 0;
    uint32_t nd = 0;
    for (int i = 0; i < s_nbilan; i++) { px += s_bilan[i].pixels; cv += s_bilan[i].couverts; nu += s_bilan[i].nuls; om += s_bilan[i].ombre; rc += s_bilan[i].recul; av += s_bilan[i].avance; som += s_bilan[i].sommets; nd += s_bilan[i].dessins; }
    host_log("  bilan de l'image %u : %u dessins, %u sommets, %.2f Mpixels calculés (%.1f fois l'écran), %.2f gardés, %d changements de cible",
             R.frames + 1, nd, (unsigned)som, (double)cv / 1e6, (double)cv / (960.0 * 544.0), (double)px / 1e6, s_bilan_cibles);
    host_log("    image %u, pixels d'alpha nul que rejet_inutile n'écarte plus : %llu, dont profondeur changée %llu vers le fond, %llu vers l'avant, stencil changé %llu",
             R.frames + 1, (unsigned long long)nu, (unsigned long long)rc, (unsigned long long)av, (unsigned long long)om);
    for (int n = 0; n < 40; n++) {
        int m = -1;
        for (int i = 0; i < s_nbilan; i++) if (s_bilan[i].dessins && (m < 0 || s_bilan[i].couverts > s_bilan[m].couverts)) m = i;
        if (m < 0) break;
        const BilanCle *c = &s_bilan[m].c;
        host_log("    %7u px calculés %7u gardés %6u sommets %4u dessins | cible %ux%u | shader %X | mélange %X, test alpha %X, "
                 "z %u, alpha %X | %u étage(s) | texture %ux%u, %u niveau(x), mip %u | nuls %u, recul %u, avance %u",
                 (unsigned)s_bilan[m].couverts, (unsigned)s_bilan[m].pixels, s_bilan[m].sommets, s_bilan[m].dessins, c->cible_w, c->cible_h,
                 c->shader, c->melange, c->atest, c->ecrit_z, c->alpha, c->etages, c->tw, c->th, c->niveaux, c->mip,
                 (unsigned)s_bilan[m].nuls, (unsigned)s_bilan[m].recul, (unsigned)s_bilan[m].avance);
        s_bilan[m].dessins = 0;
    }
    s_nbilan = s_bilan_cibles = s_bilan_rt = 0;
}
#endif

/* ===================== Exécution des commandes ===================== */

static void exec_cmd(uint32_t op, const uint32_t *a, const uint8_t *p) {
    if (op <= C_LAST_STATE) { apply(&R, op, a, p); return; }
    uint64_t t0 = host_os_perf_counter();
    int slot = ST_DRAW;
    int dessin = op == C_DRAW_FVF || op == C_VS_ARRAYS || op == C_VS_INDEXED || op == C_VS_UP || op == C_VS_INDEXED_UP;
    if (dessin && s_essai == E_SOMMETS) {       /* mesure : presque aucun pixel, l'image précédente reste */
        bind_target();
        if (R.ecran != s_zone_mesure) {
            if (R.ecran) { glEnable(GL_SCISSOR_TEST); glScissor(0, 0, 8, 8); }
            else glDisable(GL_SCISSOR_TEST);
            s_zone_mesure = R.ecran;
        }
    }
#if !defined(__vita__)
    int bilan = (dessin || op == C_PRESENT) && bilan_voulu();
    if (bilan && !dessin) bilan_ecrit();
    if (bilan && dessin) { bilan_dessin(op, a, p); return; }
    if (op == C_PRESENT && compare_voulu()) compare_ecrit();
#endif
    switch (op) {
    case C_CLEAR: ex_clear(a, p); slot = ST_CLEAR; break;
    case C_DRAW_FVF: ex_draw_fvf(a, p); break;
    case C_VS_ARRAYS: vs_draw_arrays(a[0], a[1], a[2], NULL, 0); break;
    case C_VS_INDEXED: vs_draw_indexed(a[0], a[1], a[2], a[3]); break;
    case C_VS_UP: vs_draw_arrays(a[0], a[1], 0, p, a[2]); break;
    case C_VS_INDEXED_UP: vs_draw_indexed_up(a, p); break;
    case C_TEX_NEW: ex_tex_new((int)a[0]); slot = ST_TEX; break;
    case C_DEPTH_NEW: ex_depth_new((int)a[0]); slot = ST_TEX; break;
    case C_BUF_NEW: ex_buf_new((int)a[0]); slot = ST_TEX; break;
    case C_TEX_UPLOAD: upload_level(&s_res[a[0]], a[1], p); slot = ST_TEX; break;
    case C_BUF_UPDATE: ex_buf_update(a, p); slot = ST_TEX; break;
    case C_TEX_FREE: ex_tex_free((int)a[0]); slot = ST_TEX; break;
    case C_SURF_FREE: ex_surf_free((int)a[0]); slot = ST_TEX; break;
    case C_BUF_FREE: ex_buf_free((int)a[0]); slot = ST_TEX; break;
    case C_PRESENT: ex_present(a[0], a[1]); slot = ST_PRESENT; break;
    default: host_fatal("Direct3D : commande inconnue %u dans la file", op);
    }
#if !defined(__vita__)
    if ((dessin || op == C_CLEAR) && compare_voulu()) compare_dessin(op, a, p);
#endif
    st_add(slot, host_os_perf_counter() - t0);
}

/* Exécute tout ce qui est publié. Le jeu est réveillé s'il attend de la place, un bloc
 * à part ou la fin d'une image. */
static void run_pending(void) {
    uint32_t r = __atomic_load_n(&s_rpos, __ATOMIC_RELAXED), since = 0;
    for (uint32_t w; (w = ACQ(s_wpos)) != r;) {
        while (r != w) {
            const CmdHdr *h = (const CmdHdr *)(s_ring + (r & (RING_BYTES - 1)));
            uint32_t op = h->op, size = h->size;
            if ((op & 255u) != C_WRAP) {
                uint32_t nargs = op >> 8 & 255u, side_g = 0, side_n = 0;
                const uint32_t *a = (const uint32_t *)((const uint8_t *)h + 8);
                const uint8_t *pay = (const uint8_t *)h + ((8u + 4u * nargs + 7u) & ~7u);
                if (op >> 16 & 1u) {
                    side_g = ((const uint32_t *)pay)[0];
                    side_n = ((const uint32_t *)pay)[1];
                    pay = (const uint8_t *)G2H(side_g);
                }
                exec_cmd(op & 255u, a, pay);
                if (side_g) { host_free(side_g); __atomic_fetch_sub(&s_side_out, side_n, __ATOMIC_SEQ_CST); }
            }
            r += size;
            if (!(++since & 31u)) {
                REL(s_rpos, r);
                if (s_threaded && !(since & 255u) && LOAD(s_front_waiting)) host_os_event_signal(s_ev_front);
            }
        }
        REL(s_rpos, r);
    }
    if (s_threaded && LOAD(s_front_waiting)) host_os_event_signal(s_ev_front);
}

/* Démarrage d'OpenGL, dans le thread qui fera ensuite tous les appels. */
static int render_init(void) {
    if (host_os_gfx_init(&s_screen_w, &s_screen_h) != 0) return 0;
    GLint units = 2;
    glGetIntegerv(GL_MAX_TEXTURE_UNITS, &units);
    s_units = units < 1 ? 1 : units > 4 ? 4 : units;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    static const uint8_t white[4] = {255, 255, 255, 255};
    glGenTextures(1, &s_white);
    glBindTexture(GL_TEXTURE_2D, s_white);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    host_log("  Direct3D : OpenGL prêt (%s), %d étages de texture", (const char *)glGetString(GL_RENDERER), s_units);
    return 1;
}

/* Format 16/9 : voulu par défaut, sauf avec un fichier « format_4_3.txt » dans le dossier de
 * données (PES5_FORMAT=4:3 sur PC). Appelé une fois la taille de l'écran et celle du tampon
 * arrière connues, avant toute création de texture côté OpenGL. */
static int s_veut_large;
static int want_large(void) {
    const char *e = getenv("PES5_FORMAT");
    if (e) return strcmp(e, "4:3") != 0;
    char path[512];
    host_os_data_path("format_4_3.txt", path, sizeof path);
    return host_os_stat(path, NULL, NULL) != 0;
}
static void format_init(void) {
    float f = ((float)s_screen_w / (float)s_screen_h) / ((float)D.bb_w / (float)D.bb_h);
    s_wide = s_veut_large && f > 1.02f ? f : 0.0f;
}

/* L'image 4:3 du jeu est au centre de l'écran dans les deux formats (voir « Format 16/9 »). */
int host_port_image_point(float u, float v, float *x, float *y) {
    if (!s_screen_w || !D.bb_w) return 0;
    float sx = (float)s_screen_w / (float)D.bb_w, sy = (float)s_screen_h / (float)D.bb_h, k = sx < sy ? sx : sy;
    *x = (u - 0.5f) * sx / k + 0.5f;
    *y = (v - 0.5f) * sy / k + 0.5f;
    return 1;
}

static void render_main(void *arg) {
    (void)arg;
    STORE(s_render_tid, host_os_thread_id());
    int ok = render_init();
    if (ok) format_init();
    STORE(s_init_state, ok ? 1 : -1);
    host_os_event_signal(s_ev_front);
    if (!ok) return;
    for (;;) {
        run_pending();
        STORE(s_render_sleeping, 1);
        if (LOAD(s_wpos) == LOAD(s_rpos)) {
            uint64_t t0 = host_os_perf_counter();
            host_os_event_wait(s_ev_work, 2);
            st_add(ST_IDLE, host_os_perf_counter() - t0);
        }
        STORE(s_render_sleeping, 0);
        host_os_gfx_idle();
    }
}

/* =====================================================================================
 * Méthodes : thread du jeu.
 * ===================================================================================== */

/* ---- Enregistrement des dessins ---- */

static int fvf_ok(void) { return !(D.vs & 1u); }

static uint32_t index_at(uint32_t addr, int i32, int i) {
    return i32 ? MEM32(addr + 4u * (uint32_t)i) : MEM16(addr + 2u * (uint32_t)i);
}
static void index_range(uint32_t addr, int i32, int n, uint32_t *lo, uint32_t *hi) {
    uint32_t l = 0xFFFFFFFFu, h = 0;
    for (int i = 0; i < n; i++) {
        uint32_t v = index_at(addr, i32, i);
        if (v < l) l = v;
        if (v > h) h = v;
    }
    *lo = l; *hi = h;
}

/* Pipeline fixe, sommets consécutifs (DrawPrimitive, DrawPrimitiveUP). */
static void rec_fvf_arrays(uint32_t type, uint32_t n, uint32_t vaddr, uint32_t stride) {
    if (!fvf_ok()) return;
    GLenum mode;
    int nv = prim_mode(type, n, &mode);
    if (nv <= 0) return;
    if (!stride) { once("dessin sans pas entre les sommets (ignoré)"); return; }
    uint32_t *a;
    uint8_t *p = cmd_begin(C_DRAW_FVF, 6, (uint32_t)nv * stride, &a);
    a[0] = type; a[1] = n; a[2] = stride; a[3] = (uint32_t)nv; a[4] = 0; a[5] = g_pes5_decoupe;
    memcpy(p, G2H(vaddr), (size_t)nv * stride);
    cmd_end(0);
}

/* Pipeline fixe indexé : sommets [min, max] des indices, indices rebasés en 16 bits. */
static void rec_fvf_indexed(uint32_t type, uint32_t n, uint32_t idx_addr, int idx32, uint32_t vbase, uint32_t stride,
                            uint32_t base_vertex) {
    if (!fvf_ok()) return;
    GLenum mode;
    int ni = prim_mode(type, n, &mode);
    if (ni <= 0) return;
    uint32_t lo, hi;
    index_range(idx_addr, idx32, ni, &lo, &hi);
    if (hi - lo > 65535u) { once("dessin indexé de plus de 65536 sommets (ignoré)"); return; }
    if (!stride) { once("dessin sans pas entre les sommets (ignoré)"); return; }
    uint32_t nv = hi - lo + 1, ibytes = ((uint32_t)ni * 2u + 7u) & ~7u, *a;
    uint8_t *p = cmd_begin(C_DRAW_FVF, 6, ibytes + nv * stride, &a);
    a[0] = type; a[1] = n; a[2] = stride; a[3] = nv; a[4] = (uint32_t)ni; a[5] = g_pes5_decoupe;
    uint16_t *ix = (uint16_t *)p;
    for (int i = 0; i < ni; i++) ix[i] = (uint16_t)(index_at(idx_addr, idx32, i) - lo);
    memcpy(p + ibytes, G2H(vbase + (base_vertex + lo) * stride), (size_t)nv * stride);
    cmd_end(0);
}

static void rec_vs_arrays(uint32_t type, uint32_t n, uint32_t start) {
    GLenum mode;
    if (prim_mode(type, n, &mode) <= 0) return;
    uint32_t *a;
    cmd_begin(C_VS_ARRAYS, 3, 0, &a);
    a[0] = type; a[1] = n; a[2] = start;
    cmd_end(0);
}

static void rec_vs_indexed(uint32_t type, uint32_t n, uint32_t start, uint32_t base_vertex) {
    GLenum mode;
    if (prim_mode(type, n, &mode) <= 0) return;
    uint32_t *a;
    cmd_begin(C_VS_INDEXED, 4, 0, &a);
    a[0] = type; a[1] = n; a[2] = start; a[3] = base_vertex;
    cmd_end(0);
}

static void rec_vs_up(uint32_t type, uint32_t n, uint32_t data, uint32_t stride) {
    GLenum mode;
    int count = prim_mode(type, n, &mode);
    if (count <= 0 || !stride) return;
    uint32_t *a;
    uint8_t *p = cmd_begin(C_VS_UP, 3, (uint32_t)count * stride, &a);
    a[0] = type; a[1] = n; a[2] = stride;
    memcpy(p, G2H(data), (size_t)count * stride);
    cmd_end(0);
}

static void rec_vs_indexed_up(uint32_t type, uint32_t n, uint32_t idx, int i32, uint32_t data, uint32_t stride) {
    GLenum mode;
    int ni = prim_mode(type, n, &mode);
    if (ni <= 0 || !stride) return;
    uint32_t lo, hi;
    index_range(idx, i32, ni, &lo, &hi);
    if (hi - lo > 65535u) { once("dessin indexé de plus de 65536 sommets (ignoré)"); return; }
    uint32_t nv = hi - lo + 1, ibytes = ((uint32_t)ni * 2u + 7u) & ~7u, *a;
    uint8_t *p = cmd_begin(C_VS_INDEXED_UP, 4, ibytes + nv * stride, &a);
    a[0] = type; a[1] = n; a[2] = 0; a[3] = stride;
    uint16_t *ix = (uint16_t *)p;
    for (int i = 0; i < ni; i++) ix[i] = (uint16_t)(index_at(idx, i32, i) - lo);
    memcpy(p + ibytes, G2H(data + lo * stride), (size_t)nv * stride);
    cmd_end(0);
}

/* ===================== IDirect3DDevice8 ===================== */

static void dv_QueryInterface(void) { MEM32(ARG(2)) = ARG(0); STDCALL_RET(3, D3D_OK_); }
static void dv_AddRef(void) { STDCALL_RET(1, 1); }
static void dv_Release(void) { STDCALL_RET(1, 1); }
static void dv_TestCooperativeLevel(void) { STDCALL_RET(1, D3D_OK_); }
static void dv_GetAvailableTextureMem(void) { STDCALL_RET(1, 64u << 20); }
static void dv_ResourceManagerDiscardBytes(void) { STDCALL_RET(2, D3D_OK_); }
static void dv_GetDirect3D(void) { MEM32(ARG(1)) = host_port_d3d8_object(); STDCALL_RET(2, D3D_OK_); }
static void dv_GetDeviceCaps(void) { host_port_d3d8_fill_caps(ARG(1), 0); STDCALL_RET(2, D3D_OK_); }
static void dv_GetDisplayMode(void) {
    uint32_t p = ARG(1);
    MEM32(p) = (uint32_t)s_screen_w; MEM32(p + 4) = (uint32_t)s_screen_h; MEM32(p + 8) = 60; MEM32(p + 12) = F_X8R8G8B8;
    STDCALL_RET(2, D3D_OK_);
}
static void dv_SetCursorProperties(void) { STDCALL_RET(4, D3D_OK_); }
static void dv_SetCursorPosition(void) { STDCALL_RET(4, 0); }
static void dv_ShowCursor(void) { STDCALL_RET(2, 0); }
static void dv_Reset(void) {
    uint32_t pp = ARG(1);
    host_log("  Direct3D : Reset (%ux%u demandé, tampon arrière conservé %ux%u)", MEM32(pp), MEM32(pp + 4), D.bb_w, D.bb_h);
    put_state(C_RESET, 0, NULL, NULL, 0);
    STDCALL_RET(2, D3D_OK_);
}

/* ---- Mesure du temps par image ----
 * Thread du jeu : temps passé à enregistrer les dessins et à attendre le fil de rendu ;
 * le reste d'une image est surtout le code du jeu. Fil de rendu : temps passé à
 * exécuter les dessins, effacements, textures et tampons, et la présentation. */
static struct { uint64_t t, cpu, rcpu, calls, rec, wait, st[ST_N]; uint32_t ring, tours; } s_last;
extern volatile uint32_t g_pes5_tours;      /* tours de la boucle du jeu (patch_c.py) */
/* Rythme du jeu (régulateur du jeu, appelé juste avant Present) : à chaque image affichée, le
 * mode demandé (JEU_TRANCHES_MODE) et le nombre de tranches comptées (JEU_TRANCHES).
 * Cases : automatique, strict 1 tranche demandée avec 1, 2, 3, 4+ tranches comptées, strict 2+ demandées. */
static uint32_t s_pace[6], s_pace_slots_last;
#if defined(JEU_VITESSE)
/* Images où la boucle du jeu peut sauter des images (conditions ci-dessus). */
static uint32_t s_skip_ok;
static float jeu_f32(uint32_t a) { union { uint32_t u; float f; } v = { MEM32(a) }; return v.f; }
#endif
/* Dessins par shader par image sur la dernière fenêtre de 300 images (plus de 100 : match) ;
 * lu par le profileur de la Vita (host_profile_vita.c). */
volatile uint32_t g_pes5_vs_draws;
void host_port_wait_stats(uint32_t *n, uint64_t *ticks);
static void prof_report(uint32_t frames) {
    uint32_t nwait;
    uint64_t wticks, st[ST_N], rcpu = 0, cpu;
    host_port_wait_stats(&nwait, &wticks);
    uint64_t t = host_os_perf_counter(), calls = g_icall_count;
    uint32_t tours = g_pes5_tours;
    char sys[128];
    host_os_thread_info(host_os_thread_id(), sys, sizeof sys, &cpu);
    if (s_threaded) host_os_thread_info(LOAD(s_render_tid), sys, sizeof sys, &rcpu);
    for (int k = 0; k < ST_N; k++) st[k] = __atomic_load_n(&s_st[k], __ATOMIC_RELAXED);
    if (s_last.t) {
        double per = 1000.0 / (double)host_os_perf_frequency() / frames;     /* unités -> ms par image */
        double total = (double)(t - s_last.t) * per;
#define DST(k) ((double)(st[k] - s_last.st[k]) * per)
        double d = DST(ST_DRAW), c = DST(ST_CLEAR), x = DST(ST_TEX), p = DST(ST_PRESENT), s = DST(ST_SWAP);
        double rec = (double)(s_front_rec - s_last.rec) * per, fw = (double)(s_front_wait - s_last.wait) * per;
        /* sans fil de rendu, les commandes s'exécutent dans le thread du jeu : celles des
         * dessins sont dans « enregistrement », les autres à retirer du reste */
        double rest = total - rec - fw - (s_threaded ? 0.0 : c + x + p);
        double gcpu = cpu && total > 0 ? (double)(cpu - s_last.cpu) / 10.0 / (total * frames) : 0.0;
        double rcpu_pc = rcpu && total > 0 ? (double)(rcpu - s_last.rcpu) / 10.0 / (total * frames) : 0.0;
        double tps = (double)(tours - s_last.tours) * (double)host_os_perf_frequency() / (double)(t - s_last.t);
        char rbuf[48] = "";
        if (s_threaded) snprintf(rbuf, sizeof rbuf, ", calcul %.0f %%", rcpu_pc);
        double sps = (double)(JEU_TRANCHES_TOTAL - s_pace_slots_last) * (double)host_os_perf_frequency() / (double)(t - s_last.t);
        host_log("  rythme du jeu : %.1f tranches comptées/s ; images (sur %u) : automatique %u, strict %u + %u + %u + %u "
                 "(1, 2, 3, 4+ tranches), strict à 2+ tranches demandées %u", sps, frames,
                 s_pace[0], s_pace[1], s_pace[2], s_pace[3], s_pace[4], s_pace[5]);
#if defined(JEU_VITESSE)
        host_log("  saut d'images possible sur %u images ; maintenant : partie %u, vitesse %.3f (référence %.3f), "
                 "tranches demandées %u", s_skip_ok, JEU_PARTIE, jeu_f32(JEU_VITESSE), jeu_f32(JEU_VITESSE_REF), MEM32(JEU_DEMANDEES));
#endif
        host_log("  temps par image : %.1f ms ; jeu : enregistrement des dessins %.1f + attente du rendu %.1f + reste %.1f "
                 "(code du jeu…), calcul %.0f %% ; rendu (%s) : dessins %.1f + effacements %.1f + textures %.1f + "
                 "présentation %.1f (dont échange %.1f) = %.1f ms%s ; %llu appels indirects par image ; "
                 "%u dessins par shader et %u Ko de tampons envoyés par image ; file : %u Ko par image ; "
                 "thread principal : %.1f attentes et %.1f ms d'attente par image ; "
                 "boucle du jeu : %.1f tours/s (vitesse du match %.0f %%)",
                 total, rec, fw, rest, gcpu, s_threaded ? "fil séparé" : "direct", d, c, x, p, s, d + c + x + p, rbuf,
                 (unsigned long long)((calls - s_last.calls) / frames),
                 (unsigned)((st[ST_VS_DRAWS] - s_last.st[ST_VS_DRAWS]) / frames),
                 (unsigned)((st[ST_UPLOAD] - s_last.st[ST_UPLOAD]) / frames / 1024u),
                 (unsigned)((s_wcur - s_last.ring) / frames / 1024u), (double)nwait / frames, (double)wticks * per,
                 tps, tps / 60.0 * 100.0);
        if (mesure_gpu()) {                     /* « réglage ms (mesures) » pour chaque réglage essayé */
            static uint64_t t_prec[E_N + 1];
            static uint32_t n_prec[E_N + 1];
            char ligne[320] = "";
            for (int e = 0; e <= E_N; e++) {
                uint64_t te = __atomic_load_n(&s_puce[e].t, __ATOMIC_RELAXED);
                uint32_t ne = __atomic_load_n(&s_puce[e].n, __ATOMIC_RELAXED), n = ne - n_prec[e];
                size_t l = strlen(ligne);
                if (n) snprintf(ligne + l, sizeof ligne - l, "%s %s %.1f (%u)", l ? " ;" : "", E_NOM[e],
                                (double)(te - t_prec[e]) * per * frames / n, n);
                t_prec[e] = te; n_prec[e] = ne;
            }
            host_log("  puce graphique, ms par image :%s", ligne);
#if defined(__vita__)
            host_log("  mémoire libre pour vitaGL : vidéo %u Ko, principale %u Ko", (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10),
                     (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10));
#endif
        }
#undef DST
        g_pes5_vs_draws = (uint32_t)((st[ST_VS_DRAWS] - s_last.st[ST_VS_DRAWS]) / frames);
    }
    s_last.t = t; s_last.cpu = cpu; s_last.rcpu = rcpu; s_last.calls = calls;
    s_last.rec = s_front_rec; s_last.wait = s_front_wait; s_last.ring = s_wcur; s_last.tours = tours;
    s_pace_slots_last = JEU_TRANCHES_TOTAL; memset(s_pace, 0, sizeof s_pace);
#if defined(JEU_VITESSE)
    s_skip_ok = 0;
#endif
    memcpy(s_last.st, st, sizeof st);
}

static uint32_t s_shots[64];
static int s_nshots = -1;

static void load_shots(void) {
    s_nshots = 0;
    char buf[512] = {0};
    const char *list = getenv("PES5_SHOTS");
    if (!list) {
        char path[512];
        host_os_data_path("captures.txt", path, sizeof path);
        intptr_t f = host_os_open(path, HOST_OPEN_READ);
        if (f >= 0) { int32_t n = host_os_read(f, buf, sizeof buf - 1); host_os_close(f); if (n > 0) buf[n] = 0; list = buf; }
    }
    for (const char *p = list; p && *p && s_nshots < 64;) {
        char *end;
        unsigned long v = strtoul(p, &end, 10);
        if (end == p) { p++; continue; }
        s_shots[s_nshots++] = (uint32_t)v;
        p = end;
    }
}

#if !defined(__vita__)
void host_native_selftest(void);
#endif
void host_heap_report(void);
void host_native_report(void);
static uint64_t s_buf_bytes;           /* tampons de sommets et d'indices vivants */
/* Images longues : chaque image de plus de 50 ms (3 tranches de 1/60 s) est détaillée dans
 * le journal, 3000 lignes au plus :
 * - lectures de fichiers, tous threads confondus (la plus longue : fichier et adresse de
 *   retour dans le jeu) ;
 * - attentes du thread du jeu (la plus longue : fonction, objet, adresse de retour) ;
 * - attente du fil de rendu, enregistrement des dessins ;
 * - le reste : code du jeu, et lectures faites par le thread du jeu lui-même ;
 * - côté fil de rendu, le temps passé à envoyer des textures.
 * « match » : plus de 100 dessins par shader et par image sur la fenêtre précédente.
 * Résultat (1er décembre 2026, docs/portage-vita.md) : presque tout le temps des images
 * longues est du code du jeu (conversion des textures au format PS2 au chargement). */
uint64_t host_port_wait_total(void);
uint64_t host_port_wait_max(const char **what, uint32_t *arg, uint32_t *ret);
void host_port_lectures(uint64_t *ticks, uint64_t *octets, uint32_t *n);
uint64_t host_port_lecture_max(const char **nom, uint32_t *octets, uint32_t *ret);
/* Horloge (host_os_perf_counter) au dernier Present : le profileur de la Vita classe à part
 * les échantillons pris pendant une image déjà longue de plus de 40 ms. */
volatile uint64_t g_pes5_present_t;
static void image_longue(void) {
    static uint64_t t_prec, att_prec, fw_prec, rec_prec, lt_prec, lo_prec, tex_prec, tn_prec, to_prec, tc_prec;
    static uint32_t ln_prec, lignes;
    uint64_t t = host_os_perf_counter(), att = host_port_wait_total(), lt, lo;
    uint64_t tex = __atomic_load_n(&s_st[ST_TEX], __ATOMIC_RELAXED);
    uint64_t tn = __atomic_load_n(&s_st[ST_TEX_N], __ATOMIC_RELAXED), to = __atomic_load_n(&s_st[ST_TEX_KO], __ATOMIC_RELAXED);
    uint64_t tc = __atomic_load_n(&s_st[ST_TEX_CONV], __ATOMIC_RELAXED);
    uint32_t ln, warg, wret, loct, lret;
    const char *wwhat, *lnom;
    host_port_lectures(&lt, &lo, &ln);
    uint64_t wmax = host_port_wait_max(&wwhat, &warg, &wret);
    uint64_t lmax = host_port_lecture_max(&lnom, &loct, &lret);
    double ms = 1000.0 / (double)host_os_perf_frequency();
    double d = (double)(t - t_prec) * ms;
    if (t_prec && d > 50.0 && lignes < 3000) {
        lignes++;
        double a = (double)(att - att_prec) * ms, fw = (double)(s_front_wait - fw_prec) * ms;
        double rec = (double)(s_front_rec - rec_prec) * ms;
        char lect[160] = "aucune";
        if (ln != ln_prec)
            snprintf(lect, sizeof lect, "%.1f ms (%u, %llu Ko ; la plus longue %.1f ms, %u Ko de %s, depuis 0x%08X)",
                     (double)(lt - lt_prec) * ms, ln - ln_prec, (unsigned long long)((lo - lo_prec) >> 10),
                     (double)lmax * ms, loct >> 10, lnom, lret);
        host_log("  image longue %u : %.0f ms ; lectures : %s ; attentes %.1f ms (la plus longue : %s(0x%X) %.1f ms, "
                 "depuis 0x%08X) ; attente du rendu %.1f ; enregistrement %.1f ; reste %.1f ms ; rendu : textures %.1f ms (%u, %u Ko, dont conversion %.1f ms) ; "
                 "tranches %u, partie %u, match %u", D.frames, d, lect, a, wwhat, warg, (double)wmax * ms, wret, fw, rec,
                 d - a - fw - rec, (double)(tex - tex_prec) * ms, (unsigned)(tn - tn_prec), (unsigned)((to - to_prec) >> 10),
                 (double)(tc - tc_prec) * ms, JEU_TRANCHES, JEU_PARTIE, g_pes5_vs_draws > 100);
        if (lignes == 3000) host_log("  (images longues : 3000 lignes, les suivantes sont omises)");
    }
    t_prec = t; att_prec = att; fw_prec = s_front_wait; rec_prec = s_front_rec;
    lt_prec = lt; lo_prec = lo; ln_prec = ln; tex_prec = tex; tn_prec = tn; to_prec = to; tc_prec = tc;
    g_pes5_present_t = t;
}

/* Entre deux images : 16/9 dès que le jeu tourne (JEU_PARTIE, vrai dès sa deuxième image), menus
 * comme matchs. La première image, avant que le jeu ait tout réglé, reste en 4:3. */
static void format_image(void) {
    uint32_t large = s_wide != 0.0f && JEU_PARTIE != 0;
    if ((int)large == D.large) return;
    put_state(C_LARGE, 1, &large, NULL, 0);
    g_pes5_largeur = large ? (double)s_wide : 1.0;
    MEM8(CAMERA_A_REFAIRE) = 1;
    host_log("  format : %s à partir de l'image %u", large ? "16/9" : "4/3", D.frames + 1);
}

static void dv_Present(void) {
    check_thread();
    if (s_nshots < 0) load_shots();
    D.frames++;
    image_longue();
#if !defined(__vita__)
    if (D.frames == 30 && getenv("PES5_NATIVE_TEST")) host_native_selftest();
    host_os_vite_image(D.frames);
    /* Essai : PES5_RALENTIR=<ms>[@<image>] allonge chaque image affichée (attente active),
     * à partir de l'image donnée, pour imiter sur PC un appareil en retard sur le rythme de
     * 60 images/s, comme la Vita (les images sautées par le jeu ne sont pas ralenties). */
    static int slow = -1;
    static uint32_t slow_from = 0;
    if (slow < 0) {
        const char *e = getenv("PES5_RALENTIR"), *at = e ? strchr(e, '@') : NULL;
        slow = e ? atoi(e) : 0;
        if (at) slow_from = (uint32_t)strtoul(at + 1, NULL, 10);
    }
    if (slow > 0 && D.frames >= slow_from) { uint64_t end = host_os_perf_counter() + host_os_perf_frequency() * (uint64_t)slow / 1000u; while (host_os_perf_counter() < end) {} }
    /* Diagnostic : PES5_LIRE=<adresse>[,<adresse>…]@<image> journalise ces mots de la mémoire
     * du jeu (en hexadécimal) à l'image donnée (par exemple des tables de fonctions). */
    static const char *peek = (const char *)1;
    if (peek == (const char *)1) peek = getenv("PES5_LIRE");
    if (peek && strchr(peek, '@') && D.frames == (uint32_t)strtoul(strchr(peek, '@') + 1, NULL, 10)) {
        for (const char *p = peek; *p && *p != '@';) {
            uint32_t va = (uint32_t)strtoul(p, (char **)&p, 16);
            host_log("  mémoire du jeu 0x%08X = 0x%08X", va, MEM32(va));
            if (*p == ',') p++;
        }
    }
#endif
    {   uint32_t n = JEU_TRANCHES_MODE, k = JEU_TRANCHES;
        s_pace[n == 0 ? 0 : n >= 2 ? 5 : k >= 4 ? 4 : k == 0 ? 1 : k]++;
#if defined(JEU_VITESSE)
        if (JEU_PARTIE && MEM32(JEU_VITESSE) == MEM32(JEU_VITESSE_REF) && MEM32(JEU_DEMANDEES) <= 1) s_skip_ok++;
#endif
    }
    uint32_t shot = 0, *a;
    for (int i = 0; i < s_nshots; i++) if (s_shots[i] == D.frames) shot = 1;
    cmd_begin(C_PRESENT, 2, 0, &a);
    a[0] = D.frames; a[1] = shot;
    cmd_end(1);
    format_image();
    /* Une image d'avance au plus : la précédente doit être affichée. */
    WAIT_RENDER(LOAD(s_done_frames) + 1u >= D.frames);
    uint32_t now = host_os_ticks_ms();
    if (D.frames == 1) { host_log("  Direct3D : première image affichée (%u ms après le lancement)", now); s_last_ms = now; }
    if (D.frames % 300 == 0) {
        /* Ces mesures tournent dans le thread du jeu : leur durée est journalisée à la
         * fenêtre suivante (un blocage ici fait sauter des tranches de 1/60 s au jeu). */
        static double s_report_ms = -1.0;
        uint64_t r0 = host_os_perf_counter();
        host_log("  Present : %u images affichées (%.1f images/s sur les 300 dernières)", D.frames,
                 300000.0 / (double)(now - s_last_ms ? now - s_last_ms : 1));
        if (s_report_ms >= 0.0) host_log("  mesures de la fenêtre précédente : %.1f ms dans le thread du jeu", s_report_ms);
        s_last_ms = now;
        prof_report(300);
        uint64_t r1 = host_os_perf_counter();
        host_os_stack_report();
        if (D.frames % 1500 == 0) {
            host_log("  [mémoire] tampons de sommets et d'indices : %.1f Mo", (double)s_buf_bytes / 1048576.0);
            host_heap_report();
            host_native_report();
        }
        uint64_t r2 = host_os_perf_counter();
        double f = 1000.0 / (double)host_os_perf_frequency();
        s_report_ms = (double)(r2 - r0) * f;
        if ((double)(r2 - r1) * f > 5.0) host_log("  (piles et mémoire : %.1f ms)", (double)(r2 - r1) * f);
    }
    if (D.frames == 1) prof_report(1);          /* point de départ des mesures */
    STDCALL_RET(5, D3D_OK_);
}

static void dv_GetBackBuffer(void) {
    s_res[D.bb_tex].refs++;
    MEM32(ARG(3)) = s_res[D.bb_surf].obj;
    STDCALL_RET(4, D3D_OK_);
}
static void dv_GetRasterStatus(void) { MEM32(ARG(1)) = 0; MEM32(ARG(1) + 4) = 0; STDCALL_RET(2, D3D_OK_); }
static void dv_SetGammaRamp(void) { STDCALL_RET(3, 0); }
static void dv_GetGammaRamp(void) {
    uint32_t p = ARG(1);
    for (uint32_t c = 0; c < 3; c++) for (uint32_t i = 0; i < 256; i++) MEM16(p + c * 512 + i * 2) = (uint16_t)(i * 257);
    STDCALL_RET(2, 0);
}

static int s_creation_ecran;           /* tampon arrière et sa profondeur en cours de création */
static int new_texture(uint32_t w, uint32_t h, uint32_t levels, uint32_t usage, uint32_t fmt, uint32_t pool) {
    int i = res_new(RK_TEX);
    Res *t = &s_res[i];
    t->ecran = s_creation_ecran;
    if (!levels) { levels = 1; for (uint32_t m = w > h ? w : h; m > 1; m >>= 1) levels++; }
    t->w = w; t->h = h; t->levels = levels; t->usage = usage; t->fmt = fmt; t->pool = pool;
    put1(C_TEX_NEW, (uint32_t)i);
    return i;
}

static void dv_CreateTexture(void) {
    check_thread();
    uint32_t w = ARG(1), h = ARG(2), levels = ARG(3), usage = ARG(4), fmt = ARG(5), pool = ARG(6);
    static int logged;
    if (logged++ < 40)
        host_log("  CreateTexture(%ux%u, %u niveau(x), usage 0x%X, format %u, pool %u)", w, h, levels, usage, fmt, pool);
    int i = new_texture(w, h, levels, usage, fmt, pool);
    MEM32(ARG(7)) = s_res[i].obj;
    STDCALL_RET(8, D3D_OK_);
}

static int new_buffer(int kind, uint32_t size, uint32_t usage, uint32_t fmt_or_fvf, uint32_t pool) {
    int i = res_new(kind);
    Res *b = &s_res[i];
    b->size = size; b->usage = usage; b->pool = pool;
    if (kind == RK_VB) b->fvf = fmt_or_fvf; else b->fmt = fmt_or_fvf;
    b->data = host_alloc(size ? size : 4, 1);
    s_buf_bytes += size;
    put1(C_BUF_NEW, (uint32_t)i);
    return i;
}
static void dv_CreateVertexBuffer(void) {
    check_thread();
    int i = new_buffer(RK_VB, ARG(1), ARG(2), ARG(3), ARG(4));
    MEM32(ARG(5)) = s_res[i].obj;
    STDCALL_RET(6, D3D_OK_);
}
static void dv_CreateIndexBuffer(void) {
    check_thread();
    int i = new_buffer(RK_IB, ARG(1), ARG(2), ARG(3), ARG(4));
    MEM32(ARG(5)) = s_res[i].obj;
    STDCALL_RET(6, D3D_OK_);
}

static int new_depth(uint32_t w, uint32_t h, uint32_t fmt) {
    int i = res_new(RK_SURF);
    Res *s = &s_res[i];
    s->w = w; s->h = h; s->fmt = fmt; s->depth = 1; s->usage = 2;
    s->ecran = s_creation_ecran;
    put1(C_DEPTH_NEW, (uint32_t)i);
    return i;
}
static void dv_CreateDepthStencilSurface(void) {
    check_thread();
    int i = new_depth(ARG(1), ARG(2), ARG(3));
    MEM32(ARG(5)) = s_res[i].obj;
    STDCALL_RET(6, D3D_OK_);
}
static void dv_CreateRenderTarget(void) {
    check_thread();
    int t = new_texture(ARG(1), ARG(2), 1, 1, ARG(3), 0);
    int s = res_new(RK_SURF);
    s_res[s].owner = t; s_res[s].level = 0; s_res[t].surf[0] = s;
    MEM32(ARG(6)) = s_res[s].obj;
    STDCALL_RET(7, D3D_OK_);
}

static void dv_SetRenderTarget(void) {
    uint32_t rt = ARG(1), ds = ARG(2);
    uint32_t a[3] = { rt ? (uint32_t)IDX_OF(rt) : 0u, ds ? (uint32_t)IDX_OF(ds) : 0u, 0 };
    a[2] = (a[0] ? (int)a[0] : D.rt) == D.bb_surf;
#if defined(JEU_PROFONDEUR)
    a[2] |= ds && ds == MEM32(JEU_PROFONDEUR);
#endif
    put_state(C_RT, 3, a, NULL, 0);
    STDCALL_RET(3, D3D_OK_);
}
static void addref_surface(int s) {
    if (s_res[s].owner) s_res[s_res[s].owner].refs++; else s_res[s].refs++;
}
static void dv_GetRenderTarget(void) { addref_surface(D.rt); MEM32(ARG(1)) = s_res[D.rt].obj; STDCALL_RET(2, D3D_OK_); }
static void dv_GetDepthStencilSurface(void) {
    if (!D.ds) { MEM32(ARG(1)) = 0; STDCALL_RET(2, D3DERR_NOTFOUND_); return; }
    addref_surface(D.ds);
    MEM32(ARG(1)) = s_res[D.ds].obj;
    STDCALL_RET(2, D3D_OK_);
}
static void dv_BeginScene(void) { STDCALL_RET(1, D3D_OK_); }
static void dv_EndScene(void) { STDCALL_RET(1, D3D_OK_); }

static void dv_Clear(void) {
    uint32_t count = ARG(1), rects = ARG(2), *a;
    if (!rects) count = 0;
    uint8_t *p = cmd_begin(C_CLEAR, 5, 16u * count, &a);
    a[0] = count; a[1] = ARG(3); a[2] = ARG(4); a[3] = ARG(5); a[4] = ARG(6);
    if (count) memcpy(p, G2H(rects), 16u * count);
    cmd_end(0);
    STDCALL_RET(7, D3D_OK_);
}

static void dv_SetTransform(void) {
    float *slot = xform_slot(&D, ARG(1));
    if (slot) { uint32_t a[1] = { ARG(1) }; change_state(C_XFORM, 1, a, G2H(ARG(2)), 64); }
    STDCALL_RET(3, D3D_OK_);
}
static void dv_GetTransform(void) {
    float *m = xform_slot(&D, ARG(1));
    memcpy(G2H(ARG(2)), m ? m : IDENT, 64);
    STDCALL_RET(3, D3D_OK_);
}
static void dv_MultiplyTransform(void) {
    float *m = xform_slot(&D, ARG(1));
    if (m) {
        float a[16], r[16];
        memcpy(a, G2H(ARG(2)), 64);
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a[i * 4 + k] * m[k * 4 + j];
            r[i * 4 + j] = s;
        }
        uint32_t args[1] = { ARG(1) };
        change_state(C_XFORM, 1, args, r, 64);
    }
    STDCALL_RET(3, D3D_OK_);
}
static void dv_SetViewport(void) {
    uint32_t p = ARG(1);
    uint32_t a[6] = { MEM32(p), MEM32(p + 4), MEM32(p + 8), MEM32(p + 12), MEM32(p + 16), MEM32(p + 20) };
    change_state(C_VP, 6, a, NULL, 0);
    STDCALL_RET(2, D3D_OK_);
}
static void dv_GetViewport(void) {
    uint32_t p = ARG(1);
    MEM32(p) = D.vp.x; MEM32(p + 4) = D.vp.y; MEM32(p + 8) = D.vp.w; MEM32(p + 12) = D.vp.h;
    MEM32(p + 16) = f2u(D.vp.minz); MEM32(p + 20) = f2u(D.vp.maxz);
    STDCALL_RET(2, D3D_OK_);
}
static void dv_SetMaterial(void) { memcpy(s_material, G2H(ARG(1)), 68); STDCALL_RET(2, D3D_OK_); }
static void dv_GetMaterial(void) { memcpy(G2H(ARG(1)), s_material, 68); STDCALL_RET(2, D3D_OK_); }
static void dv_SetLight(void) { STDCALL_RET(3, D3D_OK_); }
static void dv_GetLight(void) { memset(G2H(ARG(2)), 0, 104); STDCALL_RET(3, D3D_OK_); }
static void dv_LightEnable(void) { STDCALL_RET(3, D3D_OK_); }
static void dv_GetLightEnable(void) { MEM32(ARG(2)) = 0; STDCALL_RET(3, D3D_OK_); }
static void dv_SetClipPlane(void) { STDCALL_RET(3, D3D_OK_); }
static void dv_SetRenderState(void) {
    uint32_t k = ARG(1), v = ARG(2);
    if (k < 256) { uint32_t a[2] = { k, v }; change_state(C_RS, 2, a, NULL, 0); }
    STDCALL_RET(3, D3D_OK_);
}
static void dv_GetRenderState(void) { MEM32(ARG(2)) = ARG(1) < 256 ? D.rs[ARG(1)] : 0; STDCALL_RET(3, D3D_OK_); }
static void dv_SetClipStatus(void) { STDCALL_RET(2, D3D_OK_); }
static void dv_GetClipStatus(void) { memset(G2H(ARG(1)), 0, 8); STDCALL_RET(2, D3D_OK_); }
static void dv_GetTexture(void) {
    uint32_t s = ARG(1);
    int t = s < NSTAGES ? D.tex[s] : 0;
    if (t) s_res[t].refs++;
    MEM32(ARG(2)) = t ? s_res[t].obj : 0;
    STDCALL_RET(3, D3D_OK_);
}
static void dv_SetTexture(void) {
    uint32_t s = ARG(1), obj = ARG(2);
    if (s < NSTAGES) {
        uint32_t a[2] = { s, obj ? (uint32_t)IDX_OF(obj) : 0u };
        change_state(C_TEX, 2, a, NULL, 0);
    }
    STDCALL_RET(3, D3D_OK_);
}
static void dv_GetTextureStageState(void) {
    MEM32(ARG(3)) = (ARG(1) < NSTAGES && ARG(2) < 32) ? D.tss[ARG(1)][ARG(2)] : 0;
    STDCALL_RET(4, D3D_OK_);
}
static void dv_SetTextureStageState(void) {
    uint32_t s = ARG(1), k = ARG(2), v = ARG(3);
    if (s < NSTAGES && k < 32) { uint32_t a[3] = { s, k, v }; change_state(C_TSS, 3, a, NULL, 0); }
    STDCALL_RET(4, D3D_OK_);
}
static void dv_ValidateDevice(void) { if (ARG(1)) MEM32(ARG(1)) = 1; STDCALL_RET(2, D3D_OK_); }
static void dv_GetInfo(void) { STDCALL_RET(4, 1u /* S_FALSE */); }

static void dv_DrawPrimitive(void) {
    if (D.vs & 1u) { rec_vs_arrays(ARG(1), ARG(3), ARG(2)); STDCALL_RET(4, D3D_OK_); return; }
    if (!D.stream_vb) { STDCALL_RET(4, D3DERR_INVALIDCALL_); return; }
    rec_fvf_arrays(ARG(1), ARG(3), s_res[D.stream_vb].data + ARG(2) * D.stream_stride, D.stream_stride);
    STDCALL_RET(4, D3D_OK_);
}
static void dv_DrawIndexedPrimitive(void) {
    if (!D.stream_vb || !D.ib) { STDCALL_RET(6, D3DERR_INVALIDCALL_); return; }
    if (D.vs & 1u) { rec_vs_indexed(ARG(1), ARG(5), ARG(4), D.base_vertex); STDCALL_RET(6, D3D_OK_); return; }
    Res *ib = &s_res[D.ib];
    int i32 = ib->fmt == F_INDEX32;
    rec_fvf_indexed(ARG(1), ARG(5), ib->data + ARG(4) * (i32 ? 4u : 2u), i32, s_res[D.stream_vb].data, D.stream_stride,
                    D.base_vertex);
    STDCALL_RET(6, D3D_OK_);
}
#if !defined(__vita__)
/* Diagnostic : PES5_TRACE_2D=<image>[-<image>] journalise les dessins 2D (sommets déjà
 * transformés) de ces images (une sur 60 pour une longue série) : position, texture et adresses de retour trouvées sur la pile
 * du jeu (les fonctions qui ont demandé le dessin). */
static void trace_2d(uint32_t n, uint32_t data, uint32_t stride) {
    static uint32_t de = 1, a = 0;
    if (de == 1 && a == 0) {
        const char *e = getenv("PES5_TRACE_2D"), *t = e ? strchr(e, '-') : NULL;
        de = e ? (uint32_t)strtoul(e, NULL, 10) : 0;
        a = t ? (uint32_t)strtoul(t + 1, NULL, 10) : de;
    }
    if (!de || D.frames < de || D.frames > a || (a - de > 60 && D.frames % 60) || (D.vs & 0xEu) != 4u) return;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (uint32_t i = 0; i < n; i++) {
        float x = u2f(MEM32(data + i * stride)), y = u2f(MEM32(data + i * stride + 4));
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    char b[256] = "";
    int len = 0, k = 0;
    uint32_t arg = 0;                               /* premier argument de la fonction la plus proche */
    for (uint32_t sp = g_esp; sp < g_esp + 0x600 && k < 9; sp += 4) {
        uint32_t r = MEM32(sp);
        if (r > 0x401000u && r < 0xACC000u && MEM8(r - 5) == 0xE8 && len < 230) { if (!k) arg = MEM32(sp + 4); len += snprintf(b + len, sizeof b - (size_t)len, " %06X", r); k++; }
    }
    host_log("  2D image %u : x %.1f à %.1f, y %.1f à %.1f, texture %d, argument 0x%X, appelé par%s", D.frames, x0, x1, y0, y1, D.tex[0], arg, b);
}
#endif

static void dv_DrawPrimitiveUP(void) {
    if (D.vs & 1u) rec_vs_up(ARG(1), ARG(2), ARG(3), ARG(4));
    else {
#if !defined(__vita__)
        GLenum mode;
        int nv = prim_mode(ARG(1), ARG(2), &mode);
        if (nv > 0) trace_2d((uint32_t)nv, ARG(3), ARG(4));
#endif
        rec_fvf_arrays(ARG(1), ARG(2), ARG(3), ARG(4));
    }
    STDCALL_RET(5, D3D_OK_);
}
static void dv_DrawIndexedPrimitiveUP(void) {
    if (D.vs & 1u) rec_vs_indexed_up(ARG(1), ARG(4), ARG(5), ARG(6) == F_INDEX32, ARG(7), ARG(8));
    else rec_fvf_indexed(ARG(1), ARG(4), ARG(5), ARG(6) == F_INDEX32, ARG(7), ARG(8), 0);
    STDCALL_RET(9, D3D_OK_);
}

/* Poignées de shaders : impaires, comme Direct3D 8. */
static uint32_t *copy_tokens(uint32_t p, uint32_t end) {
    if (!p) return NULL;
    uint32_t n = 0;
    while (n < 65536 && MEM32(p + 4 * n) != end) n++;
    uint32_t *t = malloc(4 * (n + 1));
    memcpy(t, G2H(p), 4 * (n + 1));
    return t;
}
static void dv_CreateVertexShader(void) {
    if (s_nvs == MAX_SHADERS) { STDCALL_RET(5, D3DERR_INVALIDCALL_); return; }
    VsEntry *v = calloc(1, sizeof *v);
    v->decl = copy_tokens(ARG(1), 0xFFFFFFFFu);
    v->code = copy_tokens(ARG(2), 0x0000FFFFu);
    static char src[48000];
    char err[128];
    if (hvs_translate(v->decl, v->code, &v->info, src, sizeof src, err, sizeof err) != 0) {
        host_log("  *** Direct3D : shader de sommets %d non traduit : %s", s_nvs, err);
        v->bad = 1;
    } else {
        v->src = malloc(strlen(src) + 1);
        strcpy(v->src, src);
    }
    s_vs[s_nvs] = v;
    MEM32(ARG(3)) = 3u + 2u * (uint32_t)s_nvs;
    __atomic_store_n(&s_nvs, s_nvs + 1, __ATOMIC_RELEASE);       /* lu par le fil de rendu */
    STDCALL_RET(5, D3D_OK_);
}
static void dv_SetVertexShader(void) {
    uint32_t a[1] = { ARG(1) };
    change_state(C_VS, 1, a, NULL, 0);
    STDCALL_RET(2, D3D_OK_);
}
static void dv_GetVertexShader(void) { MEM32(ARG(1)) = D.vs; STDCALL_RET(2, D3D_OK_); }
static void dv_DeleteVertexShader(void) { STDCALL_RET(2, D3D_OK_); }
static void dv_SetVertexShaderConstant(void) {
    uint32_t reg = ARG(1), n = ARG(3);
    if (reg < 96) {
        uint32_t a[2] = { reg, reg + n <= 96 ? n : 96 - reg };
        change_state(C_VSC, 2, a, G2H(ARG(2)), 16u * a[1]);
    }
    STDCALL_RET(4, D3D_OK_);
}
static void dv_GetVertexShaderConstant(void) {
    uint32_t reg = ARG(1), n = ARG(3);
    if (reg < 96) memcpy(G2H(ARG(2)), D.vsc + 4 * reg, 16 * (reg + n <= 96 ? n : 96 - reg));
    STDCALL_RET(4, D3D_OK_);
}
static void dv_SetStreamSource(void) {
    if (ARG(1) < 16) {
        uint32_t a[3] = { ARG(1), ARG(2) ? (uint32_t)IDX_OF(ARG(2)) : 0u, ARG(3) };
        change_state(C_STREAM, 3, a, NULL, 0);
    }
    STDCALL_RET(4, D3D_OK_);
}
static void dv_GetStreamSource(void) {
    int sv = ARG(1) < 16 ? D.svb[ARG(1)] : 0;
    MEM32(ARG(2)) = sv ? s_res[sv].obj : 0;
    MEM32(ARG(3)) = ARG(1) < 16 ? D.sstride[ARG(1)] : 0;
    STDCALL_RET(4, D3D_OK_);
}
static void dv_SetIndices(void) {
    uint32_t a[2] = { ARG(1) ? (uint32_t)IDX_OF(ARG(1)) : 0u, ARG(2) };
    change_state(C_INDICES, 2, a, NULL, 0);
    STDCALL_RET(3, D3D_OK_);
}
static void dv_GetIndices(void) {
    MEM32(ARG(1)) = D.ib ? s_res[D.ib].obj : 0;
    MEM32(ARG(2)) = D.base_vertex;
    STDCALL_RET(3, D3D_OK_);
}
static void dv_CreatePixelShader(void) { MEM32(ARG(2)) = 3u + 2u * (uint32_t)s_nps++; STDCALL_RET(3, D3D_OK_); }
static void dv_SetPixelShader(void) {
    uint32_t a[1] = { ARG(1) };
    change_state(C_PS, 1, a, NULL, 0);
    STDCALL_RET(2, D3D_OK_);
}
static void dv_GetPixelShader(void) { MEM32(ARG(1)) = D.ps; STDCALL_RET(2, D3D_OK_); }
static void dv_DeletePixelShader(void) { STDCALL_RET(2, D3D_OK_); }
static void dv_SetPixelShaderConstant(void) { STDCALL_RET(4, D3D_OK_); }

/* ===================== Textures et surfaces ===================== */

/* Le jeu rend tout de suite ce qui est à lui ; le fil de rendu détruit les objets OpenGL
 * puis libère la case. */
static void free_texture(int ti) {
    Res *t = &s_res[ti];
    for (int s = 0; s < NSTAGES; s++) if (D.tex[s] == ti) D.tex[s] = 0;
    for (int l = 0; l < 16; l++) if (t->shadow[l]) { host_free(t->shadow[l]); t->shadow[l] = 0; }
    host_free(t->obj);
    t->obj = 0;
    put1(C_TEX_FREE, (uint32_t)ti);
}

static void tx_QueryInterface(void) { MEM32(ARG(2)) = ARG(0); STDCALL_RET(3, D3D_OK_); }
static void tx_AddRef(void) { Res *t = RES_OF(ARG(0)); STDCALL_RET(1, (uint32_t)++t->refs); }
static uint32_t release_texture(int ti) {
    int r = --s_res[ti].refs;
    if (r <= 0 && ti != D.bb_tex) { free_texture(ti); r = 0; }
    return (uint32_t)(r < 0 ? 0 : r);
}
static void tx_Release(void) { STDCALL_RET(1, release_texture(IDX_OF(ARG(0)))); }
static void tx_GetDevice(void) { MEM32(ARG(1)) = s_dev_obj; STDCALL_RET(2, D3D_OK_); }
static void tx_SetPriority(void) { STDCALL_RET(2, 0); }
static void tx_GetPriority(void) { STDCALL_RET(1, 0); }
static void tx_PreLoad(void) { STDCALL_RET(1, 0); }
static void tx_GetType(void) { STDCALL_RET(1, 3u); }
static void tx_SetLOD(void) { STDCALL_RET(2, 0); }
static void tx_GetLOD(void) { STDCALL_RET(1, 0); }
static void tx_GetLevelCount(void) { STDCALL_RET(1, RES_OF(ARG(0))->levels); }

static void fill_desc(uint32_t p, uint32_t fmt, uint32_t type, uint32_t usage, uint32_t pool, uint32_t w, uint32_t h, uint32_t size) {
    MEM32(p) = fmt; MEM32(p + 4) = type; MEM32(p + 8) = usage; MEM32(p + 12) = pool;
    MEM32(p + 16) = size; MEM32(p + 20) = 0; MEM32(p + 24) = w; MEM32(p + 28) = h;
}
static void tx_GetLevelDesc(void) {
    Res *t = RES_OF(ARG(0));
    uint32_t l = ARG(1);
    fill_desc(ARG(2), t->fmt, 1, t->usage, t->pool, dim(t->w, l), dim(t->h, l), level_pitch(t, l) * level_rows(t, l));
    STDCALL_RET(3, D3D_OK_);
}
static void tx_GetSurfaceLevel(void) {
    int ti = IDX_OF(ARG(0));
    Res *t = &s_res[ti];
    uint32_t l = ARG(1);
    if (l >= t->levels || l >= 16) { STDCALL_RET(3, D3DERR_INVALIDCALL_); return; }
    if (!t->surf[l]) {
        int s = res_new(RK_SURF);
        t = &s_res[ti];
        s_res[s].owner = ti; s_res[s].level = (int)l;
        t->surf[l] = s;
    }
    t->refs++;
    MEM32(ARG(2)) = s_res[t->surf[l]].obj;
    STDCALL_RET(3, D3D_OK_);
}

static uint32_t lock_level(Res *t, uint32_t l, uint32_t lr, uint32_t rect) {
    if (t->usage & 1u) { once("LockRect sur une cible de rendu : non pris en charge"); return D3DERR_INVALIDCALL_; }
    uint32_t pitch = level_pitch(t, l);
    if (!t->shadow[l]) {
        if (t->uploaded >> l & 1u) {
            t->relocked |= 1u << l;           /* texture modifiée en cours de route : on garde sa copie */
            if (rect) once("verrouillage partiel d'un niveau déjà envoyé : le reste est perdu");
        }
        t->shadow[l] = host_alloc(pitch * level_rows(t, l), 1);
    }
    uint32_t off = 0;
    if (rect) {
        uint32_t x = MEM32(rect), y = MEM32(rect + 4);
        int dxt = fmt_dxt(t->fmt);
        off = dxt ? (y / 4) * pitch + (x / 4) * (dxt == 1 ? 8u : 16u) : y * pitch + x * fmt_bpp(t->fmt);
    }
    MEM32(lr) = pitch;
    MEM32(lr + 4) = t->shadow[l] + off;
    return D3D_OK_;
}
static void tx_LockRect(void) {
    Res *t = RES_OF(ARG(0));
    STDCALL_RET(5, ARG(1) < t->levels ? lock_level(t, ARG(1), ARG(2), ARG(3)) : D3DERR_INVALIDCALL_);
}
/* Le processeur graphique garde les textures : une copie de plus dans la mémoire du jeu la
 * ferait déborder pendant un match. Mais le jeu relit le niveau 0 pour calculer les niveaux
 * suivants : la copie n'est rendue que lorsque 16 autres textures ont été chargées depuis. */
#define TEX_PENDING 16
static struct { int res; uint32_t obj; } s_tex_pending[TEX_PENDING];
static int s_tex_pending_pos;

static void release_shadows(int ti, uint32_t obj) {
    Res *t = &s_res[ti];
    if (!ti || t->kind != RK_TEX || !obj || t->obj != obj) return;
    for (uint32_t l = 0; l < 16; l++)
        if (t->shadow[l] && !(t->relocked >> l & 1u)) { host_free(t->shadow[l]); t->shadow[l] = 0; }
}
/* Envoi d'un niveau : ses pixels sont copiés dans la file, le jeu pouvant les réécrire. */
static void finish_level(Res *t, uint32_t l) {
    int ti = (int)(t - s_res);
    uint32_t bytes = level_pitch(t, l) * level_rows(t, l), *a;
    uint8_t *p = cmd_begin(C_TEX_UPLOAD, 2, bytes, &a);
    a[0] = (uint32_t)ti; a[1] = l;
    memcpy(p, G2H(t->shadow[l]), bytes);
    cmd_end(0);
    t->uploaded |= 1u << l;
    for (int i = 0; i < TEX_PENDING; i++) if (s_tex_pending[i].res == ti && s_tex_pending[i].obj == t->obj) return;
    int k = s_tex_pending_pos;
    s_tex_pending_pos = (k + 1) % TEX_PENDING;
    release_shadows(s_tex_pending[k].res, s_tex_pending[k].obj);
    s_tex_pending[k].res = ti;
    s_tex_pending[k].obj = t->obj;
}
static void tx_UnlockRect(void) {
    Res *t = RES_OF(ARG(0));
    if (ARG(1) < t->levels && t->shadow[ARG(1)]) finish_level(t, ARG(1));
    STDCALL_RET(2, D3D_OK_);
}
static void tx_AddDirtyRect(void) { STDCALL_RET(2, D3D_OK_); }

/* Surfaces : niveau d'une texture (références partagées avec elle), profondeur, image. */
static void sf_QueryInterface(void) { MEM32(ARG(2)) = ARG(0); STDCALL_RET(3, D3D_OK_); }
static void sf_AddRef(void) {
    Res *s = RES_OF(ARG(0));
    if (s->owner) { STDCALL_RET(1, (uint32_t)++s_res[s->owner].refs); return; }
    STDCALL_RET(1, (uint32_t)++s->refs);
}
static void sf_Release(void) {
    int si = IDX_OF(ARG(0));
    Res *s = &s_res[si];
    if (s->owner) {
        STDCALL_RET(1, release_texture(s->owner));
        return;
    }
    int r = --s->refs;
    if (r <= 0 && si != D.auto_ds) {
        if (D.ds == si) { D.ds = 0; D.rt_dirty = 1; }
        if (s->shadow[0]) { host_free(s->shadow[0]); s->shadow[0] = 0; }
        host_free(s->obj);
        s->obj = 0;
        put1(C_SURF_FREE, (uint32_t)si);
        r = 0;
    }
    STDCALL_RET(1, (uint32_t)(r < 0 ? 0 : r));
}
static void sf_GetDevice(void) { MEM32(ARG(1)) = s_dev_obj; STDCALL_RET(2, D3D_OK_); }
static void sf_GetContainer(void) {
    Res *s = RES_OF(ARG(0));
    if (!s->owner) { STDCALL_RET(3, D3DERR_INVALIDCALL_); return; }
    s_res[s->owner].refs++;
    MEM32(ARG(2)) = s_res[s->owner].obj;
    STDCALL_RET(3, D3D_OK_);
}
static void sf_GetDesc(void) {
    Res *s = RES_OF(ARG(0));
    if (s->owner) {
        Res *t = &s_res[s->owner];
        uint32_t l = (uint32_t)s->level;
        fill_desc(ARG(1), t->fmt, 1, t->usage, t->pool, dim(t->w, l), dim(t->h, l), level_pitch(t, l) * level_rows(t, l));
    } else {
        fill_desc(ARG(1), s->fmt, 1, s->usage, 0, s->w, s->h, s->w * s->h * 4);
    }
    STDCALL_RET(2, D3D_OK_);
}
static void sf_LockRect(void) {
    Res *s = RES_OF(ARG(0));
    if (s->owner) { STDCALL_RET(4, lock_level(&s_res[s->owner], (uint32_t)s->level, ARG(1), ARG(2))); return; }
    once("LockRect sur une surface de profondeur ou une image : non pris en charge");
    STDCALL_RET(4, D3DERR_INVALIDCALL_);
}
static void sf_UnlockRect(void) {
    Res *s = RES_OF(ARG(0));
    if (s->owner && s_res[s->owner].shadow[s->level]) finish_level(&s_res[s->owner], (uint32_t)s->level);
    STDCALL_RET(1, D3D_OK_);
}

/* Tampons de sommets et d'indices : le contenu vit dans la mémoire du jeu ; la zone
 * verrouillée est copiée dans la file à chaque Unlock. */
static void bf_QueryInterface(void) { MEM32(ARG(2)) = ARG(0); STDCALL_RET(3, D3D_OK_); }
static void bf_AddRef(void) { Res *b = RES_OF(ARG(0)); STDCALL_RET(1, (uint32_t)++b->refs); }
static uint32_t release_buffer(int i) {
    Res *b = &s_res[i];
    int r = --b->refs;
    if (r <= 0) {
        if (D.stream_vb == i) D.stream_vb = 0;
        for (int k = 0; k < 16; k++) if (D.svb[k] == i) D.svb[k] = 0;
        if (D.ib == i) D.ib = 0;
        s_buf_bytes -= b->size;
        host_free(b->data);
        host_free(b->obj);
        b->data = b->obj = 0;
        put1(C_BUF_FREE, (uint32_t)i);
        r = 0;
    }
    return (uint32_t)r;
}
static void bf_Release(void) { STDCALL_RET(1, release_buffer(IDX_OF(ARG(0)))); }

/* ---- Blocs d'états : méthodes ---- */

/* Références d'un réglage rangé dans un bloc : prises (d = 1) ou rendues (d = -1). */
static void ref_bloc(uint32_t op, const uint32_t *a, int d) {
    int i = op == C_TEX || op == C_STREAM ? (int)a[1] : op == C_INDICES ? (int)a[0] : 0;
    if (!i) return;
    if (d > 0) s_res[i].refs++;
    else if (op == C_TEX) release_texture(i);
    else release_buffer(i);
}
static Bloc *bloc_de(uint32_t poignee) {
    return poignee && poignee <= MAX_BLOCS && s_blocs[poignee].pris ? &s_blocs[poignee] : NULL;
}
static void dv_BeginStateBlock(void) {
    int i = 1;
    while (i <= MAX_BLOCS && s_blocs[i].pris) i++;
    if (s_enreg || i > MAX_BLOCS) { once("BeginStateBlock refusé"); STDCALL_RET(1, D3DERR_INVALIDCALL_); return; }
    s_blocs[i].pris = 1; s_blocs[i].n = 0;
    s_enreg = i;
    STDCALL_RET(1, D3D_OK_);
}
static void dv_EndStateBlock(void) {
    if (!s_enreg) { STDCALL_RET(2, D3DERR_INVALIDCALL_); return; }
    MEM32(ARG(1)) = (uint32_t)s_enreg;
    s_enreg = 0;
    STDCALL_RET(2, D3D_OK_);
}
static void dv_ApplyStateBlock(void) {
    const Bloc *b = bloc_de(ARG(1));
    if (!b || s_enreg) { STDCALL_RET(2, D3DERR_INVALIDCALL_); return; }
    const BlocHdr *h;
    for (uint32_t pos = 0; (h = suivant(b, &pos)) != NULL;) {
        const uint32_t *a = (const uint32_t *)(h + 1);
        change_state(h->op, h->nargs, a, a + h->nargs, h->pbytes);
    }
    STDCALL_RET(2, D3D_OK_);
}
static void dv_DeleteStateBlock(void) {
    Bloc *b = bloc_de(ARG(1));
    if (!b) { STDCALL_RET(2, D3DERR_INVALIDCALL_); return; }
    const BlocHdr *h;
    for (uint32_t pos = 0; (h = suivant(b, &pos)) != NULL;) ref_bloc(h->op, (const uint32_t *)(h + 1), -1);
    free(b->data);
    memset(b, 0, sizeof *b);
    STDCALL_RET(2, D3D_OK_);
}
static void bf_GetDevice(void) { MEM32(ARG(1)) = s_dev_obj; STDCALL_RET(2, D3D_OK_); }
static void bf_SetPriority(void) { STDCALL_RET(2, 0); }
static void bf_GetPriority(void) { STDCALL_RET(1, 0); }
static void bf_PreLoad(void) { STDCALL_RET(1, 0); }
static void vb_GetType(void) { STDCALL_RET(1, 6u); }
static void ib_GetType(void) { STDCALL_RET(1, 7u); }
static void bf_Lock(void) {
    Res *b = RES_OF(ARG(0));
    uint32_t off = ARG(1) < b->size ? ARG(1) : b->size, size = ARG(2);
    uint32_t end = size && size <= b->size - off ? off + size : b->size;
    if (b->lk_hi <= b->lk_lo) { b->lk_lo = off; b->lk_hi = end; }
    else { if (off < b->lk_lo) b->lk_lo = off; if (end > b->lk_hi) b->lk_hi = end; }
    MEM32(ARG(3)) = b->data + ARG(1);
    STDCALL_RET(5, D3D_OK_);
}
static void bf_Unlock(void) {
    int i = IDX_OF(ARG(0));
    Res *b = &s_res[i];
    if (b->lk_hi > b->lk_lo) {
        uint32_t n = b->lk_hi - b->lk_lo, *a;
        uint8_t *p = cmd_begin(C_BUF_UPDATE, 3, n, &a);
        a[0] = (uint32_t)i; a[1] = b->lk_lo; a[2] = n;
        memcpy(p, G2H(b->data + b->lk_lo), n);
        cmd_end(0);
        b->lk_lo = b->lk_hi = 0;
    }
    STDCALL_RET(1, D3D_OK_);
}
static void vb_GetDesc(void) {
    Res *b = RES_OF(ARG(0));
    uint32_t p = ARG(1);
    MEM32(p) = 100u /* D3DFMT_VERTEXDATA */; MEM32(p + 4) = 6; MEM32(p + 8) = b->usage; MEM32(p + 12) = b->pool;
    MEM32(p + 16) = b->size; MEM32(p + 20) = b->fvf;
    STDCALL_RET(2, D3D_OK_);
}
static void ib_GetDesc(void) {
    Res *b = RES_OF(ARG(0));
    uint32_t p = ARG(1);
    MEM32(p) = b->fmt; MEM32(p + 4) = 7; MEM32(p + 8) = b->usage; MEM32(p + 12) = b->pool; MEM32(p + 16) = b->size;
    STDCALL_RET(2, D3D_OK_);
}

/* ===================== Création du périphérique ===================== */

static HostShim *make_table(const HostShim *gen, int count, const HostShim *over, int nover) {
    HostShim *t = malloc(sizeof(HostShim) * (size_t)count);
    memcpy(t, gen, sizeof(HostShim) * (size_t)count);
    for (int i = 0; i < nover; i++) {
        int found = 0;
        for (int k = 0; k < count; k++) if (!strcmp(t[k].name, over[i].name)) { t[k].fn = over[i].fn; found = 1; }
        if (!found) host_fatal("méthode Direct3D inconnue : %s", over[i].name);
    }
    return t;
}

/* Côté jeu, le temps des dessins est celui de leur enregistrement. Sur PC seulement : sur la
 * Vita, deux lectures de l'horloge par dessin (plus de 1 300 par image en match) coûtaient
 * plus que l'enregistrement lui-même (voir la ligne « Horloge » au démarrage). */
#if !defined(__vita__)
#define TIMED(fn) \
    static void fn##_t(void) { uint64_t t0_ = host_os_perf_counter(); fn(); s_front_rec += host_os_perf_counter() - t0_; }
TIMED(dv_DrawPrimitive)
TIMED(dv_DrawIndexedPrimitive)
TIMED(dv_DrawPrimitiveUP)
TIMED(dv_DrawIndexedPrimitiveUP)
#define dv_DrawPrimitive dv_DrawPrimitive_t
#define dv_DrawIndexedPrimitive dv_DrawIndexedPrimitive_t
#define dv_DrawPrimitiveUP dv_DrawPrimitiveUP_t
#define dv_DrawIndexedPrimitiveUP dv_DrawIndexedPrimitiveUP_t
#endif

#define M(p, n) { #n, p##_##n }
static void build_tables(void) {
    static const HostShim dev[] = {
        M(dv, QueryInterface), M(dv, AddRef), M(dv, Release), M(dv, TestCooperativeLevel), M(dv, GetAvailableTextureMem),
        M(dv, ResourceManagerDiscardBytes), M(dv, GetDirect3D), M(dv, GetDeviceCaps), M(dv, GetDisplayMode),
        M(dv, SetCursorProperties), M(dv, SetCursorPosition), M(dv, ShowCursor), M(dv, Reset), M(dv, Present),
        M(dv, GetBackBuffer), M(dv, GetRasterStatus), M(dv, SetGammaRamp), M(dv, GetGammaRamp), M(dv, CreateTexture),
        M(dv, CreateVertexBuffer), M(dv, CreateIndexBuffer), M(dv, CreateRenderTarget), M(dv, CreateDepthStencilSurface),
        M(dv, SetRenderTarget), M(dv, GetRenderTarget), M(dv, GetDepthStencilSurface), M(dv, BeginScene), M(dv, EndScene),
        M(dv, Clear), M(dv, SetTransform), M(dv, GetTransform), M(dv, MultiplyTransform), M(dv, SetViewport),
        M(dv, GetViewport), M(dv, SetMaterial), M(dv, GetMaterial), M(dv, SetLight), M(dv, GetLight), M(dv, LightEnable),
        M(dv, GetLightEnable), M(dv, SetClipPlane), M(dv, SetRenderState), M(dv, GetRenderState), M(dv, SetClipStatus),
        M(dv, GetClipStatus), M(dv, GetTexture), M(dv, SetTexture), M(dv, GetTextureStageState),
        M(dv, SetTextureStageState), M(dv, ValidateDevice), M(dv, GetInfo), M(dv, DrawPrimitive),
        M(dv, DrawIndexedPrimitive), M(dv, DrawPrimitiveUP), M(dv, DrawIndexedPrimitiveUP), M(dv, CreateVertexShader),
        M(dv, SetVertexShader), M(dv, GetVertexShader), M(dv, DeleteVertexShader), M(dv, SetVertexShaderConstant),
        M(dv, GetVertexShaderConstant), M(dv, SetStreamSource), M(dv, GetStreamSource), M(dv, SetIndices),
        M(dv, GetIndices), M(dv, CreatePixelShader), M(dv, SetPixelShader), M(dv, GetPixelShader),
        M(dv, DeletePixelShader), M(dv, SetPixelShaderConstant), M(dv, BeginStateBlock), M(dv, EndStateBlock),
        M(dv, ApplyStateBlock), M(dv, DeleteStateBlock),
    };
    static const HostShim tex[] = {
        M(tx, QueryInterface), M(tx, AddRef), M(tx, Release), M(tx, GetDevice), M(tx, SetPriority), M(tx, GetPriority),
        M(tx, PreLoad), M(tx, GetType), M(tx, SetLOD), M(tx, GetLOD), M(tx, GetLevelCount), M(tx, GetLevelDesc),
        M(tx, GetSurfaceLevel), M(tx, LockRect), M(tx, UnlockRect), M(tx, AddDirtyRect),
    };
    static const HostShim surf[] = {
        M(sf, QueryInterface), M(sf, AddRef), M(sf, Release), M(sf, GetDevice), M(sf, GetContainer), M(sf, GetDesc),
        M(sf, LockRect), M(sf, UnlockRect),
    };
    static const HostShim vb[] = {
        M(bf, QueryInterface), M(bf, AddRef), M(bf, Release), M(bf, GetDevice), M(bf, SetPriority), M(bf, GetPriority),
        M(bf, PreLoad), {"GetType", vb_GetType}, M(bf, Lock), M(bf, Unlock), {"GetDesc", vb_GetDesc},
    };
    static const HostShim ib[] = {
        M(bf, QueryInterface), M(bf, AddRef), M(bf, Release), M(bf, GetDevice), M(bf, SetPriority), M(bf, GetPriority),
        M(bf, PreLoad), {"GetType", ib_GetType}, M(bf, Lock), M(bf, Unlock), {"GetDesc", ib_GetDesc},
    };
    s_tbl_dev = make_table(gen_stubs_IDirect3DDevice8, gen_stubs_IDirect3DDevice8_count, dev, sizeof dev / sizeof dev[0]);
    s_tbl_tex = make_table(gen_stubs_IDirect3DTexture8, gen_stubs_IDirect3DTexture8_count, tex, sizeof tex / sizeof tex[0]);
    s_tbl_surf = make_table(gen_stubs_IDirect3DSurface8, gen_stubs_IDirect3DSurface8_count, surf, sizeof surf / sizeof surf[0]);
    s_tbl_vb = make_table(gen_stubs_IDirect3DVertexBuffer8, gen_stubs_IDirect3DVertexBuffer8_count, vb, sizeof vb / sizeof vb[0]);
    s_tbl_ib = make_table(gen_stubs_IDirect3DIndexBuffer8, gen_stubs_IDirect3DIndexBuffer8_count, ib, sizeof ib / sizeof ib[0]);
}
#undef M

/* Rendu dans le thread du jeu, sans fil séparé ? */
static int want_direct(void) {
    const char *e = getenv("PES5_RENDU");
    if (e) return !strcmp(e, "direct");
    char path[512];
    host_os_data_path("rendu_direct.txt", path, sizeof path);
    return host_os_stat(path, NULL, NULL) == 0;
}

/* Appelé par IDirect3D8::CreateDevice (host_port_d3d8.c). pp : D3DPRESENT_PARAMETERS. */
uint32_t host_port_d3d8_create_device(uint32_t pp) {
    if (s_dev_obj) return s_dev_obj;
    s_front_tid = host_os_thread_id();
    s_once_lock = host_lock_create();
    s_ring = malloc(RING_BYTES);
    s_ev_work = host_os_event_create();
    s_ev_front = host_os_event_create();
    s_threaded = !want_direct();
    /* Sans affichage, le jeu réessaie puis appelle un périphérique nul : on s'arrête
     * proprement à la place. */
    if (!s_threaded && !render_init()) {
        host_log("*** ARRÊT : affichage impossible (voir le message ci-dessus)");
        host_os_exit(2);
    }
    build_tables();
    s_dev_obj = host_com_object("IDirect3DDevice8", s_tbl_dev, gen_stubs_IDirect3DDevice8_count, 0);
    defaults(&D);

    D.bb_w = MEM32(pp) ? MEM32(pp) : 640;
    D.bb_h = MEM32(pp + 4) ? MEM32(pp + 4) : 480;
    D.ecran = 1;
    s_veut_large = want_large();
    if (!s_threaded) format_init();
    s_creation_ecran = 1;
    D.bb_tex = new_texture(D.bb_w, D.bb_h, 1, 1, F_A8R8G8B8, 0);
    D.bb_surf = res_new(RK_SURF);
    s_res[D.bb_surf].owner = D.bb_tex;
    s_res[D.bb_tex].surf[0] = D.bb_surf;
    s_res[D.bb_tex].refs = 1000000;                             /* jamais détruit */
    if (MEM32(pp + 32)) {                                        /* EnableAutoDepthStencil */
        D.auto_ds = new_depth(D.bb_w, D.bb_h, MEM32(pp + 36));
        s_res[D.auto_ds].refs = 1000000;
    }
    s_creation_ecran = 0;
    D.rt = D.bb_surf;
    D.ds = D.auto_ds;
    D.rs[7] = D.auto_ds ? 1u : 0u;
    D.vp.w = D.bb_w; D.vp.h = D.bb_h; D.vp.maxz = 1;
    D.rt_dirty = 1;
    R = D;                                                       /* le fil de rendu part du même état */
    uint32_t *a;
    cmd_begin(C_CLEAR, 5, 0, &a);
    a[0] = 0; a[1] = 1; a[2] = 0xFF000000u; a[3] = 0; a[4] = 0;
    cmd_end(1);

    if (s_threaded && !host_os_thread_create(render_main, NULL, RENDER_STACK)) {
        host_log("  *** Direct3D : fil de rendu impossible à créer : rendu dans le thread du jeu");
        s_threaded = 0;
        if (!render_init()) { host_log("*** ARRÊT : affichage impossible (voir le message ci-dessus)"); host_os_exit(2); }
        format_init();
        run_pending();
    }
    if (s_threaded) {
        while (!LOAD(s_init_state)) host_os_event_wait(s_ev_front, 10);
        if (LOAD(s_init_state) < 0) {
            host_log("*** ARRÊT : affichage impossible (voir le message ci-dessus)");
            host_os_exit(2);
        }
    }
    host_log("  Direct3D : périphérique créé sur OpenGL, tampon arrière %ux%u, écran %dx%d, rendu %s",
             D.bb_w, D.bb_h, s_screen_w, s_screen_h,
             s_threaded ? "dans un fil séparé" : "dans le thread du jeu (PES5_RENDU=direct)");
    if (s_wide != 0.0f) host_log("  format : 16/9 (champ élargi de %.0f %%) ; format_4_3.txt dans le dossier de données pour le 4/3", (s_wide - 1.0f) * 100.0f);
    else host_log("  format : 4/3 partout");
    return s_dev_obj;
}
