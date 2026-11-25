/* settings.dat de PES5 (format et règles : host_settings_dat.h).
 *
 * Au lancement, on prépare la copie du bac à sable (le vrai fichier n'est jamais modifié) :
 * une entrée par manette virtuelle, avec la disposition d'une manette Xbox 360 vue par
 * DirectInput, et les ports : la première manette branchée devient le joueur 1 (port 0)
 * et le clavier le port suivant ; sans manette, le clavier reste le joueur 1.
 * PES5_PAD_PORTS=0 désactive tout cela. */
#include "host_settings_dat.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>

static int load(const char *path, uint8_t *d) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(d, 1, SETTINGS_SIZE, f);
    fclose(f);
    return n == SETTINGS_SIZE && settings_valid(d);
}

void host_pes5_settings_prepare(void) {
    const char *e = getenv("PES5_PAD_PORTS");
    if (e && strcmp(e, "0") == 0) return;
    char docs[MAX_PATH], real[MAX_PATH], sb[MAX_PATH];
    if (FAILED(SHGetFolderPathA(NULL, CSIDL_PERSONAL, NULL, 0, docs))) return;
    snprintf(real, MAX_PATH, "%s\\KONAMI\\Pro Evolution Soccer 5\\settings.dat", docs);
    host_sandbox_path(real, sb);

    uint8_t d[SETTINGS_SIZE];
    const char *from = "bac à sable";
    if (!load(sb, d)) {
        from = "fichier de l'utilisateur (copié)";
        if (!load(real, d)) { settings_defaults(d); from = "réglages par défaut"; }
    }

    int kb_port, nconn = settings_assign_ports(d, &kb_port);
    FILE *f = fopen(sb, "wb");
    if (!f) { host_log("  settings.dat : écriture impossible dans le bac à sable"); return; }
    fwrite(d, 1, SETTINGS_SIZE, f);
    fclose(f);
    host_log("  settings.dat préparé (%s) : %d manette(s) branchée(s), clavier = joueur %d", from, nconn, kb_port + 1);
}
