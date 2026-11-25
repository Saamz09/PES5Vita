/* pes5_port.exe : la couche Windows portable de la Vita (runtime/port), exécutée sur
 * PC avec le plan mémoire de la Vita, pour la mettre au point sans la console. Le code
 * du jeu est le même que pour pes5_pc.exe (lots compilés pour x86).
 * Voir runtime/pc/host_os_win.c pour les variables d'environnement. */
#include "host_port.h"

int main(void) {
    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
    return host_port_main();
}
