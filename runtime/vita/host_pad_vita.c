/* Manette de la Vita (sceCtrl et surfaces tactiles) vue par host_pad.h, avec la disposition
 * d'une manette Xbox : croix = A, rond = B, carré = X, triangle = Y, L/R = LB/RB,
 * Select = Back, Start = Start, croix directionnelle, deux sticks.
 *
 * La Vita n'a ni gâchettes L2/R2 ni clics de sticks L3/R3. settings.dat les associe aux
 * gâchettes (axe Z) et aux clics des sticks (host_settings_dat.h) ; ils viennent ici :
 *   - L2 / R2 : surface tactile arrière, moitié gauche / moitié droite ;
 *   - L3 / R3 : coins bas de l'écran tactile, à gauche / à droite (zones de 15 % de la
 *     largeur et 25 % de la hauteur, loin du jeu).
 * Le reste de l'écran tactile sert de souris (host_os_pointer), pour les écrans qui en demandent une.
 * Le fichier ux0:data/pes5/tactile_arriere_off.txt (contenu sans importance) coupe la
 * surface arrière, si elle se déclenche en tenant la console. Le journal note la première
 * utilisation de chacune de ces quatre commandes. */
#include "host.h"
#include "host_os.h"
#include "host_pad.h"

#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/io/stat.h>

static SceTouchPanelInfo s_back, s_front;
static int s_back_on = 1;

void host_pad_init(void) {
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
    sceTouchGetPanelInfo(SCE_TOUCH_PORT_FRONT, &s_front);
    sceTouchGetPanelInfo(SCE_TOUCH_PORT_BACK, &s_back);
    char path[256];
    SceIoStat st;
    host_os_data_path("tactile_arriere_off.txt", path, sizeof path);
    s_back_on = sceIoGetstat(path, &st) < 0;
    host_log("Manette : L2/R2 = %s, L3/R3 = coins bas de l'écran tactile",
             s_back_on ? "surface arrière (moitié gauche / droite)" : "désactivées (tactile_arriere_off.txt)");
}
int host_pad_connected(int i) { return i == 0; }

static int16_t axis(unsigned char v, int invert) {
    int a = ((int)v - 128) * 256;
    if (invert) a = -a - 1;
    if (a > 32767) a = 32767;
    if (a < -32768) a = -32768;
    return (int16_t)a;
}

/* Position relative (0..1) d'un point dans la zone active d'une surface. */
static float rel(int v, int lo, int hi) { return hi > lo ? (float)(v - lo) / (float)(hi - lo) : 0.5f; }

static void first_use(int k) {
    static int seen[4];
    static const char *name[4] = {"L2 (surface arrière, à gauche)", "R2 (surface arrière, à droite)",
                                  "L3 (coin bas gauche de l'écran)", "R3 (coin bas droit de l'écran)"};
    if (!seen[k]) { seen[k] = 1; host_log("Manette : première utilisation de %s", name[k]); }
}

/* Point touché sur l'écran : 0 à 1, et coin bas gauche (1) ou droit (2), réservés à L3 et R3. */
static int ecran(const SceTouchReport *r, float *x, float *y) {
    *x = rel(r->x, s_front.minAaX, s_front.maxAaX);
    *y = rel(r->y, s_front.minAaY, s_front.maxAaY);
    return *y < 0.75f ? 0 : *x < 0.15f ? 1 : *x > 0.85f ? 2 : 0;
}

/* Le doigt sur l'écran est la souris du jeu, bouton gauche enfoncé. */
int host_os_pointer(float *u, float *v, uint32_t *buttons) {
    SceTouchData t;
    *buttons = 0;
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) <= 0) return 0;
    for (uint32_t k = 0; k < t.reportNum && k < SCE_TOUCH_MAX_REPORT; k++)
        if (ecran(&t.report[k], u, v) == 0) { *buttons = 1; return 1; }
    return 0;
}

int host_pad_read(int i, HostPad *out) {
    memset(out, 0, sizeof *out);
    if (i != 0) return 0;
    SceCtrlData c;
    if (sceCtrlPeekBufferPositive(0, &c, 1) < 0) return 0;
    static const struct { uint32_t vita; uint16_t pad; } map[] = {
        {SCE_CTRL_CROSS, PAD_A}, {SCE_CTRL_CIRCLE, PAD_B}, {SCE_CTRL_SQUARE, PAD_X}, {SCE_CTRL_TRIANGLE, PAD_Y},
        {SCE_CTRL_LTRIGGER, PAD_LB}, {SCE_CTRL_RTRIGGER, PAD_RB}, {SCE_CTRL_SELECT, PAD_BACK},
        {SCE_CTRL_START, PAD_START}, {SCE_CTRL_UP, PAD_UP}, {SCE_CTRL_DOWN, PAD_DOWN}, {SCE_CTRL_LEFT, PAD_LEFT},
        {SCE_CTRL_RIGHT, PAD_RIGHT},
    };
    for (size_t k = 0; k < sizeof map / sizeof map[0]; k++) if (c.buttons & map[k].vita) out->buttons |= map[k].pad;
    out->lx = axis(c.lx, 0);
    out->ly = axis(c.ly, 1);                                    /* XInput : vers le haut = positif */
    out->rx = axis(c.rx, 0);
    out->ry = axis(c.ry, 1);

    SceTouchData t;
    int doigt = 0;
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) > 0) {
        for (uint32_t k = 0; k < t.reportNum && k < SCE_TOUCH_MAX_REPORT; k++) {
            float x, y;
            int c = ecran(&t.report[k], &x, &y);
            if (c == 0) doigt = 1;
            else if (c == 1) { out->buttons |= PAD_LS; first_use(2); }
            else { out->buttons |= PAD_RS; first_use(3); }
        }
    }
    /* Qui touche l'écran d'une main tient la console de l'autre, un doigt souvent posé derrière :
     * l'écran des touches y verrait L2 ou R2. La surface arrière attend d'avoir été relâchée. */
    static int arriere_attend;
    if (doigt) arriere_attend = 1;
    if (s_back_on && sceTouchPeek(SCE_TOUCH_PORT_BACK, &t, 1) > 0) {
        if (!doigt && t.reportNum == 0) arriere_attend = 0;
        for (uint32_t k = 0; !arriere_attend && k < t.reportNum && k < SCE_TOUCH_MAX_REPORT; k++) {
            if (rel(t.report[k].x, s_back.minAaX, s_back.maxAaX) < 0.5f) { out->lt = 255; first_use(0); }
            else { out->rt = 255; first_use(1); }
        }
    }
    return 1;
}
