/* Segments, styles et motifs DirectMusic (PES3).
 *
 * PES3 joue ses chants et ses ambiances de stade avec DirectMusic : le jeu charge des jeux de
 * quatre fichiers (banque DLS, style, configuration de chemin audio, segment), demande au segment
 * son style, puis au style chacun de ses motifs, et joue ces motifs sur ses chemins audio.
 *
 *   Loader8::SetObject(mémoire)            -> fiche (classe, identifiant, adresse)
 *   Loader8::GetObject(segment)            -> segment ; charge le style et la banque qu'il cite
 *   Segment8::GetParam(IDirectMusicStyle)  -> style ; Style8::EnumMotif / GetMotif -> segments
 *   Performance8::PlaySegmentEx / StopEx / IsPlaying, AudioPath::SetVolume
 *
 * Un motif est aplati au chargement en une liste de notes : instrument, touche, volume et
 * panoramique viennent de sa bande. Le mixage (host_dmsynth_mix) appelle host_dmotifs_avance, qui
 * lance les notes à la trame près. Ce que les données de PES3 n'utilisent pas n'est pas rendu :
 * accords (toutes les notes sont fixes), variations (toutes les notes sont dans toutes), plages
 * aléatoires (nulles) ; les courbes ne portent que des repères de boucle (CC 99 et 6), sans effet
 * sur le son. */
#include "host.h"
#include "host_dmsynth.h"
#include "host_riff.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define S_OK_ 0u
#define S_FALSE_ 1u
#define E_FAIL_ 0x80004005u
#define DMUS_E_NOT_FOUND_ 0x88781183u

#define NOIRE 768                         /* DMUS_PPQ : unités de temps par noire */
#define TEMPO 120.0                       /* tempo par défaut : aucun segment principal n'est joué */

/* Premiers mots des identifiants de classe et d'interface utilisés par PES3 */
#define CLSID_SEGMENT 0xD2AC2882u
#define CLSID_STYLE 0xD2AC288Au
#define CLSID_COLLECTION 0x480FF4B0u
#define GUID_PARAM_STYLE 0xD2AC28A1u      /* GUID_IDirectMusicStyle */

/* ===================== Objets ===================== */

typedef struct Banque { uint8_t guid[16]; int refs; SynthBanque *dls; struct Banque *suiv; } Banque;

typedef struct {
    int32_t temps, duree;                 /* en unités de temps */
    uint32_t patch;
    SynthBanque *dls;
    uint8_t touche, velocite, volume, pan;
} Note;

typedef struct {
    uint16_t nom[64];
    int32_t repetitions, debut, boucle0, boucle1, longueur;
    int nnotes;
    Note *notes;                          /* par temps croissant */
} Motif;

typedef struct {
    int refs, nmotifs, nbanques;
    uint32_t objet;
    Motif *motifs;
    Banque *banques[8];
} Style;

typedef struct {
    int refs;
    uint32_t objet;
    Style *style;                         /* tenu */
    const Motif *motif;                   /* NULL : segment de fichier, muet */
    int32_t repetitions, debut, longueur;
} Segment;

/* Lecture en cours d'un segment */
#define MAX_LECTURES 96                   /* le jeu en garde 72, plus un segment par jeu de sons */
typedef struct {
    int joue, objet_vivant;
    uint32_t id;                          /* propriétaire des notes dans le synthé */
    Segment *seg;
    int voie, mono, note;                 /* note : prochaine note à lancer */
    int32_t reste;                        /* répétitions restantes, -1 = sans fin */
    double pos;
} Lecture;

typedef struct { uint32_t classe, donnees, taille; uint8_t guid[16]; } Fiche;
#define MAX_FICHES 256

static Fiche s_fiches[MAX_FICHES];
static int s_nfiches;
static Banque *s_banques;
static Lecture s_lect[MAX_LECTURES];
static uint32_t s_id;
static uint8_t s_voie_prise[SYNTH_VOIES] = {1};       /* voie 0 : chemin par défaut */

/* Objet COM : [table][adresse native]. L'adresse tient dans deux mots (PC 64 bits). */
static void range_ptr(uint32_t o, void *p) { memcpy(G2H(o + 4), &p, sizeof p); }
static void *ptr(uint32_t o) { void *p; memcpy(&p, G2H(o + 4), sizeof p); return p; }

/* ===================== Notes ===================== */

static int touche_midi(uint32_t v) {
    /* Valeur musicale : octave, degré de l'accord, degré de la gamme, altération. Les notes de
     * PES3 sont fixes : accord et gamme de do majeur. */
    static const int accord[4] = {0, 4, 7, 11}, gamme[7] = {0, 2, 4, 5, 7, 9, 11};
    int oct = (int)(v >> 12), deg = (int)(v >> 8 & 15), g = (int)(v >> 4 & 15), alt = (int)(v & 15);
    if (oct > 13) oct -= 16;
    if (alt > 7) alt -= 16;
    int n = 12 * oct + accord[deg & 3] + 12 * (deg >> 2);
    if (g) {
        int k = 0;
        while (gamme[k] != accord[deg & 3]) k++;
        n = 12 * oct + 12 * (deg >> 2) + gamme[(k + g) % 7] + 12 * ((k + g) / 7);
    }
    n += alt;
    return n < 0 ? 0 : n > 127 ? 127 : n;
}

static int par_temps(const void *a, const void *b) {
    int32_t x = ((const Note *)a)->temps, y = ((const Note *)b)->temps;
    return x < y ? -1 : x > y;
}

/* ===================== Fiches et banques ===================== */

static uint32_t taille_fiche(uint32_t donnees, uint32_t taille) {
    uint32_t n = riff_u32((const uint8_t *)G2H(donnees) + 4) + 8;
    return taille && taille < n ? taille : n;
}

/* Identifiant inscrit dans le fichier (« guid », ou « dlid » pour une banque). */
static void lire_guid(uint32_t donnees, uint32_t taille, uint8_t *guid) {
    const uint8_t *d = (const uint8_t *)G2H(donnees);
    RiffBloc f, b;
    uint32_t pos = 0;
    memset(guid, 0, 16);
    if (!riff_suivant(d, &pos, taille, &f)) return;
    RIFF_PARCOURS(b, f.p, f.n)
        if ((RIFF_EST(b, "guid") || RIFF_EST(b, "dlid")) && b.n >= 16) { memcpy(guid, b.p, 16); return; }
}

static const Fiche *cherche_fiche(uint32_t classe, const uint8_t *guid) {
    for (int i = s_nfiches - 1; i >= 0; i--)
        if (s_fiches[i].classe == classe && !memcmp(s_fiches[i].guid, guid, 16)) return &s_fiches[i];
    return NULL;
}

static void ajoute_fiche(uint32_t classe, uint32_t donnees, uint32_t taille) {
    Fiche f = { classe, donnees, taille_fiche(donnees, taille), {0} };
    lire_guid(donnees, f.taille, f.guid);
    for (int i = 0; i < s_nfiches; i++)
        if (s_fiches[i].donnees == donnees || (s_fiches[i].classe == classe && !memcmp(s_fiches[i].guid, f.guid, 16))) {
            s_fiches[i] = f;
            return;
        }
    if (s_nfiches == MAX_FICHES) memmove(s_fiches, s_fiches + 1, sizeof *s_fiches * (size_t)--s_nfiches);
    s_fiches[s_nfiches++] = f;
}

static Banque *prend_banque(const uint8_t *guid) {
    for (Banque *b = s_banques; b; b = b->suiv) if (!memcmp(b->guid, guid, 16)) { b->refs++; return b; }
    const Fiche *f = cherche_fiche(CLSID_COLLECTION, guid);
    SynthBanque *dls = f ? host_dmsynth_banque((const uint8_t *)G2H(f->donnees), f->taille) : NULL;
    if (!dls) { host_log("  motifs : banque DLS %02X%02X%02X%02X… absente ou illisible", guid[3], guid[2], guid[1], guid[0]); return NULL; }
    Banque *b = calloc(1, sizeof *b);
    memcpy(b->guid, guid, 16);
    b->refs = 1;
    b->dls = dls;
    b->suiv = s_banques;
    s_banques = b;
    return b;
}
static void rend_banque(Banque *b) {
    if (--b->refs) return;
    for (Banque **p = &s_banques; *p; p = &(*p)->suiv) if (*p == b) { *p = b->suiv; break; }
    host_dmsynth_banque_fin(b->dls);
    free(b);
}

/* ===================== Style ===================== */

typedef struct { uint32_t patch, canal; uint8_t pan, volume; int transpo; SynthBanque *dls; } Instr;

static SynthBanque *banque_du_style(Style *st, const uint8_t *guid) {
    for (int i = 0; i < st->nbanques; i++) if (!memcmp(st->banques[i]->guid, guid, 16)) return st->banques[i]->dls;
    if (st->nbanques == 8) return NULL;
    Banque *b = prend_banque(guid);
    if (!b) return NULL;
    st->banques[st->nbanques++] = b;
    return b->dls;
}

/* Bande d'un motif (« DMBD » -> « lbil » -> « lbin ») : un instrument par canal. */
static int lire_bande(Style *st, const RiffBloc *bande, Instr *in, int max) {
    RiffBloc a, b, c, d;
    int n = 0;
    RIFF_PARCOURS(a, bande->p, bande->n) {
        if (!RIFF_EST(a, "lbil")) continue;
        RIFF_PARCOURS(b, a.p, a.n) {
            const uint8_t *bins = NULL, *guid = NULL;
            RIFF_PARCOURS(c, b.p, b.n) {
                if (RIFF_EST(c, "bins") && c.n >= 40) bins = c.p;
                else if (RIFF_EST(c, "DMRF")) RIFF_PARCOURS(d, c.p, c.n) if (RIFF_EST(d, "guid") && d.n >= 16) guid = d.p;
            }
            if (!bins || !guid || n == max) continue;
            /* DMUS_IO_INSTRUMENT : patch 0, canal 24, drapeaux 28, panoramique 32, volume 33, transposition 34 */
            Instr *i = &in[n++];
            i->patch = riff_u32(bins);
            i->canal = riff_u32(bins + 24);
            i->pan = bins[32];
            i->volume = bins[33];
            i->transpo = (int16_t)riff_u16(bins + 34);
            i->dls = banque_du_style(st, guid);
        }
    }
    return n;
}

/* Ajoute au motif les notes de la partie `guid`, jouées par l'instrument du canal. */
static void ajoute_partie(Motif *m, const RiffBloc *style, const uint8_t *guid, const Instr *in) {
    RiffBloc a, b;
    RIFF_PARCOURS(a, style->p, style->n) {
        if (!RIFF_EST(a, "part")) continue;
        const uint8_t *prth = NULL, *note = NULL;
        uint32_t taille = 0;
        RIFF_PARCOURS(b, a.p, a.n) {
            if (RIFF_EST(b, "prth") && b.n >= 148) prth = b.p;
            else if (RIFF_EST(b, "note") && b.n > 4) { note = b.p; taille = b.n; }
        }
        if (!prth || memcmp(prth + 132, guid, 16)) continue;
        uint32_t pas = note ? riff_u32(note) : 0;
        if (pas < 20) return;
        /* DMUS_IO_STYLEPART commence par la mesure : temps par mesure, valeur du temps, grilles par temps */
        int grilles = riff_u16(prth + 2), temps = prth[1] ? prth[1] : 256;
        int32_t grille = 4 * NOIRE / temps / (grilles ? grilles : 1);
        int n = (int)((taille - 4) / pas);
        m->notes = realloc(m->notes, sizeof(Note) * (size_t)(m->nnotes + n));
        for (int i = 0; i < n; i++) {
            /* DMUS_IO_STYLENOTE : grille 0, variations 4, durée 8, décalage 12, valeur 14, vélocité 16 */
            const uint8_t *q = note + 4 + (uint32_t)i * pas;
            Note *o = &m->notes[m->nnotes++];
            o->temps = (int32_t)riff_u32(q) * grille + (int16_t)riff_u16(q + 12);
            if (o->temps < 0) o->temps = 0;
            o->duree = (int32_t)riff_u32(q + 8);
            o->patch = in->patch;
            o->dls = in->dls;
            o->touche = (uint8_t)((touche_midi(riff_u16(q + 14)) + in->transpo) & 127);
            o->velocite = q[16] & 127;
            o->volume = in->volume;
            o->pan = in->pan;
        }
        return;
    }
}

static void lire_motif(Style *st, const RiffBloc *style, const RiffBloc *pttn) {
    RiffBloc a, b;
    const uint8_t *mtfs = NULL, *ptnh = NULL;
    RiffBloc bande = {0};
    Motif m;
    memset(&m, 0, sizeof m);
    RIFF_PARCOURS(a, pttn->p, pttn->n) {
        if (RIFF_EST(a, "mtfs") && a.n >= 20) mtfs = a.p;
        else if (RIFF_EST(a, "ptnh") && a.n >= 10) ptnh = a.p;
        else if (RIFF_EST(a, "DMBD")) bande = a;
        else if (RIFF_EST(a, "UNFO")) RIFF_PARCOURS(b, a.p, a.n) {
            if (!RIFF_EST(b, "UNAM")) continue;
            uint32_t n = b.n / 2;
            memcpy(m.nom, b.p, 2 * (n < 63 ? n : 63));
        }
    }
    if (!mtfs || !ptnh) return;                                    /* pas un motif */
    /* DMUS_IO_PATTERN : mesure 0, groove 4, ornement 6, nombre de mesures 8 */
    m.longueur = (int32_t)riff_u16(ptnh + 8) * ptnh[0] * (4 * NOIRE / (ptnh[1] ? ptnh[1] : 256));
    /* DMUS_IO_MOTIFSETTINGS : répétitions, début, boucle (début, fin), résolution */
    m.repetitions = (int32_t)riff_u32(mtfs);
    m.debut = (int32_t)riff_u32(mtfs + 4);
    m.boucle0 = (int32_t)riff_u32(mtfs + 8);
    m.boucle1 = (int32_t)riff_u32(mtfs + 12);
    if (m.boucle1 <= m.boucle0 || m.boucle1 > m.longueur) { m.boucle0 = 0; m.boucle1 = m.longueur; }
    Instr in[32];
    int nin = bande.p ? lire_bande(st, &bande, in, 32) : 0;
    RIFF_PARCOURS(a, pttn->p, pttn->n) {
        if (!RIFF_EST(a, "pref")) continue;
        /* DMUS_IO_PARTREF : partie 0, …, canal 24 */
        RIFF_PARCOURS(b, a.p, a.n) if (RIFF_EST(b, "prfc") && b.n >= 28)
            for (int i = 0; i < nin; i++)
                if (in[i].canal == riff_u32(b.p + 24) && in[i].dls) { ajoute_partie(&m, style, b.p, &in[i]); break; }
    }
    if (m.nnotes) qsort(m.notes, (size_t)m.nnotes, sizeof *m.notes, par_temps);
    st->motifs = realloc(st->motifs, sizeof m * (size_t)(st->nmotifs + 1));
    st->motifs[st->nmotifs++] = m;
}

static uint32_t objet_style(Style *st);
static uint32_t objet_segment(Segment *s);

static Style *charge_style(const uint8_t *guid) {
    const Fiche *f = cherche_fiche(CLSID_STYLE, guid);
    RiffBloc r, a;
    if (!f || !riff_ouvre((const uint8_t *)G2H(f->donnees), f->taille, "DMST", &r)) return NULL;
    Style *st = calloc(1, sizeof *st);
    st->refs = 1;
    st->objet = objet_style(st);
    RIFF_PARCOURS(a, r.p, r.n) if (RIFF_EST(a, "pttn")) lire_motif(st, &r, &a);
    return st;
}
static void rend_style(Style *st) {
    if (!st || --st->refs) return;
    for (int i = 0; i < st->nmotifs; i++) free(st->motifs[i].notes);
    for (int i = 0; i < st->nbanques; i++) rend_banque(st->banques[i]);
    free(st->motifs);
    host_free(st->objet);
    free(st);
}

/* ===================== Lecture ===================== */

static void arrete(Lecture *l) {
    if (l->joue) synth_relacher(l->id);
    l->joue = 0;
    l->seg = NULL;
}
static void arrete_segment(const Segment *s) {
    host_dmsynth_lock();
    for (int i = 0; i < MAX_LECTURES; i++) if (s_lect[i].joue && (!s || s_lect[i].seg == s)) arrete(&s_lect[i]);
    host_dmsynth_unlock();
}

void host_dmotifs_avance(int frames, int rate) {
    double par_trame = NOIRE * TEMPO / 60.0 / rate;
    for (int i = 0; i < MAX_LECTURES; i++) {
        Lecture *l = &s_lect[i];
        if (!l->joue) continue;
        const Motif *m = l->seg->motif;
        int fait = 0;
        while (fait < frames) {
            int boucle = m && l->reste != 0;
            int32_t borne = boucle ? m->boucle1 : l->seg->longueur;
            double fin = l->pos + (frames - fait) * par_trame;
            double jusqua = fin < borne ? fin : borne;
            for (; m && l->note < m->nnotes && m->notes[l->note].temps < jusqua; l->note++) {
                const Note *n = &m->notes[l->note];
                int32_t retard = fait + (int32_t)((n->temps - l->pos) / par_trame);
                synth_note(n->dls, n->patch, n->touche, n->velocite, n->volume, l->mono ? 64 : n->pan,
                           (int32_t)(n->duree / par_trame), retard > 0 ? retard : 0, l->id, l->voie);
            }
            if (fin < borne) { l->pos = fin; break; }
            fait += (int)ceil((borne - l->pos) / par_trame);
            if (!boucle) { l->joue = 0; l->seg = NULL; break; }
            if (l->reste > 0) l->reste--;
            l->pos = m->boucle0;
            l->note = 0;
            while (l->note < m->nnotes && m->notes[l->note].temps < m->boucle0) l->note++;
        }
    }
}

/* ===================== IDirectMusicSegmentState8 ===================== */

extern const HostShim gen_stubs_IDirectMusicSegmentState8[], gen_stubs_IDirectMusicSegment8[], gen_stubs_IDirectMusicStyle8[];
extern const int gen_stubs_IDirectMusicSegmentState8_count, gen_stubs_IDirectMusicSegment8_count,
    gen_stubs_IDirectMusicStyle8_count;

static HostShim *table(const HostShim *gen, int count, const HostShim *over, int nover) {
    HostShim *t = malloc(sizeof *t * (size_t)count);
    memcpy(t, gen, sizeof *t * (size_t)count);
    for (int i = 0; i < nover; i++) {
        int k = 0;
        while (k < count && strcmp(t[k].name, over[i].name)) k++;
        if (k == count) host_fatal("méthode COM inconnue dans une table : %s", over[i].name);
        t[k].fn = over[i].fn;
    }
    return t;
}
#define NB(t) ((int)(sizeof(t) / sizeof *(t)))

/* Objet : [table][numéro de lecture][références]. Il reste valable après la fin de la lecture. */
static void ss_AddRef(void) { STDCALL_RET(1, ++MEM32(ARG(0) + 8)); }
static void ss_QueryInterface(void) { MEM32(ARG(0) + 8)++; MEM32(ARG(2)) = ARG(0); STDCALL_RET(3, S_OK_); }
static void ss_Release(void) {
    uint32_t o = ARG(0), r = --MEM32(o + 8);
    if (!r) { s_lect[MEM32(o + 4)].objet_vivant = 0; host_free(o); }
    STDCALL_RET(1, r);
}
static uint32_t objet_lecture(int i) {
    static HostShim *t;
    static const HostShim over[] = { {"QueryInterface", ss_QueryInterface}, {"AddRef", ss_AddRef}, {"Release", ss_Release} };
    if (!t) t = table(gen_stubs_IDirectMusicSegmentState8, gen_stubs_IDirectMusicSegmentState8_count, over, NB(over));
    uint32_t o = host_com_object("IDirectMusicSegmentState8", t, gen_stubs_IDirectMusicSegmentState8_count, 8);
    MEM32(o + 4) = (uint32_t)i;
    MEM32(o + 8) = 1;
    s_lect[i].objet_vivant = 1;
    return o;
}

/* ===================== IDirectMusicSegment8 ===================== */

static void rend_segment(Segment *s) {
    if (--s->refs) return;
    arrete_segment(s);
    rend_style(s->style);
    host_free(s->objet);
    free(s);
}
static void sg_QueryInterface(void) { ((Segment *)ptr(ARG(0)))->refs++; MEM32(ARG(2)) = ARG(0); STDCALL_RET(3, S_OK_); }
static void sg_AddRef(void) { STDCALL_RET(1, (uint32_t)++((Segment *)ptr(ARG(0)))->refs); }
static void sg_Release(void) {
    Segment *s = ptr(ARG(0));
    uint32_t r = (uint32_t)(s->refs - 1);
    rend_segment(s);
    STDCALL_RET(1, r);
}
static void sg_SetRepeats(void) { ((Segment *)ptr(ARG(0)))->repetitions = (int32_t)ARG(1); STDCALL_RET(2, S_OK_); }
static void sg_SetStartPoint(void) { ((Segment *)ptr(ARG(0)))->debut = (int32_t)ARG(1); STDCALL_RET(2, S_OK_); }
static void sg_GetParam(void) {
    /* (this, rguidType, dwGroupBits, dwIndex, mtTime, pmtNext, pParam) */
    Segment *s = ptr(ARG(0));
    if (MEM32(ARG(1)) != GUID_PARAM_STYLE || !s->style) { STDCALL_RET(7, DMUS_E_NOT_FOUND_); return; }
    if (ARG(5)) MEM32(ARG(5)) = 0;
    s->style->refs++;
    MEM32(ARG(6)) = s->style->objet;
    STDCALL_RET(7, S_OK_);
}
static void sg_charge(void) { STDCALL_RET(2, S_OK_); }             /* Download, Unload : déjà en mémoire */

static uint32_t objet_segment(Segment *s) {
    static HostShim *t;
    static const HostShim over[] = {
        {"QueryInterface", sg_QueryInterface}, {"AddRef", sg_AddRef}, {"Release", sg_Release},
        {"SetRepeats", sg_SetRepeats}, {"SetStartPoint", sg_SetStartPoint}, {"GetParam", sg_GetParam},
        {"Download", sg_charge}, {"Unload", sg_charge},
    };
    if (!t) t = table(gen_stubs_IDirectMusicSegment8, gen_stubs_IDirectMusicSegment8_count, over, NB(over));
    uint32_t o = host_com_object("IDirectMusicSegment8", t, gen_stubs_IDirectMusicSegment8_count, 8);
    range_ptr(o, s);
    return o;
}

/* Première référence à un style dans un segment (piste de styles). */
static int cherche_style(const RiffBloc *r, uint8_t *guid) {
    RiffBloc a, b;
    RIFF_PARCOURS(a, r->p, r->n) {
        if (RIFF_EST(a, "DMRF")) {
            uint32_t classe = 0;
            const uint8_t *g = NULL;
            RIFF_PARCOURS(b, a.p, a.n) {
                if (RIFF_EST(b, "refh") && b.n >= 4) classe = riff_u32(b.p);
                else if (RIFF_EST(b, "guid") && b.n >= 16) g = b.p;
            }
            if (classe == CLSID_STYLE && g) { memcpy(guid, g, 16); return 1; }
        } else if (RIFF_EST(a, "trkl") || RIFF_EST(a, "DMTK") || RIFF_EST(a, "sttr") || RIFF_EST(a, "strf")) {
            if (cherche_style(&a, guid)) return 1;
        }
    }
    return 0;
}

static Segment *charge_segment(uint32_t donnees, uint32_t taille) {
    RiffBloc r, a;
    uint8_t guid[16];
    if (!riff_ouvre((const uint8_t *)G2H(donnees), taille_fiche(donnees, taille), "DMSG", &r)) return NULL;
    Segment *s = calloc(1, sizeof *s);
    s->refs = 1;
    s->objet = objet_segment(s);
    RIFF_PARCOURS(a, r.p, r.n) if (RIFF_EST(a, "segh") && a.n >= 8) s->longueur = (int32_t)riff_u32(a.p + 4);
    if (cherche_style(&r, guid)) s->style = charge_style(guid);
    if (!s->style) host_log("  motifs : segment sans style lisible");
    else {
        int n = 0;
        for (int i = 0; i < s->style->nmotifs; i++) n += s->style->motifs[i].nnotes;
        host_log("  motifs : segment chargé, %d motif(s), %d note(s), %d banque(s)", s->style->nmotifs, n, s->style->nbanques);
    }
    return s;
}

/* ===================== IDirectMusicStyle8 ===================== */

static void st_QueryInterface(void) { ((Style *)ptr(ARG(0)))->refs++; MEM32(ARG(2)) = ARG(0); STDCALL_RET(3, S_OK_); }
static void st_AddRef(void) { STDCALL_RET(1, (uint32_t)++((Style *)ptr(ARG(0)))->refs); }
static void st_Release(void) {
    Style *st = ptr(ARG(0));
    uint32_t r = (uint32_t)(st->refs - 1);
    rend_style(st);
    STDCALL_RET(1, r);
}
static void st_EnumMotif(void) {
    /* (this, dwIndex, pwszName) */
    Style *st = ptr(ARG(0));
    if (ARG(1) >= (uint32_t)st->nmotifs) { STDCALL_RET(3, S_FALSE_); return; }
    memcpy(G2H(ARG(2)), st->motifs[ARG(1)].nom, sizeof st->motifs->nom);
    STDCALL_RET(3, S_OK_);
}
static void st_GetMotif(void) {
    /* (this, pwszName, ppSegment) */
    Style *st = ptr(ARG(0));
    const uint8_t *nom = (const uint8_t *)G2H(ARG(1));
    for (int i = 0; i < st->nmotifs; i++) {
        const Motif *m = &st->motifs[i];
        int k = 0;
        while (k < 63 && m->nom[k] && riff_u16(nom + 2 * k) == m->nom[k]) k++;
        if (riff_u16(nom + 2 * k) != m->nom[k]) continue;
        Segment *s = calloc(1, sizeof *s);
        s->refs = 1;
        s->objet = objet_segment(s);
        s->style = st;
        st->refs++;
        s->motif = m;
        s->repetitions = m->repetitions;
        s->debut = m->debut;
        s->longueur = m->longueur;
        MEM32(ARG(2)) = s->objet;
        STDCALL_RET(3, S_OK_);
        return;
    }
    MEM32(ARG(2)) = 0;
    STDCALL_RET(3, S_FALSE_);
}
static uint32_t objet_style(Style *st) {
    static HostShim *t;
    static const HostShim over[] = {
        {"QueryInterface", st_QueryInterface}, {"AddRef", st_AddRef}, {"Release", st_Release},
        {"EnumMotif", st_EnumMotif}, {"GetMotif", st_GetMotif},
    };
    if (!t) t = table(gen_stubs_IDirectMusicStyle8, gen_stubs_IDirectMusicStyle8_count, over, NB(over));
    uint32_t o = host_com_object("IDirectMusicStyle8", t, gen_stubs_IDirectMusicStyle8_count, 8);
    range_ptr(o, st);
    return o;
}

/* ===================== IDirectMusicLoader8 ===================== */

/* DMUS_OBJECTDESC : classe +0x18, taille en mémoire +0x340, adresse +0x348 */
void host_ld_SetObject(void) {
    uint32_t d = ARG(1);
    if (MEM32(d + 0x348)) ajoute_fiche(MEM32(d + 0x18), MEM32(d + 0x348), MEM32(d + 0x340));
    STDCALL_RET(2, S_OK_);
}
void host_ld_GetObject(void) {
    /* (this, pDesc, riid, ppv) */
    uint32_t d = ARG(1);
    Segment *s = MEM32(d + 0x18) == CLSID_SEGMENT && MEM32(d + 0x348) ? charge_segment(MEM32(d + 0x348), MEM32(d + 0x340)) : NULL;
    if (!s) host_log("  motifs : Loader::GetObject(classe %08X…) sans suite", MEM32(d + 0x18));
    MEM32(ARG(3)) = s ? s->objet : 0;
    STDCALL_RET(4, s ? S_OK_ : E_FAIL_);
}
void host_ld_CollectGarbage(void) { STDCALL_RET(1, 0); }          /* chaque objet est rendu à sa dernière référence */
void host_ld_ReleaseObjectByUnknown(void) { STDCALL_RET(2, S_OK_); }

/* ===================== IDirectMusicPerformance8 ===================== */

void host_pf_PlaySegmentEx(void) {
    /* (this, pSource, pwzSegmentName, pTransition, dwFlags, i64StartTime, ppSegmentState, pFrom, pAudioPath) */
    Segment *s = ptr(ARG(1));
    uint32_t chemin = ARG(9);
    int i = 0;
    host_dmsynth_lock();
    while (i < MAX_LECTURES && (s_lect[i].joue || s_lect[i].objet_vivant)) i++;
    if (i < MAX_LECTURES) {
        Lecture *l = &s_lect[i];
        memset(l, 0, sizeof *l);
        if (!++s_id) s_id = 1;
        l->id = s_id;
        l->seg = s;
        l->voie = chemin ? (int)MEM32(chemin + 8) : 0;
        l->mono = chemin && MEM32(chemin + 12) == 7;               /* DMUS_APATH_DYNAMIC_MONO */
        l->reste = s->repetitions;
        l->pos = s->debut;
        while (s->motif && l->note < s->motif->nnotes && s->motif->notes[l->note].temps < s->debut) l->note++;
        l->joue = 1;
    }
    host_dmsynth_unlock();
    if (i == MAX_LECTURES) { host_log("  motifs : trop de lectures en même temps"); STDCALL_RET(10, E_FAIL_); return; }
    if (ARG(7)) MEM32(ARG(7)) = objet_lecture(i);
    STDCALL_RET(10, S_OK_);
}
void host_pf_StopEx(void) {
    /* (this, pObjectToStop, i64StopTime, dwFlags) : le jeu passe toujours un segment */
    arrete_segment(ptr(ARG(1)));
    STDCALL_RET(5, S_OK_);
}
void host_pf_Stop(void) {
    /* (this, pSegment, pSegmentState, mtTime, dwFlags) : tout arrêter */
    arrete_segment(ARG(1) ? ptr(ARG(1)) : NULL);
    STDCALL_RET(5, S_OK_);
}
void host_pf_IsPlaying(void) {
    /* (this, pSegment, pSegState) */
    int joue = 0;
    host_dmsynth_lock();
    if (ARG(2)) joue = s_lect[MEM32(ARG(2) + 4)].joue;
    else if (ARG(1)) for (int i = 0; i < MAX_LECTURES; i++) joue |= s_lect[i].joue && s_lect[i].seg == ptr(ARG(1));
    host_dmsynth_unlock();
    STDCALL_RET(3, joue ? S_OK_ : S_FALSE_);
}

/* ===================== IDirectMusicAudioPath ===================== */

/* Objet : [table][références][voie du synthé][type]. Type 0 : chemin par défaut, voie 0. */
void host_dmotifs_chemin(uint32_t o, uint32_t type) {
    int v = 0;
    if (type) while (v < SYNTH_VOIES && s_voie_prise[v]) v++;
    if (v == SYNTH_VOIES) { host_log("  motifs : trop de chemins audio"); v = 0; }
    s_voie_prise[v] = 1;
    MEM32(o + 4) = 1;
    MEM32(o + 8) = (uint32_t)v;
    MEM32(o + 12) = type;
    host_dmsynth_lock();
    synth_volume(v, 1.0f);
    host_dmsynth_unlock();
}
void host_ap_AddRef(void) { STDCALL_RET(1, ++MEM32(ARG(0) + 4)); }
void host_ap_Release(void) {
    uint32_t o = ARG(0), r = --MEM32(o + 4);
    if (!r) {
        if (MEM32(o + 8)) s_voie_prise[MEM32(o + 8)] = 0;
        host_free(o);
    }
    STDCALL_RET(1, r);
}
void host_ap_SetVolume(void) {
    /* (this, lVolume en centièmes de décibel, dwDuration) */
    int32_t v = (int32_t)ARG(1);
    host_dmsynth_lock();
    synth_volume((int)MEM32(ARG(0) + 8), v <= -9600 ? 0.0f : v >= 0 ? 1.0f : powf(10.0f, (float)v / 2000.0f));
    host_dmsynth_unlock();
    STDCALL_RET(3, S_OK_);
}
