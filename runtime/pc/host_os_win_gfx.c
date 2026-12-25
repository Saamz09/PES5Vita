/* Affichage de pes5_port.exe : une vraie fenêtre Windows de 960x544 (la taille de
 * l'écran de la Vita) avec un contexte OpenGL, pour mettre au point le périphérique
 * Direct3D 8 de la couche portable sans la console. Les fonctions OpenGL postérieures
 * à la version 1.1 sont chargées ici (wglGetProcAddress). */
#include "host_os.h"
#include "host_gl.h"

#include <stdlib.h>

#define HOST_GL_DEF(ret, name, args) ret(APIENTRY *host_##name) args;
HOST_GL_FUNCS(HOST_GL_DEF)
#undef HOST_GL_DEF

#define SCREEN_W 960
#define SCREEN_H 544

static HWND s_wnd;
static HDC s_dc;

static LRESULT CALLBACK wnd_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_CLOSE) { fflush(stdout); ExitProcess(0); }
    return DefWindowProcA(h, m, w, l);
}

int host_os_gfx_init(int *screen_w, int *screen_h) {
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = "PES5PortageVita";
    RegisterClassA(&wc);
    RECT r = {0, 0, SCREEN_W, SCREEN_H};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    s_wnd = CreateWindowA(wc.lpszClassName, "PES 5 - couche portable (écran de la Vita, 960x544)",
                          WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, r.right - r.left, r.bottom - r.top,
                          NULL, NULL, wc.hInstance, NULL);
    if (!s_wnd) return -1;
    s_dc = GetDC(s_wnd);
    PIXELFORMATDESCRIPTOR pfd = {0};
    pfd.nSize = sizeof pfd;
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cAlphaBits = 8;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    int pf = ChoosePixelFormat(s_dc, &pfd);
    if (!pf || !SetPixelFormat(s_dc, pf, &pfd)) return -2;
    HGLRC rc = wglCreateContext(s_dc);
    if (!rc || !wglMakeCurrent(s_dc, rc)) return -3;
#define HOST_GL_LOAD(ret, name, args) \
    host_##name = (ret(APIENTRY *) args)(void *)wglGetProcAddress(#name); \
    if (!host_##name) { fprintf(stdout, "OpenGL : fonction %s absente\n", #name); return -4; }
    HOST_GL_FUNCS(HOST_GL_LOAD)
#undef HOST_GL_LOAD
    fprintf(stdout, "OpenGL du PC : %s / %s / %s\n", glGetString(GL_VENDOR), glGetString(GL_RENDERER), glGetString(GL_VERSION));
    *screen_w = SCREEN_W;
    *screen_h = SCREEN_H;
    return 0;
}

/* Clavier du PC pour la couche portable : la fenêtre OpenGL doit avoir le premier plan. */
int host_os_has_focus(void) { return s_wnd && GetForegroundWindow() == s_wnd; }
void host_os_stack_report(void) {}
int host_os_key_down(uint32_t dik) {
    UINT scan = dik < 0x80 ? dik : (0xE000u | (dik & 0x7Fu));
    UINT vk = MapVirtualKeyA(scan, MAPVK_VSC_TO_VK_EX);
    return vk && (GetAsyncKeyState((int)vk) & 0x8000) != 0;
}
void host_os_key_name(uint32_t dik, char *out, uint32_t size) {
    LONG lp = (LONG)(((dik & 0x7Fu) << 16) | (dik >= 0x80 ? (1u << 24) : 0u));
    if (GetKeyNameTextA(lp, out, (int)size) <= 0) snprintf(out, size, "Touche 0x%02X", dik);
}

int host_os_pointer(float *u, float *v, uint32_t *buttons) {
    POINT p;
    if (!host_os_has_focus() || !GetCursorPos(&p) || !ScreenToClient(s_wnd, &p)) return 0;
    if (p.x < 0 || p.y < 0 || p.x >= SCREEN_W || p.y >= SCREEN_H) return 0;
    *u = (float)p.x / SCREEN_W;
    *v = (float)p.y / SCREEN_H;
    static const int vk[3] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON};
    *buttons = 0;
    for (int k = 0; k < 3; k++) if (GetAsyncKeyState(vk[k]) & 0x8000) *buttons |= 1u << k;
    return 1;
}

/* La fenêtre appartient au thread qui l'a créée (celui d'OpenGL) : c'est lui qui en
 * traite les messages. */
void host_os_gfx_idle(void) {
    MSG m;
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
}

void host_os_gfx_swap(void) {
    SwapBuffers(s_dc);
    host_os_gfx_idle();
}
