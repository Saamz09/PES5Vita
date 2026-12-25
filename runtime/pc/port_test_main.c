/* pes5_port.exe : la couche Windows portable de la Vita (runtime/port), exécutée sur
 * PC avec le plan mémoire de la Vita, pour la mettre au point sans la console. Le code
 * du jeu est le même que pour pes5_pc.exe (lots compilés pour x86).
 * Voir runtime/pc/host_os_win.c pour les variables d'environnement. */
#include "host_port.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>

/* Plantage dans un thread quelconque (jeu, rendu, son) : l'adresse visée et la pile des appels, avec les noms
 * de fonctions tirés du fichier .pdb. dbghelp.dll n'est chargée qu'à ce moment-là. */
static LONG WINAPI on_crash(EXCEPTION_POINTERS *ep) {
    static LONG once;
    if (InterlockedExchange(&once, 1)) return EXCEPTION_CONTINUE_SEARCH;
    const EXCEPTION_RECORD *er = ep->ExceptionRecord;
    host_log("\n*** ARRÊT : exception 0x%08lX en %p, thread %lu, image %u", er->ExceptionCode, er->ExceptionAddress,
             GetCurrentThreadId(), host_frame_count());
    if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
        host_log("    %s à l'adresse hôte %08lX (mémoire du jeu : %08lX + adresse)",
                 er->ExceptionInformation[0] ? "écriture" : "lecture", (unsigned long)er->ExceptionInformation[1],
                 (unsigned long)g_xbox_mem_offset);
    HMODULE m = LoadLibraryA("dbghelp.dll");
    __typeof__(&SymInitialize) init = m ? (void *)GetProcAddress(m, "SymInitialize") : NULL;
    __typeof__(&StackWalk64) walk = m ? (void *)GetProcAddress(m, "StackWalk64") : NULL;
    __typeof__(&SymFromAddr) from = m ? (void *)GetProcAddress(m, "SymFromAddr") : NULL;
    HANDLE proc = GetCurrentProcess();
    if (init && walk && from && init(proc, NULL, TRUE)) {
        CONTEXT c = *ep->ContextRecord;
        STACKFRAME64 f = {0};
        f.AddrPC.Offset = c.Eip; f.AddrFrame.Offset = c.Ebp; f.AddrStack.Offset = c.Esp;
        f.AddrPC.Mode = f.AddrFrame.Mode = f.AddrStack.Mode = AddrModeFlat;
        for (int i = 0; i < 24 && walk(IMAGE_FILE_MACHINE_I386, proc, GetCurrentThread(), &f, &c, NULL,
                                       (void *)GetProcAddress(m, "SymFunctionTableAccess64"),
                                       (void *)GetProcAddress(m, "SymGetModuleBase64"), NULL) && f.AddrPC.Offset; i++) {
            union { SYMBOL_INFO s; char b[sizeof(SYMBOL_INFO) + 256]; } u = {0};
            DWORD64 d = 0;
            char mod[MAX_PATH] = "?";
            HMODULE hm = NULL;
            u.s.SizeOfStruct = sizeof(SYMBOL_INFO);
            u.s.MaxNameLen = 255;
            if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   (LPCSTR)(uintptr_t)f.AddrPC.Offset, &hm)) GetModuleFileNameA(hm, mod, sizeof mod);
            char *base = strrchr(mod, '\\');
            BOOL ok = from(proc, f.AddrPC.Offset, &d, &u.s);
            host_log("    #%d %08lX %s %s+0x%lX", i, (unsigned long)f.AddrPC.Offset, base ? base + 1 : mod,
                     ok ? u.s.Name : "?", (unsigned long)d);
        }
    }
    fflush(stdout);
    return EXCEPTION_CONTINUE_SEARCH;
}

int main(void) {
    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
    SetUnhandledExceptionFilter(on_crash);
    return host_port_main();
}
