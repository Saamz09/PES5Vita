/* Manettes sur PC : XInput (manettes Xbox et compatibles), chargé dynamiquement.
 *
 *   PES5_PAD="400:A,500:DOWN:10,..." : appuis scriptés sur la manette 0 pour les essais
 *       automatiques (image de début : bouton [: nombre d'images, 6 par défaut]).
 *       Noms : A B X Y LB RB BACK START LS RS UP DOWN LEFT RIGHT LT RT
 *              LSUP LSDOWN LSLEFT LSRIGHT RSUP RSDOWN RSLEFT RSRIGHT.
 *   PES5_PAD_FAKE=1 : la manette 0 existe même sans matériel (implicite avec PES5_PAD). */
#include "host.h"
#include "host_pad.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct {
    WORD wButtons;
    BYTE bLeftTrigger, bRightTrigger;
    SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY;
} XPad;
typedef struct { DWORD dwPacketNumber; XPad Gamepad; } XState;
typedef DWORD(WINAPI *XInputGetStateFn)(DWORD, XState *);

static XInputGetStateFn s_get;
static int s_fake;

typedef struct { uint32_t frame, len; uint16_t button; uint8_t special; } PadScript;
static PadScript s_script[64];
static int s_nscript;

uint32_t host_frame_count(void);

static int parse_button(const char *n, uint16_t *b, uint8_t *sp) {
    static const struct { const char *n; uint16_t b; uint8_t sp; } t[] = {
        {"A", PAD_A}, {"B", PAD_B}, {"X", PAD_X}, {"Y", PAD_Y}, {"LB", PAD_LB}, {"RB", PAD_RB},
        {"BACK", PAD_BACK}, {"START", PAD_START}, {"LS", PAD_LS}, {"RS", PAD_RS},
        {"UP", PAD_UP}, {"DOWN", PAD_DOWN}, {"LEFT", PAD_LEFT}, {"RIGHT", PAD_RIGHT},
        {"LT", 0, 1}, {"RT", 0, 2}, {"LSUP", 0, 3}, {"LSDOWN", 0, 4}, {"LSLEFT", 0, 5}, {"LSRIGHT", 0, 6},
        {"RSUP", 0, 7}, {"RSDOWN", 0, 8}, {"RSLEFT", 0, 9}, {"RSRIGHT", 0, 10},
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
        if (_stricmp(t[i].n, n) == 0) { *b = t[i].b; *sp = t[i].sp; return 1; }
    return 0;
}

void host_pad_init(void) {
    static const char *dlls[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
    for (size_t i = 0; i < sizeof dlls / sizeof dlls[0] && !s_get; i++) {
        HMODULE m = LoadLibraryA(dlls[i]);
        if (m) {
            s_get = (XInputGetStateFn)(void *)GetProcAddress(m, "XInputGetState");
            if (s_get) host_log("  manettes : %s", dlls[i]);
        }
    }
    if (!s_get) host_log("  manettes : XInput introuvable, pas de manette réelle");
    const char *env = getenv("PES5_PAD");
    s_fake = getenv("PES5_PAD_FAKE") != NULL || env != NULL;
    for (const char *p = env; p && *p && s_nscript < 64;) {
        char item[64];
        size_t n = strcspn(p, ",");
        snprintf(item, sizeof item, "%.*s", (int)(n < 63 ? n : 63), p);
        p += n + (p[n] == ',');
        char *c1 = strchr(item, ':');
        if (!c1) continue;
        *c1++ = 0;
        char *c2 = strchr(c1, ':');
        if (c2) *c2++ = 0;
        PadScript *s = &s_script[s_nscript];
        if (!parse_button(c1, &s->button, &s->special)) { host_log("  PES5_PAD : bouton inconnu « %s »", c1); continue; }
        s->frame = (uint32_t)strtoul(item, NULL, 10);
        s->len = c2 ? (uint32_t)strtoul(c2, NULL, 10) : 6;
        s_nscript++;
    }
    if (s_fake) host_log("  manettes : manette 0 simulée (%d appui(s) scripté(s))", s_nscript);
    for (int i = 0; i < HOST_PAD_MAX; i++)
        if (host_pad_connected(i)) host_log("  manette %d branchée", i);
}

int host_pad_connected(int i) {
    XState st;
    if (i == 0 && s_fake) return 1;
    return s_get && i >= 0 && i < HOST_PAD_MAX && s_get((DWORD)i, &st) == ERROR_SUCCESS;
}

int host_pad_read(int i, HostPad *out) {
    memset(out, 0, sizeof *out);
    XState st;
    int ok = 0;
    /* Un essai scripté ne doit rien recevoir de la vraie manette. */
    if (!(i == 0 && s_nscript) && s_get && i >= 0 && i < HOST_PAD_MAX && s_get((DWORD)i, &st) == ERROR_SUCCESS) {
        out->buttons = st.Gamepad.wButtons;
        out->lt = st.Gamepad.bLeftTrigger;
        out->rt = st.Gamepad.bRightTrigger;
        out->lx = st.Gamepad.sThumbLX;
        out->ly = st.Gamepad.sThumbLY;
        out->rx = st.Gamepad.sThumbRX;
        out->ry = st.Gamepad.sThumbRY;
        ok = 1;
    }
    if (i == 0 && s_fake) {
        ok = 1;
        uint32_t frame = host_frame_count();
        for (int k = 0; k < s_nscript; k++) {
            const PadScript *s = &s_script[k];
            if (frame < s->frame || frame >= s->frame + s->len) continue;
            if (frame == s->frame) host_log("  manette scriptée : appui %d (image %u)", k, frame);
            out->buttons |= s->button;
            switch (s->special) {
            case 1: out->lt = 255; break;
            case 2: out->rt = 255; break;
            case 3: out->ly = 32767; break;
            case 4: out->ly = -32768; break;
            case 5: out->lx = -32768; break;
            case 6: out->lx = 32767; break;
            case 7: out->ry = 32767; break;
            case 8: out->ry = -32768; break;
            case 9: out->rx = -32768; break;
            case 10: out->rx = 32767; break;
            }
        }
    }
    return ok;
}
