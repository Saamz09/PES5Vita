/* Écran « Réglages des touches » à la manette et au doigt.
 *
 * Les jeux l'ont fait pour la souris : on clique sur une ligne, puis on appuie sur le bouton à lui
 * donner. Tant que ce bouton n'est pas venu, le clic gauche est ignoré partout, même sur « OK » :
 * seul un clic droit renonce à la ligne. Les lignes font 2 mm de haut sur l'écran de la Vita. Ici :
 *   - la croix ou le stick gauche mène la flèche de ligne en ligne, et le bouton ✕ clique. Elle part
 *     de OK, comme dans les jeux : ✕ mène droit à l'écran suivant, celui des actions (tir, passe…) ;
 *   - un doigt posé à côté d'une ligne vise la plus proche ;
 *   - toucher l'écran pendant l'attente renonce à la ligne en cours (host_port_user32.c).
 * Les zones cliquables sont lues dans la mémoire du jeu : rien ne se passe hors de cet écran. */
#include "host_port.h"
#include "host_pad.h"

#define LIGNES     26                  /* 24 commandes, puis OK et Standard : celles de la croix */
#define LIGNE_OK   24
#define ZONES_MAX  64                  /* les suivantes sont sur le dessin de la manette */
#define ECRAN_L    512.0f              /* repère des jeux */
#define ECRAN_H    448.0f
#define AIMANT     16.0f               /* un doigt vise une zone jusqu'à cette distance */

typedef struct { float x, y, l, h; } Zone;

#if defined(JEU_PES3)

/* Étape 5 de l'écran ; état 0 ou 1 : choix d'une ligne, 2 : attente d'un bouton, au-delà : sortie. */
#define ETAPE  MEM32(0x00DA3AB8u)
#define ETAT   MEM32(0x00DA3ABCu)
static int ouvert(void)  { return ETAPE == 5u && ETAT <= 2u; }
static int attente(void) { return ETAPE == 5u && ETAT == 2u; }

/* Rectangles d'un objet d'interface (sub_00463C60), autour du centre de l'écran. */
static int objet(uint32_t o, int premier, int n, Zone *z) {
    if (!o) return 0;
    uint32_t mise = MEM32(o + 0xCu), e = MEM32(mise + 0x14u);
    float k = MEMF(0x00870330u);
    float x0 = MEMF(o + 0x2Cu) + (float)(int16_t)MEM16(mise + 4u) * k + (float)((int16_t)MEM16(0x00EEF944u) / 2);
    float y0 = MEMF(o + 0x30u) + (float)(int16_t)MEM16(mise + 6u) * k + (float)((int16_t)MEM16(0x00EEF946u) / 2);
    for (int i = 0; i < MEM8(mise + 2u); i++, e += 0xEu) {
        int id = MEM16(e + 2u) - premier;
        if (id < 0 || id >= n) continue;
        z[id].x = x0 + (float)(int16_t)MEM16(e + 4u) * k;
        z[id].y = y0 + (float)(int16_t)MEM16(e + 6u) * k;
        z[id].l = (float)(int16_t)MEM16(e + 0xAu) * k;
        z[id].h = (float)(int16_t)MEM16(e + 0xCu) * k;
    }
    return n;
}
static int zones(Zone *z) {
    memset(z, 0, ZONES_MAX * sizeof *z);
    uint32_t ecran = MEM32(0x00DA3A30u);
    if (!ecran) return 0;
    int n = objet(MEM32(ecran + 0x1Cu), 0, LIGNES, z);
    return n + objet(MEM32(ecran + 0x20u), LIGNES, 24, z + LIGNES);
}

#else

/* Table de 64 zones { x, y, largeur, hauteur, numéro }, remplie à l'ouverture d'un écran à la
 * souris et vidée (numéro -1) à sa fermeture. Celle de cet écran commence par la zone 0. */
#if defined(JEU_PES4)
#define TABLE  0x02030CB0u
#define ETAT   MEM32(0x0202F7CCu)      /* 0 : choix d'une ligne, 1 : attente d'un bouton */
#else
#define TABLE  0x038B5E08u
#define ETAT   MEM32(0x038B659Cu)
#endif
static int ouvert(void)  { return MEM32(TABLE + 0x10u) == 0u && MEMF(TABLE + 8u) > 0.0f; }
static int attente(void) { return ouvert() && ETAT == 1u; }
static int zones(Zone *z) {
    memset(z, 0, ZONES_MAX * sizeof *z);
    int n = 0;
    for (uint32_t i = 0, t = TABLE; i < ZONES_MAX; i++, t += 0x14u) {
        uint32_t id = MEM32(t + 0x10u);
        if (id >= ZONES_MAX) continue;
        z[id].x = MEMF(t); z[id].y = MEMF(t + 4u); z[id].l = MEMF(t + 8u); z[id].h = MEMF(t + 0xCu);
        if ((int)id >= n) n = (int)id + 1;
    }
    return n;
}

#endif

static int s_ligne = LIGNE_OK;         /* ligne visée ; les jeux ouvrent l'écran sur OK */
static int s_fleche;                   /* la flèche est menée par la manette */
static int s_clic;                     /* ✕ vient d'être appuyé */
static uint32_t s_clic_image;

int host_port_touches_attente(void) { return attente(); }

/* Doigt en (x, y), de 0 à 1 dans la fenêtre : ramené dans la zone la plus proche. */
void host_port_touches_doigt(float *x, float *y) {
    if (!ouvert()) return;
    Zone z[ZONES_MAX];
    int n = zones(z), mieux = -1;
    float px = *x * ECRAN_L, py = *y * ECRAN_H, d2 = AIMANT * AIMANT;
    for (int i = 0; i < n; i++) {
        if (z[i].l <= 0.0f) continue;
        float dx = px < z[i].x ? z[i].x - px : px > z[i].x + z[i].l ? px - z[i].x - z[i].l : 0.0f;
        float dy = py < z[i].y ? z[i].y - py : py > z[i].y + z[i].h ? py - z[i].y - z[i].h : 0.0f;
        if (dx * dx + dy * dy < d2) { d2 = dx * dx + dy * dy; mieux = i; }
    }
    s_fleche = 0;
    if (mieux < 0) return;
    const Zone *m = &z[mieux];
    if (px < m->x + 2.0f) px = m->x + 2.0f;
    if (px > m->x + m->l - 2.0f) px = m->x + m->l - 2.0f;
    *x = px / ECRAN_L;
    *y = (m->y + m->h * 0.5f) / ECRAN_H;
    if (mieux < LIGNES) s_ligne = mieux;
}

/* Flèche menée par la manette : position de 0 à 1 et bouton gauche. Rend 0 si elle ne l'est pas. */
int host_port_touches_fleche(float *x, float *y, uint32_t *boutons) {
    if (!s_fleche || !ouvert()) return 0;
    Zone z[ZONES_MAX];
    zones(z);
    const Zone *l = &z[s_ligne];
    /* Au bout de la ligne opposé au texte, qui reste lisible. */
    *x = (l->x + l->l * (l->x + l->l * 0.5f < ECRAN_L * 0.5f ? 0.1f : 0.85f)) / ECRAN_L;
    *y = (l->y + l->h * 0.5f) / ECRAN_H;
    *boutons = s_clic && host_frame_count() - s_clic_image < 2u;
    return 1;
}

/* Entrées de la manette sur 26 bits : boutons, puis gâchettes et sens des sticks. */
enum { LT = 1 << 16, RT = 1 << 17, LG = 1 << 18, LD = 1 << 19, LB_ = 1 << 20, LH = 1 << 21, RG = 1 << 22, RD = 1 << 23, RB_ = 1 << 24, RH = 1 << 25 };
static uint32_t entrees(const HostPad *p) {
    const int s = 16384;
    return p->buttons | (p->lt > 64 ? LT : 0) | (p->rt > 64 ? RT : 0)
         | (p->lx < -s ? LG : 0) | (p->lx > s ? LD : 0) | (p->ly < -s ? LB_ : 0) | (p->ly > s ? LH : 0)
         | (p->rx < -s ? RG : 0) | (p->rx > s ? RD : 0) | (p->ry < -s ? RB_ : 0) | (p->ry > s ? RH : 0);
}

/* Ligne voisine : en haut et en bas, la suivante de la colonne, puis OK ; à gauche et à droite,
 * l'autre colonne, ou « Standard » depuis OK. */
static float milieu_x(const Zone *z) { return z->x + z->l * 0.5f; }
static float milieu_y(const Zone *z) { return z->y + z->h * 0.5f; }
static int a_droite(const Zone *z) { return milieu_x(z) > ECRAN_L * 0.5f; }
static void va_vers(int dx, int dy) {
    Zone z[ZONES_MAX];
    zones(z);
    const Zone *a = &z[s_ligne];
    int titre = s_ligne >= LIGNE_OK, vers = s_ligne;
    float mieux = 1e9f;
    for (int i = 0; i < LIGNES; i++) {
        if (z[i].l <= 0.0f) continue;
        float ex = milieu_x(&z[i]) - milieu_x(a), ey = milieu_y(&z[i]) - milieu_y(a);
        float avance = ex * (float)dx + ey * (float)dy, cout = avance;
        if (avance < 4.0f) continue;
        int entre_lignes = i < LIGNE_OK && !titre, meme_colonne = a_droite(&z[i]) == a_droite(a);
        if (dx) {
            if (entre_lignes ? meme_colonne : i < LIGNE_OK || !titre) continue;
            cout += 2.0f * (ey < 0.0f ? -ey : ey);
        } else if (entre_lignes && !meme_colonne) continue;
        if (cout < mieux) { mieux = cout; vers = i; }
    }
    s_ligne = vers;
    host_log("  réglages des touches : ligne %d (image %u)", vers, host_frame_count());
}

/* Manette lue par le jeu. Pendant le choix d'une ligne, elle mène la flèche et le jeu la voit au
 * repos ; ensuite, ce qui était déjà tenu (le ✕ du clic, un doigt posé derrière la console) ne
 * compte qu'une fois relâché, sinon le jeu le prendrait pour le bouton choisi. */
void host_port_touches_manette(HostPad *p) {
    static uint32_t avant, tenus, suivis, repete;      /* suivis : sens appuyés pendant le choix, à répéter */
    static int etait_ouvert, attendait;
    int o = ouvert(), w = o && attente();
    uint32_t e = entrees(p), neufs = e & ~avant, image = host_frame_count();
    avant = e;
    if (o && !etait_ouvert) { s_ligne = LIGNE_OK; s_fleche = 0; host_log("  réglages des touches : ouverts (image %u)", image); }
    if (!o && etait_ouvert) { s_fleche = 0; host_log("  réglages des touches : fermés (image %u)", image); }
    if (w != attendait && o) host_log("  réglages des touches : %s (image %u, entrées 0x%X)", w ? "attente d'un bouton" : "fin de l'attente", image, e);
    etait_ouvert = o;
    attendait = w;

    suivis = o && !w ? (suivis | neufs) & e : 0;
    if (o && !w) {
        static const struct { uint32_t e; int dx, dy; } sens[4] = {
            {PAD_UP | LH, 0, -1}, {PAD_DOWN | LB_, 0, 1}, {PAD_LEFT | LG, -1, 0}, {PAD_RIGHT | LD, 1, 0}};
        for (int i = 0; i < 4; i++) {
            if (neufs & sens[i].e) repete = image + 24u;
            else if (!(suivis & sens[i].e) || (int32_t)(image - repete) < 0) continue;
            else repete = image + 6u;
            if (s_fleche || i > 0) va_vers(sens[i].dx, sens[i].dy);
            s_fleche = 1;
        }
        if (neufs & PAD_A) { s_fleche = s_clic = 1; s_clic_image = image; }
        tenus = e;
        memset(p, 0, sizeof *p);
        return;
    }
    tenus &= e;
    if (!tenus) return;
    p->buttons &= (uint16_t)~tenus;
    if (tenus & LT) p->lt = 0;
    if (tenus & RT) p->rt = 0;
    if (tenus & (LG | LD)) p->lx = 0;
    if (tenus & (LB_ | LH)) p->ly = 0;
    if (tenus & (RG | RD)) p->rx = 0;
    if (tenus & (RB_ | RH)) p->ry = 0;
}
