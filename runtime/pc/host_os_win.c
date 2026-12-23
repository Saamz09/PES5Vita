/* host_os.h pour Windows : sert à pes5_pc.exe (verrous, temps, journal) et à
 * pes5_port.exe, la couche Windows portable testée sur PC avant la Vita
 * (mémoire, fichiers, dossiers).
 *
 * pes5_port.exe :
 *   PES5_PORT_EXE  : PES5.exe à charger (défaut game\PES5.exe)
 *   PES5_PORT_GAME : dossier des données du jeu (défaut C:\Gxming\Pro Evolution Soccer 5)
 *   sauvegardes et réglages : <dossier de l'exe>\port_save */
#include "host_os.h"
#include "jeu.h"

#include <stdlib.h>
#include <string.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>                      /* timeBeginPeriod */

/* ---- Verrous ---- */
struct HostLock { CRITICAL_SECTION cs; };

HostLock *host_lock_create(void) {
    HostLock *l = malloc(sizeof *l);
    InitializeCriticalSection(&l->cs);
    return l;
}
void host_lock_enter(HostLock *l) { EnterCriticalSection(&l->cs); }
int host_lock_try(HostLock *l) { return TryEnterCriticalSection(&l->cs) != 0; }

static CRITICAL_SECTION s_wake_cs;
static CONDITION_VARIABLE s_wake_cv;
static volatile LONG s_wake_gen, s_wake_waiters;
void host_os_wake_init(void) { InitializeCriticalSection(&s_wake_cs); InitializeConditionVariable(&s_wake_cv); }
uint32_t host_os_wake_gen(void) { return (uint32_t)InterlockedCompareExchange(&s_wake_gen, 0, 0); }
void host_os_wake_all(void) {
    InterlockedIncrement(&s_wake_gen);
    if (!InterlockedCompareExchange(&s_wake_waiters, 0, 0)) return;
    EnterCriticalSection(&s_wake_cs);
    WakeAllConditionVariable(&s_wake_cv);
    LeaveCriticalSection(&s_wake_cs);
}
void host_os_wait_wake(uint32_t seen, uint32_t max_ms) {
    EnterCriticalSection(&s_wake_cs);
    InterlockedIncrement(&s_wake_waiters);
    if ((uint32_t)InterlockedCompareExchange(&s_wake_gen, 0, 0) == seen) SleepConditionVariableCS(&s_wake_cv, &s_wake_cs, max_ms);
    InterlockedDecrement(&s_wake_waiters);
    LeaveCriticalSection(&s_wake_cs);
}
void host_lock_leave(HostLock *l) { LeaveCriticalSection(&l->cs); }

struct HostEvent { HANDLE h; };
HostEvent *host_os_event_create(void) {
    HostEvent *e = malloc(sizeof *e);
    e->h = CreateEventA(NULL, FALSE, FALSE, NULL);
    return e;
}
void host_os_event_signal(HostEvent *e) { SetEvent(e->h); }
void host_os_event_wait(HostEvent *e, uint32_t max_ms) { WaitForSingleObject(e->h, max_ms); }

/* ---- Temps ---- */
uint32_t host_os_thread_id(void) { return GetCurrentThreadId(); }
/* PES5_VITE=n[@image] : l'horloge du jeu avance n fois plus vite, pour raccourcir les essais
 * scriptés (le jeu règle son rythme dessus ; le son, lui, garde sa vitesse). Avec @image, elle
 * reprend sa vitesse normale à cette image, sans saut. */
typedef struct { uint32_t n; uint64_t ms, qpc; } Vite;      /* heure du jeu = heure réelle * n + décalage */
static uint32_t s_vite_fin;
static const Vite *volatile s_vite;
static const Vite *vite(void) {
    static Vite v = {1, 0, 0};
    if (!s_vite) {
        const char *e = getenv("PES5_VITE"), *at = e ? strchr(e, '@') : NULL;
        if (e && atoi(e) > 1) { v.n = (uint32_t)atoi(e); timeBeginPeriod(1); }
        if (at) s_vite_fin = (uint32_t)strtoul(at + 1, NULL, 10);
        s_vite = &v;
    }
    return s_vite;
}
void host_os_vite_image(uint32_t image) {
    static Vite v = {1, 0, 0};
    const Vite *a = vite();
    if (!s_vite_fin || image != s_vite_fin || a->n == 1) return;
    LARGE_INTEGER q; QueryPerformanceCounter(&q);
    v.ms = GetTickCount64() * (a->n - 1); v.qpc = (uint64_t)q.QuadPart * (a->n - 1);
    s_vite = &v;
}
uint32_t host_os_ticks_ms(void) { const Vite *v = vite(); return (uint32_t)(GetTickCount64() * v->n + v->ms); }
uint64_t host_os_perf_counter(void) { const Vite *v = vite(); LARGE_INTEGER q; QueryPerformanceCounter(&q); return (uint64_t)q.QuadPart * v->n + v->qpc; }
uint64_t host_os_perf_frequency(void) { LARGE_INTEGER v; QueryPerformanceFrequency(&v); return (uint64_t)v.QuadPart; }
void host_os_sleep_ms(uint32_t ms) { uint32_t n = vite()->n; Sleep(ms && ms != INFINITE ? (ms + n - 1) / n : ms); }
uint64_t host_os_filetime_now(void) {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return (uint64_t)ft.dwHighDateTime << 32 | ft.dwLowDateTime;
}
void host_os_local_time(HostTime *t) {
    SYSTEMTIME s;
    GetLocalTime(&s);
    t->year = s.wYear; t->month = s.wMonth; t->dow = s.wDayOfWeek; t->day = s.wDay;
    t->hour = s.wHour; t->minute = s.wMinute; t->second = s.wSecond; t->ms = s.wMilliseconds;
}

/* ---- Journal, fichiers de travail, fin ---- */
void host_os_log_write(const char *s, size_t n) { fwrite(s, 1, n, stdout); fflush(stdout); }

static void exe_dir(char *out, size_t size) {
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, sizeof path);
    char *slash = strrchr(path, '\\');
    if (slash) *slash = 0;
    snprintf(out, size, "%s", path);
}

void host_os_data_path(const char *name, char *out, size_t size) {
    char dir[MAX_PATH];
    exe_dir(dir, sizeof dir);
    snprintf(out, size, "%s\\%s", dir, name);
}

void host_os_exit(int code) { fflush(stdout); exit(code); }

/* ---- Démarrage ---- */
void *host_os_alloc_guest(uint32_t size) {
    /* Les 64 premiers Ko restent non engagés : un déréférencement de NULL plante net. */
    char *mem = VirtualAlloc(NULL, size, MEM_RESERVE, PAGE_NOACCESS);
    if (!mem) return NULL;
    if (!VirtualAlloc(mem + 0x10000, size - 0x10000, MEM_COMMIT, PAGE_READWRITE)) return NULL;
    return mem;
}

static void (*s_big_fn)(void);
static DWORD WINAPI big_thread(LPVOID arg) { (void)arg; s_big_fn(); return 0; }
void host_os_run_big_thread(void (*fn)(void), uint32_t stack_bytes) {
    s_big_fn = fn;
    HANDLE h = CreateThread(NULL, stack_bytes, big_thread, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    WaitForSingleObject(h, INFINITE);
}

typedef struct { void (*fn)(void *); void *arg; } ThreadStart;
static DWORD WINAPI thread_tramp(LPVOID p) {
    ThreadStart t = *(ThreadStart *)p;
    free(p);
    t.fn(t.arg);
    return 0;
}
int host_os_thread_create(void (*fn)(void *), void *arg, uint32_t stack_bytes) {
    ThreadStart *t = malloc(sizeof *t);
    t->fn = fn;
    t->arg = arg;
    HANDLE h = CreateThread(NULL, stack_bytes, thread_tramp, t, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (!h) { free(t); return 0; }
    CloseHandle(h);
    return 1;
}

void host_os_thread_info(uint32_t tid, char *out, size_t size, uint64_t *cpu_us) {
    if (size) out[0] = 0;
    *cpu_us = 0;
    HANDLE h = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, tid);
    if (!h) { snprintf(out, size, "terminé"); return; }
    FILETIME c, e, k, u;
    if (GetThreadTimes(h, &c, &e, &k, &u)) {
        uint64_t t = ((uint64_t)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((uint64_t)u.dwHighDateTime << 32 | u.dwLowDateTime);
        *cpu_us = t / 10u;
    }
    CloseHandle(h);
}

const char *host_os_exe_file(void) {
    const char *e = getenv("PES5_PORT_EXE");
    return e ? e : JEU_PC_EXE;
}
const char *host_os_game_dir(void) {
    const char *e = getenv("PES5_PORT_GAME");
    return e ? e : JEU_PC_DONNEES;
}
const char *host_os_save_dir(void) {
    static char dir[MAX_PATH];
    if (!dir[0]) {
        exe_dir(dir, sizeof dir);
        strncat(dir, "\\port_save", sizeof dir - strlen(dir) - 1);
        CreateDirectoryA(dir, NULL);
    }
    return dir;
}

/* ---- Fichiers ---- */
intptr_t host_os_open(const char *path, int flags) {
    DWORD access = 0, disp;
    if (flags & HOST_OPEN_READ) access |= GENERIC_READ;
    if (flags & HOST_OPEN_WRITE) access |= GENERIC_WRITE;
    if (flags & HOST_OPEN_CREATE) disp = (flags & HOST_OPEN_TRUNC) ? CREATE_ALWAYS : OPEN_ALWAYS;
    else disp = (flags & HOST_OPEN_TRUNC) ? TRUNCATE_EXISTING : OPEN_EXISTING;
    HANDLE h = CreateFileA(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, disp, FILE_ATTRIBUTE_NORMAL, NULL);
    return h == INVALID_HANDLE_VALUE ? -1 : (intptr_t)h;
}
int32_t host_os_read(intptr_t f, void *buf, uint32_t n) {
    DWORD got = 0;
    return ReadFile((HANDLE)f, buf, n, &got, NULL) ? (int32_t)got : -1;
}
int32_t host_os_write(intptr_t f, const void *buf, uint32_t n) {
    DWORD put = 0;
    return WriteFile((HANDLE)f, buf, n, &put, NULL) ? (int32_t)put : -1;
}
int64_t host_os_seek(intptr_t f, int64_t off, int whence) {
    LARGE_INTEGER d, pos;
    d.QuadPart = off;
    DWORD m = whence == SEEK_SET ? FILE_BEGIN : whence == SEEK_CUR ? FILE_CURRENT : FILE_END;
    return SetFilePointerEx((HANDLE)f, d, &pos, m) ? pos.QuadPart : -1;
}
void host_os_close(intptr_t f) { CloseHandle((HANDLE)f); }

int host_os_stat(const char *path, int *is_dir, int64_t *size) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &a)) return -1;
    if (is_dir) *is_dir = (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (size) *size = (int64_t)a.nFileSizeHigh << 32 | a.nFileSizeLow;
    return 0;
}
int host_os_mkdir(const char *path) { return CreateDirectoryA(path, NULL) ? 0 : -1; }
int host_os_remove(const char *path, int is_dir) { return (is_dir ? RemoveDirectoryA(path) : DeleteFileA(path)) ? 0 : -1; }

typedef struct { HANDLE h; WIN32_FIND_DATAA fd; int pending; } DirIter;
void *host_os_dir_open(const char *path) {
    char pat[MAX_PATH];
    snprintf(pat, sizeof pat, "%s\\*", path);
    DirIter *d = malloc(sizeof *d);
    d->h = FindFirstFileA(pat, &d->fd);
    if (d->h == INVALID_HANDLE_VALUE) { free(d); return NULL; }
    d->pending = 1;
    return d;
}
int host_os_dir_next(void *dv, char *name, size_t size, int *is_dir, int64_t *bytes) {
    DirIter *d = dv;
    for (;;) {
        if (!d->pending && !FindNextFileA(d->h, &d->fd)) return 0;
        d->pending = 0;
        if (strcmp(d->fd.cFileName, ".") == 0 || strcmp(d->fd.cFileName, "..") == 0) continue;
        snprintf(name, size, "%s", d->fd.cFileName);
        if (is_dir) *is_dir = (d->fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (bytes) *bytes = (int64_t)d->fd.nFileSizeHigh << 32 | d->fd.nFileSizeLow;
        return 1;
    }
}
void host_os_dir_close(void *dv) { DirIter *d = dv; FindClose(d->h); free(d); }
