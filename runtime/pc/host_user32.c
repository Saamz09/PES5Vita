/* user32 / gdi32 vus par le code traduit : fenêtre, messages, écran, clavier.
 *
 * Procédure de fenêtre : le jeu enregistre une classe dont lpfnWndProc est une
 * fonction *du jeu*. On enregistre à la place une vraie classe Windows dont la
 * procédure est host_wndproc ; celle-ci retrouve la procédure du jeu (par fenêtre
 * ou par classe) et l'appelle via host_call_guest.
 *
 * Messages à pointeur : lParam pointe vers une structure de l'hôte, que le code du
 * jeu ne peut pas lire. Pour les messages connus, la structure est recopiée dans la
 * mémoire du jeu avant l'appel, puis recopiée en retour. DefWindowProcA fait la
 * conversion inverse quand le jeu lui renvoie le message.
 *
 * Rien ici ne modifie durablement le système : raccourcis globaux, réglages
 * SystemParametersInfo en écriture et boîtes de message sont simulés. */
#include "host.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define S(p) ((char *)G2H_OR_NULL(p))

/* ===================== Procédures de fenêtre du jeu ===================== */

#define MAX_CLASSES 16
#define MAX_WINDOWS 32
static struct { char name[64]; uint32_t proc; } s_class[MAX_CLASSES];
static int s_nclass;
static struct { HWND hwnd; uint32_t proc; } s_win[MAX_WINDOWS];
static int s_nwin;

static uint32_t class_proc(const char *name) {
    for (int i = 0; i < s_nclass; i++)
        if (lstrcmpiA(s_class[i].name, name) == 0) return s_class[i].proc;
    return 0;
}

static uint32_t guest_proc_for(HWND h) {
    for (int i = 0; i < s_nwin; i++)
        if (s_win[i].hwnd == h) return s_win[i].proc;
    char name[64];
    if (GetClassNameA(h, name, sizeof name)) return class_proc(name);
    return 0;
}

static void set_window_proc(HWND h, uint32_t proc) {
    for (int i = 0; i < s_nwin; i++)
        if (s_win[i].hwnd == h) { s_win[i].proc = proc; return; }
    if (s_nwin < MAX_WINDOWS) { s_win[s_nwin].hwnd = h; s_win[s_nwin].proc = proc; s_nwin++; }
}

/* Copie d'une structure de l'hôte vers la mémoire du jeu. */
static uint32_t to_guest(const void *src, uint32_t size) {
    uint32_t g = host_alloc(size, 1);
    memcpy(G2H(g), src, size);
    return g;
}

static int s_trace_msgs;

/* Compteurs de diagnostic des entrées côté user32. */
static volatile LONG s_n_async, s_n_keystate, s_n_kbstate, s_n_keymsg;

void host_user32_input_report(void) {
    host_log("  [entrées] user32 : GetAsyncKeyState %ld, GetKeyState %ld, GetKeyboardState %ld, "
             "messages clavier reçus par le jeu %ld", s_n_async, s_n_keystate, s_n_kbstate, s_n_keymsg);
}

static LRESULT CALLBACK host_wndproc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    uint32_t proc = guest_proc_for(h);
    if (!proc) return DefWindowProcA(h, m, wp, lp);
    if (s_trace_msgs) host_log("  [message 0x%04X wp=%08lX lp=%08lX]", m, (unsigned long)wp, (unsigned long)lp);
    if (m >= WM_KEYFIRST && m <= WM_KEYLAST) InterlockedIncrement(&s_n_keymsg);

    uint32_t glp = (uint32_t)lp, extra = 0, extra2 = 0;
    switch (m) {
    case WM_NCCREATE:
    case WM_CREATE: {
        CREATESTRUCTA cs = *(CREATESTRUCTA *)lp;
        cs.hInstance = (HINSTANCE)(uintptr_t)GUEST_IMAGE_BASE;
        cs.lpszName = (LPCSTR)(uintptr_t)(cs.lpszName ? host_strdup(cs.lpszName) : 0);
        cs.lpszClass = (LPCSTR)(uintptr_t)((uintptr_t)cs.lpszClass > 0xFFFF ? host_strdup(cs.lpszClass)
                                                                              : (uint32_t)(uintptr_t)cs.lpszClass);
        glp = to_guest(&cs, sizeof cs);
        break;
    }
    case WM_GETMINMAXINFO: glp = to_guest((void *)lp, sizeof(MINMAXINFO)); break;
    case WM_WINDOWPOSCHANGING:
    case WM_WINDOWPOSCHANGED: glp = to_guest((void *)lp, sizeof(WINDOWPOS)); break;
    case WM_STYLECHANGING:
    case WM_STYLECHANGED: glp = to_guest((void *)lp, sizeof(STYLESTRUCT)); break;
    case WM_SIZING:
    case WM_MOVING: glp = to_guest((void *)lp, sizeof(RECT)); break;
    case WM_SETTEXT: glp = lp ? host_strdup((const char *)lp) : 0; break;
    case WM_NCCALCSIZE:
        if (wp) {
            NCCALCSIZE_PARAMS p = *(NCCALCSIZE_PARAMS *)lp;
            extra = to_guest(p.lppos, sizeof(WINDOWPOS));
            p.lppos = (PWINDOWPOS)(uintptr_t)extra;
            glp = to_guest(&p, sizeof p);
        } else {
            glp = to_guest((void *)lp, sizeof(RECT));
        }
        break;
    case WM_GETTEXT:
        extra2 = (uint32_t)wp;
        glp = host_alloc(extra2 + 1u, 1);
        break;
    default: break;
    }

    uint32_t args[4] = { (uint32_t)(uintptr_t)h, m, (uint32_t)wp, glp };
    LRESULT r = (LRESULT)host_call_guest(proc, 4, args);

    switch (m) {   /* recopie en retour des structures modifiables */
    case WM_GETMINMAXINFO: memcpy((void *)lp, G2H(glp), sizeof(MINMAXINFO)); break;
    case WM_WINDOWPOSCHANGING: memcpy((void *)lp, G2H(glp), sizeof(WINDOWPOS)); break;
    case WM_STYLECHANGING: memcpy((void *)lp, G2H(glp), sizeof(STYLESTRUCT)); break;
    case WM_SIZING:
    case WM_MOVING: memcpy((void *)lp, G2H(glp), sizeof(RECT)); break;
    case WM_NCCALCSIZE:
        if (wp) {
            NCCALCSIZE_PARAMS *hp = (NCCALCSIZE_PARAMS *)lp;
            memcpy(hp->rgrc, G2H(glp), sizeof hp->rgrc);
            memcpy(hp->lppos, G2H(extra), sizeof(WINDOWPOS));
        } else {
            memcpy((void *)lp, G2H(glp), sizeof(RECT));
        }
        break;
    case WM_GETTEXT:
        if (extra2) { memcpy((void *)lp, G2H(glp), extra2); ((char *)lp)[extra2 - 1] = 0; }
        break;
    default: break;
    }
    if (glp != (uint32_t)lp && m != WM_SETTEXT) host_free(glp);
    if (extra) host_free(extra);
    return r;
}

/* DefWindowProcA appelé par le jeu : convertit les pointeurs du jeu en pointeurs hôte. */
static LRESULT def_proc_from_guest(HWND h, UINT m, uint32_t wp, uint32_t lp) {
    switch (m) {
    case WM_NCCREATE:
    case WM_CREATE: {
        CREATESTRUCTA cs = *(CREATESTRUCTA *)G2H(lp);
        cs.lpszName = cs.lpszName ? (LPCSTR)G2H((uint32_t)(uintptr_t)cs.lpszName) : NULL;
        if ((uintptr_t)cs.lpszClass > 0xFFFF) cs.lpszClass = (LPCSTR)G2H((uint32_t)(uintptr_t)cs.lpszClass);
        cs.hInstance = GetModuleHandleA(NULL);
        return DefWindowProcA(h, m, wp, (LPARAM)&cs);
    }
    case WM_NCCALCSIZE:
        if (wp) {
            NCCALCSIZE_PARAMS *gp = (NCCALCSIZE_PARAMS *)G2H(lp);
            NCCALCSIZE_PARAMS p = *gp;
            p.lppos = (PWINDOWPOS)G2H((uint32_t)(uintptr_t)gp->lppos);
            LRESULT r = DefWindowProcA(h, m, wp, (LPARAM)&p);
            memcpy(gp->rgrc, p.rgrc, sizeof p.rgrc);
            return r;
        }
        return DefWindowProcA(h, m, wp, (LPARAM)G2H(lp));
    case WM_GETMINMAXINFO: case WM_WINDOWPOSCHANGING: case WM_WINDOWPOSCHANGED:
    case WM_STYLECHANGING: case WM_STYLECHANGED: case WM_SIZING: case WM_MOVING:
    case WM_SETTEXT: case WM_GETTEXT:
        return DefWindowProcA(h, m, wp, lp ? (LPARAM)G2H(lp) : 0);
    default:
        return DefWindowProcA(h, m, wp, (LPARAM)lp);
    }
}

/* ===================== Classes et fenêtres ===================== */

static void w_RegisterClassExA(void) {
    const WNDCLASSEXA *g = (const WNDCLASSEXA *)G2H(ARG(0));
    WNDCLASSEXA wc = *g;
    const char *name = (uintptr_t)g->lpszClassName > 0xFFFF ? (const char *)G2H((uint32_t)(uintptr_t)g->lpszClassName) : "?";
    if (s_nclass < MAX_CLASSES) {
        snprintf(s_class[s_nclass].name, sizeof s_class[0].name, "%s", name);
        s_class[s_nclass].proc = (uint32_t)(uintptr_t)g->lpfnWndProc;
        s_nclass++;
    }
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = host_wndproc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = name;
    wc.lpszMenuName = NULL;
    ATOM a = RegisterClassExA(&wc);
    host_log("  RegisterClassExA(\"%s\", procédure du jeu 0x%08X) -> atome %u", name,
             (uint32_t)(uintptr_t)g->lpfnWndProc, a);
    STDCALL_RET(1, a);
}

static void w_CreateWindowExA(void) {
    const char *cls = ARG(1) > 0xFFFF ? S(ARG(1)) : (const char *)(uintptr_t)ARG(1);
    const char *title = S(ARG(2));
    host_log("  CreateWindowExA(classe \"%s\", titre \"%s\", style 0x%08X, %dx%d en %d,%d)",
             ARG(1) > 0xFFFF ? cls : "(atome)", title ? title : "", ARG(3), (int)ARG(6), (int)ARG(7),
             (int)ARG(4), (int)ARG(5));
    HWND h = CreateWindowExA(ARG(0), cls, title, ARG(3), (int)ARG(4), (int)ARG(5), (int)ARG(6), (int)ARG(7),
                             (HWND)(uintptr_t)ARG(8), (HMENU)(uintptr_t)ARG(9), GetModuleHandleA(NULL),
                             (LPVOID)(uintptr_t)ARG(11));
    host_log("  CreateWindowExA -> fenêtre %p (erreur %lu)", (void *)h, h ? 0ul : GetLastError());
    STDCALL_RET(12, (uint32_t)(uintptr_t)h);
}

static void w_DefWindowProcA(void) {
    STDCALL_RET(4, def_proc_from_guest((HWND)(uintptr_t)ARG(0), ARG(1), ARG(2), ARG(3)));
}

static void w_CallWindowProcA(void) {
    uint32_t prev = ARG(0);
    uint32_t args[4] = { ARG(1), ARG(2), ARG(3), ARG(4) };
    LRESULT r;
    if (prev >= g_xbox_code_lo && prev < g_xbox_code_hi) r = (LRESULT)host_call_guest(prev, 4, args);
    else r = def_proc_from_guest((HWND)(uintptr_t)args[0], args[1], args[2], args[3]);
    STDCALL_RET(5, r);
}

static void w_SetWindowLongA(void) {
    HWND h = (HWND)(uintptr_t)ARG(0);
    int idx = (int)ARG(1);
    uint32_t v = ARG(2);
    if (idx == GWL_WNDPROC) {
        uint32_t old = guest_proc_for(h);
        set_window_proc(h, v);
        host_log("  SetWindowLongA(GWL_WNDPROC) : procédure du jeu 0x%08X", v);
        STDCALL_RET(3, old);
        return;
    }
    STDCALL_RET(3, (uint32_t)SetWindowLongA(h, idx, (LONG)v));
}

static void w_GetWindowLongA(void) {
    HWND h = (HWND)(uintptr_t)ARG(0);
    int idx = (int)ARG(1);
    if (idx == GWL_WNDPROC) { STDCALL_RET(2, guest_proc_for(h)); return; }
    if (idx == GWL_HINSTANCE) { STDCALL_RET(2, GUEST_IMAGE_BASE); return; }
    STDCALL_RET(2, (uint32_t)GetWindowLongA(h, idx));
}

static void w_GetClassLongA(void) {
    HWND h = (HWND)(uintptr_t)ARG(0);
    int idx = (int)ARG(1);
    if (idx == GCL_WNDPROC) { STDCALL_RET(2, guest_proc_for(h)); return; }
    STDCALL_RET(2, (uint32_t)GetClassLongA(h, idx));
}

#define HW(n) ((HWND)(uintptr_t)ARG(n))
static void w_ShowWindow(void) { STDCALL_RET(2, ShowWindow(HW(0), (int)ARG(1))); }
static void w_UpdateWindow(void) { STDCALL_RET(1, UpdateWindow(HW(0))); }
static void w_SetFocus(void) { STDCALL_RET(1, (uint32_t)(uintptr_t)SetFocus(HW(0))); }
static void w_SetForegroundWindow(void) { STDCALL_RET(1, SetForegroundWindow(HW(0))); }
static void w_GetForegroundWindow(void) { STDCALL_RET(0, (uint32_t)(uintptr_t)GetForegroundWindow()); }
static void w_GetActiveWindow(void) { STDCALL_RET(0, (uint32_t)(uintptr_t)GetActiveWindow()); }
static void w_IsIconic(void) { STDCALL_RET(1, IsIconic(HW(0))); }
static void w_FindWindowA(void) { STDCALL_RET(2, (uint32_t)(uintptr_t)FindWindowA(S(ARG(0)), S(ARG(1)))); }
static void w_InvalidateRect(void) { STDCALL_RET(3, InvalidateRect(HW(0), (const RECT *)G2H_OR_NULL(ARG(1)), (BOOL)ARG(2))); }
static void w_RedrawWindow(void) {
    STDCALL_RET(4, RedrawWindow(HW(0), (const RECT *)G2H_OR_NULL(ARG(1)), (HRGN)(uintptr_t)ARG(2), ARG(3)));
}
static void w_SetWindowPos(void) {
    STDCALL_RET(7, SetWindowPos(HW(0), HW(1), (int)ARG(2), (int)ARG(3), (int)ARG(4), (int)ARG(5), ARG(6)));
}
static void w_GetWindowRect(void) { STDCALL_RET(2, GetWindowRect(HW(0), (LPRECT)G2H(ARG(1)))); }
static void w_AdjustWindowRectEx(void) {
    STDCALL_RET(4, AdjustWindowRectEx((LPRECT)G2H(ARG(0)), ARG(1), (BOOL)ARG(2), ARG(3)));
}
static void w_ScreenToClient(void) { STDCALL_RET(2, ScreenToClient(HW(0), (LPPOINT)G2H(ARG(1)))); }
static void w_GetCursorPos(void) { STDCALL_RET(1, GetCursorPos((LPPOINT)G2H(ARG(0)))); }
static void w_WindowFromPoint(void) {
    POINT pt = { (LONG)ARG(0), (LONG)ARG(1) };
    STDCALL_RET(2, (uint32_t)(uintptr_t)WindowFromPoint(pt));
}
static void w_SetCursor(void) { STDCALL_RET(1, (uint32_t)(uintptr_t)SetCursor((HCURSOR)(uintptr_t)ARG(0))); }
static void w_ShowCursor(void) { STDCALL_RET(1, (uint32_t)ShowCursor((BOOL)ARG(0))); }
static void w_LoadIconA(void) { STDCALL_RET(2, (uint32_t)(uintptr_t)LoadIconA(NULL, IDI_APPLICATION)); }
static void w_LoadCursorA(void) {
    HCURSOR c = ARG(0) == 0 ? LoadCursorA(NULL, (LPCSTR)(uintptr_t)ARG(1)) : NULL;
    STDCALL_RET(2, (uint32_t)(uintptr_t)(c ? c : LoadCursorA(NULL, IDC_ARROW)));
}
static void w_BeginPaint(void) { STDCALL_RET(2, (uint32_t)(uintptr_t)BeginPaint(HW(0), (LPPAINTSTRUCT)G2H(ARG(1)))); }
static void w_EndPaint(void) { STDCALL_RET(2, EndPaint(HW(0), (const PAINTSTRUCT *)G2H(ARG(1)))); }
static void w_GetWindowThreadProcessId(void) {
    STDCALL_RET(2, GetWindowThreadProcessId(HW(0), (LPDWORD)G2H_OR_NULL(ARG(1))));
}
static void w_AttachThreadInput(void) { STDCALL_RET(3, TRUE); }

/* ===================== Messages ===================== */

static void w_PeekMessageA(void) {
    STDCALL_RET(5, PeekMessageA((LPMSG)G2H(ARG(0)), HW(1), ARG(2), ARG(3), ARG(4)));
}
static void w_TranslateMessage(void) { STDCALL_RET(1, TranslateMessage((const MSG *)G2H(ARG(0)))); }
static void w_DispatchMessageA(void) { STDCALL_RET(1, (uint32_t)DispatchMessageA((const MSG *)G2H(ARG(0)))); }
static void w_PostMessageA(void) { STDCALL_RET(4, PostMessageA(HW(0), ARG(1), ARG(2), ARG(3))); }
static void w_SendMessageA(void) { STDCALL_RET(4, (uint32_t)SendMessageA(HW(0), ARG(1), ARG(2), ARG(3))); }
static void w_PostQuitMessage(void) { PostQuitMessage((int)ARG(0)); STDCALL_RET(1, 0); }
static void w_PostThreadMessageA(void) { STDCALL_RET(4, PostThreadMessageA(ARG(0), ARG(1), ARG(2), ARG(3))); }
static void w_RegisterWindowMessageA(void) { STDCALL_RET(1, RegisterWindowMessageA(S(ARG(0)))); }
static void w_GetQueueStatus(void) { STDCALL_RET(1, GetQueueStatus(ARG(0))); }
static void w_MsgWaitForMultipleObjects(void) {
    STDCALL_RET(5, MsgWaitForMultipleObjects(ARG(0), (const HANDLE *)G2H_OR_NULL(ARG(1)), (BOOL)ARG(2), ARG(3), ARG(4)));
}

/* ===================== Clavier ===================== */

static void w_GetAsyncKeyState(void) { InterlockedIncrement(&s_n_async); STDCALL_RET(1, (uint16_t)GetAsyncKeyState((int)ARG(0))); }
static void w_GetKeyState(void) {
    static uint8_t seen[256];
    uint32_t vk = ARG(0) & 0xFF;
    if (!seen[vk]) {
        seen[vk] = 1;
        host_log("  GetKeyState(touche virtuelle 0x%02X) appelé depuis le thread hôte %lu", vk, GetCurrentThreadId());
    }
    InterlockedIncrement(&s_n_keystate);
    STDCALL_RET(1, (uint16_t)GetKeyState((int)ARG(0)));
}
static void w_GetKeyboardState(void) { InterlockedIncrement(&s_n_kbstate); STDCALL_RET(1, GetKeyboardState((PBYTE)G2H(ARG(0)))); }
static void w_GetKeyboardLayout(void) { STDCALL_RET(1, (uint32_t)(uintptr_t)GetKeyboardLayout(ARG(0))); }

/* ===================== Écran et système ===================== */

static void w_GetDC(void) { STDCALL_RET(1, (uint32_t)(uintptr_t)GetDC(HW(0))); }
static void w_ReleaseDC(void) { STDCALL_RET(2, ReleaseDC(HW(0), (HDC)(uintptr_t)ARG(1))); }
static void w_GetDeviceCaps(void) { STDCALL_RET(2, (uint32_t)GetDeviceCaps((HDC)(uintptr_t)ARG(0), (int)ARG(1))); }
static void w_EnumDisplaySettingsA(void) {
    STDCALL_RET(3, EnumDisplaySettingsA(S(ARG(0)), ARG(1), (DEVMODEA *)G2H(ARG(2))));
}
static void w_GetSystemMetrics(void) { STDCALL_RET(1, (uint32_t)GetSystemMetrics((int)ARG(0))); }
static void w_SystemParametersInfoA(void) {
    uint32_t action = ARG(0), pv = ARG(2), winini = ARG(3);
    /* Les réglages « SET » (écran de veille, touches rémanentes…) modifieraient le
     * système : on fait comme s'ils avaient réussi, sans rien changer. */
    int is_set = winini != 0 || action == SPI_SETSCREENSAVEACTIVE || action == SPI_SETSTICKYKEYS ||
                 action == SPI_SETTOGGLEKEYS || action == SPI_SETFILTERKEYS ||
                 action == SPI_SETLOWPOWERACTIVE || action == SPI_SETPOWEROFFACTIVE;
    if (is_set) { host_log("  SystemParametersInfoA(0x%X) : réglage ignoré", action); STDCALL_RET(4, TRUE); return; }
    STDCALL_RET(4, SystemParametersInfoA(action, ARG(1), G2H_OR_NULL(pv), 0));
}
static void w_RegisterHotKey(void) { host_log("  RegisterHotKey : ignoré"); STDCALL_RET(4, TRUE); }
static void w_UnregisterHotKey(void) { STDCALL_RET(2, TRUE); }
static void w_RegisterDeviceNotificationA(void) { STDCALL_RET(3, 0x0F100000u); }
static void w_UnregisterDeviceNotification(void) { STDCALL_RET(1, TRUE); }
static void w_MessageBoxA(void) {
    host_log("  MessageBoxA(\"%s\", \"%s\") -> IDOK (non affichée)", ARG(2) ? S(ARG(2)) : "", ARG(1) ? S(ARG(1)) : "");
    STDCALL_RET(4, IDOK);
}
static void w_SetRect(void) {
    uint32_t r = ARG(0);
    MEM32(r) = ARG(1); MEM32(r + 4) = ARG(2); MEM32(r + 8) = ARG(3); MEM32(r + 12) = ARG(4);
    STDCALL_RET(5, TRUE);
}

/* wsprintfA (__cdecl, nombre d'arguments variable) : mini formateur. */
static void w_wsprintfA(void) {
    char *out = S(ARG(0));
    const char *f = S(ARG(1));
    uint32_t argi = 2, n = 0;
    while (*f && n < 1023) {
        if (*f != '%') { out[n++] = *f++; continue; }
        char spec[32]; int k = 0;
        spec[k++] = *f++;
        while (*f && strchr("-+ #0123456789.l", *f) && k < 28) spec[k++] = *f++;
        char conv = *f ? *f++ : 0;
        if (conv == '%') { out[n++] = '%'; continue; }
        spec[k++] = conv; spec[k] = 0;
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
const HostShim host_user32_shims[] = {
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
};
#undef E
const size_t host_user32_shim_count = sizeof host_user32_shims / sizeof host_user32_shims[0];

void host_user32_init(void) { s_trace_msgs = getenv("PES5_TRACE_MESSAGES") != NULL; }
