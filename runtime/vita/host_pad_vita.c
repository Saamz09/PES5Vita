/* Manette de la Vita (sceCtrl) vue par host_pad.h, avec la disposition d'une manette
 * Xbox : croix = A, rond = B, carré = X, triangle = Y, L/R = LB/RB, Select = Back,
 * Start = Start, croix directionnelle, deux sticks. La Vita n'a pas de gâchettes L2/R2
 * (à placer plus tard sur la surface tactile arrière). */
#include "host.h"
#include "host_pad.h"

#include <psp2/ctrl.h>

void host_pad_init(void) { sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE); }
int host_pad_connected(int i) { return i == 0; }

static int16_t axis(unsigned char v, int invert) {
    int a = ((int)v - 128) * 256;
    if (invert) a = -a - 1;
    if (a > 32767) a = 32767;
    if (a < -32768) a = -32768;
    return (int16_t)a;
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
    return 1;
}
