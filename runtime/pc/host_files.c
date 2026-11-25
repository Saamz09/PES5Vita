/* Fichiers, dossiers spéciaux et COM de base, vus par le code traduit.
 *
 * Bac à sable : toute écriture du jeu (options, sauvegardes, dossiers créés) est
 * redirigée vers <dossier de pes5_pc.exe>\sandbox\<lecteur>\<chemin complet>, avec
 * copie préalable si le fichier existe déjà. Une lecture prend la version du bac à
 * sable si elle existe, sinon le vrai fichier. Les fichiers de l'utilisateur ne
 * sont donc jamais modifiés. */
#include "host.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>

#define S(p) ((char *)G2H_OR_NULL(p))
#define H(n) ((HANDLE)(uintptr_t)ARG(n))

static char s_sandbox[MAX_PATH];
static int s_trace_files;

void host_files_init(void) {
    char exe[MAX_PATH];
    GetModuleFileNameA(NULL, exe, MAX_PATH);
    char *slash = strrchr(exe, '\\');
    if (slash) *slash = 0;
    snprintf(s_sandbox, MAX_PATH, "%s\\sandbox", exe);
    CreateDirectoryA(s_sandbox, NULL);
    s_trace_files = getenv("PES5_TRACE_FILES") != NULL;
    host_log("Bac à sable des écritures : %s", s_sandbox);
}

static void full_path(const char *in, char *out) {
    if (!GetFullPathNameA(in, MAX_PATH, out, NULL)) snprintf(out, MAX_PATH, "%s", in);
}

/* "C:\a\b.dat" -> "<sandbox>\C\a\b.dat" */
static void sandbox_path(const char *full, char *out) {
    if (full[0] && full[1] == ':') snprintf(out, MAX_PATH, "%s\\%c%s", s_sandbox, full[0], full + 2);
    else snprintf(out, MAX_PATH, "%s\\autres\\%s", s_sandbox, full);
}

static int exists(const char *p) { return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }

static void make_dirs(const char *path, int include_last) {
    char tmp[MAX_PATH];
    snprintf(tmp, MAX_PATH, "%s", path);
    size_t start = strlen(s_sandbox) + 1;
    for (size_t i = start; tmp[i]; i++)
        if (tmp[i] == '\\') { tmp[i] = 0; CreateDirectoryA(tmp, NULL); tmp[i] = '\\'; }
    if (include_last) CreateDirectoryA(tmp, NULL);
}

/* Pour les autres modules : chemin du bac à sable correspondant à un chemin complet,
 * avec création des dossiers intermédiaires. */
void host_sandbox_path(const char *full, char *out) {
    sandbox_path(full, out);
    make_dirs(out, 0);
}

/* Chemin réel à utiliser pour une lecture. */
static const char *read_path(const char *name, char *full, char *sb) {
    full_path(name, full);
    sandbox_path(full, sb);
    return exists(sb) ? sb : full;
}

/* ===================== Fichiers ===================== */

static void w_CreateFileA(void) {
    const char *name = S(ARG(0));
    uint32_t access = ARG(1), share = ARG(2), disp = ARG(4), flags = ARG(5);
    char full[MAX_PATH], sb[MAX_PATH];
    const char *real;
    int write = (access & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA)) ||
                disp == CREATE_ALWAYS || disp == CREATE_NEW || disp == TRUNCATE_EXISTING;
    if (strncmp(name, "\\\\.\\", 4) == 0) {
        real = name; write = 0;                         /* périphérique : lecture seule */
    } else if (write) {
        full_path(name, full);
        sandbox_path(full, sb);
        make_dirs(sb, 0);
        if (!exists(sb) && exists(full) && disp != CREATE_ALWAYS && disp != TRUNCATE_EXISTING)
            CopyFileA(full, sb, TRUE);
        real = sb;
    } else {
        real = read_path(name, full, sb);
    }
    HANDLE h = CreateFileA(real, access, share, NULL, disp, flags, NULL);
    if (s_trace_files || h == INVALID_HANDLE_VALUE)
        host_log("  CreateFileA(\"%s\", %s) -> %s%s", name, write ? "écriture, bac à sable" : "lecture",
                 h == INVALID_HANDLE_VALUE ? "échec" : "ok", real == sb ? " [bac à sable]" : "");
    STDCALL_RET(7, (uint32_t)(uintptr_t)h);
}

static void w_ReadFile(void) {
    STDCALL_RET(5, ReadFile(H(0), G2H(ARG(1)), ARG(2), (LPDWORD)G2H_OR_NULL(ARG(3)),
                            (LPOVERLAPPED)G2H_OR_NULL(ARG(4))));
}
static void w_SetFilePointer(void) {
    STDCALL_RET(4, SetFilePointer(H(0), (LONG)ARG(1), (PLONG)G2H_OR_NULL(ARG(2)), ARG(3)));
}
static void w_GetFileSize(void) { STDCALL_RET(2, GetFileSize(H(0), (LPDWORD)G2H_OR_NULL(ARG(1)))); }
static void w_SetEndOfFile(void) { STDCALL_RET(1, SetEndOfFile(H(0))); }
static void w_GetOverlappedResult(void) {
    STDCALL_RET(4, GetOverlappedResult(H(0), (LPOVERLAPPED)G2H(ARG(1)), (LPDWORD)G2H(ARG(2)), (BOOL)ARG(3)));
}
static void w_GetFileAttributesA(void) {
    char full[MAX_PATH], sb[MAX_PATH];
    STDCALL_RET(1, GetFileAttributesA(read_path(S(ARG(0)), full, sb)));
}
static void w_FindFirstFileA(void) {
    char full[MAX_PATH], sb[MAX_PATH];
    full_path(S(ARG(0)), full);
    HANDLE h = FindFirstFileA(full, (LPWIN32_FIND_DATAA)G2H(ARG(1)));
    if (h == INVALID_HANDLE_VALUE) {
        sandbox_path(full, sb);
        h = FindFirstFileA(sb, (LPWIN32_FIND_DATAA)G2H(ARG(1)));
    }
    if (s_trace_files) host_log("  FindFirstFileA(\"%s\") -> %s", full, h == INVALID_HANDLE_VALUE ? "rien" : "trouvé");
    STDCALL_RET(2, (uint32_t)(uintptr_t)h);
}
static void w_FindNextFileA(void) { STDCALL_RET(2, FindNextFileA(H(0), (LPWIN32_FIND_DATAA)G2H(ARG(1)))); }
static void w_FindClose(void) { STDCALL_RET(1, FindClose(H(0))); }
static void w_CreateDirectoryA(void) {
    char full[MAX_PATH], sb[MAX_PATH];
    full_path(S(ARG(0)), full);
    if (exists(full)) { SetLastError(ERROR_ALREADY_EXISTS); STDCALL_RET(2, FALSE); return; }
    sandbox_path(full, sb);
    make_dirs(sb, 1);
    host_log("  CreateDirectoryA(\"%s\") -> créé dans le bac à sable", full);
    STDCALL_RET(2, TRUE);
}
static void w_DeleteFileA(void) {
    char full[MAX_PATH], sb[MAX_PATH];
    full_path(S(ARG(0)), full);
    sandbox_path(full, sb);
    if (exists(sb)) DeleteFileA(sb);
    host_log("  DeleteFileA(\"%s\") -> bac à sable uniquement", full);
    STDCALL_RET(1, TRUE);
}
static void w_RemoveDirectoryA(void) { STDCALL_RET(1, TRUE); }
static void w_SetCurrentDirectoryA(void) {
    BOOL ok = SetCurrentDirectoryA(S(ARG(0)));
    char now[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, now);
    host_log("  SetCurrentDirectoryA(\"%s\") -> %s (%s)", S(ARG(0)), ok ? "ok" : "échec", now);
    STDCALL_RET(1, ok);
}
static void w_GetFullPathNameA(void) {
    char *part = NULL;
    DWORD n = GetFullPathNameA(S(ARG(0)), ARG(1), S(ARG(2)), ARG(3) ? &part : NULL);
    if (ARG(3)) MEM32(ARG(3)) = part ? H2G(part) : 0;
    STDCALL_RET(4, n);
}

/* ===================== shell32 : dossiers spéciaux ===================== */

#define PIDL_MAGIC 0x4C444950u  /* "PIDL" */

static void w_SHGetSpecialFolderLocation(void) {
    uint32_t pidl = host_alloc(16, 1);
    MEM32(pidl) = PIDL_MAGIC;
    MEM32(pidl + 4) = ARG(1);
    MEM32(ARG(2)) = pidl;
    host_log("  SHGetSpecialFolderLocation(CSIDL 0x%X)", ARG(1));
    STDCALL_RET(3, S_OK);
}
static void w_SHGetPathFromIDListA(void) {
    uint32_t pidl = ARG(0);
    BOOL ok = FALSE;
    if (pidl && MEM32(pidl) == PIDL_MAGIC)
        ok = SUCCEEDED(SHGetFolderPathA(NULL, (int)MEM32(pidl + 4), NULL, 0, S(ARG(1))));
    host_log("  SHGetPathFromIDListA -> \"%s\"", ok ? S(ARG(1)) : "(échec)");
    STDCALL_RET(2, ok);
}

/* IMalloc fabriqué par l'hôte (méthodes __stdcall, `this` en premier argument). */
static void im_QueryInterface(void) { MEM32(ARG(2)) = ARG(0); STDCALL_RET(3, S_OK); }
static void im_AddRef(void) { STDCALL_RET(1, 1); }
static void im_Release(void) { STDCALL_RET(1, 1); }
static void im_Alloc(void) { STDCALL_RET(2, host_alloc(ARG(1), 0)); }
static void im_Realloc(void) { STDCALL_RET(3, host_realloc(ARG(1), ARG(2), 0)); }
static void im_Free(void) { host_free(ARG(1)); STDCALL_RET(2, 0); }
static void im_GetSize(void) { STDCALL_RET(2, host_size(ARG(1))); }
static void im_DidAlloc(void) { STDCALL_RET(2, 1); }
static void im_HeapMinimize(void) { STDCALL_RET(1, 0); }
static const HostShim s_imalloc[] = {
    {"QueryInterface", im_QueryInterface}, {"AddRef", im_AddRef}, {"Release", im_Release},
    {"Alloc", im_Alloc}, {"Realloc", im_Realloc}, {"Free", im_Free}, {"GetSize", im_GetSize},
    {"DidAlloc", im_DidAlloc}, {"HeapMinimize", im_HeapMinimize},
};
static uint32_t s_malloc_obj;

static void w_SHGetMalloc(void) {
    if (!s_malloc_obj) s_malloc_obj = host_com_object("IMalloc", s_imalloc, 9, 0);
    MEM32(ARG(0)) = s_malloc_obj;
    STDCALL_RET(1, S_OK);
}

/* ===================== ole32 ===================== */

static void w_CoTaskMemAlloc(void) { STDCALL_RET(1, host_alloc(ARG(0), 0)); }
static void w_CoTaskMemFree(void) { host_free(ARG(0)); STDCALL_RET(1, 0); }
static void w_CoFreeUnusedLibraries(void) { STDCALL_RET(0, 0); }

static const char *clsid_name(const uint8_t *g) {
    static const struct { uint32_t d1; const char *name; } known[] = {
        {0x3901CC3Fu, "DirectSound8"}, {0x47D4D946u, "DirectSound"},
        {0xD2AC2881u, "DirectMusicPerformance"}, {0xD2AC2892u, "DirectMusicLoader"},
        {0x636B9F10u, "DirectMusic"}, {0xE436EBB3u, "FilterGraph (DirectShow)"},
    };
    uint32_t d1 = (uint32_t)g[0] | (uint32_t)g[1] << 8 | (uint32_t)g[2] << 16 | (uint32_t)g[3] << 24;
    for (size_t i = 0; i < sizeof known / sizeof known[0]; i++)
        if (known[i].d1 == d1) return known[i].name;
    return "inconnue";
}

uint32_t host_dsound_create(void);
uint32_t host_dmusic_loader(void);
uint32_t host_dmusic_performance(void);

/* Son (runtime/common/host_dsound.c) : dans pes5_pc.exe, les événements du jeu sont de
 * vrais événements de Windows. */
void host_sound_signal(uint32_t ev) { SetEvent((HANDLE)(uintptr_t)ev); }

/* Méthodes COM non écrites (tables générées) : signalées une fois chacune. */
void host_com_stub_hit(const char *name, int nargs) {
    static const char *seen[256];
    static int nseen;
    for (int i = 0; i < nseen; i++) if (seen[i] == name) return;
    if (nseen < 256) seen[nseen++] = name;
    host_log("  COM non implémenté appelé : %s (%d argument(s)) -> E_NOTIMPL", name, nargs);
}

static void w_CoCreateInstance(void) {
    const uint8_t *g = (const uint8_t *)G2H(ARG(0));
    uint32_t d1 = (uint32_t)g[0] | (uint32_t)g[1] << 8 | (uint32_t)g[2] << 16 | (uint32_t)g[3] << 24;
    if (d1 == 0x3901CC3Fu || d1 == 0x47D4D946u) {          /* DirectSound8 / DirectSound : émulé */
        uint32_t obj = host_dsound_create();
        host_log("  CoCreateInstance(classe %s) -> DirectSound émulé", clsid_name(g));
        if (ARG(4)) MEM32(ARG(4)) = obj;
        STDCALL_RET(5, S_OK);
        return;
    }
    if (d1 == 0xD2AC2892u || d1 == 0xD2AC2881u) {          /* DirectMusic Loader / Performance : émulés */
        uint32_t obj = d1 == 0xD2AC2892u ? host_dmusic_loader() : host_dmusic_performance();
        host_log("  CoCreateInstance(classe %s) -> émulé", clsid_name(g));
        if (ARG(4)) MEM32(ARG(4)) = obj;
        STDCALL_RET(5, S_OK);
        return;
    }
    host_log("  CoCreateInstance(classe %s {%02X%02X%02X%02X-...}) -> non disponible pour l'instant",
             clsid_name(g), g[3], g[2], g[1], g[0]);
    if (ARG(4)) MEM32(ARG(4)) = 0;
    STDCALL_RET(5, 0x80040154u);   /* REGDB_E_CLASSNOTREG */
}

/* ===================== Table ===================== */

#define E(n) { #n, w_##n }
const HostShim host_files_shims[] = {
    E(CreateFileA), E(ReadFile), E(SetFilePointer), E(GetFileSize), E(SetEndOfFile), E(GetOverlappedResult),
    E(GetFileAttributesA), E(FindFirstFileA), E(FindNextFileA), E(FindClose), E(CreateDirectoryA),
    E(DeleteFileA), E(RemoveDirectoryA), E(SetCurrentDirectoryA), E(GetFullPathNameA),
    E(SHGetSpecialFolderLocation), E(SHGetPathFromIDListA), E(SHGetMalloc),
    E(CoTaskMemAlloc), E(CoTaskMemFree), E(CoFreeUnusedLibraries), E(CoCreateInstance),
};
#undef E
const size_t host_files_shim_count = sizeof host_files_shims / sizeof host_files_shims[0];
