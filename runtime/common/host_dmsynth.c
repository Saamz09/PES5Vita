/* Synthétiseur DirectMusic (port DLS) émulé : c'est par lui que PES5 joue ses effets
 * sonores (menus, sifflet de l'arbitre, ballon, public…). Voir sub_0040FD00 et
 * docs/runtime-pc.md.
 *
 *   Performance::PChannelInfo -> port ; port QI(IID_IDirectMusicPortDownload) ;
 *   PortDownload : AllocateBuffer / GetDLId / GetAppend / Download / Unload
 *     (échantillons DLS et instruments : régions, note de référence, boucles, enveloppe) ;
 *   Performance QI(IID_IDirectMusicGraph)::StampPMsg ;
 *   Performance : AllocPMsg / SendPMsg / FreePMsg. PES5 envoie des messages MIDI
 *     immédiats : PATCH (instrument), 0x90/0x80 (note), 0xB0 (volume 7, panoramique 10,
 *     expression 11, réverbération 91…), 0xE0 (pitch bend).
 *
 * Synthèse : 64 voix, lecture des échantillons à la bonne hauteur (interpolation
 * linéaire), boucles DLS, enveloppe de volume DLS (attaque, déclin, maintien,
 * relâchement), vélocité, volume et panoramique du canal. Le résultat est ajouté au
 * mixeur DirectSound (host_audio_mix -> host_dmsynth_mix). C portable, commun au PC et
 * à la Vita : les structures de DirectMusic viennent de host_dmusic_types.h. La
 * réverbération (CC91) n'est pas rendue.
 *
 * PES3 passe par l'étage au-dessus (segments, styles, motifs : host_dmotifs.c), qui charge ses
 * banques DLS avec host_dmsynth_banque et joue ses notes avec synth_note. */
#include "host.h"
#include "host_os.h"
#include "host_dmsynth.h"
#include "host_riff.h"
#include "host_dmusic_types.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define S_OK_ 0u
#define E_FAIL_ 0x80004005u

uint32_t host_frame_count(void);

extern const HostShim gen_stubs_IDirectMusicPort[], gen_stubs_IDirectMusicPortDownload[],
    gen_stubs_IDirectMusicDownload[], gen_stubs_IDirectMusicGraph[];
extern const int gen_stubs_IDirectMusicPort_count, gen_stubs_IDirectMusicPortDownload_count,
    gen_stubs_IDirectMusicDownload_count, gen_stubs_IDirectMusicGraph_count;

/* Journal : quelques téléchargements et messages au début, puis seulement le bilan. */
static int s_log_budget = 24, s_msg_budget = 60;
#define LOGB(...) do { if (s_log_budget > 0) { s_log_budget--; host_log(__VA_ARGS__); } } while (0)
#define LOGM(...) do { if (s_msg_budget > 0) { s_msg_budget--; host_log(__VA_ARGS__); } } while (0)

static HostLock *s_lock;
__attribute__((constructor)) static void synth_lock_init(void) { s_lock = host_lock_create(); }

static HostShim *override(const HostShim *gen, int count, const HostShim *over, int n) {
    HostShim *t = malloc(sizeof(HostShim) * (size_t)count);
    memcpy(t, gen, sizeof(HostShim) * (size_t)count);
    for (int i = 0; i < n; i++) {
        int found = 0;
        for (int k = 0; k < count; k++) if (!strcmp(t[k].name, over[i].name)) { t[k].fn = over[i].fn; found = 1; }
        if (!found) host_fatal("méthode COM inconnue : %s", over[i].name);
    }
    return t;
}

static void self_QueryInterface(void) { MEM32(ARG(2)) = ARG(0); STDCALL_RET(3, S_OK_); }

/* ===================== État du synthétiseur ===================== */

typedef struct { float attack, decay, sustain, release; } Env;   /* secondes ; sustain = amplitude 0..1 */
static const Env ENV_DEFAULT = { 0.0f, 0.0f, 1.0f, 0.0f };      /* valeurs DLS par défaut */

#define MAX_WAVES 1024
typedef struct {
    int used;
    uint32_t dlid, dlobj;
    const uint8_t *data;
    uint32_t frames, rate;
    int channels, bits, align;
} SWave;

typedef struct {
    uint16_t klo, khi, vlo, vhi;
    uint32_t wave_dlid;
    int unity, fine;              /* note de référence, accord fin (cents) */
    float gain;
    int nloops;
    uint32_t loop_type, ls, ll;
    int keygroup;
    Env env;
    int sortie;                   /* banque : 1 = gauche, 2 = droite (échantillon stéréo en deux parties) */
    float coupure, resonance;     /* banque : filtre passe-bas, Hz (0 = aucun) et facteur Q */
} SRegion;

#define MAX_INSTS 1024
typedef struct {
    int used;
    uint32_t dlid, dlobj, patch, seq;
    int nreg;
    SRegion *reg;
} SInst;

enum { ST_ATTACK, ST_DECAY, ST_SUSTAIN, ST_RELEASE };
#define MAX_VOICES 64
typedef struct {
    int on;
    uint32_t pch, age;
    int note, keygroup, stage, held, loop, loop_release;
    SWave *w;
    double pos;
    float cents, vgain, amp, att_inc, dec_k, sus, rel_k;
    uint32_t ls, le;
    int32_t off_in;               /* note DMUS_NOTE_PMSG : trames avant relâchement (0 = aucun) */
    /* notes des banques (synth_note) : volume et panoramique fixés au départ de la note */
    uint32_t proprio;             /* 0 = note reçue par SendPMsg */
    int voie;
    int32_t retard;               /* trames avant le départ */
    float gg, gd;
    int filtre;
    float b0, b1, b2, a1, a2, z1, z2;
} Voice;

#define NCHAN 1024
typedef struct {
    int init;
    uint32_t patch;
    uint8_t vol, expr, pan, pedal, rpn_msb, rpn_lsb;
    int bend;                     /* -8192..8191 */
    float bend_range;             /* demi-tons */
} Chan;

static SWave s_wave[MAX_WAVES];
static SInst s_inst[MAX_INSTS];
static Voice s_voice[MAX_VOICES];
static Chan s_chan[NCHAN];
static uint32_t s_seq, s_age;
static int s_out_rate = 44100;
/* bilan */
static uint32_t st_waves, st_insts, st_unloads, st_notes, st_noinst, st_stolen, st_peak_voices, st_artic;

static Chan *chan(uint32_t pch) {
    Chan *c = &s_chan[pch % NCHAN];
    if (!c->init) {
        memset(c, 0, sizeof *c);
        c->init = 1;
        c->vol = 100;
        c->expr = 127;
        c->pan = 64;
        c->bend_range = 2.0f;
        c->rpn_msb = c->rpn_lsb = 127;
    }
    return c;
}

/* ===================== Unités DLS ===================== */

static float tc_secs(int32_t tc) {               /* timecents absolus, 16.16 */
    if (tc == (int32_t)0x80000000) return 0.0f;
    float s = powf(2.0f, (float)tc / 65536.0f / 1200.0f);
    return s > 40.0f ? 40.0f : s;
}
static float sustain_amp(int32_t pt) {           /* pourcentage en 0,1 % (16.16) -> amplitude */
    float pct = (float)pt / 65536.0f / 10.0f;
    if (pct >= 100.0f) return 1.0f;
    if (pct <= 0.0f) return 0.0f;
    return powf(10.0f, -96.0f * (1.0f - pct / 100.0f) / 20.0f);
}

/* ===================== Analyse des téléchargements ===================== */

typedef struct { uint32_t buf, size, n; const DMUS_OFFSETTABLE *ot; } DlView;

static const void *dl_at(const DlView *v, uint32_t idx, uint32_t need) {
    if (idx >= v->n) return NULL;
    uint32_t off = v->ot->ulOffsetTable[idx];
    if (off >= v->size || need > v->size - off) return NULL;
    return G2H(v->buf + off);
}

/* Articulation DLS1 (DMUS_ARTICPARAMS) ou DLS2 (liste de connexions) -> enveloppe de volume. */
static int parse_artic(const DlView *v, uint32_t idx, int dls2, Env *e) {
    if (!idx) return 0;
    if (!dls2) {
        const DMUS_ARTICULATION *a = dl_at(v, idx, sizeof *a);
        if (!a) return 0;
        const DMUS_ARTICPARAMS *p = dl_at(v, a->ulArt1Idx, sizeof *p);
        if (!p) return 0;
        e->attack = tc_secs(p->VolEG.tcAttack);
        e->decay = tc_secs(p->VolEG.tcDecay);
        e->sustain = sustain_amp(p->VolEG.ptSustain);
        e->release = tc_secs(p->VolEG.tcRelease);
        return 1;
    }
    int found = 0;
    for (int guard = 0; idx && guard < 16; guard++) {
        const DMUS_ARTICULATION2 *a = dl_at(v, idx, sizeof *a);
        if (!a) break;
        const CONNECTIONLIST *cl = dl_at(v, a->ulArtIdx, sizeof *cl);
        if (cl && cl->cConnections < 4096 &&
            dl_at(v, a->ulArtIdx, cl->cbSize + cl->cConnections * (uint32_t)sizeof(CONNECTION))) {
            const CONNECTION *c = (const CONNECTION *)((const uint8_t *)cl + cl->cbSize);
            for (uint32_t i = 0; i < cl->cConnections; i++) {
                if (c[i].usSource != 0 || c[i].usControl != 0) continue;     /* sources fixes seulement */
                switch (c[i].usDestination) {
                case 0x0206: e->attack = tc_secs(c[i].lScale); found = 1; break;   /* EG1 attaque */
                case 0x0207: e->decay = tc_secs(c[i].lScale); found = 1; break;    /* EG1 déclin */
                case 0x0209: e->release = tc_secs(c[i].lScale); found = 1; break;  /* EG1 relâchement */
                case 0x020A: e->sustain = sustain_amp(c[i].lScale); found = 1; break;
                }
            }
        }
        idx = a->ulNextArtIdx;
    }
    return found;
}

static void stop_voices_of_wave(const SWave *w) {
    for (int i = 0; i < MAX_VOICES; i++) if (s_voice[i].on && s_voice[i].w == w) s_voice[i].on = 0;
}

static void store_wave(const DlView *v, const DMUS_DOWNLOADINFO *info, uint32_t dlobj) {
    const DMUS_WAVE *w = dl_at(v, 0, sizeof *w);
    if (!w) return;
    const DMUS_WAVEDATA *wd = dl_at(v, w->ulWaveDataIdx, 4);
    if (!wd) return;
    const WAVEFORMATEX *f = &w->WaveformatEx;
    uint32_t off = v->ot->ulOffsetTable[w->ulWaveDataIdx];
    uint32_t avail = v->size - off - 4u;
    uint32_t bytes = wd->cbSize < avail ? wd->cbSize : avail;
    if (st_waves < 3) LOGB("  synthé : échantillon %lu : %u Hz, %u bits, %u canal(aux), %u octets, format %u", info->dwDLId,
         (unsigned)f->nSamplesPerSec, f->wBitsPerSample, f->nChannels, bytes, f->wFormatTag);
    if (f->wFormatTag != 1 || (f->wBitsPerSample != 8 && f->wBitsPerSample != 16) || !f->nChannels ||
        f->nChannels > 2 || !f->nSamplesPerSec) {
        host_log("  synthé : échantillon %lu ignoré (format %u, %u bits, %u canaux non gérés)", info->dwDLId,
                 f->wFormatTag, f->wBitsPerSample, f->nChannels);
        return;
    }
    int slot = -1;
    for (int i = 0; i < MAX_WAVES; i++) {
        if (s_wave[i].used && s_wave[i].dlid == info->dwDLId) { stop_voices_of_wave(&s_wave[i]); slot = i; break; }
        if (!s_wave[i].used && slot < 0) slot = i;
    }
    if (slot < 0) { host_log("  synthé : plus de place pour les échantillons"); return; }
    SWave *s = &s_wave[slot];
    s->used = 1;
    s->dlid = info->dwDLId;
    s->dlobj = dlobj;
    s->data = wd->byData;
    s->channels = f->nChannels;
    s->bits = f->wBitsPerSample;
    s->align = f->nChannels * f->wBitsPerSample / 8;
    s->frames = bytes / (uint32_t)s->align;
    s->rate = f->nSamplesPerSec;
    st_waves++;
}

static void store_instrument(const DlView *v, const DMUS_DOWNLOADINFO *info, uint32_t dlobj) {
    int dls2 = info->dwDLType == HD_DOWNLOADINFO_INSTRUMENT2;
    const DMUS_INSTRUMENT *in = dl_at(v, 0, sizeof *in);
    if (!in) return;
    Env genv = ENV_DEFAULT;
    if (parse_artic(v, in->ulGlobalArtIdx, dls2, &genv)) st_artic++;
    SRegion tmp[128];
    int nreg = 0;
    for (uint32_t r = in->ulFirstRegionIdx; r && nreg < 128;) {
        const DMUS_REGION *rg = dl_at(v, r, sizeof *rg);
        if (!rg) break;
        SRegion *o = &tmp[nreg++];
        memset(o, 0, sizeof *o);
        o->klo = rg->RangeKey.usLow;
        o->khi = rg->RangeKey.usHigh;
        o->vlo = rg->RangeVelocity.usLow;
        o->vhi = rg->RangeVelocity.usHigh;
        if (!o->vhi) o->vhi = 127;                         /* DLS1 : pas de plage de vélocité */
        o->wave_dlid = rg->WaveLink.ulTableIndex;
        o->unity = rg->WSMP.usUnityNote;
        o->fine = rg->WSMP.sFineTune;
        o->gain = powf(10.0f, -fabsf((float)rg->WSMP.lAttenuation / 655360.0f) / 20.0f);
        o->nloops = (int)rg->WSMP.cSampleLoops;
        if (o->nloops) {
            o->loop_type = rg->WLOOP[0].ulType;
            o->ls = rg->WLOOP[0].ulStart;
            o->ll = rg->WLOOP[0].ulLength;
        }
        o->keygroup = rg->usKeyGroup;
        o->env = genv;
        if (parse_artic(v, rg->ulRegionArtIdx, dls2, &o->env)) st_artic++;
        if (nreg <= 2)
            LOGB("    patch 0x%08lX région %d : touches %u-%u, vélocité %u-%u, échantillon %u, référence %d, "
                 "boucles %d (%u+%u), enveloppe A %.3f D %.3f S %.2f R %.3f",
                 in->ulPatch, nreg - 1, o->klo, o->khi, o->vlo, o->vhi, o->wave_dlid, o->unity, o->nloops, o->ls,
                 o->ll, o->env.attack, o->env.decay, o->env.sustain, o->env.release);
        r = rg->ulNextRegionIdx;
    }
    int slot = -1;
    for (int i = 0; i < MAX_INSTS; i++) {
        if (s_inst[i].used && s_inst[i].dlid == info->dwDLId) { free(s_inst[i].reg); slot = i; break; }
        if (!s_inst[i].used && slot < 0) slot = i;
    }
    if (slot < 0) { host_log("  synthé : plus de place pour les instruments"); return; }
    SInst *s = &s_inst[slot];
    s->used = 1;
    s->dlid = info->dwDLId;
    s->dlobj = dlobj;
    s->patch = in->ulPatch;
    s->seq = ++s_seq;
    s->nreg = nreg;
    s->reg = malloc(sizeof(SRegion) * (size_t)(nreg ? nreg : 1));
    memcpy(s->reg, tmp, sizeof(SRegion) * (size_t)nreg);
    st_insts++;
}

/* ===================== IDirectMusicDownload : un tampon de téléchargement ===================== */
/* objet : [table][adresse du tampon][taille][références][téléchargé] */

static void dl_GetBuffer(void) {
    uint32_t self = ARG(0);
    if (ARG(1)) MEM32(ARG(1)) = MEM32(self + 4);
    if (ARG(2)) MEM32(ARG(2)) = MEM32(self + 8);
    STDCALL_RET(3, S_OK_);
}
/* Le tampon est libéré quand le jeu a rendu toutes ses références ET l'a déchargé du port
 * (le synthé lit les échantillons directement dedans). */
static void dl_maybe_free(uint32_t self) {
    if ((int32_t)MEM32(self + 12) <= 0 && !MEM32(self + 16)) {
        host_free(MEM32(self + 4));
        host_free(self);
    }
}
static void dl_AddRef(void) {
    host_lock_enter(s_lock);
    uint32_t r = ++MEM32(ARG(0) + 12);
    host_lock_leave(s_lock);
    STDCALL_RET(1, r);
}
static void dl_Release(void) {
    host_lock_enter(s_lock);
    uint32_t self = ARG(0);
    int32_t r = (int32_t)--MEM32(self + 12);
    dl_maybe_free(self);
    host_lock_leave(s_lock);
    STDCALL_RET(1, r < 0 ? 0 : (uint32_t)r);
}
static HostShim *s_dl_tbl;
static uint32_t download_object(uint32_t size) {
    if (!s_dl_tbl) {
        static const HostShim over[] = {
            {"QueryInterface", self_QueryInterface}, {"AddRef", dl_AddRef}, {"Release", dl_Release},
            {"GetBuffer", dl_GetBuffer},
        };
        s_dl_tbl = override(gen_stubs_IDirectMusicDownload, gen_stubs_IDirectMusicDownload_count, over, 4);
    }
    uint32_t o = host_com_object("IDirectMusicDownload", s_dl_tbl, gen_stubs_IDirectMusicDownload_count, 16);
    MEM32(o + 4) = host_alloc(size, 1);
    MEM32(o + 8) = size;
    MEM32(o + 12) = 1;
    MEM32(o + 16) = 0;
    return o;
}

/* ===================== IDirectMusicPortDownload ===================== */

static uint32_t s_next_dlid = 1;

static void pd_AllocateBuffer(void) {
    uint32_t o = download_object(ARG(1));
    MEM32(ARG(2)) = o;
    STDCALL_RET(3, S_OK_);
}
static void pd_GetDLId(void) {
    host_lock_enter(s_lock);
    MEM32(ARG(1)) = s_next_dlid;
    s_next_dlid += ARG(2);
    host_lock_leave(s_lock);
    STDCALL_RET(3, S_OK_);
}
static void pd_GetAppend(void) { MEM32(ARG(1)) = 0; STDCALL_RET(2, S_OK_); }

static int dl_view(uint32_t dl, DlView *v, const DMUS_DOWNLOADINFO **info) {
    v->buf = MEM32(dl + 4);
    v->size = MEM32(dl + 8);
    if (v->size < sizeof(DMUS_DOWNLOADINFO) + 4) return 0;
    *info = (const DMUS_DOWNLOADINFO *)G2H(v->buf);
    v->ot = (const DMUS_OFFSETTABLE *)G2H(v->buf + sizeof(DMUS_DOWNLOADINFO));
    v->n = (*info)->dwNumOffsetTableEntries;
    if (v->n > (v->size - sizeof(DMUS_DOWNLOADINFO)) / 4) v->n = (v->size - sizeof(DMUS_DOWNLOADINFO)) / 4;
    return 1;
}

static void pd_Download(void) {
    uint32_t dl = ARG(1);
    DlView v;
    const DMUS_DOWNLOADINFO *info;
    if (!dl_view(dl, &v, &info)) { STDCALL_RET(2, E_FAIL_); return; }
    host_lock_enter(s_lock);
    MEM32(dl + 16) = 1;
    switch (info->dwDLType) {
    case HD_DOWNLOADINFO_WAVE:
        store_wave(&v, info, dl);
        break;
    case HD_DOWNLOADINFO_INSTRUMENT:
    case HD_DOWNLOADINFO_INSTRUMENT2:
        store_instrument(&v, info, dl);
        break;
    default:
        host_log("  synthé : téléchargement de type %lu non géré (id %lu)", info->dwDLType, info->dwDLId);
    }
    host_lock_leave(s_lock);
    STDCALL_RET(2, S_OK_);
}

static void pd_Unload(void) {
    uint32_t dl = ARG(1);
    host_lock_enter(s_lock);
    for (int i = 0; i < MAX_WAVES; i++)
        if (s_wave[i].used && s_wave[i].dlobj == dl) { stop_voices_of_wave(&s_wave[i]); s_wave[i].used = 0; }
    for (int i = 0; i < MAX_INSTS; i++)
        if (s_inst[i].used && s_inst[i].dlobj == dl) { free(s_inst[i].reg); s_inst[i].reg = NULL; s_inst[i].used = 0; }
    st_unloads++;
    MEM32(dl + 16) = 0;
    dl_maybe_free(dl);
    host_lock_leave(s_lock);
    STDCALL_RET(2, S_OK_);
}
/* GetBuffer(dwDLId, ppIDMDownload) : le tampon téléchargé sous cet identifiant. À la
 * fermeture, le jeu redemande ainsi chaque tampon pour le décharger, et s'arrête dans
 * une boucle sans fin (sub_0040F1F0) s'il n'obtient pas le même. */
static void pd_GetBuffer(void) {
    uint32_t id = ARG(1), found = 0;
    host_lock_enter(s_lock);
    for (int i = 0; i < MAX_WAVES && !found; i++) if (s_wave[i].used && s_wave[i].dlid == id) found = s_wave[i].dlobj;
    for (int i = 0; i < MAX_INSTS && !found; i++) if (s_inst[i].used && s_inst[i].dlid == id) found = s_inst[i].dlobj;
    if (found) ++MEM32(found + 12);
    host_lock_leave(s_lock);
    if (ARG(2)) MEM32(ARG(2)) = found;
    STDCALL_RET(3, found ? S_OK_ : E_FAIL_);
}

static HostShim *s_pd_tbl;
static uint32_t s_portdl;
static uint32_t portdownload_object(void) {
    if (!s_portdl) {
        static const HostShim over[] = {
            {"QueryInterface", self_QueryInterface}, {"GetBuffer", pd_GetBuffer}, {"AllocateBuffer", pd_AllocateBuffer},
            {"GetDLId", pd_GetDLId}, {"GetAppend", pd_GetAppend}, {"Download", pd_Download}, {"Unload", pd_Unload},
        };
        s_pd_tbl = override(gen_stubs_IDirectMusicPortDownload, gen_stubs_IDirectMusicPortDownload_count, over, 7);
        s_portdl = host_com_object("IDirectMusicPortDownload", s_pd_tbl, gen_stubs_IDirectMusicPortDownload_count, 0);
    }
    return s_portdl;
}

/* ===================== IDirectMusicPort ===================== */

static void pt_QueryInterface(void) {
    uint32_t d1 = MEM32(ARG(1));
    if (d1 == 0xD2AC287Au) { MEM32(ARG(2)) = portdownload_object(); STDCALL_RET(3, S_OK_); return; }
    MEM32(ARG(2)) = ARG(0);
    STDCALL_RET(3, S_OK_);
}
static void pt_GetCaps(void) {
    DMUS_PORTCAPS *c = (DMUS_PORTCAPS *)G2H(ARG(1));
    uint32_t size = c->dwSize;
    memset(c, 0, size);
    c->dwSize = size;
    c->dwFlags = HD_PC_DLS | HD_PC_DLS2 | HD_PC_SOFTWARESYNTH | HD_PC_DIRECTSOUND | HD_PC_AUDIOPATH |
                 HD_PC_WAVE | HD_PC_SHAREABLE;
    c->dwClass = HD_PC_OUTPUTCLASS;
    c->dwType = HD_PORT_USER_MODE_SYNTH;
    c->dwMemorySize = HD_PC_SYSTEMMEMORY;
    c->dwMaxChannelGroups = 1000;
    c->dwMaxVoices = MAX_VOICES;
    c->dwMaxAudioChannels = 2;
    static const char desc[] = "Synthetiseur emule (PS2VITA)";
    for (unsigned i = 0; i < sizeof desc; i++) c->wszDescription[i] = (uint16_t)desc[i];
    STDCALL_RET(2, S_OK_);
}
static HostShim *s_port_tbl;
static uint32_t s_port;
static uint32_t port_object(void) {
    if (!s_port) {
        static const HostShim over[] = { {"QueryInterface", pt_QueryInterface}, {"GetCaps", pt_GetCaps} };
        s_port_tbl = override(gen_stubs_IDirectMusicPort, gen_stubs_IDirectMusicPort_count, over, 2);
        s_port = host_com_object("IDirectMusicPort", s_port_tbl, gen_stubs_IDirectMusicPort_count, 0);
    }
    return s_port;
}

/* ===================== IDirectMusicGraph ===================== */

static void gr_StampPMsg(void) { STDCALL_RET(2, S_OK_); }
static HostShim *s_graph_tbl;
static uint32_t s_graph;
uint32_t host_dmusic_graph_object(void) {
    if (!s_graph) {
        static const HostShim over[] = { {"QueryInterface", self_QueryInterface}, {"StampPMsg", gr_StampPMsg} };
        s_graph_tbl = override(gen_stubs_IDirectMusicGraph, gen_stubs_IDirectMusicGraph_count, over, 2);
        s_graph = host_com_object("IDirectMusicGraph", s_graph_tbl, gen_stubs_IDirectMusicGraph_count, 0);
    }
    return s_graph;
}

/* ===================== Voix ===================== */

static SInst *find_inst(uint32_t patch, uint32_t pch) {
    SInst *best = NULL;
    uint32_t want[2] = { patch, patch };
    if (pch % 16 == 9) want[0] = patch | 0x80000000u;              /* canal MIDI 10 : batterie */
    for (int pass = 0; pass < 2 && !best; pass++)
        for (int i = 0; i < MAX_INSTS; i++)
            if (s_inst[i].used && s_inst[i].patch == want[pass] && (!best || s_inst[i].seq > best->seq))
                best = &s_inst[i];
    if (!best)                                                      /* même programme, autre banque */
        for (int i = 0; i < MAX_INSTS; i++)
            if (s_inst[i].used && (s_inst[i].patch & 0x7F) == (patch & 0x7F) && (!best || s_inst[i].seq > best->seq))
                best = &s_inst[i];
    return best;
}

static SWave *find_wave(uint32_t dlid) {
    for (int i = 0; i < MAX_WAVES; i++) if (s_wave[i].used && s_wave[i].dlid == dlid) return &s_wave[i];
    return NULL;
}

static void release_voice(Voice *v) { if (v->on && v->stage != ST_RELEASE) v->stage = ST_RELEASE; }

static Voice *alloc_voice(void) {
    Voice *best = NULL;
    for (int i = 0; i < MAX_VOICES; i++) if (!s_voice[i].on) return &s_voice[i];
    /* vol de voix : la plus ancienne en relâchement, sinon la plus ancienne */
    for (int i = 0; i < MAX_VOICES; i++)
        if (s_voice[i].stage == ST_RELEASE && (!best || s_voice[i].age < best->age)) best = &s_voice[i];
    if (!best)
        for (int i = 0; i < MAX_VOICES; i++) if (!best || s_voice[i].age < best->age) best = &s_voice[i];
    st_stolen++;
    return best;
}

static void note_off(uint32_t pch, int note) {
    Chan *c = chan(pch);
    for (int i = 0; i < MAX_VOICES; i++) {
        Voice *v = &s_voice[i];
        if (!v->on || v->proprio || v->pch != pch || v->note != note || v->stage == ST_RELEASE) continue;
        if (c->pedal >= 64) v->held = 1;
        else release_voice(v);
    }
}

static void start_voice(Voice *v, const SRegion *g, SWave *w, int note, int vel, int32_t dur_frames) {
    float r = (float)s_out_rate;
    memset(v, 0, sizeof *v);
    v->on = 1;
    v->age = ++s_age;
    v->note = note;
    v->keygroup = g->keygroup;
    v->w = w;
    v->cents = (float)((note - g->unity) * 100 + g->fine);
    float vg = (float)vel / 127.0f;
    v->vgain = vg * vg * g->gain;
    /* enveloppe */
    v->sus = g->env.sustain;
    v->att_inc = g->env.attack > 0.0005f ? 1.0f / (g->env.attack * r) : 2.0f;
    v->dec_k = g->env.decay > 0.0005f ? powf(10.0f, -96.0f / 20.0f / (g->env.decay * r)) : 0.0f;
    float rel = g->env.release < 0.005f ? 0.005f : g->env.release;  /* 5 ms mini : pas de clic */
    v->rel_k = powf(10.0f, -96.0f / 20.0f / (rel * r));
    v->stage = ST_ATTACK;
    v->amp = 0.0f;
    /* boucle */
    if (g->nloops && g->ll > 1 && g->ls < w->frames) {
        v->loop = 1;
        v->loop_release = g->loop_type == 1;                    /* WLOOP_TYPE_RELEASE */
        v->ls = g->ls;
        v->le = g->ls + g->ll <= w->frames ? g->ls + g->ll : w->frames;
    }
    v->off_in = dur_frames;
}
static void count_voices(void) {
    int n = 0;
    for (int i = 0; i < MAX_VOICES; i++) n += s_voice[i].on;
    if ((uint32_t)n > st_peak_voices) st_peak_voices = (uint32_t)n;
}

static void note_on(uint32_t pch, int note, int vel, int32_t dur_frames) {
    if (vel == 0) { note_off(pch, note); return; }
    Chan *c = chan(pch);
    SInst *in = find_inst(c->patch, pch);
    st_notes++;
    if (!in) {
        st_noinst++;
        LOGM("  synthé : pas d'instrument pour le patch 0x%08X (canal %u)", c->patch, pch);
        return;
    }
    note_off(pch, note);                                            /* même note relancée */
    for (int k = 0; k < in->nreg; k++) {
        SRegion *g = &in->reg[k];
        if (note < g->klo || note > g->khi || vel < g->vlo || vel > g->vhi) continue;
        SWave *w = find_wave(g->wave_dlid);
        if (!w || !w->frames) continue;
        if (g->keygroup)
            for (int i = 0; i < MAX_VOICES; i++)
                if (s_voice[i].on && !s_voice[i].proprio && s_voice[i].pch == pch && s_voice[i].keygroup == g->keygroup) s_voice[i].on = 0;
        Voice *v = alloc_voice();
        start_voice(v, g, w, note, vel, dur_frames);
        v->pch = pch;
    }
    count_voices();
}

static void control_change(uint32_t pch, int cc, int val) {
    Chan *c = chan(pch);
    switch (cc) {
    case 6:                                                         /* entrée de données (RPN) */
        if (c->rpn_msb == 0 && c->rpn_lsb == 0) c->bend_range = (float)val;
        break;
    case 7: c->vol = (uint8_t)val; break;
    case 10: c->pan = (uint8_t)val; break;
    case 11: c->expr = (uint8_t)val; break;
    case 64:
        c->pedal = (uint8_t)val;
        if (val < 64)
            for (int i = 0; i < MAX_VOICES; i++)
                if (s_voice[i].on && !s_voice[i].proprio && s_voice[i].pch == pch && s_voice[i].held) { s_voice[i].held = 0; release_voice(&s_voice[i]); }
        break;
    case 100: c->rpn_lsb = (uint8_t)val; break;
    case 101: c->rpn_msb = (uint8_t)val; break;
    case 120:                                                       /* tous les sons coupés */
        for (int i = 0; i < MAX_VOICES; i++) if (s_voice[i].on && !s_voice[i].proprio && s_voice[i].pch == pch) s_voice[i].on = 0;
        break;
    case 121:                                                       /* contrôleurs remis à zéro */
        c->expr = 127; c->pedal = 0; c->bend = 0; c->rpn_msb = c->rpn_lsb = 127;
        break;
    case 123:                                                       /* toutes les notes relâchées */
        for (int i = 0; i < MAX_VOICES; i++) if (s_voice[i].on && !s_voice[i].proprio && s_voice[i].pch == pch) release_voice(&s_voice[i]);
        break;
    }
}

/* ===================== Méthodes de la Performance liées au synthé ===================== */

void host_pf_PChannelInfo(void) {
    /* (this, dwPChannel, ppPort, pdwGroup, pdwMChannel) */
    if (ARG(2)) MEM32(ARG(2)) = port_object();
    if (ARG(3)) MEM32(ARG(3)) = 1 + ARG(1) / 16;
    if (ARG(4)) MEM32(ARG(4)) = ARG(1) % 16;
    STDCALL_RET(5, S_OK_);
}

void host_pf_AllocPMsg(void) {
    uint32_t cb = ARG(1);
    uint32_t p = host_alloc(cb, 1);
    MEM32(p) = cb;
    MEM32(ARG(2)) = p;
    STDCALL_RET(3, S_OK_);
}
void host_pf_FreePMsg(void) { host_free(ARG(1)); STDCALL_RET(2, S_OK_); }

static const char *pmsg_name(uint32_t t) {
    static const char *n[] = {"MIDI", "NOTE", "SYSEX", "NOTIFICATION", "TEMPO", "CURVE", "TIMESIG", "PATCH",
                              "TRANSPOSE", "CHANNEL_PRIORITY", "STOP", "DIRTY", "WAVE", "LYRIC", "SCRIPTLYRIC"};
    return t < sizeof n / sizeof n[0] ? n[t] : (t == 255 ? "USER" : "?");
}

void host_pf_SendPMsg(void) {
    uint32_t p = ARG(1);
    const DMUS_PMSG *m = (const DMUS_PMSG *)G2H(p);
    uint32_t pch = m->dwPChannel;
    host_lock_enter(s_lock);
    switch (m->dwType) {
    case HD_PMSGT_NOTE: {
        const DMUS_NOTE_PMSG *n = (const DMUS_NOTE_PMSG *)m;
        /* durée en temps musical : 768 unités par noire, tempo par défaut 120 */
        int32_t frames = n->mtDuration > 0 ? (int32_t)((double)n->mtDuration / 768.0 * 0.5 * s_out_rate) : 0;
        LOGM("  synthé : NOTE canal %u, note %u, vélocité %u, durée %ld", pch, n->bMidiValue, n->bVelocity, n->mtDuration);
        note_on(pch, n->bMidiValue & 127, n->bVelocity & 127, frames ? frames : 1);
        break;
    }
    case HD_PMSGT_MIDI: {
        const DMUS_MIDI_PMSG *n = (const DMUS_MIDI_PMSG *)m;
        int b1 = n->bByte1 & 127, b2 = n->bByte2 & 127;
        switch (n->bStatus & 0xF0) {
        case 0x90: note_on(pch, b1, b2, 0); break;
        case 0x80: note_off(pch, b1); break;
        case 0xB0: control_change(pch, b1, b2); break;
        case 0xC0: { Chan *c = chan(pch); c->patch = (c->patch & ~0x7Fu) | (uint32_t)b1; break; }
        case 0xE0: chan(pch)->bend = ((b2 << 7) | b1) - 8192; break;
        }
        break;
    }
    case HD_PMSGT_PATCH: {
        const DMUS_PATCH_PMSG *n = (const DMUS_PATCH_PMSG *)m;
        chan(pch)->patch = ((uint32_t)n->byMSB << 16) | ((uint32_t)n->byLSB << 8) | n->byInstrument;
        break;
    }
    default:
        LOGM("  synthé : message %s (%lu) ignoré, canal %u", pmsg_name(m->dwType), m->dwType, pch);
    }
    host_lock_leave(s_lock);
    host_free(p);   /* après SendPMsg, la Performance possède le message */
    STDCALL_RET(2, S_OK_);
}

/* ===================== Banques DLS complètes (motifs de PES3) ===================== */

struct SynthBanque { int nw, ni; SWave *w; SInst *in; uint32_t pcm; };

static Chan s_chan_neutre = { .init = 1, .vol = 127, .expr = 127, .pan = 64, .bend_range = 2.0f };
static float s_voie[SYNTH_VOIES];

void host_dmsynth_lock(void) { host_lock_enter(s_lock); }
void host_dmsynth_unlock(void) { host_lock_leave(s_lock); }

/* « wsmp » : note de référence, accord, atténuation et boucle. */
static void lire_wsmp(const RiffBloc *b, SRegion *g) {
    if (b->n < 20) return;
    g->unity = riff_u16(b->p + 4);
    g->fine = (int16_t)riff_u16(b->p + 6);
    g->gain = powf(10.0f, -fabsf((float)(int32_t)riff_u32(b->p + 8) / 655360.0f) / 20.0f);
    uint32_t cb = riff_u32(b->p);
    g->nloops = (int)riff_u32(b->p + 16);
    if (g->nloops && cb + 16 <= b->n) {
        g->loop_type = riff_u32(b->p + cb + 4);
        g->ls = riff_u32(b->p + cb + 8);
        g->ll = riff_u32(b->p + cb + 12);
    }
}
/* « lart » / « lar2 » : réglages fixes (enveloppe de volume et filtre). */
static void lire_art(const RiffBloc *liste, SRegion *g) {
    RiffBloc b;
    RIFF_PARCOURS(b, liste->p, liste->n) {
        if ((!RIFF_EST(b, "art1") && !RIFF_EST(b, "art2")) || b.n < 8) continue;
        const uint8_t *c = b.p + riff_u32(b.p);
        for (uint32_t i = 0, n = riff_u32(b.p + 4); i < n && (uint32_t)(c - b.p) + 12 <= b.n; i++, c += 12) {
            int32_t v = (int32_t)riff_u32(c + 8);
            if (riff_u16(c) || riff_u16(c + 2)) continue;
            switch (riff_u16(c + 4)) {
            case 0x0206: g->env.attack = tc_secs(v); break;
            case 0x0207: g->env.decay = tc_secs(v); break;
            case 0x0209: g->env.release = tc_secs(v); break;
            case 0x020A: g->env.sustain = sustain_amp(v); break;
            case 0x0500: g->coupure = v == 0x7FFFFFFF ? 0.0f : 440.0f * powf(2.0f, ((float)v / 65536.0f - 6900.0f) / 1200.0f); break;
            case 0x0501: g->resonance = 0.7071f * powf(10.0f, (float)v / 655360.0f / 20.0f); break;
            }
        }
    }
}

void host_dmsynth_banque_fin(SynthBanque *b) {
    if (!b) return;
    host_lock_enter(s_lock);
    for (int i = 0; i < b->nw; i++) stop_voices_of_wave(&b->w[i]);
    host_lock_leave(s_lock);
    for (int i = 0; i < b->ni; i++) free(b->in[i].reg);
    if (b->pcm) host_free(b->pcm);
    free(b->w); free(b->in); free(b);
}

SynthBanque *host_dmsynth_banque(const uint8_t *d, uint32_t taille) {
    RiffBloc b, c, e, f, h, fichier, ondes = {0}, insts = {0}, table = {0};
    if (!riff_ouvre(d, taille, "DLS ", &fichier)) return NULL;
    RIFF_PARCOURS(b, fichier.p, fichier.n) { if (RIFF_EST(b, "wvpl")) ondes = b; else if (RIFF_EST(b, "lins")) insts = b; else if (RIFF_EST(b, "ptbl")) table = b; }
    if (!ondes.p || !insts.p || !table.p || table.n < 8) return NULL;
    SynthBanque *q = calloc(1, sizeof *q);
    /* échantillons : comptés puis copiés d'un bloc */
    uint32_t octets = 0;
    RIFF_PARCOURS(b, ondes.p, ondes.n) { q->nw++; RIFF_PARCOURS(c, b.p, b.n) if (RIFF_EST(c, "data")) octets += (c.n + 3) & ~3u; }
    q->w = calloc((size_t)(q->nw ? q->nw : 1), sizeof *q->w);
    uint32_t *debut = calloc((size_t)(q->nw ? q->nw : 1), sizeof *debut);
    RiffBloc *wsmp = calloc((size_t)(q->nw ? q->nw : 1), sizeof *wsmp);
    q->pcm = octets ? host_alloc(octets, 0) : 0;
    uint32_t pris = 0;
    int k = 0;
    RIFF_PARCOURS(b, ondes.p, ondes.n) {
        SWave *w = &q->w[k];
        debut[k] = (uint32_t)(b.p - 12 - ondes.p);              /* ptbl compte depuis le début de wvpl */
        RIFF_PARCOURS(c, b.p, b.n) {
            if (RIFF_EST(c, "fmt ") && c.n >= 16 && riff_u16(c.p) == 1) {
                w->channels = riff_u16(c.p + 2); w->rate = riff_u32(c.p + 4); w->align = riff_u16(c.p + 12); w->bits = riff_u16(c.p + 14);
            } else if (RIFF_EST(c, "wsmp")) wsmp[k] = c;
            else if (RIFF_EST(c, "data") && q->pcm) {
                memcpy(G2H(q->pcm + pris), c.p, c.n);
                w->data = (const uint8_t *)G2H(q->pcm + pris);
                w->frames = c.n;                                  /* en octets, converti plus bas */
                pris += (c.n + 3) & ~3u;
            }
        }
        w->used = w->data && w->align && (w->bits == 8 || w->bits == 16) && w->channels >= 1 && w->channels <= 2 && w->rate;
        w->frames = w->used ? w->frames / (uint32_t)w->align : 0;
        k++;
    }
    RIFF_PARCOURS(b, insts.p, insts.n) if (RIFF_EST(b, "ins ")) q->ni++;
    q->in = calloc((size_t)(q->ni ? q->ni : 1), sizeof *q->in);
    k = 0;
    RIFF_PARCOURS(b, insts.p, insts.n) {
        if (!RIFF_EST(b, "ins ")) continue;
        SInst *in = &q->in[k++];
        SRegion commun = { .env = ENV_DEFAULT, .resonance = 0.7071f };
        RIFF_PARCOURS(c, b.p, b.n) {
            if (RIFF_EST(c, "insh") && c.n >= 12) {
                uint32_t bq = riff_u32(c.p + 4);
                in->patch = (bq >> 8 & 0x7F) << 16 | (bq & 0x7F) << 8 | (riff_u32(c.p + 8) & 0x7F) | (bq & 0x80000000u);
            } else if (RIFF_EST(c, "lart") || RIFF_EST(c, "lar2")) lire_art(&c, &commun);
            else if (RIFF_EST(c, "lrgn")) { RIFF_PARCOURS(e, c.p, c.n) in->nreg++; }
        }
        in->reg = calloc((size_t)(in->nreg ? in->nreg : 1), sizeof *in->reg);
        in->used = 1;
        int m = 0;
        RIFF_PARCOURS(c, b.p, b.n) {
            if (!RIFF_EST(c, "lrgn")) continue;
            RIFF_PARCOURS(e, c.p, c.n) {
                SRegion *g = &in->reg[m++];
                RiffBloc propre = {0};
                *g = commun;
                g->wave_dlid = 0xFFFFFFFFu;
                RIFF_PARCOURS(f, e.p, e.n) {
                    if (RIFF_EST(f, "rgnh") && f.n >= 12) {
                        g->klo = riff_u16(f.p); g->khi = riff_u16(f.p + 2); g->vlo = riff_u16(f.p + 4); g->vhi = riff_u16(f.p + 6);
                        g->keygroup = riff_u16(f.p + 10);
                        if (!g->vhi) g->vhi = 127;
                    } else if (RIFF_EST(f, "wsmp")) propre = f;
                    else if (RIFF_EST(f, "wlnk") && f.n >= 12) {
                        uint32_t canal = riff_u32(f.p + 4), idx = riff_u32(f.p + 8), cb = riff_u32(table.p);
                        if (canal == 1 || canal == 2) g->sortie = (int)canal;
                        if (cb + 4 * idx + 4 <= table.n)
                            for (int i = 0; i < q->nw; i++) if (debut[i] == riff_u32(table.p + cb + 4 * idx)) g->wave_dlid = (uint32_t)i;
                    } else if (RIFF_EST(f, "lart") || RIFF_EST(f, "lar2")) lire_art(&f, g);
                }
                if (g->wave_dlid < (uint32_t)q->nw) h = propre.p ? propre : wsmp[g->wave_dlid];
                else h = propre;
                g->gain = 1.0f; g->unity = 60;
                if (h.p) lire_wsmp(&h, g);
            }
        }
    }
    /* un « gauche » sans « droite » sur la même note est un son mono ordinaire */
    for (int i = 0; i < q->ni; i++)
        for (int a = 0; a < q->in[i].nreg; a++) {
            SRegion *g = &q->in[i].reg[a];
            int paire = 0;
            for (int z = 0; z < q->in[i].nreg; z++)
                paire |= q->in[i].reg[z].sortie == 3 - g->sortie && q->in[i].reg[z].klo == g->klo;
            if (g->sortie && !paire) g->sortie = 0;
        }
    free(debut); free(wsmp);
    LOGB("  synthé : banque DLS de %d instrument(s) et %d échantillon(s), %u Ko", q->ni, q->nw, octets / 1024);
    return q;
}

void synth_note(SynthBanque *b, uint32_t patch, int note, int vel, int volume, int pan, int32_t duree, int32_t retard,
                uint32_t proprio, int voie) {
    st_notes++;
    SInst *in = NULL;
    for (int i = 0; i < b->ni && !in; i++) if (((b->in[i].patch ^ patch) & 0x7FFFFFFFu) == 0) in = &b->in[i];
    if (!in) { st_noinst++; return; }
    for (int k = 0; k < in->nreg; k++) {
        const SRegion *g = &in->reg[k];
        if (note < g->klo || note > g->khi || vel < g->vlo || vel > g->vhi || g->wave_dlid >= (uint32_t)b->nw) continue;
        SWave *w = &b->w[g->wave_dlid];
        if (!w->frames) continue;
        Voice *v = alloc_voice();
        start_voice(v, g, w, note, vel, duree > 0 ? duree : 1);
        v->proprio = proprio;
        v->voie = voie;
        v->retard = retard;
        float cv = (float)volume / 127.0f, th = (float)(pan > 127 ? 127 : pan) / 127.0f * 1.5707963f;
        float gn = v->vgain * cv * cv;
        v->gg = g->sortie == 2 ? 0.0f : g->sortie == 1 ? gn : gn * cosf(th);
        v->gd = g->sortie == 1 ? 0.0f : g->sortie == 2 ? gn : gn * sinf(th);
        if (g->coupure > 20.0f && g->coupure < 0.45f * (float)s_out_rate && w->channels == 1) {   /* passe-bas du 2e ordre */
            float o = 6.2831853f * g->coupure / (float)s_out_rate, al = sinf(o) / (2.0f * g->resonance), co = cosf(o), a0 = 1.0f + al;
            v->filtre = 1;
            v->b0 = v->b2 = (1.0f - co) / 2.0f / a0; v->b1 = (1.0f - co) / a0;
            v->a1 = -2.0f * co / a0; v->a2 = (1.0f - al) / a0;
        }
    }
    count_voices();
}
void synth_relacher(uint32_t proprio) {
    for (int i = 0; i < MAX_VOICES; i++) {
        Voice *v = &s_voice[i];
        if (!v->on || v->proprio != proprio) continue;
        if (v->retard > 0) v->on = 0; else release_voice(v);
    }
}
void synth_volume(int voie, float gain) { s_voie[voie] = gain; }

/* ===================== Mixage ===================== */

static inline void read_wave(const SWave *w, uint32_t f, float *l, float *r) {
    const uint8_t *p = w->data + (size_t)f * (uint32_t)w->align;
    if (w->bits == 16) {
        *l = (float)(int16_t)(p[0] | p[1] << 8);
        *r = w->channels > 1 ? (float)(int16_t)(p[2] | p[3] << 8) : *l;
    } else {
        *l = (float)(((int)p[0] - 128) << 8);
        *r = w->channels > 1 ? (float)(((int)p[1] - 128) << 8) : *l;
    }
}

/* Ajoute les voix du synthé à `acc` (stéréo entrelacé, échelle 16 bits). */
void host_dmsynth_mix(float *acc, int frames, int out_rate) {
    host_lock_enter(s_lock);
    s_out_rate = out_rate;
    host_dmotifs_avance(frames, out_rate);
    for (int i = 0; i < MAX_VOICES; i++) {
        Voice *v = &s_voice[i];
        if (!v->on) continue;
        const SWave *w = v->w;
        int k0 = 0;
        if (v->retard > 0) {
            k0 = v->retard < frames ? v->retard : frames;
            v->retard -= k0;
            if (k0 == frames) continue;
        }
        Chan *c = v->proprio ? &s_chan_neutre : chan(v->pch);
        float cents = v->cents + (float)c->bend / 8192.0f * c->bend_range * 100.0f;
        double step = (double)w->rate / (double)out_rate * pow(2.0, cents / 1200.0);
        float cv = c->vol / 127.0f, ce = c->expr / 127.0f;
        float th = (c->pan > 127 ? 127 : c->pan) / 127.0f * 1.5707963f;
        float g = v->vgain * cv * cv * ce * ce;
        float gl = g * cosf(th), gr = g * sinf(th);
        if (v->proprio) { gl = v->gg * s_voie[v->voie]; gr = v->gd * s_voie[v->voie]; }
        double pos = v->pos;
        uint32_t nf = w->frames;
        for (int k = k0; k < frames; k++) {
            if (v->off_in > 0 && --v->off_in == 0) {
                if (c->pedal >= 64) v->held = 1; else v->stage = ST_RELEASE;
            }
            switch (v->stage) {
            case ST_ATTACK:
                v->amp += v->att_inc;
                if (v->amp >= 1.0f) { v->amp = 1.0f; v->stage = ST_DECAY; }
                break;
            case ST_DECAY:
                v->amp *= v->dec_k;
                if (v->amp <= v->sus) { v->amp = v->sus; v->stage = ST_SUSTAIN; }
                break;
            case ST_SUSTAIN:
                break;
            case ST_RELEASE:
                v->amp *= v->rel_k;
                if (v->amp < 1.6e-5f) v->on = 0;
                break;
            }
            if (!v->on) break;
            int looping = v->loop && !(v->loop_release && v->stage == ST_RELEASE);
            uint32_t f0 = (uint32_t)pos, f1 = f0 + 1;
            if (looping && f1 >= v->le) f1 = v->ls;
            if (f1 >= nf) f1 = f0;
            float t = (float)(pos - f0), l0, r0, l1, r1;
            read_wave(w, f0, &l0, &r0);
            read_wave(w, f1, &l1, &r1);
            l0 += (l1 - l0) * t;
            r0 += (r1 - r0) * t;
            if (v->filtre) {                                        /* échantillons mono seulement */
                float y = v->b0 * l0 + v->z1;
                v->z1 = v->b1 * l0 - v->a1 * y + v->z2;
                v->z2 = v->b2 * l0 - v->a2 * y;
                l0 = r0 = y;
            }
            acc[2 * k] += l0 * gl * v->amp;
            acc[2 * k + 1] += r0 * gr * v->amp;
            pos += step;
            if (looping) {
                while (pos >= v->le) pos -= (double)(v->le - v->ls);
            } else if (pos >= nf) {
                v->on = 0;
                break;
            }
        }
        v->pos = pos;
    }
    host_lock_leave(s_lock);
}

void host_dmsynth_report(void) {
    host_lock_enter(s_lock);
    int nv = 0, nw = 0, ni = 0;
    for (int i = 0; i < MAX_VOICES; i++) nv += s_voice[i].on;
    for (int i = 0; i < MAX_WAVES; i++) nw += s_wave[i].used;
    for (int i = 0; i < MAX_INSTS; i++) ni += s_inst[i].used;
    host_lock_leave(s_lock);
    host_log("  synthé : %d échantillons et %d instruments chargés (%u et %u téléchargés, %u déchargements, "
             "%u articulations) | notes %u, sans instrument %u, voix actives %d (max %u), volées %u",
             nw, ni, st_waves, st_insts, st_unloads, st_artic, st_notes, st_noinst, nv, st_peak_voices, st_stolen);
}
