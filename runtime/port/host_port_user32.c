/* user32 (et un peu de gdi32) sans Windows : une fenêtre virtuelle.
 *
 * Le jeu crée sa fenêtre, la montre, puis tourne avec PeekMessage/DispatchMessage. Ici :
 *   - les classes et fenêtres sont des enregistrements de l'hôte (poignées 0x00010010 + 0x10 n) ;
 *   - CreateWindowExA envoie WM_NCCREATE puis WM_CREATE à la procédure du jeu ;
 *   - la première activation (ShowWindow, SetFocus, SetForegroundWindow) envoie ce que
 *     Windows envoyait : WM_SHOWWINDOW, WM_ACTIVATEAPP, WM_ACTIVATE, WM_SETFOCUS, WM_SIZE ;
 *   - une file de messages sert PeekMessageA, PostMessageA, PostQuitMessage ;
 *   - l'écran est celui de la Vita : 960x544, 32 bits, 60 Hz.
 * Le clavier passe par DirectInput : GetKeyState & co ne connaissent que les boutons de la souris.
 * La souris sert à quelques écrans, dont celui des touches, qui ne se règle pas autrement. Sur la
 * Vita, c'est le doigt sur l'écran (host_os_pointer) : toucher un point, c'est y cliquer. */
#include "host_port.h"

#define S(p) ((char *)G2H(p))

uint32_t host_port_wait(uint32_t n, uint32_t handles, int all, uint32_t timeout);

#define SCREEN_W 960
#define SCREEN_H 544

static HostLock *s_lock;
static int s_trace;

/* ===================== Classes et fenêtres ===================== */

#define MAX_CLASSES 16
static struct { int used; char name[64]; uint32_t atom, proc, style, icon, cursor; } s_cls[MAX_CLASSES];
#define MAX_WINDOWS 8
#define HWND_BASE 0x00010010u
static struct {
    int used, visible, activated;
    int cls;
    uint32_t proc, style, exstyle, userdata, id;
    int32_t x, y, w, h;
    uint32_t extra[16];
} s_win[MAX_WINDOWS];
static uint32_t s_main_hwnd;

static int win_index(uint32_t hwnd) {
    if (hwnd < HWND_BASE || hwnd >= HWND_BASE + 0x10u * MAX_WINDOWS || (hwnd & 0xFu)) return -1;
    int i = (int)((hwnd - HWND_BASE) / 0x10u);
    return s_win[i].used ? i : -1;
}

static uint32_t s_defproc_synth;   /* adresse synthétique de DefWindowProcA */
static uint32_t default_proc(uint32_t hwnd, uint32_t msg, uint32_t w, uint32_t l);

/* Appelle la procédure d'une fenêtre (celle du jeu, ou DefWindowProcA). */
static uint32_t call_proc(uint32_t proc, uint32_t hwnd, uint32_t msg, uint32_t w, uint32_t l) {
    if (s_trace) host_log("  message 0x%04X -> fenêtre 0x%08X (procédure 0x%08X)", msg, hwnd, proc);
    if (!proc || proc >= SYNTH_BASE) return default_proc(hwnd, msg, w, l);
    uint32_t args[4] = { hwnd, msg, w, l };
    return host_call_guest(proc, 4, args);
}

static uint32_t send(uint32_t hwnd, uint32_t msg, uint32_t w, uint32_t l) {
    int i = win_index(hwnd);
    return i < 0 ? 0 : call_proc(s_win[i].proc, hwnd, msg, w, l);
}

/* Ce que Windows envoie quand la fenêtre apparaît et prend le premier plan. */
static void activate(uint32_t hwnd) {
    int i = win_index(hwnd);
    if (i < 0 || s_win[i].activated) return;
    s_win[i].activated = 1;
    s_win[i].visible = 1;
    send(hwnd, 0x0018, 1, 0);                                   /* WM_SHOWWINDOW */
    send(hwnd, 0x001C, 1, 0);                                   /* WM_ACTIVATEAPP */
    send(hwnd, 0x0006, 1, 0);                                   /* WM_ACTIVATE (WA_ACTIVE) */
    send(hwnd, 0x0007, 0, 0);                                   /* WM_SETFOCUS */
    send(hwnd, 0x0005, 0, (uint32_t)(s_win[i].w & 0xFFFF) | (uint32_t)s_win[i].h << 16);   /* WM_SIZE */
    host_log("  fenêtre 0x%08X activée (WM_ACTIVATEAPP, WM_ACTIVATE, WM_SETFOCUS envoyés)", hwnd);
}

/* ===================== File de messages ===================== */

#define QSIZE 256
static struct { uint32_t hwnd, msg, w, l; } s_q[QSIZE];
static uint32_t s_qhead, s_qtail;

static void post(uint32_t hwnd, uint32_t msg, uint32_t w, uint32_t l) {
    host_lock_enter(s_lock);
    if (s_qtail - s_qhead < QSIZE) {
        uint32_t k = s_qtail++ % QSIZE;
        s_q[k].hwnd = hwnd; s_q[k].msg = msg; s_q[k].w = w; s_q[k].l = l;
    }
    host_lock_leave(s_lock);
}

static uint32_t default_proc(uint32_t hwnd, uint32_t msg, uint32_t w, uint32_t l) {
    (void)w; (void)l;
    switch (msg) {
    case 0x0081: return 1;                                      /* WM_NCCREATE */
    case 0x0010:                                                /* WM_CLOSE -> DestroyWindow */
        send(hwnd, 0x0002, 0, 0);                               /* WM_DESTROY */
        return 0;
    case 0x0112:                                                /* WM_SYSCOMMAND */
        if ((w & 0xFFF0u) == 0xF060u) post(hwnd, 0x0010, 0, 0); /* SC_CLOSE */
        return 0;
    case 0x0084: return 1;                                      /* WM_NCHITTEST : HTCLIENT */
    case 0x0014: return 1;                                      /* WM_ERASEBKGND */
    case 0x0013: return 1;                                      /* WM_QUERYOPEN */
    }
    return 0;
}

/* ===================== Fonctions ===================== */

static void w_RegisterClassExA(void) {
    uint32_t wc = ARG(0), name = MEM32(wc + 40);
    host_lock_enter(s_lock);
    int i = 0;
    while (i < MAX_CLASSES && s_cls[i].used) i++;
    if (i == MAX_CLASSES) host_fatal("trop de classes de fenêtres");
    s_cls[i].used = 1;
    s_cls[i].atom = 0xC100u + (uint32_t)i;
    if (name >= 0x10000u) snprintf(s_cls[i].name, sizeof s_cls[i].name, "%s", S(name));
    else snprintf(s_cls[i].name, sizeof s_cls[i].name, "#%u", name);
    s_cls[i].proc = MEM32(wc + 8);
    s_cls[i].style = MEM32(wc + 4);
    s_cls[i].icon = MEM32(wc + 24);
    s_cls[i].cursor = MEM32(wc + 28);
    host_lock_leave(s_lock);
    host_log("  RegisterClassExA(\"%s\", procédure du jeu 0x%08X) -> atome 0x%04X", s_cls[i].name, s_cls[i].proc, s_cls[i].atom);
    STDCALL_RET(1, s_cls[i].atom);
}

static int find_class(uint32_t name) {
    for (int i = 0; i < MAX_CLASSES; i++) {
        if (!s_cls[i].used) continue;
        if (name < 0x10000u ? s_cls[i].atom == name : strcasecmp(s_cls[i].name, S(name)) == 0) return i;
    }
    return -1;
}

static void w_CreateWindowExA(void) {
    uint32_t exstyle = ARG(0), cname = ARG(1), title = ARG(2), style = ARG(3);
    int32_t x = (int32_t)ARG(4), y = (int32_t)ARG(5), w = (int32_t)ARG(6), h = (int32_t)ARG(7);
    uint32_t parent = ARG(8), menu = ARG(9), inst = ARG(10), param = ARG(11);
    int c = find_class(cname);
    if (c < 0) { host_log("  CreateWindowExA : classe inconnue"); host_port_set_last_error(1407u); STDCALL_RET(12, 0); return; }
    if (x == (int32_t)0x80000000) x = y = 0;                    /* CW_USEDEFAULT */
    if (w == (int32_t)0x80000000) { w = SCREEN_W; h = SCREEN_H; }
    host_lock_enter(s_lock);
    int i = 0;
    while (i < MAX_WINDOWS && s_win[i].used) i++;
    if (i == MAX_WINDOWS) host_fatal("trop de fenêtres");
    memset(&s_win[i], 0, sizeof s_win[i]);
    s_win[i].used = 1;
    s_win[i].cls = c;
    s_win[i].proc = s_cls[c].proc;
    s_win[i].style = style;
    s_win[i].exstyle = exstyle;
    s_win[i].id = menu;
    s_win[i].x = x; s_win[i].y = y; s_win[i].w = w; s_win[i].h = h;
    host_lock_leave(s_lock);
    uint32_t hwnd = HWND_BASE + 0x10u * (uint32_t)i;
    if (!s_main_hwnd) s_main_hwnd = hwnd;
    host_log("  CreateWindowExA(\"%s\", \"%s\", %dx%d) -> fenêtre virtuelle 0x%08X", s_cls[c].name,
             title ? S(title) : "", w, h, hwnd);

    /* CREATESTRUCTA dans la mémoire du jeu */
    uint32_t cs = host_alloc(48, 1);
    MEM32(cs + 0) = param; MEM32(cs + 4) = inst; MEM32(cs + 8) = menu; MEM32(cs + 12) = parent;
    MEM32(cs + 16) = (uint32_t)h; MEM32(cs + 20) = (uint32_t)w; MEM32(cs + 24) = (uint32_t)y; MEM32(cs + 28) = (uint32_t)x;
    MEM32(cs + 32) = style; MEM32(cs + 36) = title; MEM32(cs + 40) = cname; MEM32(cs + 44) = exstyle;
    uint32_t ok = send(hwnd, 0x0081, 0, cs);                    /* WM_NCCREATE */
    uint32_t r = ok ? send(hwnd, 0x0001, 0, cs) : 0xFFFFFFFFu;  /* WM_CREATE */
    host_free(cs);
    if (!ok || r == 0xFFFFFFFFu) {
        host_log("  CreateWindowExA : la procédure du jeu a refusé la création");
        s_win[i].used = 0;
        STDCALL_RET(12, 0);
        return;
    }
    if (style & 0x10000000u) activate(hwnd);                   /* WS_VISIBLE */
    STDCALL_RET(12, hwnd);
}

static void w_DefWindowProcA(void) { STDCALL_RET(4, default_proc(ARG(0), ARG(1), ARG(2), ARG(3))); }
static void w_CallWindowProcA(void) { STDCALL_RET(5, call_proc(ARG(0), ARG(1), ARG(2), ARG(3), ARG(4))); }

static uint32_t *win_long(int i, int32_t idx) {
    switch (idx) {
    case -4: return &s_win[i].proc;                             /* GWL_WNDPROC */
    case -16: return &s_win[i].style;                           /* GWL_STYLE */
    case -20: return &s_win[i].exstyle;                         /* GWL_EXSTYLE */
    case -21: return &s_win[i].userdata;                        /* GWL_USERDATA */
    case -12: return &s_win[i].id;                              /* GWL_ID */
    }
    if (idx >= 0 && idx < 64 && !(idx & 3)) return &s_win[i].extra[idx / 4];
    return NULL;
}
static void w_SetWindowLongA(void) {
    int i = win_index(ARG(0));
    uint32_t *p = i >= 0 ? win_long(i, (int32_t)ARG(1)) : NULL;
    if (!p) { STDCALL_RET(3, 0); return; }
    uint32_t old = *p;
    *p = ARG(2);
    if ((int32_t)ARG(1) == -4) host_log("  SetWindowLongA(GWL_WNDPROC) : procédure du jeu 0x%08X", ARG(2));
    STDCALL_RET(3, old);
}
static void w_GetWindowLongA(void) {
    int i = win_index(ARG(0));
    uint32_t *p = i >= 0 ? win_long(i, (int32_t)ARG(1)) : NULL;
    STDCALL_RET(2, p ? *p : 0);
}
static void w_GetClassLongA(void) {
    int i = win_index(ARG(0));
    if (i < 0) { STDCALL_RET(2, 0); return; }
    int c = s_win[i].cls;
    switch ((int32_t)ARG(1)) {
    case -26: STDCALL_RET(2, s_cls[c].style); return;           /* GCL_STYLE */
    case -24: STDCALL_RET(2, s_cls[c].proc); return;            /* GCL_WNDPROC */
    case -14: STDCALL_RET(2, s_cls[c].icon); return;            /* GCL_HICON */
    case -12: STDCALL_RET(2, s_cls[c].cursor); return;          /* GCL_HCURSOR */
    }
    STDCALL_RET(2, 0);
}

static void w_ShowWindow(void) {
    int i = win_index(ARG(0));
    uint32_t was = i >= 0 ? (uint32_t)s_win[i].visible : 0;
    if (i >= 0 && ARG(1) != 0) activate(ARG(0));                /* SW_HIDE = 0 */
    STDCALL_RET(2, was);
}
static void w_UpdateWindow(void) { STDCALL_RET(1, PORT_TRUE); }
static void w_SetFocus(void) { uint32_t prev = s_main_hwnd; activate(ARG(0)); STDCALL_RET(1, prev); }
static void w_SetForegroundWindow(void) { activate(ARG(0)); STDCALL_RET(1, PORT_TRUE); }
static void w_GetForegroundWindow(void) { STDCALL_RET(0, s_main_hwnd); }
static void w_GetActiveWindow(void) { STDCALL_RET(0, s_main_hwnd); }
static void w_IsIconic(void) { STDCALL_RET(1, 0); }
static void w_FindWindowA(void) { STDCALL_RET(2, 0); }
static void w_InvalidateRect(void) { STDCALL_RET(3, PORT_TRUE); }
static void w_RedrawWindow(void) { STDCALL_RET(4, PORT_TRUE); }

static void w_SetWindowPos(void) {
    int i = win_index(ARG(0));
    uint32_t flags = ARG(6);
    if (i >= 0) {
        if (!(flags & 2u)) { s_win[i].x = (int32_t)ARG(2); s_win[i].y = (int32_t)ARG(3); }     /* SWP_NOMOVE */
        if (!(flags & 1u)) { s_win[i].w = (int32_t)ARG(4); s_win[i].h = (int32_t)ARG(5); }     /* SWP_NOSIZE */
    }
    STDCALL_RET(7, PORT_TRUE);
}
static void w_GetWindowRect(void) {
    int i = win_index(ARG(0));
    uint32_t r = ARG(1);
    if (i < 0) { STDCALL_RET(2, PORT_FALSE); return; }
    MEM32(r + 0) = (uint32_t)s_win[i].x; MEM32(r + 4) = (uint32_t)s_win[i].y;
    MEM32(r + 8) = (uint32_t)(s_win[i].x + s_win[i].w); MEM32(r + 12) = (uint32_t)(s_win[i].y + s_win[i].h);
    STDCALL_RET(2, PORT_TRUE);
}
static void w_AdjustWindowRectEx(void) { STDCALL_RET(4, PORT_TRUE); }   /* pas de bordures */
static void w_ScreenToClient(void) {
    int i = win_index(ARG(0));
    if (i >= 0) { MEM32(ARG(1)) -= (uint32_t)s_win[i].x; MEM32(ARG(1) + 4) -= (uint32_t)s_win[i].y; }
    STDCALL_RET(2, PORT_TRUE);
}
/* Souris scriptée pour les essais : PES5_SOURIS="400:480:272,500:120:300:10,..." (image de début :
 * x : y sur l'écran de 960x544 [: durée du clic en images, 6 par défaut]). */
static struct { uint32_t image, duree; float u, v; } s_clics[64];
static int s_nclics = -1;
static void charge_clics(void) {
    s_nclics = 0;
    const char *p = getenv("PES5_SOURIS");
    while (p && *p && s_nclics < (int)(sizeof s_clics / sizeof s_clics[0])) {
        unsigned image, x, y, duree = 6;
        if (sscanf(p, "%u:%u:%u:%u", &image, &x, &y, &duree) >= 3) {
            s_clics[s_nclics].image = image; s_clics[s_nclics].duree = duree;
            s_clics[s_nclics].u = (float)x / SCREEN_W; s_clics[s_nclics++].v = (float)y / SCREEN_H;
        }
        p += strcspn(p, ",");
        p += *p == ',';
    }
}

/* Position en pixels de l'écran virtuel et boutons, relus à chaque GetCursorPos : les jeux
 * demandent ensuite les boutons. Au départ, dans le coin bas droit : la flèche ne se voit pas.
 * Les jeux choisissent une ligne au survol, puis lisent le clic : un doigt arrive et appuie en même
 * temps, donc le clic n'est donné que SURVOL images après, et dure au moins autant.
 * Écran des touches (host_port_touches.c) : la manette mène aussi la flèche, et un clic donné
 * pendant l'attente d'un bouton est précédé du clic droit qui y renonce. */
#define SURVOL 2u
static int32_t s_souris_x, s_souris_y;
static uint32_t s_souris_b;
static void lit_souris(void) {
    static int servie;                 /* pas avant : la fenêtre change de taille au démarrage */
    static uint32_t debut, appui;      /* appui en cours : première image, boutons */
    static uint32_t delai;             /* images entre la position et le clic */
    int i = win_index(s_main_hwnd);
    if (i < 0) return;
    if (!servie) { s_souris_x = s_win[i].x + s_win[i].w; s_souris_y = s_win[i].y + s_win[i].h; }
    float u, v, x, y;
    uint32_t b = 0, image = host_frame_count();
    int lu = host_os_pointer(&u, &v, &b);
    if (s_nclics < 0) charge_clics();
    for (int k = 0; k < s_nclics; k++)
        if (image >= s_clics[k].image && image < s_clics[k].image + s_clics[k].duree) { u = s_clics[k].u; v = s_clics[k].v; b = lu = 1; }
    static float u0, v0;
    int bouge = lu && (b || u != u0 || v != v0);       /* souris immobile : la manette garde la flèche */
    if (bouge) { u0 = u; v0 = v; }
    if (!bouge && host_port_touches_fleche(&x, &y, &b)) lu = 1;
    else if ((lu = lu && host_port_image_point(u, v, &x, &y)) != 0 && b) host_port_touches_doigt(&x, &y);
    if (lu) {
        servie = 1;
        s_souris_x = s_win[i].x + (int32_t)(x * (float)s_win[i].w);
        s_souris_y = s_win[i].y + (int32_t)(y * (float)s_win[i].h);
        if (b && !appui) {
            debut = image;
            appui = b;
            delai = host_port_touches_attente() ? 2u * SURVOL : SURVOL;
            host_log("  clic (boutons %u) en %d, %d de la fenêtre %d x %d (image %u)", b,
                     s_souris_x - s_win[i].x, s_souris_y - s_win[i].y, s_win[i].w, s_win[i].h, image);
        }
    }
    uint32_t age = image - debut;
    s_souris_b = !appui ? 0 : age >= delai ? appui : delai > SURVOL && age < SURVOL ? 2u : 0;
    if (!(lu && b) && age >= delai + SURVOL) appui = 0;
}
/* Boutons de la souris : VK_LBUTTON = 1, VK_RBUTTON = 2, VK_MBUTTON = 4. */
static uint32_t bouton_souris(uint32_t vk) { return (vk == 1 || vk == 2 || vk == 4) && (s_souris_b & vk) ? 0x8000u : 0u; }

static void w_GetCursorPos(void) {
    lit_souris();
    MEM32(ARG(0)) = (uint32_t)s_souris_x;
    MEM32(ARG(0) + 4) = (uint32_t)s_souris_y;
    STDCALL_RET(1, PORT_TRUE);
}
static void w_SetCursorPos(void) { STDCALL_RET(2, PORT_TRUE); }
static void w_WindowFromPoint(void) { STDCALL_RET(2, s_main_hwnd); }
static void w_SetCursor(void) { STDCALL_RET(1, 0); }
static int32_t s_cursor_count;
static void w_ShowCursor(void) { s_cursor_count += ARG(0) ? 1 : -1; STDCALL_RET(1, (uint32_t)s_cursor_count); }
static void w_LoadIconA(void) { STDCALL_RET(2, 0x00030001u); }
static void w_LoadCursorA(void) { STDCALL_RET(2, 0x00030002u); }
static void w_BeginPaint(void) {
    memset(G2H(ARG(1)), 0, 64);
    MEM32(ARG(1)) = 0x00020000u;
    STDCALL_RET(2, 0x00020000u);
}
static void w_EndPaint(void) { STDCALL_RET(2, PORT_TRUE); }
static void w_GetWindowThreadProcessId(void) {
    if (ARG(1)) MEM32(ARG(1)) = 0x1000u;
    STDCALL_RET(2, host_os_thread_id());
}
static void w_AttachThreadInput(void) { STDCALL_RET(3, PORT_TRUE); }

/* MSG : hwnd +0, message +4, wParam +8, lParam +12, time +16, pt +20/+24. */
static void w_PeekMessageA(void) {
    uint32_t m = ARG(0), hwnd = ARG(1), lo = ARG(2), hi = ARG(3), flags = ARG(4);
    host_lock_enter(s_lock);
    for (uint32_t k = s_qhead; k != s_qtail; k++) {
        uint32_t e = k % QSIZE;
        if (hwnd && s_q[e].hwnd != hwnd && s_q[e].msg != 0x0012) continue;
        if ((lo || hi) && (s_q[e].msg < lo || s_q[e].msg > hi)) continue;
        MEM32(m + 0) = s_q[e].hwnd; MEM32(m + 4) = s_q[e].msg; MEM32(m + 8) = s_q[e].w; MEM32(m + 12) = s_q[e].l;
        MEM32(m + 16) = host_os_ticks_ms(); MEM32(m + 20) = 0; MEM32(m + 24) = 0;
        if (flags & 1u) {                                       /* PM_REMOVE */
            for (uint32_t j = k; j != s_qhead; j--) s_q[j % QSIZE] = s_q[(j - 1) % QSIZE];
            s_qhead++;
        }
        host_lock_leave(s_lock);
        STDCALL_RET(5, PORT_TRUE);
        return;
    }
    host_lock_leave(s_lock);
    STDCALL_RET(5, PORT_FALSE);
}
/* Attend un message (PES3 : seulement après un échec de son démarrage). */
static void w_GetMessageA(void) {
    uint32_t m = ARG(0), hwnd = ARG(1), lo = ARG(2), hi = ARG(3), sp = g_esp;
    for (;;) {
        g_esp -= 24u;                                           /* PeekMessageA(m, hwnd, lo, hi, PM_REMOVE) */
        MEM32(g_esp + 4) = m; MEM32(g_esp + 8) = hwnd; MEM32(g_esp + 12) = lo; MEM32(g_esp + 16) = hi; MEM32(g_esp + 20) = 1;
        w_PeekMessageA();
        g_esp = sp;
        if (g_eax) break;
        host_os_sleep_ms(1);
    }
    STDCALL_RET(4, MEM32(m + 4) != 0x0012);                     /* faux sur WM_QUIT */
}
static void w_TranslateMessage(void) { STDCALL_RET(1, PORT_FALSE); }
static void w_DispatchMessageA(void) {
    uint32_t m = ARG(0);
    STDCALL_RET(1, send(MEM32(m), MEM32(m + 4), MEM32(m + 8), MEM32(m + 12)));
}
static void w_PostMessageA(void) { post(ARG(0), ARG(1), ARG(2), ARG(3)); STDCALL_RET(4, PORT_TRUE); }
static void w_SendMessageA(void) { STDCALL_RET(4, send(ARG(0), ARG(1), ARG(2), ARG(3))); }
static void w_PostQuitMessage(void) {
    host_log("  PostQuitMessage(%u)", ARG(0));
    post(0, 0x0012, ARG(0), 0);                                 /* WM_QUIT */
    STDCALL_RET(1, 0);
}
static void w_PostThreadMessageA(void) { post(0, ARG(1), ARG(2), ARG(3)); STDCALL_RET(4, PORT_TRUE); }
static uint32_t s_next_msg = 0xC000u;
static void w_RegisterWindowMessageA(void) { STDCALL_RET(1, s_next_msg++); }
static void w_GetQueueStatus(void) { STDCALL_RET(1, s_qhead != s_qtail ? 0x00040004u : 0u); }   /* QS_POSTMESSAGE */
static void w_MsgWaitForMultipleObjects(void) {
    uint32_t n = ARG(0), handles = ARG(1), all = ARG(2), timeout = ARG(3);
    uint32_t start = host_os_ticks_ms();
    for (;;) {
        if (s_qhead != s_qtail) { STDCALL_RET(5, n); return; }  /* WAIT_OBJECT_0 + n : un message */
        if (n) {
            uint32_t r = host_port_wait(n, handles, (int)all, 0);
            if (r != 0x102u) { STDCALL_RET(5, r); return; }
        }
        if (timeout != 0xFFFFFFFFu && host_os_ticks_ms() - start >= timeout) { STDCALL_RET(5, 0x102u); return; }
        host_os_sleep_ms(1);
    }
}

static void w_GetAsyncKeyState(void) { STDCALL_RET(1, bouton_souris(ARG(0))); }
static void w_GetKeyState(void) { STDCALL_RET(1, bouton_souris(ARG(0))); }
static void w_GetKeyboardState(void) { memset(G2H(ARG(0)), 0, 256); STDCALL_RET(1, PORT_TRUE); }
static void w_GetKeyboardLayout(void) { STDCALL_RET(1, 0x040C040Cu); }

/* ===================== GDI et écran ===================== */

static void w_GetDC(void) { STDCALL_RET(1, 0x00020000u); }
static void w_ReleaseDC(void) { STDCALL_RET(2, 1); }
static void w_GetDeviceCaps(void) {
    switch (ARG(1)) {
    case 8: STDCALL_RET(2, SCREEN_W); return;                   /* HORZRES */
    case 10: STDCALL_RET(2, SCREEN_H); return;                  /* VERTRES */
    case 12: STDCALL_RET(2, 32); return;                        /* BITSPIXEL */
    case 14: STDCALL_RET(2, 1); return;                         /* PLANES */
    case 88: case 90: STDCALL_RET(2, 96); return;               /* LOGPIXELSX/Y */
    case 116: STDCALL_RET(2, 60); return;                       /* VREFRESH */
    }
    STDCALL_RET(2, 0);
}
/* Images en GDI (PES3 : aperçu des photos importées) et saisie asiatique : refusées, le jeu
 * vérifie chaque résultat. */
static void w_CreateCompatibleDC(void) { STDCALL_RET(1, 0); }
static void w_CreateDIBSection(void) { if (ARG(3)) MEM32(ARG(3)) = 0; STDCALL_RET(6, 0); }
static void w_SelectObject(void) { STDCALL_RET(2, 0); }
static void w_DeleteObject(void) { STDCALL_RET(1, PORT_FALSE); }
static void w_DeleteDC(void) { STDCALL_RET(1, PORT_FALSE); }
static void w_StretchDIBits(void) { STDCALL_RET(13, 0); }
/* Texte en GDI (PES4 : discussion du jeu en ligne) : même règle, aucune police n'est créée. */
static void w_CreateFontIndirectA(void) { STDCALL_RET(1, 0); }
static void w_GetTextExtentPoint32W(void) { if (ARG(3)) { MEM32(ARG(3)) = 0; MEM32(ARG(3) + 4) = 0; } STDCALL_RET(4, PORT_FALSE); }
static void w_TextOutW(void) { STDCALL_RET(5, PORT_FALSE); }
static void w_SetTextColor(void) { STDCALL_RET(2, 0); }
static void w_SetBkColor(void) { STDCALL_RET(2, 0); }
static void w_SetBkMode(void) { STDCALL_RET(2, 1); }
static void w_ImmGetContext(void) { STDCALL_RET(1, 0); }
static void w_ImmAssociateContext(void) { STDCALL_RET(2, 0); }
/* Modes annoncés au jeu (les mêmes que Direct3D, host_port_d3d8.c). */
static const uint16_t MODES[][2] = { {640, 480}, {800, 600}, {960, 544}, {1024, 768} };
static void w_EnumDisplaySettingsA(void) {
    int32_t n = (int32_t)ARG(1);
    uint32_t dm = ARG(2);
    int k = n == -1 || n == -2 ? 2 : n;                         /* ENUM_CURRENT/REGISTRY_SETTINGS : 960x544 */
    if (k < 0 || k >= (int)(sizeof MODES / sizeof MODES[0])) { STDCALL_RET(3, PORT_FALSE); return; }
    uint16_t size = MEM16(dm + 36);
    memset(G2H(dm), 0, size ? size : 156);
    MEM16(dm + 36) = size ? size : 156;
    MEM32(dm + 40) = 0x5C0000u;                                 /* DM_BITSPERPEL|PELSWIDTH|PELSHEIGHT|DISPLAYFREQUENCY */
    MEM32(dm + 104) = 32;
    MEM32(dm + 108) = MODES[k][0];
    MEM32(dm + 112) = MODES[k][1];
    MEM32(dm + 120) = 60;
    STDCALL_RET(3, PORT_TRUE);
}
static void w_GetSystemMetrics(void) {
    switch (ARG(0)) {
    case 0: case 16: case 78: STDCALL_RET(1, SCREEN_W); return; /* SM_CXSCREEN, CXFULLSCREEN, CXVIRTUALSCREEN */
    case 1: case 17: case 79: STDCALL_RET(1, SCREEN_H); return;
    case 80: STDCALL_RET(1, 1); return;                         /* SM_CMONITORS */
    }
    STDCALL_RET(1, 0);
}
static void w_SystemParametersInfoA(void) {
    uint32_t action = ARG(0), pv = ARG(2);
    if (action == 0x30 && pv) {                                 /* SPI_GETWORKAREA */
        MEM32(pv) = 0; MEM32(pv + 4) = 0; MEM32(pv + 8) = SCREEN_W; MEM32(pv + 12) = SCREEN_H;
    } else if (pv && (action & 0xF000u) == 0 && (action % 2 == 0 || action < 0x100)) {
        /* lectures (SPI_GET…) : 0 ; écritures ignorées */
    }
    STDCALL_RET(4, PORT_TRUE);
}
static void w_RegisterHotKey(void) { STDCALL_RET(4, PORT_TRUE); }
static void w_UnregisterHotKey(void) { STDCALL_RET(2, PORT_TRUE); }
static void w_RegisterDeviceNotificationA(void) { STDCALL_RET(3, 0x00040001u); }
static void w_UnregisterDeviceNotification(void) { STDCALL_RET(1, PORT_TRUE); }
static void w_MessageBoxA(void) {
    host_log("  MessageBoxA(\"%s\", \"%s\") -> OK (non affichée)", ARG(2) ? S(ARG(2)) : "", ARG(1) ? S(ARG(1)) : "");
    STDCALL_RET(4, 1);                                          /* IDOK */
}
static void w_SetRect(void) {
    uint32_t r = ARG(0);
    MEM32(r) = ARG(1); MEM32(r + 4) = ARG(2); MEM32(r + 8) = ARG(3); MEM32(r + 12) = ARG(4);
    STDCALL_RET(5, PORT_TRUE);
}

/* wsprintfA (__cdecl, nombre d'arguments variable) : les formats simples du jeu. */
static void w_wsprintfA(void) {
    char *out = S(ARG(0));
    const char *f = S(ARG(1));
    uint32_t argi = 2, n = 0;
    while (*f && n < 1023) {
        if (*f != '%') { out[n++] = *f++; continue; }
        char spec[32];
        int k = 0;
        spec[k++] = *f++;
        while (*f && strchr("-+ #0123456789.l", *f) && k < 28) spec[k++] = *f++;
        char conv = *f ? *f++ : 0;
        if (conv == '%') { out[n++] = '%'; continue; }
        spec[k++] = conv;
        spec[k] = 0;
        char tmp[512];
        uint32_t v = ARG(argi++);
        if (conv == 's') snprintf(tmp, sizeof tmp, spec, v ? S(v) : "(null)");
        else snprintf(tmp, sizeof tmp, spec, v);
        for (char *t = tmp; *t && n < 1023; t++) out[n++] = *t;
    }
    out[n] = 0;
    CDECL_RET(n);
}

/* ===================== Table ===================== */

#define E(n) { #n, w_##n }
const HostShim host_port_user32_shims[] = {
    E(RegisterClassExA), E(CreateWindowExA), E(DefWindowProcA), E(CallWindowProcA), E(SetWindowLongA),
    E(GetWindowLongA), E(GetClassLongA), E(ShowWindow), E(UpdateWindow), E(SetFocus), E(SetForegroundWindow),
    E(GetForegroundWindow), E(GetActiveWindow), E(IsIconic), E(FindWindowA), E(InvalidateRect), E(RedrawWindow),
    E(SetWindowPos), E(GetWindowRect), E(AdjustWindowRectEx), E(ScreenToClient), E(GetCursorPos),
    E(WindowFromPoint), E(SetCursor), E(ShowCursor), E(LoadIconA), E(LoadCursorA), E(BeginPaint), E(EndPaint),
    E(GetWindowThreadProcessId), E(AttachThreadInput),
    E(PeekMessageA), E(TranslateMessage), E(DispatchMessageA), E(PostMessageA), E(SendMessageA),
    E(PostQuitMessage), E(PostThreadMessageA), E(RegisterWindowMessageA), E(GetQueueStatus),
    E(MsgWaitForMultipleObjects),
    E(GetAsyncKeyState), E(GetKeyState), E(GetKeyboardState), E(GetKeyboardLayout),
    E(GetDC), E(ReleaseDC), E(GetDeviceCaps), E(EnumDisplaySettingsA), E(GetSystemMetrics),
    E(SystemParametersInfoA), E(RegisterHotKey), E(UnregisterHotKey), E(RegisterDeviceNotificationA),
    E(UnregisterDeviceNotification), E(MessageBoxA), E(SetRect), E(wsprintfA),
    E(GetMessageA), E(SetCursorPos), E(CreateCompatibleDC), E(CreateDIBSection), E(SelectObject), E(DeleteObject),
    E(DeleteDC), E(StretchDIBits), E(ImmGetContext), E(ImmAssociateContext),
    E(CreateFontIndirectA), E(GetTextExtentPoint32W), E(TextOutW), E(SetTextColor), E(SetBkColor), E(SetBkMode),
};
#undef E
const size_t host_port_user32_shim_count = sizeof host_port_user32_shims / sizeof host_port_user32_shims[0];

void host_port_user32_init(void) {
    s_lock = host_lock_create();
    s_trace = getenv("PES5_TRACE_MESSAGES") != NULL;
    s_defproc_synth = host_synth_for_name("DefWindowProcA");
}
