/*
 * shimapi163.c - RetroExtender shim, batch 163: waitable timers, files in
 *                pieces, small things Office 2007 imports
 * by ages2001
 *
 *   CreateWaitableTimerA / W, OpenWaitableTimerA / W, SetWaitableTimer,
 *   CancelWaitableTimer        Windows NT 4.0 / 98.  A timer is an event here -
 *                              it can be waited for like one, also by its name
 *                              from another process - and one thread of the
 *                              process that sets it signals it in time.
 *   ReadFileScatter, WriteFileGather       through one buffer
 *   Get / SetProcessWorkingSetSize         NT 3.5; the native calls are older
 *   GetCharacterPlacementA / W, GetFontLanguageInfo     left-to-right text
 *   SetICMMode                 no colour matching: asked, it says "off"
 *   SHBindToParent, WNetGetUniversalNameA, GetUserNameExA / W, GetCurrentHwProfileW,
 *   CredUIConfirmCredentialsA / W, SetupCloseInfFile, SetupGetFieldCount
 *
 * Where the system has the function it is called (REXPATCH and REXCORE ask
 * the host first, and so do the ones other parts of REXSHIM call).
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"

static FARPROC k163(const char *dll, const char *fn) { HMODULE m = GetModuleHandleA(dll); return m ? GetProcAddress(m, fn) : NULL; }
static BOOL bad163(DWORD e) { SetLastError(e); return FALSE; }

/* ---- waitable timers ---------------------------------------------------- */
typedef struct TM163 { struct TM163 *next; HANDLE h, ev, thr; DWORD due, per; int on; void (WINAPI *fn)(LPVOID, DWORD, DWORD); LPVOID arg; } TM163;
static TM163 *g_tm; static CRITICAL_SECTION g_cs; static LONG g_csi; static HANDLE g_wake;
DWORD WINAPI rex_QueueUserAPC(PAPCFUNC fn, HANDLE th, ULONG_PTR data);                      /* shimapi12.c */
static void lock163(void) { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
#define unlock163() LeaveCriticalSection(&g_cs)
typedef struct { void (WINAPI *fn)(LPVOID, DWORD, DWORD); LPVOID arg; FILETIME t; } AP163;
static void WINAPI apc163(ULONG_PTR p) { AP163 a = *(AP163 *)p; HeapFree(GetProcessHeap(), 0, (LPVOID)p); a.fn(a.arg, a.t.dwLowDateTime, a.t.dwHighDateTime); }
static void ftnow163(FILETIME *t) { SYSTEMTIME s; GetSystemTime(&s); SystemTimeToFileTime(&s, t); }
static DWORD WINAPI run163(LPVOID x)
{
    (void)x;
    for (;;) {
        DWORD now = GetTickCount(), wait = INFINITE; TM163 *t;
        lock163();
        for (t = g_tm; t; t = t->next) {
            if (!t->on) continue;
            if ((LONG)(t->due - now) <= 0) {
                SetEvent(t->ev);
                if (t->fn) {
                    AP163 *a = (AP163 *)HeapAlloc(GetProcessHeap(), 0, sizeof *a);
                    if (a) { a->fn = t->fn; a->arg = t->arg; ftnow163(&a->t); if (!rex_QueueUserAPC((PAPCFUNC)apc163, t->thr, (ULONG_PTR)a)) HeapFree(GetProcessHeap(), 0, a); }
                }
                if (t->per) { do t->due += t->per; while ((LONG)(t->due - now) <= 0); } else t->on = 0;
            }
            if (t->on && t->due - now < wait) wait = t->due - now;
        }
        unlock163();
        WaitForSingleObject(g_wake, wait);
    }
}
static TM163 *of163(HANDLE h) { TM163 *t; for (t = g_tm; t; t = t->next) if (t->h == h) return t; return NULL; }
REXAPI HANDLE WINAPI rex_CreateWaitableTimerW(LPSECURITY_ATTRIBUTES sa, BOOL manual, LPCWSTR name)
{
    typedef HANDLE (WINAPI *P)(LPSECURITY_ATTRIBUTES, BOOL, LPCWSTR); P h = (P)k163("KERNEL32.DLL", "CreateWaitableTimerW");
    if (h && !(GetVersion() & 0x80000000UL)) return h(sa, manual, name);
    return CreateEventW(sa, manual, FALSE, name);
}
REXAPI HANDLE WINAPI rex_CreateWaitableTimerA(LPSECURITY_ATTRIBUTES sa, BOOL manual, LPCSTR name)
{
    typedef HANDLE (WINAPI *P)(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR); P h = (P)k163("KERNEL32.DLL", "CreateWaitableTimerA");
    return h ? h(sa, manual, name) : CreateEventA(sa, manual, FALSE, name);
}
REXAPI HANDLE WINAPI rex_OpenWaitableTimerW(DWORD acc, BOOL inh, LPCWSTR name) { return OpenEventW(acc == 0x1F0003UL ? EVENT_ALL_ACCESS : acc | EVENT_MODIFY_STATE, inh, name); }
REXAPI HANDLE WINAPI rex_OpenWaitableTimerA(DWORD acc, BOOL inh, LPCSTR name) { return OpenEventA(acc == 0x1F0003UL ? EVENT_ALL_ACCESS : acc | EVENT_MODIFY_STATE, inh, name); }
REXAPI BOOL WINAPI rex_CancelWaitableTimer(HANDLE h)
{
    typedef BOOL (WINAPI *P)(HANDLE); P f = (P)k163("KERNEL32.DLL", "CancelWaitableTimer"); TM163 *t; DWORD fl;
    if (f) return f(h);
    lock163(); t = of163(h); if (t) t->on = 0; unlock163();
    if (t) return TRUE;
    return WaitForSingleObject(h, 0) != WAIT_FAILED || (fl = GetLastError(), bad163(fl));      /* one never set: nothing to do */
}
REXAPI BOOL WINAPI rex_SetWaitableTimer(HANDLE h, const LARGE_INTEGER *due, LONG per, void (WINAPI *fn)(LPVOID, DWORD, DWORD), LPVOID arg, BOOL resume)
{
    typedef BOOL (WINAPI *P)(HANDLE, const LARGE_INTEGER *, LONG, void (WINAPI *)(LPVOID, DWORD, DWORD), LPVOID, BOOL); P f = (P)k163("KERNEL32.DLL", "SetWaitableTimer");
    TM163 *t; HANDLE ev, me = GetCurrentProcess(), thr = NULL; DWORD ms, id; __int64 q;
    if (f) return f(h, due, per, fn, arg, resume);
    if (!due || per < 0) return bad163(ERROR_INVALID_PARAMETER);
    if (fn && !k163("KERNEL32.DLL", "QueueUserAPC") && !k163("NTDLL.DLL", "NtQueueApcThread")) return bad163(ERROR_CALL_NOT_IMPLEMENTED);   /* a call into the waiting thread: Windows NT 3.51 */
    if (!DuplicateHandle(me, h, me, &ev, 0, FALSE, DUPLICATE_SAME_ACCESS)) return FALSE;
    if (!ResetEvent(ev)) { DWORD e = GetLastError(); CloseHandle(ev); return bad163(e); }
    if (fn) DuplicateHandle(me, GetCurrentThread(), me, &thr, 0, FALSE, DUPLICATE_SAME_ACCESS);
    memcpy(&q, due, 8);
    if (q > 0) { FILETIME n; __int64 now; ftnow163(&n); now = ((__int64)n.dwHighDateTime << 32) | n.dwLowDateTime; q = q > now ? now - q : 0; }
    q = (-q + 9999) / 10000; ms = q > 0x7FFFFFF0 ? 0x7FFFFFF0UL : (DWORD)q;
    lock163();
    if (!g_wake) {
        HANDLE th;
        g_wake = CreateEventA(NULL, FALSE, FALSE, NULL); th = CreateThread(NULL, 0, run163, NULL, 0, &id);
        if (!th) { DWORD e = GetLastError(); CloseHandle(g_wake); g_wake = NULL; unlock163(); CloseHandle(ev); if (thr) CloseHandle(thr); return bad163(e); }
        SetThreadPriority(th, THREAD_PRIORITY_TIME_CRITICAL); CloseHandle(th);
    }
    t = of163(h);
    if (!t) { t = (TM163 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t); if (t) { t->next = g_tm; g_tm = t; } }
    if (t) {
        if (t->ev) CloseHandle(t->ev);
        if (t->thr) CloseHandle(t->thr);
        t->h = h; t->ev = ev; t->thr = thr; t->due = GetTickCount() + ms; t->per = (DWORD)per; t->fn = fn; t->arg = arg; t->on = 1;
    }
    SetEvent(g_wake);
    unlock163();
    if (!t) { CloseHandle(ev); if (thr) CloseHandle(thr); return bad163(ERROR_NOT_ENOUGH_MEMORY); }
    SetLastError(resume ? 50 /* ERROR_NOT_SUPPORTED: the timer is set, but wakes no sleeping computer - as documented */ : 0);
    return TRUE;
}

/* ---- files in pieces ---------------------------------------------------- */
/* seg: one 64-bit pointer for each memory page; a zero ends the list */
static BOOL seg163(HANDLE h, void *const *seg, DWORD n, LPOVERLAPPED o, int wr)
{
    SYSTEM_INFO si; DWORD i, ps, done = 0, e = 0; BYTE *b; BOOL ok;
    if (!seg || !o) return bad163(ERROR_INVALID_PARAMETER);
    GetSystemInfo(&si); ps = si.dwPageSize;
    b = (BYTE *)VirtualAlloc(NULL, n ? n : 1, MEM_COMMIT, PAGE_READWRITE);
    if (!b) return FALSE;
    if (wr) for (i = 0; i < n; i += ps) memcpy(b + i, seg[i / ps * 2], n - i < ps ? n - i : ps);
    ok = wr ? WriteFile(h, b, n, &done, o) : ReadFile(h, b, n, &done, o);
    if (!ok && GetLastError() == ERROR_IO_PENDING) ok = GetOverlappedResult(h, o, &done, TRUE);
    if (!ok) e = GetLastError();
    if (ok && !wr) for (i = 0; i < done; i += ps) memcpy(seg[i / ps * 2], b + i, done - i < ps ? done - i : ps);
    VirtualFree(b, 0, MEM_RELEASE);
    if (!ok) SetLastError(e);
    return ok;
}
REXAPI BOOL WINAPI rex_WriteFileGather(HANDLE h, void *const *seg, DWORD n, LPDWORD r, LPOVERLAPPED o) { (void)r; return seg163(h, seg, n, o, 1); }
REXAPI BOOL WINAPI rex_ReadFileScatter(HANDLE h, void *const *seg, DWORD n, LPDWORD r, LPOVERLAPPED o) { (void)r; return seg163(h, seg, n, o, 0); }

/* ---- the working set (the native calls of NT 3.1) ----------------------- */
typedef struct { ULONG paged, nonpaged, min, max, pagefile, pad; LARGE_INTEGER time; } QL163;
static BOOL nt163(LONG s) { typedef ULONG (NTAPI *P)(LONG); P f = (P)k163("NTDLL.DLL", "RtlNtStatusToDosError"); return s >= 0 ? TRUE : bad163(f ? f(s) : ERROR_ACCESS_DENIED); }
REXAPI BOOL WINAPI rex_GetProcessWorkingSetSize(HANDLE p, PSIZE_T mn, PSIZE_T mx)
{
    typedef LONG (NTAPI *P)(HANDLE, ULONG, PVOID, ULONG, PULONG); P f = (P)k163("NTDLL.DLL", "NtQueryInformationProcess"); QL163 q; ULONG n; LONG s;
    if (!f || !mn || !mx) return bad163(f ? ERROR_INVALID_PARAMETER : ERROR_CALL_NOT_IMPLEMENTED);
    memset(&q, 0, sizeof q); s = f(p, 1, &q, sizeof q, &n);                                     /* ProcessQuotaLimits */
    if (s < 0) return nt163(s);
    *mn = q.min; *mx = q.max; return TRUE;
}
REXAPI BOOL WINAPI rex_SetProcessWorkingSetSize(HANDLE p, SIZE_T mn, SIZE_T mx)
{
    typedef LONG (NTAPI *P)(HANDLE, ULONG, PVOID, ULONG); typedef LONG (NTAPI *G)(HANDLE, ULONG, PVOID, ULONG, PULONG);
    P f = (P)k163("NTDLL.DLL", "NtSetInformationProcess"); G g = (G)k163("NTDLL.DLL", "NtQueryInformationProcess"); QL163 q; ULONG n;
    if (!f || !g) return bad163(ERROR_CALL_NOT_IMPLEMENTED);
    memset(&q, 0, sizeof q); g(p, 1, &q, sizeof q, &n);
    q.min = (ULONG)mn; q.max = (ULONG)mx;
    return nt163(f(p, 1, &q, sizeof q));
}

/* ---- text ----------------------------------------------------------------- */
DWORD WINAPI rex_GetGlyphIndicesW(HDC, LPCWSTR, int, LPWORD, DWORD);
typedef struct { DWORD cb; LPWSTR out; UINT *order; int *dx, *caret; LPSTR cls; LPWSTR glyphs; UINT n; int fit; } GCP163;
REXAPI DWORD WINAPI rex_GetCharacterPlacementW(HDC dc, LPCWSTR s, int n, int maxext, void *res, DWORD fl)
{
    typedef DWORD (WINAPI *P)(HDC, LPCWSTR, int, int, void *, DWORD); P f = (P)k163("GDI32.DLL", "GetCharacterPlacementW");
    GCP163 *r = (GCP163 *)res; SIZE z; UINT i, k = (UINT)n; int x = 0, w;
    if (f && !(GetVersion() & 0x80000000UL)) return f(dc, s, n, maxext, res, fl);
    if (!s || n < 0) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (r && r->cb < sizeof *r) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (r && k > r->n) k = r->n;
    if (fl & 0x00100000UL) {                            /* GCP_MAXEXTENT: as many as fit */
        int fit = 0; if (k && GetTextExtentExPointW(dc, s, (int)k, maxext, &fit, NULL, &z)) k = (UINT)fit;
    }
    if (r) {
        r->n = k; r->fit = (int)k;
        if (r->out) memcpy(r->out, s, k * sizeof(WCHAR));
        for (i = 0; i < k; i++) {
            if (r->order) r->order[i] = i;
            if (r->caret) r->caret[i] = x;
            if (r->dx || r->caret) { w = 0; GetCharWidthW(dc, s[i], s[i], &w); if (r->dx) r->dx[i] = w; x += w; }
            if (r->cls) { WORD t = 0; GetStringTypeW(CT_CTYPE2, s + i, 1, &t); r->cls[i] = (char)(t == C2_RIGHTTOLEFT ? 2 : t == C2_EUROPENUMBER ? 5 : t == C2_WHITESPACE || t == C2_OTHERNEUTRAL ? 9 : 1); }
        }
        if (r->glyphs) rex_GetGlyphIndicesW(dc, s, (int)k, (LPWORD)r->glyphs, 0);
    }
    if (!GetTextExtentPointW(dc, s, (int)k, &z)) return 0;
    return (DWORD)MAKELONG(z.cx, z.cy);
}
REXAPI DWORD WINAPI rex_GetCharacterPlacementA(HDC dc, LPCSTR s, int n, int maxext, void *res, DWORD fl)
{
    WCHAR *w; DWORD r; GCP163 g, *a = (GCP163 *)res; LPSTR out = NULL; int k;
    if (!s || n < 0) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ((DWORD)n + 1) * 4);
    if (!w) return 0;
    k = n ? MultiByteToWideChar(CP_ACP, 0, s, n, w, n) : 0;
    if (a) { if (a->cb < sizeof g) { HeapFree(GetProcessHeap(), 0, w); SetLastError(ERROR_INVALID_PARAMETER); return 0; } g = *a; out = (LPSTR)g.out; g.out = NULL; }
    r = rex_GetCharacterPlacementW(dc, w, k, maxext, a ? (void *)&g : NULL, fl);
    if (a) { a->n = g.n; a->fit = g.fit; if (out && r) WideCharToMultiByte(CP_ACP, 0, w, (int)g.n, out, (int)g.n * 2, NULL, NULL); }
    HeapFree(GetProcessHeap(), 0, w);
    return r;
}
REXAPI DWORD WINAPI rex_GetFontLanguageInfo(HDC dc) { typedef DWORD (WINAPI *P)(HDC); P f = (P)k163("GDI32.DLL", "GetFontLanguageInfo"); return f ? f(dc) : 0; }       /* 0: a font for left-to-right text without shaping */
REXAPI int WINAPI rex_SetICMMode(HDC dc, int m)
{
    typedef int (WINAPI *P)(HDC, int); P f = (P)k163("GDI32.DLL", "SetICMMode");
    if (f) return f(dc, m);
    if (m == 1 || m == 3) return 1;                     /* ICM_OFF: done; ICM_QUERY: ICM_OFF */
    SetLastError(m == 2 || m == 4 ? ERROR_CALL_NOT_IMPLEMENTED : ERROR_INVALID_PARAMETER);
    return 0;
}

/* ---- shell, network, account -------------------------------------------- */
typedef struct { void **v; } OBJ163;
HRESULT WINAPI rex_SHGetDesktopFolder(void **out); void *WINAPI rex_ILClone(const void *p); void *WINAPI rex_ILFindLastID(const void *p); BOOL WINAPI rex_ILRemoveLastID(void *p);
REXAPI HRESULT WINAPI rex_SHBindToParent(const void *pidl, REFIID iid, void **out, const void **last)
{
    typedef HRESULT (WINAPI *P)(const void *, REFIID, void **, const void **); P f = (P)k163("SHELL32.DLL", "SHBindToParent");
    typedef HRESULT (WINAPI *QI)(void *, REFIID, void **); typedef HRESULT (WINAPI *BO)(void *, const void *, void *, REFIID, void **); typedef ULONG (WINAPI *RL)(void *);
    typedef HRESULT (WINAPI *GD)(void **); typedef void (WINAPI *FR)(void *);
    GD gd = (GD)k163("SHELL32.DLL", "SHGetDesktopFolder"); OBJ163 *d = NULL; void *c, *l; HRESULT r;
    if (f) return f(pidl, iid, out, last);
    if (out) *out = NULL;
    if (!pidl || !out) return E_INVALIDARG;
    r = gd ? gd((void **)&d) : rex_SHGetDesktopFolder((void **)&d);
    if (r < 0) return r;
    l = rex_ILFindLastID(pidl);
    if (last) *last = l;
    if (l == (void *)pidl) r = ((QI)d->v[0])(d, iid, out);                                        /* a child of the desktop itself */
    else {
        c = rex_ILClone(pidl);
        if (!c) r = E_OUTOFMEMORY;
        else { FR ff = (FR)k163("OLE32.DLL", "CoTaskMemFree"); rex_ILRemoveLastID(c); r = ((BO)d->v[5])(d, c, NULL, iid, out); if (ff) ff(c); }
    }
    ((RL)d->v[2])(d);
    return r;
}
DWORD WINAPI rex_WNetGetUniversalNameW(LPCWSTR, DWORD, LPVOID, LPDWORD);
REXAPI DWORD WINAPI rex_WNetGetUniversalNameA(LPCSTR path, DWORD level, LPVOID buf, LPDWORD size)
{
    WCHAR w[MAX_PATH]; BYTE tmp[4096]; DWORD n = sizeof tmp, r, k, i, need, at; LPWSTR *s = (LPWSTR *)tmp; LPSTR *o = (LPSTR *)buf;
    if (!path || !size || (level != 1 && level != 2)) return ERROR_INVALID_PARAMETER;
    if (!MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH)) return ERROR_INVALID_PARAMETER;
    r = rex_WNetGetUniversalNameW(w, level, tmp, &n);
    if (r) return r;
    k = level == 1 ? 1 : 3; need = k * sizeof(LPSTR);
    for (i = 0; i < k; i++) if (s[i]) need += (DWORD)WideCharToMultiByte(CP_ACP, 0, s[i], -1, NULL, 0, NULL, NULL);
    if (!buf || *size < need) { *size = need; return ERROR_MORE_DATA; }
    at = k * sizeof(LPSTR);
    for (i = 0; i < k; i++) {
        if (!s[i]) { o[i] = NULL; continue; }
        o[i] = (LPSTR)buf + at; at += (DWORD)WideCharToMultiByte(CP_ACP, 0, s[i], -1, o[i], (int)(*size - at), NULL, NULL);
    }
    return ERROR_SUCCESS;
}
/* "DOMAIN\user" (NameSamCompatible); the names of a directory are not there: "no mapping", as on a computer outside a domain */
REXAPI BOOLEAN WINAPI rex_GetUserNameExW(int fmt, LPWSTR out, PULONG size)
{
    typedef BOOLEAN (WINAPI *P)(int, LPWSTR, PULONG); P f = (P)k163("SECUR32.DLL", "GetUserNameExW"); WCHAR u[128], d[128], r[260]; DWORD cu = 128, cd = 128, cs, n; BYTE sid[256]; SID_NAME_USE use;
    typedef BOOL (WINAPI *LAN)(LPCWSTR, LPCWSTR, PSID, LPDWORD, LPWSTR, LPDWORD, PSID_NAME_USE); LAN la = (LAN)k163("ADVAPI32.DLL", "LookupAccountNameW");
    if (f) return f(fmt, out, size);
    if (!size) return (BOOLEAN)bad163(ERROR_INVALID_PARAMETER);
    if (fmt != 2) return (BOOLEAN)bad163(1332 /* ERROR_NONE_MAPPED */);
    if (!GetUserNameW(u, &cu)) return FALSE;
    cs = sizeof sid; d[0] = 0;
    if (!la || !la(NULL, u, sid, &cs, d, &cd, &use)) { cd = 128; if (!GetComputerNameW(d, &cd)) d[0] = 0; }
    lstrcpyW(r, d); n = (DWORD)lstrlenW(r); r[n++] = '\\'; lstrcpyW(r + n, u); n = (DWORD)lstrlenW(r);
    if (!out || *size < n + 1) { *size = n + 1; return (BOOLEAN)bad163(ERROR_MORE_DATA); }
    lstrcpyW(out, r); *size = n;
    return TRUE;
}
REXAPI BOOLEAN WINAPI rex_GetUserNameExA(int fmt, LPSTR out, PULONG size)
{
    typedef BOOLEAN (WINAPI *P)(int, LPSTR, PULONG); P f = (P)k163("SECUR32.DLL", "GetUserNameExA"); WCHAR w[260]; ULONG n = 260; int k;
    if (f) return f(fmt, out, size);
    if (!size) return (BOOLEAN)bad163(ERROR_INVALID_PARAMETER);
    if (!rex_GetUserNameExW(fmt, w, &n)) return FALSE;
    k = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL);
    if (!out || *size < (ULONG)k) { *size = (ULONG)k; return (BOOLEAN)bad163(ERROR_MORE_DATA); }
    WideCharToMultiByte(CP_ACP, 0, w, -1, out, (int)*size, NULL, NULL); *size = (ULONG)k - 1;
    return TRUE;
}
BOOL WINAPI rex_GetCurrentHwProfileA(LPVOID p);                                                      /* dock info, GUID[39], name[80] */
REXAPI BOOL WINAPI rex_GetCurrentHwProfileW(LPVOID p)
{
    struct { DWORD dock; char g[39], n[80]; } a; struct { DWORD dock; WCHAR g[39], n[80]; } *w = p;
    if (!w) return bad163(ERROR_INVALID_PARAMETER);
    memset(&a, 0, sizeof a);
    if (!rex_GetCurrentHwProfileA(&a)) return FALSE;
    w->dock = a.dock; MultiByteToWideChar(CP_ACP, 0, a.g, -1, w->g, 39); MultiByteToWideChar(CP_ACP, 0, a.n, -1, w->n, 80);
    return TRUE;
}
/* nothing waits for a confirmation: REXSHIM's CredUIPromptForCredentials keeps none */
REXAPI DWORD WINAPI rex_CredUIConfirmCredentialsW(LPCWSTR t, BOOL c) { (void)t; (void)c; return 1168; /* ERROR_NOT_FOUND */ }
REXAPI DWORD WINAPI rex_CredUIConfirmCredentialsA(LPCSTR t, BOOL c) { (void)t; (void)c; return 1168; }
/* (there is no open INF file: SetupOpenInfFile says so) */
REXAPI void WINAPI rex_SetupCloseInfFile(LPVOID h) { (void)h; }
REXAPI DWORD WINAPI rex_SetupGetFieldCount(LPVOID c) { (void)c; SetLastError(ERROR_INVALID_PARAMETER); return 0; }
