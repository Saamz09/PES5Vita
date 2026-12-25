/* Fichiers vus par le jeu (couche portable).
 *
 * Chemins : le jeu voit un Windows virtuel.
 *   C:\PES5\...       (dossier d'installation : registre « installdir »)  -> host_os_game_dir()
 *   C:\Documents\...  (SHGetSpecialFolderLocation : réglages, sauvegardes) -> host_os_save_dir()
 *   autre chemin      -> host_os_save_dir()/autres/<lecteur>/... (journalisé)
 * Les chemins relatifs partent du dossier courant du jeu (SetCurrentDirectoryA), les
 * comparaisons ignorent la casse (comme Windows ; le système de fichiers de la Vita aussi).
 *
 * Poignées : 0x00100000 + 4 n (fichiers), 0x00180000 + 4 n (recherches FindFirstFile),
 * 0x0000F000..F002 (entrée, sortie, erreur standard : le texte va au journal).
 * Lectures « recouvrées » (OVERLAPPED) : faites tout de suite, puis marquées terminées. */
#include "host_port.h"

#include <ctype.h>
#include <strings.h>

#define S(p) ((char *)G2H(p))

void host_port_signal_event(uint32_t h);
int  host_port_is_kernel_object(uint32_t h);
void host_port_close_kernel_object(uint32_t h);

static HostLock *s_lock;
static char s_cwd[260] = PORT_GAME_DIR;
static int s_trace;

/* ===================== Chemins ===================== */

/* Chemin Windows absolu et propre : lecteur, séparateurs '\', sans "." ni "..". */
static void win_normalize(const char *in, char *out, size_t size) {
    char tmp[600];
    if (in[0] && in[1] == ':') snprintf(tmp, sizeof tmp, "%s", in);
    else if (in[0] == '\\' || in[0] == '/') snprintf(tmp, sizeof tmp, "%.2s%s", s_cwd, in);
    else snprintf(tmp, sizeof tmp, "%s\\%s", s_cwd, in);
    for (char *c = tmp; *c; c++) if (*c == '/') *c = '\\';
    /* découpe en éléments */
    char *parts[64];
    int n = 0;
    char *drive = tmp;                         /* "C:" */
    size_t whole = strlen(tmp);                /* "C:" seul : rien à lire après le lecteur */
    tmp[2] = 0;
    for (char *tok = whole > 3 ? strtok(tmp + 3, "\\") : NULL; tok; tok = strtok(NULL, "\\")) {
        if (strcmp(tok, ".") == 0) continue;
        if (strcmp(tok, "..") == 0) { if (n) n--; continue; }
        if (n < 64) parts[n++] = tok;
    }
    size_t len = (size_t)snprintf(out, size, "%c:", toupper((unsigned char)drive[0]));
    if (!n) { snprintf(out + len, size - len, "\\"); return; }
    for (int i = 0; i < n && len < size; i++) len += (size_t)snprintf(out + len, size - len, "\\%s", parts[i]);
}

static int prefix_ci(const char *path, const char *prefix) {
    size_t n = strlen(prefix);
    return strncasecmp(path, prefix, n) == 0 && (path[n] == 0 || path[n] == '\\');
}

void host_port_map_path(const char *win, char *host, size_t size) {
    char abs[600];
    win_normalize(win, abs, sizeof abs);
    const char *rest;
    if (prefix_ci(abs, PORT_GAME_DIR)) {
        rest = abs + strlen(PORT_GAME_DIR);
#if defined(JEU_ECRIT_CHEZ_LUI)
        const char *racine = !*rest || prefix_ci(rest, "\\dat") ? host_os_game_dir() : host_os_save_dir();
#else
        const char *racine = host_os_game_dir();
#endif
        snprintf(host, size, "%s%s", racine, rest);
    } else if (prefix_ci(abs, PORT_DOCS_DIR)) {
        rest = abs + strlen(PORT_DOCS_DIR);
        snprintf(host, size, "%s%s", host_os_save_dir(), rest);
    } else {
        snprintf(host, size, "%s/autres/%c%s", host_os_save_dir(), abs[0], abs + 2);
        static int warned;
        if (warned++ < 20) host_log("  (chemin hors du jeu : %s -> %s)", abs, host);
    }
    for (char *c = host; *c; c++) if (*c == '\\') *c = '/';
    size_t l = strlen(host);
    if (l > 1 && host[l - 1] == '/' && host[l - 2] != ':') host[l - 1] = 0;
}

/* ===================== Poignées de fichiers ===================== */

#define MAX_FILES 256
#define FILE_BASE 0x00100000u
static struct { int used; intptr_t fd; char nom[24]; } s_files[MAX_FILES];

/* Mesure des lectures (tous les threads), pour le détail des images longues
 * (host_port_d3d8_dev.c) : totaux cumulés, et la lecture la plus longue depuis le
 * dernier relevé. Diagnostic seulement : les écarts entre threads sont sans importance. */
static uint64_t s_lect_ticks, s_lect_octets, s_lect_max;
static uint32_t s_lect_n, s_lect_max_octets, s_lect_max_ret;
static char s_lect_max_nom[24];
static void compte_lecture(uint64_t t0, int32_t got, int i) {
    uint64_t d = host_os_perf_counter() - t0;
    __atomic_fetch_add(&s_lect_ticks, d, __ATOMIC_RELAXED);
    __atomic_fetch_add(&s_lect_octets, (uint64_t)(got > 0 ? got : 0), __ATOMIC_RELAXED);
    __atomic_fetch_add(&s_lect_n, 1u, __ATOMIC_RELAXED);
    if (d > s_lect_max) {
        s_lect_max = d;
        s_lect_max_octets = (uint32_t)(got > 0 ? got : 0);
        s_lect_max_ret = MEM32(g_esp);
        memcpy(s_lect_max_nom, s_files[i].nom, sizeof s_lect_max_nom);
    }
}
void host_port_lectures(uint64_t *ticks, uint64_t *octets, uint32_t *n) {
    *ticks = __atomic_load_n(&s_lect_ticks, __ATOMIC_RELAXED);
    *octets = __atomic_load_n(&s_lect_octets, __ATOMIC_RELAXED);
    *n = __atomic_load_n(&s_lect_n, __ATOMIC_RELAXED);
}
/* Lecture la plus longue depuis l'appel précédent (remise à zéro). */
uint64_t host_port_lecture_max(const char **nom, uint32_t *octets, uint32_t *ret) {
    uint64_t m = s_lect_max;
    *nom = s_lect_max_nom; *octets = s_lect_max_octets; *ret = s_lect_max_ret;
    s_lect_max = 0;
    return m;
}

#define STD_IN_H  0x0000F000u
#define STD_OUT_H 0x0000F001u
#define STD_ERR_H 0x0000F002u

static int file_index(uint32_t h) {
    if (h < FILE_BASE || h >= FILE_BASE + 4u * MAX_FILES || (h & 3u)) return -1;
    int i = (int)((h - FILE_BASE) / 4u);
    return s_files[i].used ? i : -1;
}

int host_port_files_close(uint32_t h) {
    int i = file_index(h);
    if (i < 0) return 0;
    host_os_close(s_files[i].fd);
    s_files[i].used = 0;
    return 1;
}

static void w_GetStdHandle(void) {
    uint32_t n = ARG(0);
    STDCALL_RET(1, n == 0xFFFFFFF6u ? STD_IN_H : n == 0xFFFFFFF5u ? STD_OUT_H : n == 0xFFFFFFF4u ? STD_ERR_H : 0xFFFFFFFFu);
}
static void w_SetStdHandle(void) { STDCALL_RET(2, PORT_TRUE); }
static void w_SetHandleCount(void) { STDCALL_RET(1, ARG(0)); }
static void w_GetFileType(void) {
    uint32_t h = ARG(0);
    STDCALL_RET(1, (h >= STD_IN_H && h <= STD_ERR_H) ? 2u /* CHAR */ : file_index(h) >= 0 ? 1u /* DISK */ : 0u);
}

#define GENERIC_READ_  0x80000000u
#define GENERIC_WRITE_ 0x40000000u

static void w_CreateFileA(void) {
    const char *name = S(ARG(0));
    uint32_t access = ARG(1), disp = ARG(4);
    char host[600];
    host_port_map_path(name, host, sizeof host);
    int is_dir = 0;
    int exists = host_os_stat(host, &is_dir, NULL) == 0;
    int write = (access & (GENERIC_WRITE_ | 0x10000000u /* GENERIC_ALL */ | 0x2u | 0x4u)) != 0;
    int flags = (access & GENERIC_READ_ || !write) ? HOST_OPEN_READ : 0;
    if (write) flags |= HOST_OPEN_WRITE;
    uint32_t err = 0;
    switch (disp) {
    case 1: /* CREATE_NEW */
        if (exists) { host_port_set_last_error(80u /* ERROR_FILE_EXISTS */); STDCALL_RET(7, 0xFFFFFFFFu); return; }
        flags |= HOST_OPEN_CREATE | HOST_OPEN_TRUNC | HOST_OPEN_WRITE;
        break;
    case 2: /* CREATE_ALWAYS */
        flags |= HOST_OPEN_CREATE | HOST_OPEN_TRUNC | HOST_OPEN_WRITE;
        if (exists) err = ERROR_ALREADY_EXISTS_;
        break;
    case 4: /* OPEN_ALWAYS */
        flags |= HOST_OPEN_CREATE;
        if (exists) err = ERROR_ALREADY_EXISTS_;
        break;
    case 5: /* TRUNCATE_EXISTING */
        flags |= HOST_OPEN_TRUNC | HOST_OPEN_WRITE;
        break;
    }
    if (!exists && !(flags & HOST_OPEN_CREATE)) {
        if (s_trace) host_log("  CreateFileA(\"%s\") -> introuvable (%s)", name, host);
        host_port_set_last_error(ERROR_FILE_NOT_FOUND_);
        STDCALL_RET(7, 0xFFFFFFFFu);
        return;
    }
    intptr_t fd = host_os_open(host, flags);
    if (fd < 0) {
        host_log("  CreateFileA(\"%s\") -> échec d'ouverture (%s)", name, host);
        host_port_set_last_error(ERROR_ACCESS_DENIED_);
        STDCALL_RET(7, 0xFFFFFFFFu);
        return;
    }
    host_lock_enter(s_lock);
    int i = 0;
    while (i < MAX_FILES && s_files[i].used) i++;
    if (i == MAX_FILES) host_fatal("trop de fichiers ouverts");
    s_files[i].used = 1;
    s_files[i].fd = fd;
    {   const char *b = name;
        for (const char *p = name; *p; p++) if (*p == '\\' || *p == '/') b = p + 1;
        snprintf(s_files[i].nom, sizeof s_files[i].nom, "%s", b);
    }
    host_lock_leave(s_lock);
    if (s_trace || write) host_log("  CreateFileA(\"%s\", %s) -> %s", name, write ? "écriture" : "lecture", host);
    host_port_set_last_error(err);
    STDCALL_RET(7, FILE_BASE + 4u * (uint32_t)i);
}

static int64_t ovl_offset(uint32_t ovl) { return (int64_t)((uint64_t)MEM32(ovl + 12) << 32 | MEM32(ovl + 8)); }
static void ovl_done(uint32_t ovl, uint32_t bytes) {
    MEM32(ovl + 0) = 0;                       /* Internal = STATUS_SUCCESS */
    MEM32(ovl + 4) = bytes;                   /* InternalHigh = octets transférés */
    if (MEM32(ovl + 16)) host_port_signal_event(MEM32(ovl + 16));
}

static void w_ReadFile(void) {
    uint32_t h = ARG(0), buf = ARG(1), n = ARG(2), pread = ARG(3), ovl = ARG(4);
    int i = file_index(h);
    if (i < 0) { host_port_set_last_error(ERROR_INVALID_HANDLE_); STDCALL_RET(5, PORT_FALSE); return; }
    uint64_t t0 = host_os_perf_counter();
    if (ovl) host_os_seek(s_files[i].fd, ovl_offset(ovl), SEEK_SET);
    int32_t got = host_os_read(s_files[i].fd, G2H(buf), n);
    compte_lecture(t0, got, i);
    if (got < 0) { host_port_set_last_error(30u /* ERROR_READ_FAULT */); STDCALL_RET(5, PORT_FALSE); return; }
    if (pread) MEM32(pread) = (uint32_t)got;
    if (ovl) ovl_done(ovl, (uint32_t)got);
    STDCALL_RET(5, PORT_TRUE);
}

static void w_WriteFile(void) {
    uint32_t h = ARG(0), buf = ARG(1), n = ARG(2), pwritten = ARG(3), ovl = ARG(4);
    if (h == STD_OUT_H || h == STD_ERR_H) {
        host_log("  [jeu, console] %.*s", (int)n, S(buf));
        if (pwritten) MEM32(pwritten) = n;
        STDCALL_RET(5, PORT_TRUE);
        return;
    }
    int i = file_index(h);
    if (i < 0) { host_port_set_last_error(ERROR_INVALID_HANDLE_); STDCALL_RET(5, PORT_FALSE); return; }
    if (ovl) host_os_seek(s_files[i].fd, ovl_offset(ovl), SEEK_SET);
    int32_t put = host_os_write(s_files[i].fd, G2H(buf), n);
    if (put < 0) { host_port_set_last_error(29u /* ERROR_WRITE_FAULT */); STDCALL_RET(5, PORT_FALSE); return; }
    if (pwritten) MEM32(pwritten) = (uint32_t)put;
    if (ovl) ovl_done(ovl, (uint32_t)put);
    STDCALL_RET(5, PORT_TRUE);
}

static void w_SetFilePointer(void) {
    uint32_t h = ARG(0), lo = ARG(1), phigh = ARG(2), method = ARG(3);
    int i = file_index(h);
    if (i < 0) { host_port_set_last_error(ERROR_INVALID_HANDLE_); STDCALL_RET(4, 0xFFFFFFFFu); return; }
    int64_t off = phigh ? (int64_t)((uint64_t)MEM32(phigh) << 32 | lo) : (int64_t)(int32_t)lo;
    int64_t pos = host_os_seek(s_files[i].fd, off, method == 0 ? SEEK_SET : method == 1 ? SEEK_CUR : SEEK_END);
    if (pos < 0) { host_port_set_last_error(131u /* ERROR_NEGATIVE_SEEK */); STDCALL_RET(4, 0xFFFFFFFFu); return; }
    if (phigh) MEM32(phigh) = (uint32_t)((uint64_t)pos >> 32);
    host_port_set_last_error(0);
    STDCALL_RET(4, (uint32_t)pos);
}

static void w_GetFileSize(void) {
    uint32_t h = ARG(0), phigh = ARG(1);
    int i = file_index(h);
    if (i < 0) { host_port_set_last_error(ERROR_INVALID_HANDLE_); STDCALL_RET(2, 0xFFFFFFFFu); return; }
    int64_t cur = host_os_seek(s_files[i].fd, 0, SEEK_CUR);
    int64_t end = host_os_seek(s_files[i].fd, 0, SEEK_END);
    host_os_seek(s_files[i].fd, cur, SEEK_SET);
    if (phigh) MEM32(phigh) = (uint32_t)((uint64_t)end >> 32);
    STDCALL_RET(2, (uint32_t)end);
}

static void w_SetEndOfFile(void) {
    host_log("  SetEndOfFile : non pris en charge par la couche portable (ignoré)");
    STDCALL_RET(1, PORT_TRUE);
}
static void w_FlushFileBuffers(void) { STDCALL_RET(1, PORT_TRUE); }
static void w_GetOverlappedResult(void) {
    uint32_t ovl = ARG(1), pbytes = ARG(2);
    if (pbytes) MEM32(pbytes) = MEM32(ovl + 4);
    STDCALL_RET(4, PORT_TRUE);
}

/* ===================== Attributs, dossiers, dossier courant ===================== */

static void w_GetFileAttributesA(void) {
    char host[600];
    host_port_map_path(S(ARG(0)), host, sizeof host);
    int is_dir = 0;
    if (host_os_stat(host, &is_dir, NULL) != 0) {
        host_port_set_last_error(ERROR_FILE_NOT_FOUND_);
        STDCALL_RET(1, 0xFFFFFFFFu);
        return;
    }
    STDCALL_RET(1, is_dir ? 0x10u /* DIRECTORY */ : 0x80u /* NORMAL */);
}

static void w_CreateDirectoryA(void) {
    char host[600];
    host_port_map_path(S(ARG(0)), host, sizeof host);
    int is_dir = 0;
    if (host_os_stat(host, &is_dir, NULL) == 0) { host_port_set_last_error(ERROR_ALREADY_EXISTS_); STDCALL_RET(2, PORT_FALSE); return; }
    int ok = host_os_mkdir(host) == 0;
    host_log("  CreateDirectoryA(\"%s\") -> %s", S(ARG(0)), ok ? host : "échec");
    if (!ok) host_port_set_last_error(ERROR_PATH_NOT_FOUND_);
    STDCALL_RET(2, ok ? PORT_TRUE : PORT_FALSE);
}

static void w_DeleteFileA(void) {
    char host[600];
    host_port_map_path(S(ARG(0)), host, sizeof host);
    int ok = host_os_remove(host, 0) == 0;
    host_log("  DeleteFileA(\"%s\") -> %s", S(ARG(0)), ok ? "supprimé" : "échec");
    if (!ok) host_port_set_last_error(ERROR_FILE_NOT_FOUND_);
    STDCALL_RET(1, ok ? PORT_TRUE : PORT_FALSE);
}

static void w_RemoveDirectoryA(void) {
    char host[600];
    host_port_map_path(S(ARG(0)), host, sizeof host);
    int ok = host_os_remove(host, 1) == 0;
    if (!ok) host_port_set_last_error(ERROR_PATH_NOT_FOUND_);
    STDCALL_RET(1, ok ? PORT_TRUE : PORT_FALSE);
}

static void w_SetCurrentDirectoryA(void) {
    char abs[600], host[600];
    win_normalize(S(ARG(0)), abs, sizeof abs);
    host_port_map_path(abs, host, sizeof host);
    int is_dir = 0;
    int ok = host_os_stat(host, &is_dir, NULL) == 0 && is_dir;
    if (ok) snprintf(s_cwd, sizeof s_cwd, "%s", abs);
    else host_port_set_last_error(ERROR_PATH_NOT_FOUND_);
    host_log("  SetCurrentDirectoryA(\"%s\") -> %s (%s)", S(ARG(0)), ok ? "ok" : "introuvable", host);
    STDCALL_RET(1, ok ? PORT_TRUE : PORT_FALSE);
}

static void w_GetCurrentDirectoryA(void) {
    uint32_t n = ARG(0), buf = ARG(1);
    uint32_t len = (uint32_t)strlen(s_cwd);
    if (n <= len) { STDCALL_RET(2, len + 1); return; }
    memcpy(G2H(buf), s_cwd, len + 1);
    STDCALL_RET(2, len);
}

static void w_GetFullPathNameA(void) {
    uint32_t n = ARG(1), buf = ARG(2), filepart = ARG(3);
    char abs[600];
    win_normalize(S(ARG(0)), abs, sizeof abs);
    uint32_t len = (uint32_t)strlen(abs);
    if (n <= len) { STDCALL_RET(4, len + 1); return; }
    memcpy(G2H(buf), abs, len + 1);
    if (filepart) {
        char *slash = strrchr(abs, '\\');
        MEM32(filepart) = slash ? buf + (uint32_t)(slash + 1 - abs) : buf;
    }
    STDCALL_RET(4, len);
}

static void w_GetDriveTypeA(void) { STDCALL_RET(1, 3u /* DRIVE_FIXED */); }

/* ===================== Recherche (FindFirstFile) ===================== */

#define MAX_FINDS 32
#define FIND_BASE 0x00180000u
static struct { int used; void *dir; char mask[260]; } s_finds[MAX_FINDS];

static int wild_match(const char *m, const char *s) {
    for (; *m; m++, s++) {
        if (*m == '*') {
            while (m[1] == '*') m++;
            if (!m[1]) return 1;
            for (; *s; s++) if (wild_match(m + 1, s)) return 1;
            return 0;
        }
        if (!*s) return 0;
        if (*m != '?' && tolower((unsigned char)*m) != tolower((unsigned char)*s)) return 0;
    }
    return *s == 0;
}

/* WIN32_FIND_DATAA : attributs +0, dates +4/+12/+20, taille haute +28, basse +32, nom +44 (260). */
static void fill_find_data(uint32_t p, const char *name, int is_dir, int64_t size) {
    memset(G2H(p), 0, 320);
    MEM32(p) = is_dir ? 0x10u : 0x80u;
    uint64_t ft = host_os_filetime_now();
    for (int k = 0; k < 3; k++) { MEM32(p + 4 + 8 * k) = (uint32_t)ft; MEM32(p + 8 + 8 * k) = (uint32_t)(ft >> 32); }
    MEM32(p + 28) = (uint32_t)((uint64_t)size >> 32);
    MEM32(p + 32) = (uint32_t)size;
    snprintf(S(p + 44), 260, "%s", name);
}

static int find_next(int i, uint32_t data) {
    if (!s_finds[i].dir) return 0;                /* nom exact, déjà rendu */
    char name[260];
    int is_dir = 0;
    int64_t size = 0;
    while (host_os_dir_next(s_finds[i].dir, name, sizeof name, &is_dir, &size))
        if (wild_match(s_finds[i].mask, name)) { fill_find_data(data, name, is_dir, size); return 1; }
    return 0;
}

static void w_FindFirstFileA(void) {
    const char *pattern = S(ARG(0));
    uint32_t data = ARG(1);
    char abs[600], dirwin[600], host[600];
    win_normalize(pattern, abs, sizeof abs);
    char *slash = strrchr(abs, '\\');
    const char *mask = slash ? slash + 1 : abs;
    snprintf(dirwin, sizeof dirwin, "%.*s", slash ? (int)(slash - abs) : 0, abs);
    if (strlen(dirwin) == 2) strcat(dirwin, "\\");
    host_port_map_path(dirwin, host, sizeof host);
    host_lock_enter(s_lock);
    int i = 0;
    while (i < MAX_FINDS && s_finds[i].used) i++;
    if (i == MAX_FINDS) host_fatal("trop de recherches FindFirstFile ouvertes");
    s_finds[i].used = 1;
    host_lock_leave(s_lock);
    snprintf(s_finds[i].mask, sizeof s_finds[i].mask, "%s", strcmp(mask, "*.*") == 0 ? "*" : mask);
    int found, is_dir = 0;
    int64_t size = 0;
    if (strpbrk(mask, "*?")) {
        s_finds[i].dir = host_os_dir_open(host);
        found = find_next(i, data);
    } else {
        /* Nom exact : le fichier peut être dans le dossier de sauvegarde et non dans celui du jeu, comme le
         * settings.dat de PES4 ; sa présence est donc cherchée par le même chemin que pour l'ouvrir. */
        s_finds[i].dir = NULL;
        host_port_map_path(abs, host, sizeof host);
        found = host_os_stat(host, &is_dir, &size) == 0;
        if (found) fill_find_data(data, mask, is_dir, size);
    }
    host_log("  FindFirstFileA(\"%s\") -> %s", pattern, found ? "trouvé" : "rien");
    if (!found) {
        if (s_finds[i].dir) host_os_dir_close(s_finds[i].dir);
        s_finds[i].used = 0;
        host_port_set_last_error(ERROR_FILE_NOT_FOUND_);
        STDCALL_RET(2, 0xFFFFFFFFu);
        return;
    }
    STDCALL_RET(2, FIND_BASE + 4u * (uint32_t)i);
}

static int find_index(uint32_t h) {
    if (h < FIND_BASE || h >= FIND_BASE + 4u * MAX_FINDS || (h & 3u)) return -1;
    int i = (int)((h - FIND_BASE) / 4u);
    return s_finds[i].used ? i : -1;
}

static void w_FindNextFileA(void) {
    int i = find_index(ARG(0));
    if (i < 0 || !find_next(i, ARG(1))) { host_port_set_last_error(ERROR_NO_MORE_FILES_); STDCALL_RET(2, PORT_FALSE); return; }
    STDCALL_RET(2, PORT_TRUE);
}

static void w_FindClose(void) {
    int i = find_index(ARG(0));
    if (i >= 0) { if (s_finds[i].dir) host_os_dir_close(s_finds[i].dir); s_finds[i].used = 0; }
    STDCALL_RET(1, i >= 0 ? PORT_TRUE : PORT_FALSE);
}

/* ===================== CloseHandle : toutes les poignées ===================== */

static void w_CloseHandle(void) {
    uint32_t h = ARG(0);
    if (host_port_files_close(h)) { STDCALL_RET(1, PORT_TRUE); return; }
    if (host_port_is_kernel_object(h)) { host_port_close_kernel_object(h); STDCALL_RET(1, PORT_TRUE); return; }
    STDCALL_RET(1, PORT_TRUE);              /* pseudo-poignées, poignées standard, factices */
}

/* ===================== Table ===================== */

#define E(n) { #n, w_##n }
const HostShim host_port_files_shims[] = {
    E(GetStdHandle), E(SetStdHandle), E(SetHandleCount), E(GetFileType),
    E(CreateFileA), E(ReadFile), E(WriteFile), E(SetFilePointer), E(GetFileSize), E(SetEndOfFile),
    E(FlushFileBuffers), E(GetOverlappedResult),
    E(GetFileAttributesA), E(CreateDirectoryA), E(DeleteFileA), E(RemoveDirectoryA),
    E(SetCurrentDirectoryA), E(GetCurrentDirectoryA), E(GetFullPathNameA), E(GetDriveTypeA),
    E(FindFirstFileA), E(FindNextFileA), E(FindClose), E(CloseHandle),
};
#undef E
const size_t host_port_files_shim_count = sizeof host_port_files_shims / sizeof host_port_files_shims[0];

void host_port_files_init(void) {
    s_lock = host_lock_create();
    s_trace = getenv("PES5_TRACE_FILES") != NULL;
    /* La racine « C:\ » doit exister : pour enregistrer ses options, le jeu crée le chemin
     * dossier par dossier en partant du lecteur, et tout échec autre que « existe déjà »
     * devient le message « Pas assez d'espace sur le disque dur ». */
    char root[600];
    snprintf(root, sizeof root, "%s/autres", host_os_save_dir());
    host_os_mkdir(root);
    snprintf(root, sizeof root, "%s/autres/C", host_os_save_dir());
    host_os_mkdir(root);
    host_log("Fichiers : %s = %s, %s = %s", PORT_GAME_DIR, host_os_game_dir(), PORT_DOCS_DIR, host_os_save_dir());
}
