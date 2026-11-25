/* Relais Direct3D 8 : enveloppes d'objets, méthodes écrites à la main, Direct3DCreate8.
 *
 * Verrous (Lock/LockRect) : le jeu ne peut écrire que dans sa propre mémoire, alors
 * que le vrai Lock renvoie un pointeur dans la mémoire du pilote. On donne au jeu un
 * tampon miroir dans sa mémoire (recopié depuis le vrai à l'ouverture, sauf DISCARD
 * ou tampon en écriture seule), et on recopie le miroir vers le vrai à l'Unlock. */
#include "host_d3d8.h"

int g_d3d8_trace;

/* ===================== Enveloppes ===================== */

/* keep : la ressource est dynamique (verrouillée à chaque image) -> on garde le miroir ;
 * sinon il est libéré à l'Unlock (textures chargées une fois, tampons statiques). */
typedef struct { uint32_t shadow, cap; void *host; uint32_t bytes, offset; int keep; } LockRec;

static void release_shadow_unless_kept(LockRec *L) {
    if (L->keep || !L->shadow) return;
    host_free(L->shadow);
    L->shadow = 0;
    L->cap = 0;
}
typedef struct {
    void *host;
    const char *iface;
    uint32_t guest;
    LockRec *locks;     /* 96 enregistrements : face * 16 + niveau (0 pour les tampons) */
} WrapInfo;

#define MAP_SIZE (1u << 16)
static struct { void *key; uint32_t guest; } s_map[MAP_SIZE];
#define TOMBSTONE ((void *)1)

static uint32_t map_slot(void *key) { return (uint32_t)(((uintptr_t)key >> 4) * 2654435761u) & (MAP_SIZE - 1); }

static uint32_t map_get(void *key) {
    for (uint32_t i = map_slot(key), n = 0; n < MAP_SIZE; i = (i + 1) & (MAP_SIZE - 1), n++) {
        if (s_map[i].key == key) return s_map[i].guest;
        if (!s_map[i].key) return 0;
    }
    return 0;
}
static void map_put(void *key, uint32_t guest) {
    for (uint32_t i = map_slot(key), n = 0; n < MAP_SIZE; i = (i + 1) & (MAP_SIZE - 1), n++)
        if (!s_map[i].key || s_map[i].key == TOMBSTONE) { s_map[i].key = key; s_map[i].guest = guest; return; }
    host_fatal("table des objets Direct3D pleine");
}
static void map_del(void *key) {
    for (uint32_t i = map_slot(key), n = 0; n < MAP_SIZE; i = (i + 1) & (MAP_SIZE - 1), n++) {
        if (s_map[i].key == key) { s_map[i].key = TOMBSTONE; return; }
        if (!s_map[i].key) return;
    }
}

static WrapInfo *info_of(uint32_t guest) { return (WrapInfo *)(uintptr_t)MEM32(guest + 8); }

void *d3d8_host(uint32_t guest) {
    if (!guest) return NULL;
    void *h = (void *)(uintptr_t)MEM32(guest + 4);
    if (!h) host_fatal("objet Direct3D 0x%08X utilisé après sa destruction", guest);
    return h;
}

static const D3D8Iface *iface_desc(const char *name) {
    for (int i = 0; i < d3d8_iface_count; i++)
        if (strcmp(d3d8_ifaces[i].name, name) == 0) return &d3d8_ifaces[i];
    host_fatal("interface Direct3D inconnue : %s", name);
}

uint32_t d3d8_wrap(void *host, const char *iface) {
    if (!host) return 0;
    uint32_t g = map_get(host);
    if (g) return g;
    const D3D8Iface *d = iface_desc(iface);
    g = host_com_object(d->name, d->methods, d->count, 8);
    WrapInfo *w = calloc(1, sizeof *w);
    w->host = host;
    w->iface = d->name;
    w->guest = g;
    MEM32(g + 4) = (uint32_t)(uintptr_t)host;
    MEM32(g + 8) = (uint32_t)(uintptr_t)w;
    map_put(host, g);
    return g;
}

uint32_t d3d8_wrap_basetex(void *host) {
    if (!host) return 0;
    IDirect3DBaseTexture8 *b = host;
    switch (b->lpVtbl->GetType(b)) {
    case D3DRTYPE_CUBETEXTURE: return d3d8_wrap(host, "IDirect3DCubeTexture8");
    case D3DRTYPE_VOLUMETEXTURE: return d3d8_wrap(host, "IDirect3DVolumeTexture8");
    default: return d3d8_wrap(host, "IDirect3DTexture8");
    }
}

void d3d8_fail(const char *what, uint32_t hr) {
    static int n;
    if (n++ < 200) host_log("  d3d ÉCHEC %s -> 0x%08X", what, hr);
}

/* ===================== Diagnostic ===================== */
/* PES5_TRACE_D3D=1          : tous les appels (nom seulement pour les méthodes écrites à la main)
 * PES5_TRACE_D3D_FRAME=N    : tous les appels de l'image N, avec leurs arguments
 * PES5_SKIP_DRAW=a-b        : n'exécute pas les appels de dessin a à b de chaque image */

static uint32_t s_draw_index, s_skip_lo = 1, s_skip_hi;
static DWORD s_skip_vs;   /* PES5_SKIP_VS=h : n'exécute pas les dessins faits avec le shader de sommets h */

void d3d8_trace_args(const char *name, int nargs) {
    char buf[512];
    int len = snprintf(buf, sizeof buf, "  d3d %s(", name);
    for (int i = 1; i <= nargs && len < (int)sizeof buf - 16; i++)
        len += snprintf(buf + len, sizeof buf - (size_t)len, "%s0x%X", i > 1 ? ", " : "", ARG(i));
    if (strncmp(name, "IDirect3DDevice8::Draw", 22) == 0)
        snprintf(buf + len, sizeof buf - (size_t)len, ")   [dessin n° %u]", s_draw_index);
    else
        snprintf(buf + len, sizeof buf - (size_t)len, ")");
    host_log("%s", buf);
}

/* Écrit le niveau `level` d'une texture en DDS (lisible par Pillow) : work/pes5/tex_<objet>_<niveau>.dds.
 * Seulement les textures verrouillables (pool géré ou mémoire système). */
static void dump_texture_level(uint32_t guest, IDirect3DTexture8 *t, UINT level) {
    D3DSURFACE_DESC d;
    D3DLOCKED_RECT lr;
    t->lpVtbl->GetLevelDesc(t, level, &d);
    if (d.Pool == D3DPOOL_DEFAULT) return;
    uint32_t fourcc = 0, bpp = 0, rmask = 0, gmask = 0, bmask = 0, amask = 0;
    switch (d.Format) {
    case D3DFMT_DXT1: fourcc = 0x31545844; break;
    case D3DFMT_DXT3: fourcc = 0x33545844; break;
    case D3DFMT_DXT5: fourcc = 0x35545844; break;
    case D3DFMT_A8R8G8B8: bpp = 32; rmask = 0xFF0000; gmask = 0xFF00; bmask = 0xFF; amask = 0xFF000000u; break;
    case D3DFMT_X8R8G8B8: bpp = 32; rmask = 0xFF0000; gmask = 0xFF00; bmask = 0xFF; break;
    case D3DFMT_R5G6B5: bpp = 16; rmask = 0xF800; gmask = 0x7E0; bmask = 0x1F; break;
    case D3DFMT_A1R5G5B5: bpp = 16; rmask = 0x7C00; gmask = 0x3E0; bmask = 0x1F; amask = 0x8000; break;
    case D3DFMT_A4R4G4B4: bpp = 16; rmask = 0xF00; gmask = 0xF0; bmask = 0xF; amask = 0xF000; break;
    default: host_log("      (format %d non exporté)", d.Format); return;
    }
    if (FAILED(t->lpVtbl->LockRect(t, level, &lr, NULL, D3DLOCK_READONLY))) return;
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = strrchr(path, '\\');
    snprintf(slash ? slash + 1 : path, 64, "tex_%08X_%u.dds", guest, level);
    FILE *f = fopen(path, "wb");
    if (f) {
        uint32_t h[32] = {0};
        int blocks = fourcc != 0;
        uint32_t rows = blocks ? (d.Height + 3) / 4 : d.Height;
        uint32_t row_bytes = blocks ? ((d.Width + 3) / 4) * (d.Format == D3DFMT_DXT1 ? 8 : 16) : d.Width * bpp / 8;
        h[0] = 124;                                       /* dwSize */
        h[1] = 0x1007 | (blocks ? 0x80000 : 0x8);         /* CAPS|HEIGHT|WIDTH|PIXELFORMAT + LINEARSIZE/PITCH */
        h[2] = d.Height; h[3] = d.Width;
        h[4] = blocks ? row_bytes * rows : row_bytes;
        h[18] = 32;                                       /* ddspf.dwSize */
        h[19] = blocks ? 0x4 : (0x40 | (amask ? 0x1 : 0));
        h[20] = fourcc; h[21] = bpp; h[22] = rmask; h[23] = gmask; h[24] = bmask; h[25] = amask;
        h[26] = 0x1000;                                   /* DDSCAPS_TEXTURE */
        fwrite("DDS ", 1, 4, f);
        fwrite(h, 4, 31, f);
        for (uint32_t y = 0; y < rows; y++) fwrite((const uint8_t *)lr.pBits + y * (uint32_t)lr.Pitch, 1, row_bytes, f);
        fclose(f);
    }
    t->lpVtbl->UnlockRect(t, level);
}

static int already_dumped(uint32_t guest) {
    static uint32_t seen[1024];
    static int n;
    for (int i = 0; i < n; i++) if (seen[i] == guest) return 1;
    if (n < 1024) seen[n++] = guest;
    return 0;
}

void d3d8_trace_texture(uint32_t guest, IDirect3DBaseTexture8 *t) {
    if (!t) { host_log("      texture : aucune"); return; }
    D3DRESOURCETYPE ty = t->lpVtbl->GetType(t);
    DWORD levels = t->lpVtbl->GetLevelCount(t);
    if (ty == D3DRTYPE_TEXTURE) {
        D3DSURFACE_DESC d;
        ((IDirect3DTexture8 *)t)->lpVtbl->GetLevelDesc((IDirect3DTexture8 *)t, 0, &d);
        host_log("      texture 0x%X : %ux%u, format %d, %lu niveau(x), pool %d, usage 0x%lX", guest, d.Width,
                 d.Height, d.Format, levels, d.Pool, d.Usage);
        if (getenv("PES5_DUMP_TEX") && !already_dumped(guest))
            for (UINT l = 0; l < levels && l < 3; l++) dump_texture_level(guest, (IDirect3DTexture8 *)t, l);
    } else {
        host_log("      texture 0x%X : type %d, %lu niveau(x)", guest, ty, levels);
    }
}

void d3d8_trace_matrix(const D3DMATRIX *m) {
    if (!m) return;
    for (int r = 0; r < 4; r++)
        host_log("      [%10.4f %10.4f %10.4f %10.4f]", m->m[r][0], m->m[r][1], m->m[r][2], m->m[r][3]);
}

void d3d8_trace_vsconst(DWORD reg, const float *data, DWORD count) {
    if (!data) return;
    for (DWORD i = 0; i < count && i < 96; i++)
        host_log("      c%-3lu = %12.5f %12.5f %12.5f %12.5f", reg + i, data[4 * i], data[4 * i + 1], data[4 * i + 2],
                 data[4 * i + 3]);
}

/* Tampon de sommets lié pendant l'image tracée ; PES5_DUMP_VB=1 l'écrit (une fois) dans
 * work/pes5/vb_<objet>.bin. Lecture possible seulement hors du pool par défaut. */
void d3d8_trace_vb(uint32_t guest, IDirect3DVertexBuffer8 *vb, UINT stride) {
    if (!vb) return;
    D3DVERTEXBUFFER_DESC d;
    vb->lpVtbl->GetDesc(vb, &d);
    host_log("      tampon de sommets 0x%X : %u octets, usage 0x%lX, FVF 0x%lX, pool %d (pas %u)", guest, d.Size, d.Usage,
             d.FVF, d.Pool, stride);
    static int dump = -1;
    if (dump < 0) dump = getenv("PES5_DUMP_VB") != NULL;
    if (!dump || d.Pool == D3DPOOL_DEFAULT || already_dumped(guest)) return;
    BYTE *p = NULL;
    if (FAILED(vb->lpVtbl->Lock(vb, 0, 0, &p, D3DLOCK_READONLY)) || !p) return;
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = strrchr(path, '\\');
    snprintf(slash ? slash + 1 : path, 64, "vb_%08X.bin", guest);
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(p, 1, d.Size, f); fclose(f); }
    vb->lpVtbl->Unlock(vb);
}

/* PES5_DUMP_SHADERS=1 : écrit chaque shader créé dans work/pes5/shader_<vs|ps>_<poignée>.decl / .code
 * (jetons bruts, fin incluse), pour les désassembler hors ligne. */
static void write_tokens(const char *kind, DWORD handle, const char *ext, const DWORD *t, DWORD end) {
    if (!t) return;
    uint32_t n = 0;
    while (n < 65536 && t[n] != end) n++;
    n++;
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = strrchr(path, '\\');
    snprintf(slash ? slash + 1 : path, 64, "shader_%s_%lX.%s", kind, handle, ext);
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(t, 4, n, f); fclose(f); }
}
void d3d8_note_shader(const char *kind, const DWORD *decl, const DWORD *code, DWORD handle, uint32_t hr) {
    static int dump = -1;
    if (dump < 0) dump = getenv("PES5_DUMP_SHADERS") != NULL;
    if (!dump) return;
    host_log("  d3d shader %s 0x%lX créé (0x%08X)%s", kind, handle, hr, code ? "" : " (fonction fixe)");
    write_tokens(kind, handle, "decl", decl, 0xFFFFFFFFu);
    write_tokens(kind, handle, "code", code, 0x0000FFFFu);
}

/* PES5_SKIP_PLAN="6601:vs5,6603:1-9" : sauts limités à certaines images (le jeu n'est pas
 * déterministe d'un lancement à l'autre ; on compare ainsi deux images voisines d'une même partie). */
static struct { uint32_t frame, lo, hi; DWORD vs; int dp; } s_plan[32];
static int s_nplan;
static uint32_t s_cur_frame;

int d3d8_draw_skip(IDirect3DDevice8 *dev, int non_indexed) {
    uint32_t i = ++s_draw_index;
    for (int k = 0; k < s_nplan; k++) {
        if (s_plan[k].frame != s_cur_frame + 1) continue;
        if (s_plan[k].dp) {                       /* « dp » : les DrawPrimitive non indexés */
            if (non_indexed) return 1;
        } else if (s_plan[k].vs) {
            DWORD h = 0;
            dev->lpVtbl->GetVertexShader(dev, &h);
            if (h == s_plan[k].vs) return 1;
        } else if (i >= s_plan[k].lo && i <= s_plan[k].hi) {
            return 1;
        }
    }
    if (s_skip_vs) {
        DWORD h = 0;
        dev->lpVtbl->GetVertexShader(dev, &h);
        if (h == s_skip_vs) return 1;
    }
    return i >= s_skip_lo && i <= s_skip_hi;
}

static void trace_frame_setup(uint32_t frames_done) {
    static int init;
    static uint32_t want;
    if (!init) {
        init = 1;
        const char *e = getenv("PES5_TRACE_D3D_FRAME");
        want = e ? (uint32_t)strtoul(e, NULL, 10) : 0;
        const char *k = getenv("PES5_SKIP_DRAW");
        if (k) {
            char *end;
            s_skip_lo = (uint32_t)strtoul(k, &end, 10);
            s_skip_hi = *end == '-' ? (uint32_t)strtoul(end + 1, NULL, 10) : s_skip_lo;
            host_log("  d3d : appels de dessin %u à %u ignorés à chaque image", s_skip_lo, s_skip_hi);
        }
        const char *plan = getenv("PES5_SKIP_PLAN");
        for (const char *p = plan; p && *p && s_nplan < 32;) {
            char *end;
            uint32_t fr = (uint32_t)strtoul(p, &end, 10);
            if (*end != ':') break;
            p = end + 1;
            if (p[0] == 'v' && p[1] == 's') {
                s_plan[s_nplan].vs = (DWORD)strtoul(p + 2, &end, 16);
            } else if (p[0] == 'd' && p[1] == 'p') {
                s_plan[s_nplan].dp = 1;
                end = (char *)p + 2;
            } else {
                s_plan[s_nplan].lo = (uint32_t)strtoul(p, &end, 10);
                s_plan[s_nplan].hi = *end == '-' ? (uint32_t)strtoul(end + 1, &end, 10) : s_plan[s_nplan].lo;
            }
            s_plan[s_nplan++].frame = fr;
            p = *end == ',' ? end + 1 : end;
        }
        if (s_nplan) host_log("  d3d : plan de sauts sur %d image(s)", s_nplan);
        const char *v = getenv("PES5_SKIP_VS");
        if (v) {
            s_skip_vs = (DWORD)strtoul(v, NULL, 0);
            host_log("  d3d : dessins du shader de sommets 0x%lX ignorés", s_skip_vs);
        }
    }
    s_draw_index = 0;
    s_cur_frame = frames_done;
    if (!want) return;
    if (frames_done + 1 == want) { g_d3d8_trace = 1; host_log("  d3d ===== début de l'image %u =====", want); }
    else if (frames_done == want) { g_d3d8_trace = 0; host_log("  d3d ===== fin de l'image %u =====", want); }
}

/* ===================== IUnknown ===================== */

void d3dh_AddRef(void) {
    IUnknown *u = d3d8_host(ARG(0));
    STDCALL_RET(1, u->lpVtbl->AddRef(u));
}

void d3dh_Release(void) {
    uint32_t g = ARG(0);
    IUnknown *u = d3d8_host(g);
    ULONG r = u->lpVtbl->Release(u);
    if (r == 0) {
        WrapInfo *w = info_of(g);
        map_del(u);
        if (w->locks) {
            for (int i = 0; i < 96; i++) if (w->locks[i].shadow) host_free(w->locks[i].shadow);
            free(w->locks);
            w->locks = NULL;
        }
        MEM32(g + 4) = 0;   /* tout usage ultérieur sera signalé */
    }
    STDCALL_RET(1, r);
}

void d3dh_QueryInterface(void) {
    uint32_t g = ARG(0);
    IUnknown *u = d3d8_host(g);
    const GUID *riid = (const GUID *)G2H(ARG(1));
    void *out = NULL;
    HRESULT r = u->lpVtbl->QueryInterface(u, riid, &out);
    if (SUCCEEDED(r) && out) {
        const char *iface = info_of(g)->iface;
        for (int i = 0; i < d3d8_iface_count; i++)
            if (memcmp(riid, &d3d8_ifaces[i].iid, sizeof(GUID)) == 0) iface = d3d8_ifaces[i].name;
        MEM32(ARG(2)) = d3d8_wrap(out, iface);
    } else if (ARG(2)) {
        MEM32(ARG(2)) = 0;
    }
    STDCALL_RET(3, r);
}

void d3dh_unsupported(void) {
    host_fatal("méthode Direct3D pas encore relayée : %s", host_current_import_name());
}

/* ===================== Création du périphérique ===================== */

static void present_params(IDirect3D8 *d3d, UINT adapter, D3DPRESENT_PARAMETERS *pp, const char *what) {
    host_log("  %s : %ux%u, format %d, %u tampon(s), %s, effet %d, profondeur %d (auto %d), drapeaux 0x%X",
             what, pp->BackBufferWidth, pp->BackBufferHeight, pp->BackBufferFormat, pp->BackBufferCount,
             pp->Windowed ? "fenêtré" : "plein écran", pp->SwapEffect, pp->AutoDepthStencilFormat,
             pp->EnableAutoDepthStencil, pp->Flags);
    if (pp->Windowed || getenv("PES5_FULLSCREEN")) return;
    /* Plein écran demandé : on reste en fenêtre pour ne pas changer la résolution
     * de l'écran pendant les essais (PES5_FULLSCREEN=1 pour l'autoriser). */
    D3DDISPLAYMODE m;
    d3d->lpVtbl->GetAdapterDisplayMode(d3d, adapter, &m);
    pp->Windowed = TRUE;
    pp->BackBufferFormat = m.Format;
    pp->FullScreen_RefreshRateInHz = 0;
    pp->FullScreen_PresentationInterval = 0;
    host_log("  -> forcé en mode fenêtré (format du bureau %d)", m.Format);
}

void d3dh_IDirect3D8_CreateDevice(void) {
    IDirect3D8 *self = d3d8_host(ARG(0));
    UINT adapter = ARG(1);
    D3DDEVTYPE type = (D3DDEVTYPE)ARG(2);
    HWND hwnd = (HWND)(uintptr_t)ARG(3);
    DWORD flags = ARG(4) | D3DCREATE_FPU_PRESERVE;   /* la FPU de l'hôte calcule aussi pour le jeu */
    D3DPRESENT_PARAMETERS *pp = (D3DPRESENT_PARAMETERS *)G2H(ARG(5));
    present_params(self, adapter, pp, "CreateDevice");
    IDirect3DDevice8 *dev = NULL;
    HRESULT r = self->lpVtbl->CreateDevice(self, adapter, type, hwnd, flags, pp, &dev);
    host_log("  CreateDevice(type %d, drapeaux 0x%X) -> 0x%08lX", type, flags, (unsigned long)r);
    if (ARG(6)) MEM32(ARG(6)) = d3d8_wrap(dev, "IDirect3DDevice8");
    STDCALL_RET(7, r);
}

void d3dh_IDirect3DDevice8_Reset(void) {
    IDirect3DDevice8 *self = d3d8_host(ARG(0));
    D3DPRESENT_PARAMETERS *pp = (D3DPRESENT_PARAMETERS *)G2H(ARG(1));
    IDirect3D8 *d3d = NULL;
    self->lpVtbl->GetDirect3D(self, &d3d);
    present_params(d3d, 0, pp, "Reset");
    if (d3d) d3d->lpVtbl->Release(d3d);
    HRESULT r = self->lpVtbl->Reset(self, pp);
    host_log("  Reset -> 0x%08lX", (unsigned long)r);
    STDCALL_RET(2, r);
}

/* ===================== Present : compteur d'images et captures ===================== */

static uint32_t s_frames;
uint32_t host_frame_count(void) { return s_frames; }

/* Écrit le tampon arrière en BMP 32 bits (lu directement : le jeu le crée verrouillable). */
static void capture_backbuffer(IDirect3DDevice8 *dev, uint32_t frame) {
    IDirect3DSurface8 *bb = NULL;
    if (FAILED(dev->lpVtbl->GetBackBuffer(dev, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return;
    D3DSURFACE_DESC d;
    D3DLOCKED_RECT lr;
    bb->lpVtbl->GetDesc(bb, &d);
    if (SUCCEEDED(bb->lpVtbl->LockRect(bb, &lr, NULL, D3DLOCK_READONLY))) {
        char path[MAX_PATH];
        GetModuleFileNameA(NULL, path, MAX_PATH);
        char *slash = strrchr(path, '\\');
        snprintf(slash ? slash + 1 : path, 64, "capture_%05u.bmp", frame);
        FILE *f = fopen(path, "wb");
        if (f) {
            uint32_t w = d.Width, h = d.Height, size = w * h * 4;
            uint8_t hdr[54] = {'B', 'M'};
            *(uint32_t *)(hdr + 2) = 54 + size;
            *(uint32_t *)(hdr + 10) = 54;
            *(uint32_t *)(hdr + 14) = 40;
            *(int32_t *)(hdr + 18) = (int32_t)w;
            *(int32_t *)(hdr + 22) = -(int32_t)h;          /* de haut en bas */
            *(uint16_t *)(hdr + 26) = 1;
            *(uint16_t *)(hdr + 28) = 32;
            fwrite(hdr, 1, 54, f);
            for (uint32_t y = 0; y < h; y++) {
                const uint8_t *row = (const uint8_t *)lr.pBits + y * (uint32_t)lr.Pitch;
                if (d.Format == D3DFMT_R5G6B5) {
                    for (uint32_t x = 0; x < w; x++) {
                        uint16_t p = ((const uint16_t *)row)[x];
                        uint8_t px[4] = { (uint8_t)((p & 31) << 3), (uint8_t)(((p >> 5) & 63) << 2), (uint8_t)((p >> 11) << 3), 255 };
                        fwrite(px, 1, 4, f);
                    }
                } else {
                    fwrite(row, 1, w * 4, f);
                }
            }
            fclose(f);
            host_log("  capture de l'image %u (%ux%u, format %d) -> %s", frame, w, h, d.Format, path);
        }
        bb->lpVtbl->UnlockRect(bb);
    } else {
        host_log("  capture de l'image %u impossible : tampon arrière non verrouillable", frame);
    }
    bb->lpVtbl->Release(bb);
}

static int shot_wanted(uint32_t frame) {
    const char *list = getenv("PES5_SHOTS");
    if (!list) return 0;
    for (const char *p = list; *p;) {
        char *end;
        unsigned long v = strtoul(p, &end, 10);
        if (end == p) break;
        if (v == frame) return 1;
        p = *end ? end + 1 : end;
    }
    return 0;
}

void d3dh_IDirect3DDevice8_Present(void) {
    IDirect3DDevice8 *self = d3d8_host(ARG(0));
    s_frames++;
    /* F11 (fenêtre du jeu au premier plan) : capture à la demande pendant les essais. */
    static int f11_was_down;
    int f11_down = (GetAsyncKeyState(VK_F11) & 0x8000) != 0;
    if (shot_wanted(s_frames) || (f11_down && !f11_was_down)) capture_backbuffer(self, s_frames);
    f11_was_down = f11_down;
    HRESULT r = self->lpVtbl->Present(self, (const RECT *)G2H_OR_NULL(ARG(1)), (const RECT *)G2H_OR_NULL(ARG(2)),
                                      (HWND)(uintptr_t)ARG(3), (const RGNDATA *)G2H_OR_NULL(ARG(4)));
    if (s_frames == 1 || s_frames % 300 == 0) {
        host_log("  Present : %u images affichées", s_frames);
        host_input_report();
        host_user32_input_report();
    }
    if (FAILED(r)) D3D8_FAIL("IDirect3DDevice8::Present", (uint32_t)r);
    if (s_frames % 1500 == 0) { void host_heap_report(void); host_heap_report(); }
    trace_frame_setup(s_frames);
    STDCALL_RET(5, r);
}

/* ===================== Verrous : tampons de sommets et d'indices ===================== */

static LockRec *lock_rec(uint32_t g, int index) {
    WrapInfo *w = info_of(g);
    if (!w->locks) w->locks = calloc(96, sizeof(LockRec));
    return &w->locks[index];
}

static void ensure_shadow(LockRec *L, uint32_t size) {
    if (L->cap >= size) return;
    if (L->shadow) host_free(L->shadow);
    L->shadow = host_alloc(size, 1);
    L->cap = size;
}

void d3dh_Buffer_Lock(void) {
    uint32_t g = ARG(0), off = ARG(1), size = ARG(2), pp = ARG(3), flags = ARG(4);
    WrapInfo *w = info_of(g);
    int is_vb = strcmp(w->iface, "IDirect3DVertexBuffer8") == 0;
    uint32_t total, usage;
    BYTE *hp = NULL;
    HRESULT r;
    if (is_vb) {
        IDirect3DVertexBuffer8 *b = w->host;
        D3DVERTEXBUFFER_DESC d;
        b->lpVtbl->GetDesc(b, &d);
        total = d.Size; usage = d.Usage;
        if (!size) size = total - off;
        r = b->lpVtbl->Lock(b, off, size, &hp, flags);
    } else {
        IDirect3DIndexBuffer8 *b = w->host;
        D3DINDEXBUFFER_DESC d;
        b->lpVtbl->GetDesc(b, &d);
        total = d.Size; usage = d.Usage;
        if (!size) size = total - off;
        r = b->lpVtbl->Lock(b, off, size, &hp, flags);
    }
    if (FAILED(r) || !hp) {
        if (pp) MEM32(pp) = 0;
        D3D8_FAIL(is_vb ? "IDirect3DVertexBuffer8::Lock" : "IDirect3DIndexBuffer8::Lock", (uint32_t)r);
        STDCALL_RET(5, r);
        return;
    }
    LockRec *L = lock_rec(g, 0);
    ensure_shadow(L, total);
    L->keep = (usage & D3DUSAGE_DYNAMIC) != 0;
    if (!(flags & D3DLOCK_DISCARD) && !(usage & D3DUSAGE_WRITEONLY))
        memcpy((char *)G2H(L->shadow) + off, hp, size);
    L->host = hp; L->bytes = size; L->offset = off;
    if (pp) MEM32(pp) = L->shadow + off;
    STDCALL_RET(5, r);
}

void d3dh_Buffer_Unlock(void) {
    uint32_t g = ARG(0);
    WrapInfo *w = info_of(g);
    LockRec *L = lock_rec(g, 0);
    if (L->host) memcpy(L->host, (char *)G2H(L->shadow) + L->offset, L->bytes);
    L->host = NULL;
    release_shadow_unless_kept(L);
    HRESULT r = strcmp(w->iface, "IDirect3DVertexBuffer8") == 0
        ? ((IDirect3DVertexBuffer8 *)w->host)->lpVtbl->Unlock(w->host)
        : ((IDirect3DIndexBuffer8 *)w->host)->lpVtbl->Unlock(w->host);
    STDCALL_RET(1, r);
}

/* ===================== Verrous : textures et surfaces ===================== */

static int is_block_format(D3DFORMAT f) {
    return f == D3DFMT_DXT1 || f == D3DFMT_DXT2 || f == D3DFMT_DXT3 || f == D3DFMT_DXT4 || f == D3DFMT_DXT5;
}

/* Octets par pixel (ou par bloc de 4x4 pour les formats compressés). */
static uint32_t unit_bytes(D3DFORMAT f) {
    switch (f) {
    case D3DFMT_DXT1: return 8;
    case D3DFMT_DXT2: case D3DFMT_DXT3: case D3DFMT_DXT4: case D3DFMT_DXT5: return 16;
    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_A2B10G10R10: case D3DFMT_G16R16: return 4;
    case D3DFMT_R8G8B8: return 3;
    case D3DFMT_A8: case D3DFMT_L8: case D3DFMT_P8: case D3DFMT_A4L4: case D3DFMT_R3G3B2: return 1;
    default: return 2;
    }
}

/* Partie commune : le vrai verrou est déjà posé (hl), on prépare le miroir. */
static void lock_mirror(uint32_t g, int index, const D3DSURFACE_DESC *d, const D3DLOCKED_RECT *hl,
                        const RECT *rc, uint32_t flags, uint32_t lr_guest) {
    uint32_t rows = rc ? (uint32_t)(rc->bottom - rc->top) : d->Height;
    uint32_t width = rc ? (uint32_t)(rc->right - rc->left) : d->Width;
    if (is_block_format(d->Format)) { rows = (rows + 3) / 4; width = (width + 3) / 4; }
    uint32_t pitch = (uint32_t)hl->Pitch;
    uint32_t row_bytes = width * unit_bytes(d->Format);
    if (row_bytes > pitch) row_bytes = pitch;
    uint32_t bytes = rows ? (rows - 1) * pitch + row_bytes : 0;
    LockRec *L = lock_rec(g, index);
    ensure_shadow(L, bytes ? bytes : 4);
    L->keep = (d->Usage & D3DUSAGE_DYNAMIC) != 0;
    if (rc || !(flags & D3DLOCK_DISCARD)) memcpy(G2H(L->shadow), hl->pBits, bytes);
    L->host = hl->pBits; L->bytes = bytes; L->offset = 0;
    MEM32(lr_guest) = pitch;
    MEM32(lr_guest + 4) = L->shadow;
}

static void unlock_mirror(uint32_t g, int index) {
    LockRec *L = lock_rec(g, index);
    if (L->host) memcpy(L->host, G2H(L->shadow), L->bytes);
    L->host = NULL;
    release_shadow_unless_kept(L);
}

void d3dh_Texture_LockRect(void) {
    uint32_t g = ARG(0), level = ARG(1), lr = ARG(2), flags = ARG(4);
    IDirect3DTexture8 *t = d3d8_host(g);
    const RECT *rc = (const RECT *)G2H_OR_NULL(ARG(3));
    D3DSURFACE_DESC d;
    D3DLOCKED_RECT hl;
    t->lpVtbl->GetLevelDesc(t, level, &d);
    HRESULT r = t->lpVtbl->LockRect(t, level, &hl, rc, flags);
    if (SUCCEEDED(r)) lock_mirror(g, (int)(level & 15), &d, &hl, rc, flags, lr);
    else D3D8_FAIL("IDirect3DTexture8::LockRect", (uint32_t)r);
    STDCALL_RET(5, r);
}

void d3dh_Texture_UnlockRect(void) {
    uint32_t g = ARG(0), level = ARG(1);
    IDirect3DTexture8 *t = d3d8_host(g);
    unlock_mirror(g, (int)(level & 15));
    STDCALL_RET(2, t->lpVtbl->UnlockRect(t, level));
}

void d3dh_CubeTexture_LockRect(void) {
    uint32_t g = ARG(0), face = ARG(1), level = ARG(2), lr = ARG(3), flags = ARG(5);
    IDirect3DCubeTexture8 *t = d3d8_host(g);
    const RECT *rc = (const RECT *)G2H_OR_NULL(ARG(4));
    D3DSURFACE_DESC d;
    D3DLOCKED_RECT hl;
    t->lpVtbl->GetLevelDesc(t, level, &d);
    HRESULT r = t->lpVtbl->LockRect(t, (D3DCUBEMAP_FACES)face, level, &hl, rc, flags);
    if (SUCCEEDED(r)) lock_mirror(g, (int)((face % 6) * 16 + (level & 15)), &d, &hl, rc, flags, lr);
    else D3D8_FAIL("IDirect3DCubeTexture8::LockRect", (uint32_t)r);
    STDCALL_RET(6, r);
}

void d3dh_CubeTexture_UnlockRect(void) {
    uint32_t g = ARG(0), face = ARG(1), level = ARG(2);
    IDirect3DCubeTexture8 *t = d3d8_host(g);
    unlock_mirror(g, (int)((face % 6) * 16 + (level & 15)));
    STDCALL_RET(3, t->lpVtbl->UnlockRect(t, (D3DCUBEMAP_FACES)face, level));
}

void d3dh_Surface_LockRect(void) {
    uint32_t g = ARG(0), lr = ARG(1), flags = ARG(3);
    IDirect3DSurface8 *s = d3d8_host(g);
    const RECT *rc = (const RECT *)G2H_OR_NULL(ARG(2));
    D3DSURFACE_DESC d;
    D3DLOCKED_RECT hl;
    s->lpVtbl->GetDesc(s, &d);
    HRESULT r = s->lpVtbl->LockRect(s, &hl, rc, flags);
    if (SUCCEEDED(r)) lock_mirror(g, 0, &d, &hl, rc, flags, lr);
    else D3D8_FAIL("IDirect3DSurface8::LockRect", (uint32_t)r);
    STDCALL_RET(4, r);
}

void d3dh_Surface_UnlockRect(void) {
    uint32_t g = ARG(0);
    IDirect3DSurface8 *s = d3d8_host(g);
    unlock_mirror(g, 0);
    STDCALL_RET(1, s->lpVtbl->UnlockRect(s));
}

/* ===================== Direct3DCreate8 ===================== */

static void w_Direct3DCreate8(void) {
    static HMODULE dll;
    g_d3d8_trace = getenv("PES5_TRACE_D3D") != NULL;
    if (!dll) dll = LoadLibraryA("d3d8.dll");
    typedef IDirect3D8 *(WINAPI *CreateFn)(UINT);
    CreateFn create = dll ? (CreateFn)(void *)GetProcAddress(dll, "Direct3DCreate8") : NULL;
    IDirect3D8 *d3d = create ? create(ARG(0)) : NULL;
    host_log("  Direct3DCreate8(%u) -> %s", ARG(0), d3d ? "objet Direct3D 8 de Windows" : "échec");
    STDCALL_RET(1, d3d8_wrap(d3d, "IDirect3D8"));
}

const HostShim host_d3d8_shims[] = { {"Direct3DCreate8", w_Direct3DCreate8} };
const size_t host_d3d8_shim_count = 1;
