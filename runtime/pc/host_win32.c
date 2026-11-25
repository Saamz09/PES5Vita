/* Fonctions Windows importées par PES5.exe, vues depuis le code traduit.
 *
 * Chaque import reçoit une adresse synthétique SYNTH_BASE + 4*i, écrite dans sa case
 * de l'IAT. Le dispatcher d'appels indirects (RECOMP_ICALL) appelle
 * recomp_lookup_kernel(adresse), qui renvoie la fonction ci-dessous ; un import sans
 * implémentation arrête le programme en donnant son nom (développement itératif).
 *
 * Toutes ces fonctions sont __stdcall côté jeu (sauf mention) : arguments lus avec
 * ARG(n), retour avec STDCALL_RET(nombre_d_arguments, valeur). */
#include "host.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

char g_host_exe_path[MAX_PATH];
char g_host_game_dir[MAX_PATH];

#define S(p) ((char *)G2H_OR_NULL(p))
#define W(p) ((WCHAR *)G2H_OR_NULL(p))

static uint32_t s_cmdline, s_env_a, s_env_w;
static int s_trace;

/* ===================== kernel32 : système ===================== */

static void w_GetVersionExA(void) {
    uint32_t p = ARG(0);
    uint32_t size = MEM32(p);
    memset((char *)G2H(p) + 4, 0, size > 4 ? size - 4 : 0);
    MEM32(p + 4) = 5;                       /* Windows XP SP2 : l'époque du jeu */
    MEM32(p + 8) = 1;
    MEM32(p + 12) = 2600;
    MEM32(p + 16) = VER_PLATFORM_WIN32_NT;
    strcpy((char *)G2H(p + 20), "Service Pack 2");
    if (size >= 156) { MEM16(p + 148) = 2; MEM8(p + 154) = 1; }
    STDCALL_RET(1, TRUE);
}

static void w_GetModuleHandleA(void) {
    uint32_t name = ARG(0);
    STDCALL_RET(1, name == 0 ? GUEST_IMAGE_BASE : 0x7E000000u);  /* DLL système : poignée factice */
}

static void w_GetModuleFileNameA(void) {
    uint32_t buf = ARG(1), size = ARG(2);
    uint32_t n = (uint32_t)strlen(g_host_exe_path);
    if (size) {
        uint32_t c = n < size - 1 ? n : size - 1;
        memcpy(G2H(buf), g_host_exe_path, c);
        MEM8(buf + c) = 0;
        n = c;
    }
    STDCALL_RET(3, n);
}

static void w_GetCommandLineA(void) { STDCALL_RET(0, s_cmdline); }
static void w_GetEnvironmentStrings(void) { STDCALL_RET(0, s_env_a); }
static void w_GetEnvironmentStringsW(void) { STDCALL_RET(0, s_env_w); }
static void w_FreeEnvironmentStringsA(void) { STDCALL_RET(1, TRUE); }
static void w_FreeEnvironmentStringsW(void) { STDCALL_RET(1, TRUE); }
static void w_SetEnvironmentVariableA(void) { STDCALL_RET(2, TRUE); }

static void w_GetStartupInfoA(void) {
    uint32_t p = ARG(0);
    memset(G2H(p), 0, 68);
    MEM32(p) = 68;
    STDCALL_RET(1, 0);
}

static void w_GetStdHandle(void) { STDCALL_RET(1, (uint32_t)(uintptr_t)GetStdHandle(ARG(0))); }
static void w_GetFileType(void) { STDCALL_RET(1, GetFileType((HANDLE)(uintptr_t)ARG(0))); }
static void w_SetHandleCount(void) { STDCALL_RET(1, ARG(0)); }
static void w_SetStdHandle(void) { STDCALL_RET(2, TRUE); }

static void w_GetACP(void) { STDCALL_RET(0, GetACP()); }
static void w_GetOEMCP(void) { STDCALL_RET(0, GetOEMCP()); }
static void w_IsValidCodePage(void) { STDCALL_RET(1, IsValidCodePage(ARG(0))); }
static void w_GetCPInfo(void) { STDCALL_RET(2, GetCPInfo(ARG(0), (LPCPINFO)G2H(ARG(1)))); }

static void w_MultiByteToWideChar(void) {
    STDCALL_RET(6, MultiByteToWideChar(ARG(0), ARG(1), S(ARG(2)), (int)ARG(3), W(ARG(4)), (int)ARG(5)));
}
static void w_WideCharToMultiByte(void) {
    STDCALL_RET(8, WideCharToMultiByte(ARG(0), ARG(1), W(ARG(2)), (int)ARG(3), S(ARG(4)), (int)ARG(5),
                                       S(ARG(6)), (LPBOOL)G2H_OR_NULL(ARG(7))));
}
static void w_GetStringTypeA(void) {
    STDCALL_RET(5, GetStringTypeA(ARG(0), ARG(1), S(ARG(2)), (int)ARG(3), (LPWORD)G2H(ARG(4))));
}
static void w_GetStringTypeW(void) {
    STDCALL_RET(4, GetStringTypeW(ARG(0), W(ARG(1)), (int)ARG(2), (LPWORD)G2H(ARG(3))));
}
static void w_LCMapStringA(void) {
    STDCALL_RET(6, LCMapStringA(ARG(0), ARG(1), S(ARG(2)), (int)ARG(3), S(ARG(4)), (int)ARG(5)));
}
static void w_LCMapStringW(void) {
    STDCALL_RET(6, LCMapStringW(ARG(0), ARG(1), W(ARG(2)), (int)ARG(3), W(ARG(4)), (int)ARG(5)));
}
static void w_GetLocaleInfoA(void) { STDCALL_RET(4, GetLocaleInfoA(ARG(0), ARG(1), S(ARG(2)), (int)ARG(3))); }
static void w_GetLocaleInfoW(void) { STDCALL_RET(4, GetLocaleInfoW(ARG(0), ARG(1), W(ARG(2)), (int)ARG(3))); }
static void w_CompareStringA(void) {
    STDCALL_RET(6, CompareStringA(ARG(0), ARG(1), S(ARG(2)), (int)ARG(3), S(ARG(4)), (int)ARG(5)));
}
static void w_CompareStringW(void) {
    STDCALL_RET(6, CompareStringW(ARG(0), ARG(1), W(ARG(2)), (int)ARG(3), W(ARG(4)), (int)ARG(5)));
}
static void w_GetUserDefaultLCID(void) { STDCALL_RET(0, GetUserDefaultLCID()); }
static void w_IsValidLocale(void) { STDCALL_RET(2, IsValidLocale(ARG(0), ARG(1))); }
static void w_GetTimeZoneInformation(void) {
    STDCALL_RET(1, GetTimeZoneInformation((LPTIME_ZONE_INFORMATION)G2H(ARG(0))));
}

/* ===================== kernel32 : mémoire ===================== */

#define HOST_HEAP_HANDLE 0x0F000000u

static void w_HeapCreate(void) { STDCALL_RET(3, HOST_HEAP_HANDLE); }
static void w_HeapDestroy(void) { STDCALL_RET(1, TRUE); }
static void w_GetProcessHeap(void) { STDCALL_RET(0, HOST_HEAP_HANDLE); }
static void w_HeapAlloc(void) { STDCALL_RET(3, host_alloc(ARG(2), (ARG(1) & HEAP_ZERO_MEMORY) != 0)); }
static void w_HeapFree(void) { host_free(ARG(2)); STDCALL_RET(3, TRUE); }
static void w_HeapSize(void) { STDCALL_RET(3, host_size(ARG(2))); }
static void w_HeapReAlloc(void) {
    uint32_t flags = ARG(1), p = ARG(2), size = ARG(3);
    if ((flags & HEAP_REALLOC_IN_PLACE_ONLY) && size > host_size(p)) { STDCALL_RET(4, 0); return; }
    STDCALL_RET(4, host_realloc(p, size, (flags & HEAP_ZERO_MEMORY) != 0));
}
static void w_VirtualAlloc(void) { STDCALL_RET(4, host_vmem_alloc(ARG(0), ARG(1), ARG(2))); }
static void w_VirtualFree(void) { STDCALL_RET(3, TRUE); }
static void w_VirtualProtect(void) {
    if (ARG(3)) MEM32(ARG(3)) = PAGE_READWRITE;
    STDCALL_RET(4, TRUE);
}
static void w_VirtualQuery(void) {
    uint32_t a = ARG(0), buf = ARG(1);
    memset(G2H(buf), 0, 28);
    MEM32(buf + 0) = a & ~0xFFFu;            /* BaseAddress */
    MEM32(buf + 4) = a & ~0xFFFFu;           /* AllocationBase */
    MEM32(buf + 8) = PAGE_READWRITE;
    MEM32(buf + 12) = 0x10000u;              /* RegionSize */
    MEM32(buf + 16) = MEM_COMMIT;
    MEM32(buf + 20) = PAGE_READWRITE;
    MEM32(buf + 24) = MEM_PRIVATE;
    STDCALL_RET(3, 28);
}
static int guest_ptr_ok(uint32_t p) { return p >= GUEST_NULL_GUARD && p < GUEST_SPAN; }
static void w_IsBadReadPtr(void) { STDCALL_RET(2, !guest_ptr_ok(ARG(0))); }
static void w_IsBadWritePtr(void) { STDCALL_RET(2, !guest_ptr_ok(ARG(0))); }
static void w_IsBadCodePtr(void) { STDCALL_RET(1, !(ARG(0) >= g_xbox_code_lo && ARG(0) < g_xbox_code_hi)); }

/* ===================== kernel32 : threads et synchronisation ===================== */

static void w_TlsAlloc(void) { STDCALL_RET(0, TlsAlloc()); }
static void w_TlsFree(void) { STDCALL_RET(1, TlsFree(ARG(0))); }
static void w_TlsSetValue(void) { STDCALL_RET(2, TlsSetValue(ARG(0), (LPVOID)(uintptr_t)ARG(1))); }
static void w_TlsGetValue(void) { STDCALL_RET(1, (uint32_t)(uintptr_t)TlsGetValue(ARG(0))); }
static void w_GetLastError(void) { STDCALL_RET(0, GetLastError()); }
static void w_SetLastError(void) { SetLastError(ARG(0)); STDCALL_RET(1, 0); }
static void w_GetCurrentThreadId(void) { STDCALL_RET(0, GetCurrentThreadId()); }
static void w_GetCurrentProcessId(void) { STDCALL_RET(0, GetCurrentProcessId()); }
static void w_GetCurrentProcess(void) { STDCALL_RET(0, 0xFFFFFFFFu); }
static void w_GetCurrentThread(void) { STDCALL_RET(0, 0xFFFFFFFEu); }
static void w_InitializeCriticalSection(void) { InitializeCriticalSection((LPCRITICAL_SECTION)G2H(ARG(0))); STDCALL_RET(1, 0); }
static void w_DeleteCriticalSection(void) { DeleteCriticalSection((LPCRITICAL_SECTION)G2H(ARG(0))); STDCALL_RET(1, 0); }
static void w_EnterCriticalSection(void) { EnterCriticalSection((LPCRITICAL_SECTION)G2H(ARG(0))); STDCALL_RET(1, 0); }
static void w_LeaveCriticalSection(void) { LeaveCriticalSection((LPCRITICAL_SECTION)G2H(ARG(0))); STDCALL_RET(1, 0); }
static void w_InterlockedIncrement(void) { STDCALL_RET(1, (uint32_t)InterlockedIncrement((volatile LONG *)G2H(ARG(0)))); }
static void w_InterlockedDecrement(void) { STDCALL_RET(1, (uint32_t)InterlockedDecrement((volatile LONG *)G2H(ARG(0)))); }
static void w_InterlockedExchange(void) {
    STDCALL_RET(2, (uint32_t)InterlockedExchange((volatile LONG *)G2H(ARG(0)), (LONG)ARG(1)));
}
static void w_Sleep(void) { Sleep(ARG(0)); STDCALL_RET(1, 0); }
static void w_SetPriorityClass(void) { STDCALL_RET(2, TRUE); }
static void w_SetThreadPriority(void) { STDCALL_RET(2, TRUE); }
static void w_GetThreadPriority(void) { STDCALL_RET(1, 0); }
static void w_CloseHandle(void) {
    uint32_t h = ARG(0);
    STDCALL_RET(1, (h >= 0xFFFFFFF0u) ? TRUE : CloseHandle((HANDLE)(uintptr_t)h));
}
static void w_CreateMutexA(void) {
    STDCALL_RET(3, (uint32_t)(uintptr_t)CreateMutexA(NULL, (BOOL)ARG(1), S(ARG(2))));
}
static void w_ReleaseMutex(void) { STDCALL_RET(1, ReleaseMutex((HANDLE)(uintptr_t)ARG(0))); }
static void w_WaitForSingleObject(void) {
    STDCALL_RET(2, WaitForSingleObject((HANDLE)(uintptr_t)ARG(0), ARG(1)));
}
static void w_CreateEventA(void) {
    STDCALL_RET(4, (uint32_t)(uintptr_t)CreateEventA(NULL, (BOOL)ARG(1), (BOOL)ARG(2), S(ARG(3))));
}
static void w_SetEvent(void) { STDCALL_RET(1, SetEvent((HANDLE)(uintptr_t)ARG(0))); }
static void w_ResetEvent(void) { STDCALL_RET(1, ResetEvent((HANDLE)(uintptr_t)ARG(0))); }
static void w_CreateSemaphoreA(void) {
    STDCALL_RET(4, (uint32_t)(uintptr_t)CreateSemaphoreA(NULL, (LONG)ARG(1), (LONG)ARG(2), S(ARG(3))));
}
static void w_ReleaseSemaphore(void) {
    STDCALL_RET(3, ReleaseSemaphore((HANDLE)(uintptr_t)ARG(0), (LONG)ARG(1), (LPLONG)G2H_OR_NULL(ARG(2))));
}

/* ===================== kernel32 : threads du jeu ===================== */
/* Chaque thread du jeu = un vrai thread Windows. Les registres x86 sont des
 * variables propres à chaque thread : il suffit de les initialiser, avec une pile
 * et un faux TEB dans la mémoire du jeu. */

typedef struct { uint32_t start, param, stack_lo, stack_hi, teb; } GuestThread;

static DWORD WINAPI guest_thread_main(LPVOID arg) {
    GuestThread t = *(GuestThread *)arg;
    free(arg);
    MEM32(t.teb + 0x24) = GetCurrentThreadId();
    g_fs_base = t.teb;
    g_eax = g_ebx = g_ecx = g_edx = g_esi = g_edi = 0;
    g_ebp = g_seh_ebp = 0;
    g_df = 0; g_fp_top = 0; g_fp_control_word = 0x027F; g_mxcsr = 0x1F80; g_fp_cc = 0x4000;
    g_esp = t.stack_hi - 64u;
    g_esp -= 4; MEM32(g_esp) = t.param;
    g_esp -= 4; MEM32(g_esp) = 0xFFFFFFF0u;     /* adresse de retour sentinelle */
    recomp_func_t f = recomp_lookup(t.start);
    if (!f) {
        host_record_missing_code(t.start);
        host_fatal("thread du jeu : pas de fonction traduite à 0x%08X", t.start);
    }
    host_log("  thread du jeu démarré : fonction 0x%08X (thread hôte %lu)", t.start, GetCurrentThreadId());
    f();
    host_log("  thread du jeu 0x%08X terminé (code %u)", t.start, g_eax);
    return g_eax;
}

static void w_CreateThread(void) {
    uint32_t size = ARG(1) ? ARG(1) : 0x100000u;
    if (size < 0x40000u) size = 0x40000u;
    size = (size + 0xFFFFu) & ~0xFFFFu;
    GuestThread *t = malloc(sizeof *t);
    t->start = ARG(2);
    t->param = ARG(3);
    t->stack_lo = host_vmem_alloc(0, size, 0);
    if (!t->stack_lo) host_fatal("plus de place pour la pile d'un thread du jeu");
    t->stack_hi = t->stack_lo + size;
    t->teb = host_alloc(0x1000, 1);
    MEM32(t->teb + 0x00) = 0xFFFFFFFFu;
    MEM32(t->teb + 0x04) = t->stack_hi;
    MEM32(t->teb + 0x08) = t->stack_lo;
    MEM32(t->teb + 0x18) = t->teb;
    MEM32(t->teb + 0x20) = GetCurrentProcessId();
    MEM32(t->teb + 0x30) = GUEST_PEB;
    DWORD tid = 0;
    HANDLE h = CreateThread(NULL, 16u << 20, guest_thread_main, t,
                            (ARG(4) & CREATE_SUSPENDED) | STACK_SIZE_PARAM_IS_A_RESERVATION, &tid);
    if (ARG(5)) MEM32(ARG(5)) = tid;
    host_log("  CreateThread(fonction 0x%08X, paramètre 0x%08X%s) -> thread hôte %lu", ARG(2), ARG(3),
             (ARG(4) & CREATE_SUSPENDED) ? ", suspendu" : "", tid);
    STDCALL_RET(6, (uint32_t)(uintptr_t)h);
}

/* Un thread de Windows (minuteur multimédia…) qui rappelle du code du jeu n'a pas de
 * contexte x86 : on lui en crée un (pile + faux TEB) au premier rappel. */
void host_ensure_guest_context(void) {
    if (g_fs_base) return;
    uint32_t size = 0x40000u;
    uint32_t lo = host_vmem_alloc(0, size, 0);
    uint32_t teb = host_alloc(0x1000, 1);
    if (!lo) host_fatal("plus de place pour la pile d'un thread de rappel");
    MEM32(teb + 0x00) = 0xFFFFFFFFu;
    MEM32(teb + 0x04) = lo + size;
    MEM32(teb + 0x08) = lo;
    MEM32(teb + 0x18) = teb;
    MEM32(teb + 0x24) = GetCurrentThreadId();
    MEM32(teb + 0x30) = GUEST_PEB;
    g_fs_base = teb;
    g_esp = lo + size - 64u;
    g_fp_control_word = 0x027F; g_mxcsr = 0x1F80; g_fp_cc = 0x4000;
    host_log("  contexte x86 créé pour le thread hôte %lu (rappel du système)", GetCurrentThreadId());
}

static void w_ExitThread(void) { host_log("  ExitThread(%u)", ARG(0)); ExitThread(ARG(0)); }
static void w_ResumeThread(void) { STDCALL_RET(1, ResumeThread((HANDLE)(uintptr_t)ARG(0))); }
static void w_SuspendThread(void) { STDCALL_RET(1, SuspendThread((HANDLE)(uintptr_t)ARG(0))); }
static void w_GetExitCodeThread(void) {
    STDCALL_RET(2, GetExitCodeThread((HANDLE)(uintptr_t)ARG(0), (LPDWORD)G2H(ARG(1))));
}
static void w_SetThreadAffinityMask(void) { STDCALL_RET(2, 1); }
static void w_SetThreadPriorityBoost(void) { STDCALL_RET(2, TRUE); }
static void w_WaitForMultipleObjects(void) {
    STDCALL_RET(4, WaitForMultipleObjects(ARG(0), (const HANDLE *)G2H(ARG(1)), (BOOL)ARG(2), ARG(3)));
}
static void w_PulseEvent(void) { STDCALL_RET(1, PulseEvent((HANDLE)(uintptr_t)ARG(0))); }

/* ===================== kernel32 : temps ===================== */

static void w_GetSystemTimeAsFileTime(void) { GetSystemTimeAsFileTime((LPFILETIME)G2H(ARG(0))); STDCALL_RET(1, 0); }
static void w_GetLocalTime(void) { GetLocalTime((LPSYSTEMTIME)G2H(ARG(0))); STDCALL_RET(1, 0); }
static void w_FileTimeToSystemTime(void) {
    STDCALL_RET(2, FileTimeToSystemTime((const FILETIME *)G2H(ARG(0)), (LPSYSTEMTIME)G2H(ARG(1))));
}
static void w_QueryPerformanceCounter(void) {
    STDCALL_RET(1, QueryPerformanceCounter((LARGE_INTEGER *)G2H(ARG(0))));
}
static void w_QueryPerformanceFrequency(void) {
    STDCALL_RET(1, QueryPerformanceFrequency((LARGE_INTEGER *)G2H(ARG(0))));
}
static void w_GetTickCount(void) { STDCALL_RET(0, GetTickCount()); }
static void w_timeGetTime(void) { STDCALL_RET(0, GetTickCount()); }

/* Minuteur multimédia : le rappel du jeu est appelé depuis le thread de minuteur de Windows. */
typedef struct { uint32_t proc, user; } GuestTimer;

static void CALLBACK host_timer_cb(UINT id, UINT msg, DWORD_PTR user, DWORD_PTR dw1, DWORD_PTR dw2) {
    GuestTimer *t = (GuestTimer *)user;
    host_ensure_guest_context();
    uint32_t args[5] = { id, msg, t->user, (uint32_t)dw1, (uint32_t)dw2 };
    host_call_guest(t->proc, 5, args);
}

static void w_timeSetEvent(void) {
    UINT delay = ARG(0), res = ARG(1), flags = ARG(4);
    MMRESULT id;
    if (flags & (TIME_CALLBACK_EVENT_SET | TIME_CALLBACK_EVENT_PULSE)) {
        /* le « rappel » est un événement Windows : rien à traduire */
        id = timeSetEvent(delay, res, (LPTIMECALLBACK)(uintptr_t)ARG(2), ARG(3), flags);
    } else {
        GuestTimer *t = malloc(sizeof *t);
        t->proc = ARG(2);
        t->user = ARG(3);
        id = timeSetEvent(delay, res, host_timer_cb, (DWORD_PTR)t, flags);
    }
    static int logged;
    if (logged++ < 6) host_log("  timeSetEvent(%u ms, rappel 0x%08X, drapeaux 0x%X) -> minuteur %u%s", delay, ARG(2),
                               flags, id, logged == 6 ? " (suivants non journalisés)" : "");
    STDCALL_RET(5, id);
}
static void w_timeKillEvent(void) { STDCALL_RET(1, timeKillEvent(ARG(0))); }
static void w_timeBeginPeriod(void) { STDCALL_RET(1, 0); }
static void w_timeEndPeriod(void) { STDCALL_RET(1, 0); }

/* ===================== kernel32 : processeur ===================== */

static void w_IsProcessorFeaturePresent(void) {
    uint32_t f = ARG(0);
    /* Cohérent avec xbox_Cpuid : MMX et SSE oui, SSE2 et 3DNow! non. */
    STDCALL_RET(1, (f == PF_MMX_INSTRUCTIONS_AVAILABLE || f == PF_XMMI_INSTRUCTIONS_AVAILABLE ||
                    f == PF_RDTSC_INSTRUCTION_AVAILABLE) ? TRUE : FALSE);
}
static void w_GetSystemInfo(void) {
    uint32_t p = ARG(0);
    memset(G2H(p), 0, 36);
    MEM32(p + 4) = 4096;                       /* dwPageSize */
    MEM32(p + 8) = GUEST_NULL_GUARD;           /* lpMinimumApplicationAddress */
    MEM32(p + 12) = GUEST_SPAN - 1;            /* lpMaximumApplicationAddress */
    MEM32(p + 16) = 1;                         /* dwActiveProcessorMask */
    MEM32(p + 20) = 1;                         /* dwNumberOfProcessors */
    MEM32(p + 24) = PROCESSOR_INTEL_PENTIUM;
    MEM32(p + 28) = 0x10000;                   /* dwAllocationGranularity */
    MEM16(p + 32) = 6;                         /* wProcessorLevel */
    STDCALL_RET(1, 0);
}

/* ===================== kernel32 : chaînes ===================== */

static void w_lstrlenA(void) { STDCALL_RET(1, ARG(0) ? strlen(S(ARG(0))) : 0); }
static void w_lstrcpyA(void) { strcpy(S(ARG(0)), S(ARG(1))); STDCALL_RET(2, ARG(0)); }
static void w_lstrcatA(void) { strcat(S(ARG(0)), S(ARG(1))); STDCALL_RET(2, ARG(0)); }
static void w_lstrcmpiA(void) { STDCALL_RET(2, (uint32_t)lstrcmpiA(S(ARG(0)), S(ARG(1)))); }

/* ===================== kernel32 : modules et fin de programme ===================== */

static void w_LoadLibraryA(void) {
    host_log("  LoadLibraryA(\"%s\") -> poignée factice", S(ARG(0)));
    STDCALL_RET(1, 0x7E000000u);
}
static void w_FreeLibrary(void) { STDCALL_RET(1, TRUE); }
static void w_GetProcAddress(void) {
    uint32_t name = ARG(1);
    if (name < 0x10000u) { host_log("  GetProcAddress(ordinal %u) -> 0", name); STDCALL_RET(2, 0); return; }
    uint32_t synth = host_synth_for_name(S(name));
    host_log("  GetProcAddress(\"%s\") -> 0x%08X", S(name), synth);
    STDCALL_RET(2, synth);
}
static void w_ExitProcess(void) {
    host_log("ExitProcess(%u) appelé par le jeu", ARG(0));
    host_dump_state();
    exit((int)ARG(0));
}
static void w_TerminateProcess(void) {
    host_log("TerminateProcess(code %u) appelé par le jeu", ARG(1));
    exit((int)ARG(1));
}
static void w_FatalAppExitA(void) { host_fatal("FatalAppExitA : %s", S(ARG(1))); }
static void w_DebugBreak(void) { host_fatal("DebugBreak appelé par le jeu"); }
static void w_OutputDebugStringA(void) { host_log("  [jeu] %s", S(ARG(0))); STDCALL_RET(1, 0); }
static void w_SetUnhandledExceptionFilter(void) { STDCALL_RET(1, 0); }
static void w_UnhandledExceptionFilter(void) { host_fatal("UnhandledExceptionFilter : exception non gérée dans le jeu"); }
static void w_RaiseException(void) { host_fatal("RaiseException(code 0x%08X)", ARG(0)); }
static void w_GetProfileIntA(void) { STDCALL_RET(3, ARG(2)); }
static void w_AllocConsole(void) { STDCALL_RET(0, TRUE); }
static void w_SetConsoleTitleA(void) { STDCALL_RET(1, TRUE); }
static void w_WriteFile(void) {
    STDCALL_RET(5, WriteFile((HANDLE)(uintptr_t)ARG(0), G2H(ARG(1)), ARG(2), (LPDWORD)G2H_OR_NULL(ARG(3)), NULL));
}
static void w_FlushFileBuffers(void) { STDCALL_RET(1, TRUE); }

/* ===================== kernel32 : fichiers ===================== */

static void w_GetDriveTypeA(void) { STDCALL_RET(1, GetDriveTypeA(S(ARG(0)))); }

/* ===================== advapi32 : registre ===================== */
/* Lecture : le vrai registre (le processus est en 32 bits, Windows le redirige vers
 * WOW6432Node comme pour le jeu d'origine). Écriture : simulée et ignorée, pour ne
 * jamais modifier le système de l'utilisateur pendant les essais. */

static void w_RegOpenKeyExA(void) {
    HKEY k = NULL;
    LONG r = RegOpenKeyExA((HKEY)(uintptr_t)ARG(0), S(ARG(1)), 0, KEY_READ, &k);
    if (r == ERROR_SUCCESS) MEM32(ARG(4)) = (uint32_t)(uintptr_t)k;
    host_log("  RegOpenKeyExA(\"%s\") -> %ld", ARG(1) ? S(ARG(1)) : "", r);
    STDCALL_RET(5, r);
}
static void w_RegOpenKeyA(void) {
    HKEY k = NULL;
    LONG r = RegOpenKeyExA((HKEY)(uintptr_t)ARG(0), S(ARG(1)), 0, KEY_READ, &k);
    if (r == ERROR_SUCCESS) MEM32(ARG(2)) = (uint32_t)(uintptr_t)k;
    host_log("  RegOpenKeyA(\"%s\") -> %ld", ARG(1) ? S(ARG(1)) : "", r);
    STDCALL_RET(3, r);
}
static void w_RegCreateKeyExA(void) {
    HKEY k = NULL;
    LONG r = RegOpenKeyExA((HKEY)(uintptr_t)ARG(0), S(ARG(1)), 0, KEY_READ, &k);
    if (r == ERROR_SUCCESS) MEM32(ARG(7)) = (uint32_t)(uintptr_t)k;
    if (ARG(8)) MEM32(ARG(8)) = REG_OPENED_EXISTING_KEY;
    host_log("  RegCreateKeyExA(\"%s\") -> ouverture en lecture seule : %ld", ARG(1) ? S(ARG(1)) : "", r);
    STDCALL_RET(9, r);
}
static void w_RegQueryValueExA(void) {
    LONG r = RegQueryValueExA((HKEY)(uintptr_t)ARG(0), S(ARG(1)), NULL, (LPDWORD)G2H_OR_NULL(ARG(3)),
                              (LPBYTE)G2H_OR_NULL(ARG(4)), (LPDWORD)G2H_OR_NULL(ARG(5)));
    host_log("  RegQueryValueExA(\"%s\") -> %ld", ARG(1) ? S(ARG(1)) : "(défaut)", r);
    STDCALL_RET(6, r);
}
static void w_RegSetValueExA(void) {
    host_log("  RegSetValueExA(\"%s\") -> écriture ignorée", ARG(1) ? S(ARG(1)) : "(défaut)");
    STDCALL_RET(6, ERROR_SUCCESS);
}
static void w_RegCloseKey(void) {
    uint32_t h = ARG(0);
    STDCALL_RET(1, h >= 0x80000000u ? ERROR_SUCCESS : RegCloseKey((HKEY)(uintptr_t)h));
}

/* ===================== ole32 ===================== */

static void w_CoInitialize(void) { STDCALL_RET(1, 0); }
static void w_CoUninitialize(void) { STDCALL_RET(0, 0); }

/* ===================== Table des implémentations ===================== */

#define E(n) { #n, w_##n }
static const HostShim s_shims[] = {
    E(GetVersionExA), E(GetModuleHandleA), E(GetModuleFileNameA), E(GetCommandLineA),
    E(GetEnvironmentStrings), E(GetEnvironmentStringsW), E(FreeEnvironmentStringsA), E(FreeEnvironmentStringsW),
    E(SetEnvironmentVariableA), E(GetStartupInfoA), E(GetStdHandle), E(GetFileType), E(SetHandleCount),
    E(SetStdHandle), E(GetACP), E(GetOEMCP), E(IsValidCodePage), E(GetCPInfo), E(MultiByteToWideChar),
    E(WideCharToMultiByte), E(GetStringTypeA), E(GetStringTypeW), E(LCMapStringA), E(LCMapStringW),
    E(GetLocaleInfoA), E(GetLocaleInfoW), E(CompareStringA), E(CompareStringW), E(GetUserDefaultLCID),
    E(IsValidLocale), E(GetTimeZoneInformation),
    E(HeapCreate), E(HeapDestroy), E(GetProcessHeap), E(HeapAlloc), E(HeapFree), E(HeapSize), E(HeapReAlloc),
    E(VirtualAlloc), E(VirtualFree), E(VirtualProtect), E(VirtualQuery), E(IsBadReadPtr), E(IsBadWritePtr),
    E(IsBadCodePtr),
    E(TlsAlloc), E(TlsFree), E(TlsSetValue), E(TlsGetValue), E(GetLastError), E(SetLastError),
    E(GetCurrentThreadId), E(GetCurrentProcessId), E(GetCurrentProcess), E(GetCurrentThread),
    E(InitializeCriticalSection), E(DeleteCriticalSection), E(EnterCriticalSection), E(LeaveCriticalSection),
    E(InterlockedIncrement), E(InterlockedDecrement), E(InterlockedExchange), E(Sleep), E(SetPriorityClass),
    E(SetThreadPriority), E(GetThreadPriority), E(CloseHandle), E(CreateMutexA), E(ReleaseMutex),
    E(WaitForSingleObject), E(CreateEventA), E(SetEvent), E(ResetEvent), E(CreateSemaphoreA),
    E(ReleaseSemaphore),
    E(CreateThread), E(ExitThread), E(ResumeThread), E(SuspendThread), E(GetExitCodeThread),
    E(SetThreadAffinityMask), E(SetThreadPriorityBoost), E(WaitForMultipleObjects), E(PulseEvent),
    E(GetSystemTimeAsFileTime), E(GetLocalTime), E(FileTimeToSystemTime), E(QueryPerformanceCounter),
    E(QueryPerformanceFrequency), E(GetTickCount), E(timeGetTime), E(timeBeginPeriod), E(timeEndPeriod),
    E(timeSetEvent), E(timeKillEvent),
    E(IsProcessorFeaturePresent), E(GetSystemInfo),
    E(lstrlenA), E(lstrcpyA), E(lstrcatA), E(lstrcmpiA),
    E(LoadLibraryA), E(FreeLibrary), E(GetProcAddress), E(ExitProcess), E(TerminateProcess),
    E(FatalAppExitA), E(DebugBreak), E(OutputDebugStringA), E(SetUnhandledExceptionFilter),
    E(UnhandledExceptionFilter), E(RaiseException), E(GetProfileIntA), E(AllocConsole), E(SetConsoleTitleA),
    E(WriteFile), E(FlushFileBuffers),
    E(GetDriveTypeA),
    E(RegOpenKeyExA), E(RegOpenKeyA), E(RegCreateKeyExA), E(RegQueryValueExA), E(RegSetValueExA), E(RegCloseKey),
    E(CoInitialize), E(CoUninitialize),
};
#undef E

static HostGuestFn find_shim(const char *name) {
    for (size_t i = 0; i < sizeof s_shims / sizeof s_shims[0]; i++)
        if (strcmp(s_shims[i].name, name) == 0) return s_shims[i].fn;
    for (size_t i = 0; i < host_user32_shim_count; i++)
        if (strcmp(host_user32_shims[i].name, name) == 0) return host_user32_shims[i].fn;
    for (size_t i = 0; i < host_files_shim_count; i++)
        if (strcmp(host_files_shims[i].name, name) == 0) return host_files_shims[i].fn;
    for (size_t i = 0; i < host_d3d8_shim_count; i++)
        if (strcmp(host_d3d8_shims[i].name, name) == 0) return host_d3d8_shims[i].fn;
    for (size_t i = 0; i < host_dinput8_shim_count; i++)
        if (strcmp(host_dinput8_shims[i].name, name) == 0) return host_dinput8_shims[i].fn;
    for (size_t i = 0; i < host_net_shim_count; i++)
        if (strcmp(host_net_shims[i].name, name) == 0) return host_net_shims[i].fn;
    return NULL;
}

/* ===================== Table des imports et adresses synthétiques ===================== */

#define MAX_IMPORTS 1024
static struct { char dll[32]; char name[64]; HostGuestFn fn; } s_imp[MAX_IMPORTS];
static uint32_t s_nimp;
static __thread uint32_t s_cur_import;   /* propre à chaque thread du jeu */

static uint32_t add_import(const char *dll, const char *name) {
    if (s_nimp == MAX_IMPORTS) host_fatal("trop d'imports");
    snprintf(s_imp[s_nimp].dll, sizeof s_imp[0].dll, "%s", dll);
    snprintf(s_imp[s_nimp].name, sizeof s_imp[0].name, "%s", name);
    s_imp[s_nimp].fn = find_shim(name);
    return s_nimp++;
}

static void unimplemented_import(void) {
    host_fatal("fonction Windows non implémentée appelée : %s!%s  (arguments : %08X %08X %08X %08X)",
               s_imp[s_cur_import].dll, s_imp[s_cur_import].name, ARG(0), ARG(1), ARG(2), ARG(3));
}

recomp_func_t recomp_lookup_kernel(uint32_t va) {
    if (va < SYNTH_BASE) return NULL;
    uint32_t i = (va - SYNTH_BASE) / 4u;
    if (i >= s_nimp) return NULL;
    s_cur_import = i;
    if (s_trace)
        host_log("  -> %s!%s(%08X, %08X, %08X)", s_imp[i].dll, s_imp[i].name, ARG(0), ARG(1), ARG(2));
    return s_imp[i].fn ? s_imp[i].fn : unimplemented_import;
}

const char *host_current_import_name(void) { return s_imp[s_cur_import].name; }

uint32_t host_synth_register(const char *name, HostGuestFn fn) {
    uint32_t i = add_import("hôte", name);
    s_imp[i].fn = fn;
    return SYNTH_BASE + 4u * i;
}

uint32_t host_com_object(const char *iface, const HostShim *methods, int nmethods, uint32_t data_size) {
    /* Une table de méthodes par interface, partagée par tous ses objets. */
    static struct { const char *iface; uint32_t vtbl; } cache[64];
    static int ncache;
    uint32_t vtbl = 0;
    for (int i = 0; i < ncache; i++)
        if (cache[i].iface == iface || strcmp(cache[i].iface, iface) == 0) { vtbl = cache[i].vtbl; break; }
    if (!vtbl) {
        vtbl = host_alloc(4u * (uint32_t)nmethods, 1);
        for (int i = 0; i < nmethods; i++) {
            char name[64];
            snprintf(name, sizeof name, "%s::%s", iface, methods[i].name);
            MEM32(vtbl + 4u * (uint32_t)i) = host_synth_register(name, methods[i].fn);
        }
        if (ncache < 64) { cache[ncache].iface = iface; cache[ncache].vtbl = vtbl; ncache++; }
    }
    uint32_t obj = host_alloc(4u + data_size, 1);
    MEM32(obj) = vtbl;
    return obj;
}

uint32_t host_synth_for_name(const char *name) {
    for (uint32_t i = 0; i < s_nimp; i++)
        if (strcmp(s_imp[i].name, name) == 0) return SYNTH_BASE + 4u * i;
    if (!find_shim(name)) return 0;
    return SYNTH_BASE + 4u * add_import("dynamique", name);
}

/* Remplit l'IAT du jeu (déjà chargé en mémoire) avec les adresses synthétiques. */
void host_imports_install(uint32_t base) {
    s_trace = getenv("PES5_TRACE_IMPORTS") != NULL;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)G2H(base);
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)G2H(base + dos->e_lfanew);
    uint32_t dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    uint32_t implemented = 0;
    for (const IMAGE_IMPORT_DESCRIPTOR *d = (const IMAGE_IMPORT_DESCRIPTOR *)G2H(base + dir); d->Name; d++) {
        const char *dll = (const char *)G2H(base + d->Name);
        uint32_t names = d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk;
        for (uint32_t j = 0;; j++) {
            uint32_t thunk = MEM32(base + names + 4u * j);
            if (!thunk) break;
            char ord[16];
            const char *name;
            if (thunk & 0x80000000u) {
                const char *known = lstrcmpiA(dll, "WS2_32.dll") == 0 ? host_ws2_ordinal_name(thunk & 0xFFFFu) : NULL;
                snprintf(ord, sizeof ord, "#%u", thunk & 0xFFFFu);
                name = known ? known : ord;
            }
            else name = (const char *)G2H(base + thunk + 2u);
            uint32_t idx = add_import(dll, name);
            if (s_imp[idx].fn) implemented++;
            MEM32(base + d->FirstThunk + 4u * j) = SYNTH_BASE + 4u * idx;
        }
    }
    host_log("Imports : %u fonctions Windows, %u implémentées", s_nimp, implemented);

    /* Ligne de commande et environnement, recopiés dans la mémoire du jeu. */
    s_cmdline = host_strdup("\"PES5.exe\"");
    s_env_a = host_alloc(2, 1);
    s_env_w = host_alloc(4, 1);
}
