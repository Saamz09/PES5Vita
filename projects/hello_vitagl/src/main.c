// Projet test PS2VITA : vérifie que VitaSDK + vitaGL fonctionnent.
// Affiche un triangle coloré qui tourne. START pour quitter.

#include <vitaGL.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>

int main(void) {
	vglInit(0x800000);           // 8 Mo pour le pool de commandes "legacy" (glBegin/glEnd)
	vglWaitVblankStart(GL_TRUE); // V-Sync

	glClearColor(0.10f, 0.12f, 0.20f, 1.0f);

	// Projection orthographique au ratio de l'écran Vita (960x544)
	const float ratio = 960.0f / 544.0f;
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(-ratio, ratio, -1.0f, 1.0f, -1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);

	SceCtrlData pad;
	float angle = 0.0f;

	for (;;) {
		sceCtrlPeekBufferPositive(0, &pad, 1);
		if (pad.buttons & SCE_CTRL_START)
			break;

		glClear(GL_COLOR_BUFFER_BIT);
		glLoadIdentity();
		glRotatef(angle, 0.0f, 0.0f, 1.0f);

		glBegin(GL_TRIANGLES);
		glColor3f(1.0f, 0.25f, 0.25f); glVertex3f( 0.0f,  0.7f, 0.0f);
		glColor3f(0.25f, 1.0f, 0.25f); glVertex3f(-0.6f, -0.5f, 0.0f);
		glColor3f(0.25f, 0.45f, 1.0f); glVertex3f( 0.6f, -0.5f, 0.0f);
		glEnd();

		vglSwapBuffers(GL_FALSE);
		angle += 1.0f;
	}

	sceKernelExitProcess(0);
	return 0;
}
