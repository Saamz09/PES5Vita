/* Programme hôte : charge PES5.exe dans la mémoire du jeu, prépare un thread x86
 * virtuel (pile, faux TEB), branche les imports, puis lance le point d'entrée traduit.
 *
 * Jalon 1 : le démarrage du runtime C de Visual C++ doit aller jusqu'à l'appel de
 * WinMain (0x00401010). host_winmain_hook l'intercepte et arrête le programme, sauf
 * si la variable d'environnement PES5_RUN_WINMAIN est définie.
 *
 * Usage : pes5_pc.exe [chemin\vers\PES5.exe] [dossier du jeu] */
#include "host.h"
#include "host_pad.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

void xbe_entry_point(void);
void sub_00401010(void);   /* le vrai WinMain traduit */

static void load_image(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) host_fatal("impossible d'ouvrir %s", path);
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *raw = malloc((size_t)size);
    if (!raw || fread(raw, 1, (size_t)size, f) != (size_t)size) host_fatal("lecture de %s impossible", path);
    fclose(f);

    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)raw;
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(raw + dos->e_lfanew);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.Machine != IMAGE_FILE_MACHINE_I386)
        host_fatal("%s n'est pas un exe Windows x86 32 bits", path);
    if (nt->OptionalHeader.ImageBase != GUEST_IMAGE_BASE)
        host_fatal("ImageBase inattendue : 0x%08lX", nt->OptionalHeader.ImageBase);

    memcpy(G2H(GUEST_IMAGE_BASE), raw, nt->OptionalHeader.SizeOfHeaders);
    const IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        uint32_t va = GUEST_IMAGE_BASE + sec[i].VirtualAddress;
        uint32_t n = sec[i].SizeOfRawData;
        if (sec[i].Misc.VirtualSize && n > sec[i].Misc.VirtualSize) n = sec[i].Misc.VirtualSize;
        memcpy(G2H(va), raw + sec[i].PointerToRawData, n);
        if (memcmp(sec[i].Name, ".text", 6) == 0) {
            g_xbox_code_lo = va;
            g_xbox_code_hi = va + sec[i].Misc.VirtualSize;
        }
        host_log("  section %-8.8s 0x%08X  %8u octets", (const char *)sec[i].Name, va, sec[i].Misc.VirtualSize);
    }
    host_log("Image chargée : %s (point d'entrée 0x%08lX)", path,
             GUEST_IMAGE_BASE + nt->OptionalHeader.AddressOfEntryPoint);
    free(raw);
}

static void setup_thread(void) {
    /* Faux TEB : fs:[0] = chaîne SEH vide, bornes de pile, auto-pointeur, PEB. */
    memset(G2H(GUEST_TEB), 0, 0x1000);
    MEM32(GUEST_TEB + 0x00) = 0xFFFFFFFFu;
    MEM32(GUEST_TEB + 0x04) = GUEST_STACK_HI;
    MEM32(GUEST_TEB + 0x08) = GUEST_STACK_LO;
    MEM32(GUEST_TEB + 0x18) = GUEST_TEB;
    MEM32(GUEST_TEB + 0x20) = GetCurrentProcessId();
    MEM32(GUEST_TEB + 0x24) = GetCurrentThreadId();
    MEM32(GUEST_TEB + 0x30) = GUEST_PEB;
    memset(G2H(GUEST_PEB), 0, 0x1000);
    MEM32(GUEST_PEB + 0x08) = GUEST_IMAGE_BASE;
    g_fs_base = GUEST_TEB;

    g_esp = GUEST_STACK_HI - 64u;
    MEM32(g_esp) = 0;   /* adresse de retour sentinelle */
}

static LONG WINAPI on_crash(EXCEPTION_POINTERS *ep) {
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    if (code == EXCEPTION_ACCESS_VIOLATION) {
        uintptr_t host = ep->ExceptionRecord->ExceptionInformation[1];
        int write = (int)ep->ExceptionRecord->ExceptionInformation[0];
        uintptr_t base = (uintptr_t)g_xbox_mem_offset;
        if (host >= base && host < base + GUEST_SPAN)
            host_fatal("violation d'accès en %s à l'adresse du jeu 0x%08X",
                       write ? "écriture" : "lecture", (uint32_t)(host - base));
        host_fatal("violation d'accès en %s à l'adresse hôte %p (hors de la mémoire du jeu)",
                   write ? "écriture" : "lecture", (void *)host);
    }
    if (code == EXCEPTION_STACK_OVERFLOW) host_fatal("débordement de la pile hôte (récursion du code traduit ?)");
    return EXCEPTION_CONTINUE_SEARCH;
}

void host_winmain_hook(void) {
    uint32_t hinst = ARG(0), prev = ARG(1), cmd = ARG(2), show = ARG(3);
    host_log("\n=== JALON ATTEINT : WinMain(hInstance=0x%08X, hPrev=%u, lpCmdLine=\"%s\", nShowCmd=%u) ===",
             hinst, prev, cmd ? (const char *)G2H(cmd) : "", show);
    host_dump_state();
    if (!getenv("PES5_RUN_WINMAIN")) {
        host_log("(PES5_RUN_WINMAIN non défini : arrêt avant d'entrer dans WinMain)");
        exit(0);
    }
    host_log("Entrée dans le vrai WinMain traduit...");
    sub_00401010();
}

int main(int argc, char **argv) {
    const char *exe = argc > 1 ? argv[1] : "game\\PES5.exe";
    const char *dir = argc > 2 ? argv[2] : "C:\\Gxming\\Pro Evolution Soccer 5";
    setvbuf(stdout, NULL, _IOFBF, 1 << 16);

    /* Le jeu change de dossier courant : les chemins relatifs donnés en variables
     * d'environnement sont rendus absolus dès maintenant. */
    if (getenv("PES5_WAV")) {
        char full[MAX_PATH];
        if (GetFullPathNameA(getenv("PES5_WAV"), MAX_PATH, full, NULL)) _putenv_s("PES5_WAV", full);
    }

    void *mem = VirtualAlloc(NULL, GUEST_SPAN, MEM_RESERVE, PAGE_NOACCESS);
    if (!mem) host_fatal("impossible de réserver %u Mo pour la mémoire du jeu", GUEST_SPAN >> 20);
    if (!VirtualAlloc((char *)mem + GUEST_NULL_GUARD, GUEST_SPAN - GUEST_NULL_GUARD, MEM_COMMIT, PAGE_READWRITE))
        host_fatal("impossible d'engager la mémoire du jeu");
    g_xbox_mem_offset = (ptrdiff_t)(uintptr_t)mem;
    host_log("Mémoire du jeu : %u Mo à l'adresse hôte %p", GUEST_SPAN >> 20, mem);
    AddVectoredExceptionHandler(1, on_crash);

    snprintf(g_host_game_dir, MAX_PATH, "%s", dir);
    snprintf(g_host_exe_path, MAX_PATH, "%s\\PES5.exe", dir);

    load_image(exe);
    host_heap_init();
    host_imports_install(GUEST_IMAGE_BASE);
    host_user32_init();
    host_files_init();
    host_pad_init();
    host_pes5_settings_prepare();
    setup_thread();

    host_log("Lancement du point d'entrée traduit...\n");
    xbe_entry_point();
    host_log("Le point d'entrée est revenu (eax=0x%08X)", g_eax);
    return 0;
}
