/*
 * shimapi173.c - RetroExtender shim, batch 173: the Restart Manager
 *                (RSTRTMGR.DLL, Windows Vista)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A setup program names the files it is going to replace and asks which
 * programs and services use them; it can have them closed and started again.
 * Installers do so wherever they see Windows Vista or later: Office 2007's
 * service packs (a delay import, an exception where the DLL is missing), Inno
 * Setup, Windows Installer 4.
 *
 * Who uses a file is found among the modules of every process (toolhelp,
 * shimapi29.c): programs and DLLs, not data files that are merely open.
 * Programs are asked to end the way Windows does it at the end of a session,
 * then with WM_CLOSE; they are ended by force only when the caller says so.
 * Services are stopped, and started again by RmRestart.  A program is
 * never started again: that needs its RegisterApplicationRestart, which no
 * system before Windows Vista keeps for it, and bRestartable says so.
 */
#include <windows.h>
#include <winsvc.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

typedef struct { DWORD pid; FILETIME start; } UP173;                    /* RM_UNIQUE_PROCESS */
typedef struct { UP173 p; WCHAR app[256], svc[64]; int type; ULONG status; DWORD session; BOOL restartable; } PI173;     /* RM_PROCESS_INFO */
enum { UNKNOWN173, MAINWIN173, OTHERWIN173, SERVICE173, EXPLORER173, CONSOLE173, CRITICAL173 = 1000 };
#define ST_RUN173     1
#define ST_STOP173    2
#define ST_OTHER173   4
#define ST_RESTART173 8
#define ST_ERRSTOP173 0x10
#define ST_ERRSTART173 0x20
#define ST_NOSTOP173  0x40
#define ST_NOSTART173 0x80
#define WHY_DENIED173 1
#define WHY_CRIT173   4
#define WHY_SELF173   0x10
#define E_ARGS173     160                                /* ERROR_BAD_ARGUMENTS */
#define E_NOACTION173 350                                /* ERROR_FAIL_NOACTION_REBOOT */
#define E_SHUTDOWN173 351                                /* ERROR_FAIL_SHUTDOWN */
#define E_RESTART173  352                                /* ERROR_FAIL_RESTART */
#define E_SESSIONS173 353                                /* ERROR_MAX_SESSIONS_REACHED */
typedef void (WINAPI *CB173)(UINT);

typedef struct { DWORD dwSize, cntUsage, pid; ULONG_PTR heap; DWORD mod, threads, parent; LONG pri; DWORD fl; WCHAR exe[MAX_PATH]; } PE173;       /* PROCESSENTRY32W */
typedef struct { DWORD dwSize, id, pid, g, p; BYTE *base; DWORD size; HMODULE h; WCHAR name[256], path[MAX_PATH]; } ME173;      /* MODULEENTRY32W */
HANDLE WINAPI rex_CreateToolhelp32Snapshot(DWORD fl, DWORD pid);
BOOL WINAPI rex_Process32FirstW(HANDLE s, PVOID pe); BOOL WINAPI rex_Process32NextW(HANDLE s, PVOID pe);
BOOL WINAPI rex_Module32FirstW(HANDLE s, LPVOID me); BOOL WINAPI rex_Module32NextW(HANDLE s, LPVOID me);
DWORD WINAPI rex_GetShortPathNameW(LPCWSTR l, LPWSTR s, DWORD n);
BOOL WINAPI rex_GetFileVersionInfoW(LPCWSTR f, DWORD h, DWORD n, LPVOID d);
DWORD WINAPI rex_GetFileVersionInfoSizeW(LPCWSTR f, LPDWORD h);
BOOL WINAPI rex_VerQueryValueW(LPCVOID b, LPCWSTR sub, LPVOID *p, PUINT n);
BOOL WINAPI rex_GetProcessTimes(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME, LPFILETIME);

typedef struct { WCHAR path[MAX_PATH], sh[MAX_PATH]; } FI173;           /* a file as named, and its 8.3 path */
typedef struct { int act, kind; UP173 p; WCHAR name[MAX_PATH]; } FL173; /* a filter; kind 1 module, 2 process, 3 service */
typedef struct {
    int used; WCHAR key[33]; volatile LONG cancel;
    FI173 *file; UINT nf; UP173 *app; UINT na; WCHAR (*svc)[256]; UINT ns; FL173 *fil; UINT nfil;
    PI173 *list; UINT nl; DWORD why; int have;
} SES173;
static SES173 g_ses[64]; static CRITICAL_SECTION g_cs173; static LONG g_csi173;
static void lock173(void) { rexl_cs_once(&g_csi173, &g_cs173); EnterCriticalSection(&g_cs173); }
#define unlock173() LeaveCriticalSection(&g_cs173)

static int up173(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c < 128 ? c : (int)(DWORD_PTR)CharUpperW((LPWSTR)(DWORD_PTR)c); }
static int same173(const WCHAR *a, const WCHAR *b) { for (; *a && up173(*a) == up173(*b); a++, b++) ; return !*a && !*b; }
static void copy173(WCHAR *d, const WCHAR *s, int n) { int i; for (i = 0; s && s[i] && i < n - 1; i++) d[i] = s[i]; d[i] = 0; }
static const WCHAR *base173(const WCHAR *p) { const WCHAR *b = p; for (; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1; return b; }
static void *grow173(void *old, UINT n, UINT more, UINT size)
{
    BYTE *q = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)(n + more) * size + 4);
    if (q && old) { memcpy(q, old, (SIZE_T)n * size); HeapFree(GetProcessHeap(), 0, old); }
    return q;
}
static void shortp173(const WCHAR *p, WCHAR *o) { DWORD n = rex_GetShortPathNameW(p, o, MAX_PATH); if (!n || n >= MAX_PATH) copy173(o, p, MAX_PATH); }
/* the session of a handle, which counts from 0 as Windows' does.  The caller
 * holds the lock */
static SES173 *ses173(DWORD h) { return h < 64 && g_ses[h].used ? &g_ses[h] : NULL; }
static void forget173(SES173 *s) { if (s->list) HeapFree(GetProcessHeap(), 0, s->list); s->list = NULL; s->nl = 0; s->have = 0; s->why = 0; }

REXAPI DWORD WINAPI rex_RmStartSession(DWORD *h, DWORD fl, WCHAR *key)
{
    static LONG count; DWORD i, k, r = E_SESSIONS173; LARGE_INTEGER c;
    if (!h || !key || fl) return E_ARGS173;
    lock173();
    for (i = 0; i < 64; i++) if (!g_ses[i].used) {
        DWORD v[4]; SES173 *s = &g_ses[i];
        memset(s, 0, sizeof *s); s->used = 1;
        QueryPerformanceCounter(&c); v[0] = c.LowPart ^ GetTickCount(); v[1] = GetCurrentProcessId() * 2654435761UL; v[2] = (DWORD)c.HighPart ^ GetCurrentThreadId() * 40503UL ^ i; v[3] = (DWORD)InterlockedIncrement(&count) ^ (DWORD)(ULONG_PTR)s;
        for (k = 0; k < 32; k++) s->key[k] = (WCHAR)"0123456789abcdef"[v[k / 8] >> (k % 8 * 4) & 15];
        copy173(key, s->key, 33); *h = i; r = 0; break;
    }
    unlock173();
    return r;
}
/* a session is known to the process that opened it only */
REXAPI DWORD WINAPI rex_RmJoinSession(DWORD *h, const WCHAR *key)
{
    DWORD i, r = E_ARGS173;
    if (!h || !key) return r;
    lock173(); for (i = 0; i < 64; i++) if (g_ses[i].used && same173(g_ses[i].key, key)) { *h = i; r = 0; break; } unlock173();
    return r;
}
REXAPI DWORD WINAPI rex_RmEndSession(DWORD h)
{
    SES173 *s; DWORD r = ERROR_INVALID_HANDLE;
    lock173();
    if ((s = ses173(h)) != NULL) {
        forget173(s);
        if (s->file) HeapFree(GetProcessHeap(), 0, s->file);
        if (s->app) HeapFree(GetProcessHeap(), 0, s->app);
        if (s->svc) HeapFree(GetProcessHeap(), 0, s->svc);
        if (s->fil) HeapFree(GetProcessHeap(), 0, s->fil);
        memset(s, 0, sizeof *s); r = 0;
    }
    unlock173();
    return r;
}
REXAPI DWORD WINAPI rex_RmRegisterResources(DWORD h, UINT nf, LPCWSTR *f, UINT na, UP173 *a, UINT ns, LPCWSTR *sv)
{
    SES173 *s; UINT i; DWORD r = 0; void *q;
    if ((nf && !f) || (na && !a) || (ns && !sv)) return E_ARGS173;
    lock173();
    if ((s = ses173(h)) == NULL) { unlock173(); return ERROR_INVALID_HANDLE; }
    forget173(s);
    if (nf) {
        if ((q = grow173(s->file, s->nf, nf, sizeof(FI173))) == NULL) r = ERROR_OUTOFMEMORY;
        else for (s->file = (FI173 *)q, i = 0; i < nf; i++) {
            LPWSTR part; FI173 *o = &s->file[s->nf]; DWORD n;
            if (!f[i]) continue;
            n = GetFullPathNameW(f[i], MAX_PATH, o->path, &part);
            if (!n || n >= MAX_PATH) copy173(o->path, f[i], MAX_PATH);
            shortp173(o->path, o->sh); s->nf++;
        }
    }
    if (na && !r) { if ((q = grow173(s->app, s->na, na, sizeof(UP173))) == NULL) r = ERROR_OUTOFMEMORY; else { s->app = (UP173 *)q; memcpy(s->app + s->na, a, na * sizeof(UP173)); s->na += na; } }
    if (ns && !r) { if ((q = grow173(s->svc, s->ns, ns, sizeof *s->svc)) == NULL) r = ERROR_OUTOFMEMORY; else for (s->svc = (WCHAR (*)[256])q, i = 0; i < ns; i++) if (sv[i]) copy173(s->svc[s->ns++], sv[i], 256); }
    unlock173();
    return r;
}

/* ---- who it is ---- */
typedef struct { DWORD pid; int main, any; HWND w[64]; int n; } WF173;
static BOOL CALLBACK win173(HWND w, LPARAM l)
{
    WF173 *f = (WF173 *)l; DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != f->pid) return TRUE;
    f->any = 1; if (IsWindowVisible(w) && !GetWindow(w, GW_OWNER)) f->main = 1;
    if (f->n < 64) f->w[f->n++] = w;
    return TRUE;
}
static void windows173(DWORD pid, WF173 *f) { memset(f, 0, sizeof *f); f->pid = pid; EnumWindows(win173, (LPARAM)f); }
static int started173(DWORD pid, FILETIME *t)            /* 0: it may not be asked */
{
    FILETIME e, k, u; HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid); int r = 0;
    memset(t, 0, sizeof *t);
    if (p) { r = rex_GetProcessTimes(p, t, &e, &k, &u) != 0; CloseHandle(p); }
    return r;
}
/* the program's description out of its version information */
static void describe173(const WCHAR *file, WCHAR *o)
{
    static const WCHAR tr[] = { '\\','V','a','r','F','i','l','e','I','n','f','o','\\','T','r','a','n','s','l','a','t','i','o','n',0 };
    DWORD z = 0, n = rex_GetFileVersionInfoSizeW(file, &z); BYTE *b = n ? (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n + 16) : NULL; WORD *t = NULL; UINT c = 0; WCHAR *v = NULL;
    copy173(o, base173(file), 256);
    if (b && rex_GetFileVersionInfoW(file, 0, n, b) && rex_VerQueryValueW(b, tr, (LPVOID *)&t, &c) && c >= 4) {
        char q[60]; WCHAR w[60]; int i;
        wsprintfA(q, "\\StringFileInfo\\%04x%04x\\FileDescription", t[0], t[1]);
        for (i = 0; (w[i] = (WCHAR)(BYTE)q[i]) != 0; i++) ;
        if (rex_VerQueryValueW(b, w, (LPVOID *)&v, &c) && c > 1 && v && v[0]) copy173(o, v, 256);
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
}
static int is173(const WCHAR *w, const char *const *n) { for (; *n; n++) { const char *a = *n; const WCHAR *p = w; for (; *a && up173(*p) == *a; a++, p++) ; if (!*a && !*p) return 1; } return 0; }
static const char *const CRIT173[] = { "CSRSS.EXE", "SMSS.EXE", "WINLOGON.EXE", "LSASS.EXE", "SERVICES.EXE", "SCREG.EXE", "SYSTEM", NULL };
static const char *const SHELL173[] = { "EXPLORER.EXE", "PROGMAN.EXE", NULL };
/* the running services: name and program */
typedef struct { WCHAR name[64], shown[256], sh[MAX_PATH]; } SV173;
static SV173 *services173(UINT *cnt)
{
    SC_HANDLE m = OpenSCManagerW(NULL, NULL, SC_MANAGER_ENUMERATE_SERVICE | SC_MANAGER_CONNECT), h; DWORD need = 0, n = 0, res = 0, i, x; BYTE *b, *c; SV173 *o = NULL;
    *cnt = 0;
    if (!m) return NULL;
    EnumServicesStatusW(m, SERVICE_WIN32, SERVICE_ACTIVE, NULL, 0, &need, &n, &res);
    b = need ? (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, need + 2048) : NULL; res = 0;
    if (b && EnumServicesStatusW(m, SERVICE_WIN32, SERVICE_ACTIVE, (LPENUM_SERVICE_STATUSW)b, need + 2048, &x, &n, &res) && n && (o = (SV173 *)grow173(NULL, 0, n, sizeof *o)) != NULL) {
        const ENUM_SERVICE_STATUSW *e = (const ENUM_SERVICE_STATUSW *)b;
        for (i = 0; i < n; i++) {
            SV173 *s = &o[(*cnt)++]; WCHAR p[MAX_PATH], q[MAX_PATH]; int k = 0, j = 0, quo = 0;
            copy173(s->name, e[i].lpServiceName, 64); copy173(s->shown, e[i].lpDisplayName, 256);
            if ((h = OpenServiceW(m, e[i].lpServiceName, SERVICE_QUERY_CONFIG)) == NULL) continue;
            c = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 4096);
            if (c && QueryServiceConfigW(h, (LPQUERY_SERVICE_CONFIGW)c, 4096, &x)) {
                const WCHAR *l = ((LPQUERY_SERVICE_CONFIGW)c)->lpBinaryPathName;
                if (l && l[0] == '"') { quo = 1; k = 1; }
                for (; l && l[k] && j < MAX_PATH - 1; k++) { if (quo ? l[k] == '"' : l[k] == ' ' && j > 4 && p[j - 4] == '.') break; p[j++] = l[k]; }
                p[j] = 0;
                if (ExpandEnvironmentStringsW(p, q, MAX_PATH)) shortp173(q, s->sh);
            }
            if (c) HeapFree(GetProcessHeap(), 0, c);
            CloseServiceHandle(h);
        }
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
    CloseServiceHandle(m);
    return o;
}
static PI173 *add173(SES173 *s) { PI173 *q = (PI173 *)grow173(s->list, s->nl, 1, sizeof *q); if (!q) return NULL; s->list = q; return &q[s->nl++]; }

/* the processes that have one of the files loaded, the ones named, the
 * services named.  The caller holds the lock */
static DWORD find173(SES173 *s)
{
    HANDLE ps, ms; PE173 *pe = (PE173 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *pe); ME173 *me = (ME173 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *me);
    DWORD self = GetCurrentProcessId(), r = 0; BOOL ok; UINT i, nsv = 0; SV173 *sv; BYTE *said;
    forget173(s); s->have = 1;
    if (!pe || !me) { if (pe) HeapFree(GetProcessHeap(), 0, pe); if (me) HeapFree(GetProcessHeap(), 0, me); return ERROR_OUTOFMEMORY; }
    sv = services173(&nsv); said = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, nsv + 1);
    ps = rex_CreateToolhelp32Snapshot(2 /* TH32CS_SNAPPROCESS */, 0); pe->dwSize = sizeof *pe;
    if (ps == INVALID_HANDLE_VALUE) r = ERROR_WRITE_FAULT;
    else {
        for (ok = rex_Process32FirstW(ps, pe); ok && !s->cancel; ok = rex_Process32NextW(ps, pe)) {
            int hit = 0, first = 1; WCHAR exe[MAX_PATH], sh[MAX_PATH]; FILETIME t; PI173 *p; WF173 *w;
            if (!pe->pid) continue;
            copy173(exe, pe->exe, MAX_PATH);
            for (i = 0; i < s->na && !hit; i++) if (s->app[i].pid == pe->pid && started173(pe->pid, &t) && !CompareFileTime(&t, &s->app[i].start)) hit = 1;
            me->dwSize = sizeof *me; ms = rex_CreateToolhelp32Snapshot(8 /* TH32CS_SNAPMODULE */, pe->pid);
            if (ms != INVALID_HANDLE_VALUE) {
                BOOL m;
                for (m = rex_Module32FirstW(ms, me); m; m = rex_Module32NextW(ms, me)) {
                    const WCHAR *b = base173(me->path);
                    if (first) { copy173(exe, me->path, MAX_PATH); first = 0; }
                    if (hit) break;
                    for (i = 0; i < s->nf && !hit; i++) if (same173(b, base173(s->file[i].path)) || same173(b, base173(s->file[i].sh))) { shortp173(me->path, sh); if (same173(sh, s->file[i].sh)) hit = 1; }
                }
                CloseHandle(ms);
            }
            if (!hit) continue;
            if ((p = add173(s)) == NULL) { r = ERROR_OUTOFMEMORY; break; }
            p->p.pid = pe->pid; p->status = ST_RUN173;
            if (!started173(pe->pid, &p->p.start)) s->why |= WHY_DENIED173;
            if (pe->pid == self) s->why |= WHY_SELF173;
            describe173(exe, p->app); shortp173(exe, sh);
            for (i = 0; i < nsv; i++) if (sv[i].sh[0] && same173(sv[i].sh, sh)) { p->type = SERVICE173; copy173(p->svc, sv[i].name, 64); copy173(p->app, sv[i].shown, 256); if (said) said[i] = 1; break; }
            if (is173(base173(exe), CRIT173)) { p->type = CRITICAL173; copy173(p->app, base173(exe), 256); s->why |= WHY_CRIT173; }
            else if (is173(base173(exe), SHELL173)) p->type = EXPLORER173;
            else if (p->type != SERVICE173 && (w = (WF173 *)HeapAlloc(GetProcessHeap(), 0, sizeof *w)) != NULL) { windows173(pe->pid, w); p->type = w->main ? MAINWIN173 : w->any ? OTHERWIN173 : CONSOLE173; HeapFree(GetProcessHeap(), 0, w); }
        }
        CloseHandle(ps);
    }
    for (i = 0; i < s->ns && !r; i++) {                  /* the services asked for, when they run */
        UINT k; PI173 *p;
        for (k = 0; k < nsv && !same173(sv[k].name, s->svc[i]); k++) ;
        if (k == nsv || (said && said[k])) continue;
        if ((p = add173(s)) == NULL) { r = ERROR_OUTOFMEMORY; break; }
        p->type = SERVICE173; p->status = ST_RUN173; p->restartable = TRUE; copy173(p->svc, sv[k].name, 64); copy173(p->app, sv[k].shown, 256);
    }
    for (i = 0; i < s->nl; i++) if (s->list[i].type == SERVICE173) s->list[i].restartable = TRUE;
    if (sv) HeapFree(GetProcessHeap(), 0, sv);
    if (said) HeapFree(GetProcessHeap(), 0, said);
    HeapFree(GetProcessHeap(), 0, pe); HeapFree(GetProcessHeap(), 0, me);
    if (s->cancel) { s->cancel = 0; forget173(s); return ERROR_CANCELLED; }
    return r;
}
REXAPI DWORD WINAPI rex_RmGetList(DWORD h, UINT *need, UINT *cnt, PI173 *o, DWORD *why)
{
    SES173 *s; DWORD r; UINT i;
    if (!need || !cnt || (*cnt && !o)) return E_ARGS173;
    lock173();
    if ((s = ses173(h)) == NULL) { unlock173(); return ERROR_INVALID_HANDLE; }
    r = find173(s);
    if (!r) {
        *need = s->nl; if (why) *why = s->why;
        for (i = 0; i < s->nl && i < *cnt; i++) o[i] = s->list[i];
        if (*cnt < s->nl) r = ERROR_MORE_DATA; else *cnt = s->nl;
    }
    unlock173();
    return r;
}

/* ---- the end of a program, a service ---- */
static int filtered173(const SES173 *s, const PI173 *p, int act)
{
    UINT i;
    for (i = 0; i < s->nfil; i++) {
        const FL173 *f = &s->fil[i];
        if (f->act == act && ((f->kind == 3 && p->svc[0] && same173(f->name, p->svc)) || (f->kind == 2 && f->p.pid == p->p.pid && !CompareFileTime(&f->p.start, &p->p.start)))) return 1;
    }
    return 0;
}
static int service173(const WCHAR *n, int start)         /* 1: it is stopped / runs */
{
    SC_HANDLE m = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT), h = m ? OpenServiceW(m, n, SERVICE_START | SERVICE_STOP | SERVICE_QUERY_STATUS) : NULL; SERVICE_STATUS q; DWORD want = start ? SERVICE_RUNNING : SERVICE_STOPPED, t0 = GetTickCount(); int r = 0;
    if (h) {
        if (start ? !StartServiceW(h, 0, NULL) && GetLastError() != 1056 : !ControlService(h, SERVICE_CONTROL_STOP, &q) && GetLastError() != 1062) ;       /* (runs, does not run) */
        else while (QueryServiceStatus(h, &q)) { if (q.dwCurrentState == want) { r = 1; break; } if (GetTickCount() - t0 > 30000) break; Sleep(200); }
        CloseServiceHandle(h);
    }
    if (m) CloseServiceHandle(m);
    return r;
}
static int close173(const PI173 *p, int force)           /* 1: the process has ended */
{
    WF173 *w; HANDLE h = OpenProcess(SYNCHRONIZE | (force ? PROCESS_TERMINATE : 0), FALSE, p->p.pid); int i, r = 0, yes = 1; DWORD_PTR a;
    if (!h && force) h = OpenProcess(SYNCHRONIZE, FALSE, p->p.pid);
    if (!h) return 0;
    if (WaitForSingleObject(h, 0) == WAIT_OBJECT_0) { CloseHandle(h); return 1; }
    if ((w = (WF173 *)HeapAlloc(GetProcessHeap(), 0, sizeof *w)) != NULL) {
        windows173(p->p.pid, w);
        for (i = 0; i < w->n && yes; i++) { a = 1; if (SendMessageTimeoutW(w->w[i], WM_QUERYENDSESSION, 0, 1 /* ENDSESSION_CLOSEAPP */, SMTO_ABORTIFHUNG, 5000, (LPVOID)&a) && !a) yes = 0; }
        if (w->n) {
            for (i = 0; i < w->n; i++) SendMessageTimeoutW(w->w[i], WM_ENDSESSION, yes, 1, SMTO_ABORTIFHUNG, 5000, (LPVOID)&a);
            if (yes) {
                r = WaitForSingleObject(h, 1000) == WAIT_OBJECT_0;
                /* (a program of the time before the Restart Manager waits for the end of Windows now) */
                if (!r) { for (i = 0; i < w->n; i++) if (IsWindow(w->w[i]) && !GetWindow(w->w[i], GW_OWNER)) PostMessageW(w->w[i], WM_CLOSE, 0, 0); r = WaitForSingleObject(h, 10000) == WAIT_OBJECT_0; }
            }
        }
        HeapFree(GetProcessHeap(), 0, w);
    }
    if (!r && force) { TerminateProcess(h, 0); r = WaitForSingleObject(h, 5000) == WAIT_OBJECT_0; }
    CloseHandle(h);
    return r;
}
REXAPI DWORD WINAPI rex_RmShutdown(DWORD h, ULONG fl, CB173 cb)
{
    SES173 *s; UINT i, n; DWORD r = 0; PI173 *l;
    if (fl & ~0x11UL) return E_ARGS173;
    lock173();
    if ((s = ses173(h)) == NULL) { unlock173(); return ERROR_INVALID_HANDLE; }
    if (!s->have && (r = find173(s)) != 0) { unlock173(); return r; }
    if (s->why & (WHY_CRIT173 | WHY_SELF173)) { unlock173(); return E_NOACTION173; }       /* nobody is closed when a restart of Windows is needed anyway */
    n = s->nl; l = s->list;
    unlock173();                                         /* (the programs are asked without it: one of them may be this one's) */
    if (cb) cb(0);
    for (i = 0; i < n && !r; i++) {
        PI173 *p = &l[i];
        if (s->cancel) { r = ERROR_CANCELLED; break; }
        if (filtered173(s, p, 2)) { p->status |= ST_NOSTOP173; continue; }
        if ((fl & 0x10) && !p->restartable) r = E_SHUTDOWN173;                             /* RmShutdownOnlyRegistered */
        else if (p->type == EXPLORER173 || !(p->type == SERVICE173 && p->svc[0] ? service173(p->svc, 0) : close173(p, fl & 1))) r = E_SHUTDOWN173;
        if (r) p->status |= ST_ERRSTOP173; else p->status = ST_STOP173;
        if (cb) cb((i + 1) * 100 / n);
    }
    if (!r && cb && !n) cb(100);
    s->cancel = 0;
    return r;
}
REXAPI DWORD WINAPI rex_RmRestart(DWORD h, DWORD fl, CB173 cb)
{
    SES173 *s; UINT i; DWORD r = 0;
    if (fl) return E_ARGS173;
    lock173(); s = ses173(h); unlock173();
    if (!s) return ERROR_INVALID_HANDLE;
    if (cb) cb(0);
    for (i = 0; i < s->nl; i++) {
        PI173 *p = &s->list[i];
        if (s->cancel) { r = ERROR_CANCELLED; break; }
        if (!(p->status & ST_STOP173) || p->type != SERVICE173 || !p->svc[0]) continue;     /* (a program that did not register for it is not started) */
        if (filtered173(s, p, 1)) { p->status |= ST_NOSTART173; continue; }
        if (service173(p->svc, 1)) p->status |= ST_RESTART173; else { p->status |= ST_ERRSTART173; r = E_RESTART173; }
        if (cb) cb((i + 1) * 100 / s->nl);
    }
    if (cb && !r) cb(100);
    s->cancel = 0;
    return r;
}
REXAPI DWORD WINAPI rex_RmCancelCurrentTask(DWORD h) { SES173 *s = h < 64 && g_ses[h].used ? &g_ses[h] : NULL; if (!s) return ERROR_INVALID_HANDLE; s->cancel = 1; return 0; }

/* ---- filters: who is not to be closed, not to be started ---- */
static int filter173(FL173 *f, const WCHAR *mod, const UP173 *p, const WCHAR *svc)      /* exactly one of the three */
{
    memset(f, 0, sizeof *f);
    if ((mod != NULL) + (p != NULL) + (svc != NULL) != 1) return 0;
    f->kind = mod ? 1 : p ? 2 : 3; if (p) f->p = *p; else copy173(f->name, mod ? mod : svc, MAX_PATH);
    return 1;
}
static int samefilter173(const FL173 *a, const FL173 *b) { return a->kind == b->kind && (a->kind == 2 ? a->p.pid == b->p.pid && !CompareFileTime(&a->p.start, &b->p.start) : same173(a->name, b->name)); }
REXAPI DWORD WINAPI rex_RmAddFilter(DWORD h, LPCWSTR mod, UP173 *p, LPCWSTR svc, int act)
{
    SES173 *s; FL173 f; DWORD r = 0; void *q; UINT i;
    if (act < 1 || act > 2 || !filter173(&f, mod, p, svc)) return E_ARGS173;
    f.act = act; lock173();
    if ((s = ses173(h)) == NULL) r = ERROR_INVALID_HANDLE;
    else {
        for (i = 0; i < s->nfil && !samefilter173(&s->fil[i], &f); i++) ;
        if (i < s->nfil) s->fil[i] = f;
        else if ((q = grow173(s->fil, s->nfil, 1, sizeof f)) == NULL) r = ERROR_OUTOFMEMORY;
        else { s->fil = (FL173 *)q; s->fil[s->nfil++] = f; }
    }
    unlock173();
    return r;
}
REXAPI DWORD WINAPI rex_RmRemoveFilter(DWORD h, LPCWSTR mod, UP173 *p, LPCWSTR svc)
{
    SES173 *s; FL173 f; DWORD r = 1168 /* ERROR_NOT_FOUND */; UINT i;
    if (!filter173(&f, mod, p, svc)) return E_ARGS173;
    lock173();
    if ((s = ses173(h)) == NULL) r = ERROR_INVALID_HANDLE;
    else for (i = 0; i < s->nfil; i++) if (samefilter173(&s->fil[i], &f)) { memmove(&s->fil[i], &s->fil[i + 1], (s->nfil - i - 1) * sizeof f); s->nfil--; r = 0; break; }
    unlock173();
    return r;
}
typedef struct { int act, trigger; DWORD next; union { LPWSTR name; UP173 p; } u; } FO173;              /* RM_FILTER_INFO */
REXAPI DWORD WINAPI rex_RmGetFilterList(DWORD h, BYTE *b, DWORD cb, DWORD *need)
{
    SES173 *s; DWORD n = 0, r = 0; UINT i;
    if (!need || (cb && !b)) return E_ARGS173;
    lock173();
    if ((s = ses173(h)) == NULL) r = ERROR_INVALID_HANDLE;
    else {
#define SIZE173(f) ((sizeof(FO173) + ((f)->kind == 2 ? 0 : (lstrlenW((f)->name) + 1) * sizeof(WCHAR)) + 7) & ~(DWORD)7)
        for (i = 0; i < s->nfil; i++) n += SIZE173(&s->fil[i]);
        *need = n;
        if (n > cb) r = ERROR_MORE_DATA;
        else for (n = 0, i = 0; i < s->nfil; i++) {
            FO173 *o = (FO173 *)(b + n); const FL173 *f = &s->fil[i]; DWORD z = SIZE173(f);
            memset(o, 0, z); o->act = f->act; o->trigger = f->kind; o->next = i + 1 < s->nfil ? z : 0;
            if (f->kind == 2) o->u.p = f->p; else { o->u.name = (LPWSTR)(o + 1); lstrcpyW(o->u.name, f->name); }
            n += z;
        }
    }
    unlock173();
    return r;
}
