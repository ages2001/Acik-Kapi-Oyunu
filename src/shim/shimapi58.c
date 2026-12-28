/*
 * shimapi58.c - RetroExtender shim, batch 58: COM's contexts before Windows 2000, helpers of NTDLL
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ole32     CoWaitForMultipleHandles CoGetObjectContext CoGetDefaultContext CoGetContextToken
 *             CoAllowSetForegroundWindow StgCreateStorageEx StgOpenStorageEx
 *   ntdll     RtlComputeCrc32 RtlImageRvaToVa RtlImageRvaToSection RtlIsCurrentProcess
 *             _alldiv _allmul _allrem _aulldiv _aullrem (Windows NT 3.1, 3.5, 3.51; 95, 98)
 *   shlwapi   SHLoadIndirectString (Windows 2000)
 *
 * Windows 2000 split COM's apartments into contexts.  Before it an apartment
 * is one: the object given here stands for the calling thread's apartment, the
 * same one each time, so that programs can compare it, and calls back into it
 * - IContextCallback - with a message to a window of the single-threaded
 * apartment or, for the multithreaded one, from a thread that joins it.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define O58(P, n) P f = (P)rexl_proc("OLE32.DLL", n)
#define EPTR58 ((HRESULT)0x80004003L)
#define EARG58 ((HRESULT)0x80070057L)
#define ENOI58 ((HRESULT)0x80004002L)
#define EMEM58 ((HRESULT)0x8007000EL)
#define NOTINIT58 ((HRESULT)0x800401F0L)                                       /* CO_E_NOTINITIALIZED */
typedef struct { DWORD a; WORD b, c; BYTE d[8]; } G58;
#define SHG(n) { n, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }
static const G58 I_UNK58 = SHG(0), I_INFO58 = SHG(0x000001CEUL), I_CB58 = SHG(0x000001DAUL);                       /* IComThreadingInfo, IContextCallback */
static int is58(const void *r, const G58 *g) { return !memcmp(r, g, 16); }
HRESULT WINAPI rex_CoGetApartmentType(int *type, int *qual);                   /* shimapi9.c: APTTYPE_STA 0, _MTA 1, _MAINSTA 3 */
DWORD WINAPI rex_MsgWaitForMultipleObjectsEx(DWORD n, const HANDLE *h, DWORD ms, DWORD wake, DWORD fl); DWORD WINAPI rex_WaitForMultipleObjectsEx(DWORD n, const HANDLE *h, BOOL all, DWORD ms, BOOL al);

/* ======================================================================== */
/*  Waiting inside an apartment                                             */
/* ======================================================================== */
/* A single-threaded apartment goes on taking calls meanwhile: they come as
 * messages.  Keys and the mouse stay in the queue for the program's own loop. */
static int pump58(void)
{
    static const WORD part[4][2] = { { 1, 0x9F }, { 0xAA, 0xFF }, { 0x10A, 0x1FF }, { 0x20F, 0xFFFF } }; MSG m; int i, n = 0, quit = 0, code = 0;
    PeekMessageA(&m, NULL, 0xFFFE, 0xFFFE, PM_NOREMOVE);                       /* (calls sent from other threads come in here) */
    for (i = 0; i < 4 && n < 100; i++) while (n < 100 && PeekMessageW(&m, NULL, part[i][0], part[i][1], PM_REMOVE)) { n++; if (m.message == WM_QUIT) { quit = 1; code = (int)m.wParam; break; } TranslateMessage(&m); DispatchMessageW(&m); }
    if (quit) PostQuitMessage(code);
    return quit;
}
REXAPI HRESULT WINAPI rex_CoWaitForMultipleHandles(DWORD fl, DWORD ms, ULONG n, const HANDLE *h, DWORD *idx)
{
    typedef HRESULT (WINAPI *P)(DWORD, DWORD, ULONG, const HANDLE *, DWORD *); O58(P, "CoWaitForMultipleHandles"); int t = 0, q; DWORD t0 = GetTickCount(), left = ms, r; int quit = 0;
    if (f) return f(fl, ms, n, h, idx);
    if (!idx) return EARG58;
    *idx = 0;
    if (!h) return EARG58;
    if (!n) return (HRESULT)0x80010120L;                                       /* RPC_E_NO_SYNC */
    if (n > MAXIMUM_WAIT_OBJECTS - 1 || (fl & ~0x1FUL)) return EARG58;
    if (rex_CoGetApartmentType(&t, &q) < 0) t = 1;
    for (;;) {
        if (t == 1) r = rex_WaitForMultipleObjectsEx(n, h, (fl & 1 /* COWAIT_WAITALL */) != 0, left, (fl & 2 /* COWAIT_ALERTABLE */) != 0);
        else {
            DWORD s = left;
            r = rex_WaitForMultipleObjectsEx(n, h, (fl & 1) != 0, 0, FALSE);   /* before the messages: what is signalled counts */
            if (r == WAIT_TIMEOUT && left) {
                if ((fl & 1) && s > 20) s = 20;                                /* all of them AND a message is not what is waited for */
                r = rex_MsgWaitForMultipleObjectsEx((fl & 1) ? 0 : n, (fl & 1) ? NULL : h, quit ? (s > 50 ? 50 : s) : s, quit ? QS_SENDMESSAGE : QS_SENDMESSAGE | QS_POSTMESSAGE | QS_TIMER | QS_PAINT | QS_HOTKEY, (fl & 2) ? 2 /* MWMO_ALERTABLE */ : 0);
                if (r == WAIT_OBJECT_0 + ((fl & 1) ? 0 : n)) { quit |= pump58(); r = WAIT_TIMEOUT; }
            }
        }
        if (r != WAIT_TIMEOUT) break;
        if (ms != INFINITE) { DWORD g = GetTickCount() - t0; if (g >= ms) return (HRESULT)0x80010115L; /* RPC_S_CALLPENDING */ left = ms - g; }
    }
    if (r == WAIT_FAILED) return (HRESULT)(0x80070000UL | GetLastError());
    *idx = r;
    return S_OK;
}

/* ======================================================================== */
/*  The apartment as a context                                              */
/* ======================================================================== */
typedef HRESULT (__stdcall *CALL58)(void *);
typedef struct CX58 { const void *const *info; const void *const *cb; struct CX58 *next; LONG ref; int mta; DWORD tid; HWND w; } CX58;
#define CB58(t) ((CX58 *)((BYTE *)(t) - (size_t)&((CX58 *)0)->cb))
extern const void *const v58_info[], *const v58_cb[];
static CX58 *g_cx; static CRITICAL_SECTION g_cs58; static LONG g_i58;
static void lock58(void) { rexl_cs_once(&g_i58, &g_cs58); EnterCriticalSection(&g_cs58); }
#define unlock58() LeaveCriticalSection(&g_cs58)
typedef struct { CALL58 fn; void *arg; HRESULT hr; } JOB58;
#define WM58 (WM_USER + 58)
static LRESULT CALLBACK wnd58(HWND w, UINT m, WPARAM wp, LPARAM lp) { if (m == WM58) { JOB58 *j = (JOB58 *)lp; j->hr = j->fn(j->arg); return 1; } return DefWindowProcA(w, m, wp, lp); }
static HWND win58(void)
{
    static int reg; HWND w; HMODULE me = GetModuleHandleA("REXSHIM.DLL");
    if (!reg) { WNDCLASSA c; memset(&c, 0, sizeof c); c.lpfnWndProc = wnd58; c.hInstance = me; c.lpszClassName = "RexContextWnd"; RegisterClassA(&c); reg = 1; }
    w = CreateWindowExA(0, "RexContextWnd", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, me, NULL);
    return w;
}
/* the object of the calling thread's apartment (its reference stays with the list: apartments are few) */
static HRESULT mine58(CX58 **out)
{
    int t = 0, q; CX58 *c; DWORD me = GetCurrentThreadId(); HRESULT hr = rex_CoGetApartmentType(&t, &q);
    *out = NULL;
    if (hr < 0) return NOTINIT58;
    lock58();
    for (c = g_cx; c; c = c->next) if (t == 1 ? c->mta : !c->mta && c->tid == me) break;
    if (!c && (c = (CX58 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *c)) != NULL) { c->info = v58_info; c->cb = v58_cb; c->ref = 1; c->mta = t == 1; c->tid = me; c->next = g_cx; g_cx = c; }
    unlock58();
    if (!c) return EMEM58;
    if (!c->mta && (!c->w || !IsWindow(c->w))) c->w = win58();                 /* (a thread number is used again: its window went with the thread) */
    *out = c;
    return S_OK;
}
static ULONG WINAPI cx_ar(CX58 *t) { return (ULONG)rexl_add(&t->ref, 1); }
static ULONG WINAPI cx_rl(CX58 *t) { LONG r = rexl_add(&t->ref, -1); return (ULONG)r; }
static HRESULT WINAPI cx_qi(CX58 *t, const void *iid, void **o)
{
    if (!o) return EPTR58;
    *o = NULL;
    if (is58(iid, &I_UNK58) || is58(iid, &I_INFO58)) *o = &t->info; else if (is58(iid, &I_CB58)) *o = &t->cb; else return ENOI58;
    cx_ar(t);
    return S_OK;
}
static HRESULT WINAPI cx_apt(CX58 *t, int *a) { (void)t; if (!a) return EPTR58; { int q; return rex_CoGetApartmentType(a, &q); } }
static HRESULT WINAPI cx_thd(CX58 *t, int *a) { if (!a) return EPTR58; *a = t->mta ? 0 /* THDTYPE_BLOCKMESSAGES */ : 1 /* THDTYPE_PROCESSMESSAGES */; return S_OK; }
static HRESULT WINAPI cx_getid(CX58 *t, G58 *g) { (void)t; if (!g) return EPTR58; memset(g, 0, sizeof *g); g->a = GetCurrentThreadId(); g->b = 0x5852; memcpy(g->d, &g->a, 4); { DWORD p = GetCurrentProcessId(); memcpy(g->d + 4, &p, 4); } return S_OK; }
static HRESULT WINAPI cx_setid(CX58 *t, const G58 *g) { (void)t; (void)g; return (HRESULT)0x80004001L; }
const void *const v58_info[] = { cx_qi, cx_ar, cx_rl, cx_apt, cx_thd, cx_getid, cx_setid };
static HRESULT WINAPI cc_qi(void *t, const void *iid, void **o) { return cx_qi(CB58(t), iid, o); }
static ULONG WINAPI cc_ar(void *t) { return cx_ar(CB58(t)); }
static ULONG WINAPI cc_rl(void *t) { return cx_rl(CB58(t)); }
static DWORD WINAPI join58(LPVOID p)
{
    typedef HRESULT (WINAPI *PI)(void *, DWORD); typedef void (WINAPI *PU)(void); PI ci = (PI)rexl_proc("OLE32.DLL", "CoInitializeEx"); PU cu = (PU)rexl_proc("OLE32.DLL", "CoUninitialize"); JOB58 *j = (JOB58 *)p; HRESULT hr = ci ? ci(NULL, 0) : -1;
    j->hr = j->fn(j->arg);
    if (hr >= 0 && cu) cu();
    return 0;
}
static HRESULT WINAPI cc_call(void *t, CALL58 fn, void *arg, const void *iid, int meth, void *unk)
{
    CX58 *c = CB58(t), *me; JOB58 j; (void)iid; (void)meth; (void)unk;
    if (!fn) return EPTR58;
    if (mine58(&me) == S_OK && me == c) return fn(arg);
    j.fn = fn; j.arg = arg; j.hr = (HRESULT)0x80010108L;                       /* RPC_E_DISCONNECTED: that thread is gone */
    if (!c->mta) { SendMessageA(c->w, WM58, 0, (LPARAM)&j); return j.hr; }
    { DWORD id, k; HANDLE h = CreateThread(NULL, 0, join58, &j, 0, &id); if (!h) return EMEM58; rex_CoWaitForMultipleHandles(0, INFINITE, 1, &h, &k); CloseHandle(h); }
    return j.hr;
}
const void *const v58_cb[] = { cc_qi, cc_ar, cc_rl, cc_call };
REXAPI HRESULT WINAPI rex_CoGetObjectContext(const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(const void *, void **); O58(P, "CoGetObjectContext"); CX58 *c; HRESULT hr;
    if (f) return f(iid, out);
    if (!out) return EPTR58;
    *out = NULL; hr = mine58(&c); if (hr < 0) return hr;
    return cx_qi(c, iid, out);
}
REXAPI HRESULT WINAPI rex_CoGetContextToken(ULONG_PTR *tok)
{   /* the object itself, without a reference */
    typedef HRESULT (WINAPI *P)(ULONG_PTR *); O58(P, "CoGetContextToken"); CX58 *c; HRESULT hr;
    if (f) return f(tok);
    hr = mine58(&c); if (hr < 0) return hr;
    if (!tok) return EPTR58;
    *tok = (ULONG_PTR)c;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_CoGetDefaultContext(int type, const void *iid, void **out)
{   /* APTTYPE_CURRENT -1; the others only when the caller is in one of them: nobody keeps a list of apartments */
    typedef HRESULT (WINAPI *P)(int, const void *, void **); O58(P, "CoGetDefaultContext"); CX58 *c; HRESULT hr;
    if (f) return f(type, iid, out);
    if (!out) return EPTR58;
    *out = NULL; hr = mine58(&c); if (hr < 0) return hr;
    if (type != -1 && (type == 1) != c->mta) {
        lock58(); for (c = g_cx; c; c = c->next) if (type == 1 ? c->mta : !c->mta) break; unlock58();
        if (!c) return (HRESULT)0x800401FDL;                                   /* CO_E_OBJNOTCONNECTED */
    }
    return cx_qi(c, iid, out);
}
/* The right to come to the front (Windows 98 and 2000 took it away): where it
 * was never taken, everybody has it. */
REXAPI HRESULT WINAPI rex_CoAllowSetForegroundWindow(void *unk, void *res)
{
    typedef HRESULT (WINAPI *P)(void *, void *); O58(P, "CoAllowSetForegroundWindow"); DWORD v = GetVersion();
    if (f) return f(unk, res);
    if (res || !unk) return EARG58;
    return (v & 0x80000000UL) && HIBYTE(LOWORD(v)) >= 10 ? (HRESULT)0x80070005L : S_OK;                                 /* Windows 98: E_ACCESSDENIED */
}

/* ---- compound files -------------------------------------------------------- */
HRESULT WINAPI rex_StgOpenStorage(LPCWSTR name, void *prio, DWORD mode, void *excl, DWORD res, void **out);
#define STGFMT_FILE58 3
static HRESULT as58(void *stg, const void *iid, void **out) { HRESULT hr = (*(HRESULT (WINAPI *const **)(void *, const void *, void **))stg)[0](stg, iid, out); (*(ULONG (WINAPI *const **)(void *))stg)[2](stg); return hr; }
REXAPI HRESULT WINAPI rex_StgCreateStorageEx(LPCWSTR name, DWORD mode, DWORD fmt, DWORD attrs, void *opt, void *sd, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, DWORD, DWORD, DWORD, void *, void *, const void *, void **); O58(P, "StgCreateStorageEx"); typedef HRESULT (WINAPI *PD)(LPCWSTR, DWORD, DWORD, void **); PD d = (PD)rexl_proc("OLE32.DLL", "StgCreateDocfile"); void *s = NULL; HRESULT hr;
    if (f) return f(name, mode, fmt, attrs, opt, sd, iid, out);
    if (!out) return (HRESULT)0x80030009L;                                     /* STG_E_INVALIDPOINTER */
    *out = NULL;
    if (!d) return (HRESULT)0x80004001L;
    if (fmt == STGFMT_FILE58 || (fmt != 0 && fmt != 4 && fmt != 5) || (fmt != 5 && attrs) || !iid) return (HRESULT)0x80030057L;        /* STG_E_INVALIDPARAMETER (a plain file with property sets needs NTFS of Windows 2000) */
    hr = d(name, mode, 0, &s);                                                 /* (sectors of 4096 bytes and passwords: what the options ask for is a hint there) */
    return hr < 0 ? hr : as58(s, iid, out);
}
REXAPI HRESULT WINAPI rex_StgOpenStorageEx(LPCWSTR name, DWORD mode, DWORD fmt, DWORD attrs, void *opt, void *sd, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, DWORD, DWORD, DWORD, void *, void *, const void *, void **); O58(P, "StgOpenStorageEx"); typedef HRESULT (WINAPI *PD)(LPCWSTR, void *, DWORD, void *, DWORD, void **); PD d = (PD)rex_StgOpenStorage /* (shimapi440.c) */; void *s = NULL; HRESULT hr;
    if (f) return f(name, mode, fmt, attrs, opt, sd, iid, out);
    if (!out) return (HRESULT)0x80030009L;
    *out = NULL;
    if (!d) return (HRESULT)0x80004001L;
    if (fmt == STGFMT_FILE58 || (fmt != 0 && fmt != 4 && fmt != 5) || (fmt != 5 && attrs) || !iid) return (HRESULT)0x80030057L;
    hr = d(name, NULL, mode, NULL, 0, &s);
    return hr < 0 ? hr : as58(s, iid, out);
}

/* ======================================================================== */
/*  NTDLL                                                                   */
/* ======================================================================== */
REXAPI DWORD WINAPI rex_RtlComputeCrc32(DWORD crc, const BYTE *p, int n)
{   /* the usual one (polynomial EDB88320) */
    static DWORD tab[256]; DWORD i, k, c;
    if (!tab[255]) for (i = 0; i < 256; i++) { for (c = i, k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320UL : c >> 1; tab[i] = c; }
    for (crc = ~crc; n > 0; n--) crc = tab[(crc ^ *p++) & 0xFF] ^ crc >> 8;
    return ~crc;
}
REXAPI IMAGE_SECTION_HEADER *WINAPI rex_RtlImageRvaToSection(const IMAGE_NT_HEADERS *nt, HMODULE m, DWORD rva)
{
    IMAGE_SECTION_HEADER *s = (IMAGE_SECTION_HEADER *)((BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader); int i;
    (void)m;
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) if (rva >= s->VirtualAddress && rva - s->VirtualAddress < s->SizeOfRawData) return s;
    return NULL;
}
REXAPI void *WINAPI rex_RtlImageRvaToVa(const IMAGE_NT_HEADERS *nt, HMODULE m, DWORD rva, IMAGE_SECTION_HEADER **last)
{   /* of a file as it lies on the disk */
    IMAGE_SECTION_HEADER *s = last ? *last : NULL;
    if (!s || rva < s->VirtualAddress || rva - s->VirtualAddress >= s->SizeOfRawData) { s = rex_RtlImageRvaToSection(nt, m, rva); if (!s) return NULL; if (last) *last = s; }
    return (BYTE *)m + s->PointerToRawData + (rva - s->VirtualAddress);
}
DWORD WINAPI rex_GetProcessId(HANDLE h);
REXAPI BOOLEAN WINAPI rex_RtlIsCurrentProcess(HANDLE h) { return h == GetCurrentProcess() || rex_GetProcessId(h) == GetCurrentProcessId(); }
/* the arithmetic of 64-bit numbers as NTDLL exports it (32-bit: the callee takes the four words off the stack) */
REXAPI LONGLONG WINAPI rex__alldiv(LONGLONG a, LONGLONG b) { return a / b; }
REXAPI LONGLONG WINAPI rex__allmul(LONGLONG a, LONGLONG b) { return a * b; }
REXAPI LONGLONG WINAPI rex__allrem(LONGLONG a, LONGLONG b) { return a % b; }
REXAPI ULONGLONG WINAPI rex__aulldiv(ULONGLONG a, ULONGLONG b) { return a / b; }
REXAPI ULONGLONG WINAPI rex__aullrem(ULONGLONG a, ULONGLONG b) { return a % b; }

/* ======================================================================== */
/*  SHLWAPI                                                                 */
/* ======================================================================== */
/* "@C:\dir\file.dll,-123" or "@file.dll,-123;v2": the string of a resource; every other text is copied */
REXAPI HRESULT WINAPI rex_SHLoadIndirectString(LPCWSTR s, LPWSTR out, UINT cch, void **res)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, LPWSTR, UINT, void **); P f = (P)rexl_proc("SHLWAPI.DLL", "SHLoadIndirectString"); WCHAR p[MAX_PATH], x[MAX_PATH]; int i, k = -1, id = 0, neg = 0; HMODULE m; UINT n;
    if (f) return f(s, out, cch, res);
    if (!s || !out || !cch || res) return EARG58;
    if (s[0] != '@') { for (n = 0; s[n] && n < cch - 1; n++) out[n] = s[n]; out[n] = 0; return s[n] ? (HRESULT)0x8007007AL : S_OK; }
    for (i = 1; s[i] && i < MAX_PATH; i++) { p[i - 1] = s[i]; if (s[i] == ',') k = i - 1; }
    if (k < 0 || i == MAX_PATH) return (HRESULT)0x80004005L;
    p[k] = 0; i = k + 2; if (s[i] == '-') { neg = 1; i++; } while (s[i] >= '0' && s[i] <= '9') id = id * 10 + s[i++] - '0';
    if (!ExpandEnvironmentStringsW(p, x, MAX_PATH)) return (HRESULT)(0x80070000UL | GetLastError());
    out[0] = 0;
    m = LoadLibraryExW(x, NULL, LOAD_LIBRARY_AS_DATAFILE); if (!m) m = LoadLibraryW(x); if (!m) return (HRESULT)(0x80070000UL | GetLastError());
    n = neg ? (UINT)LoadStringW(m, (UINT)id, out, (int)cch) : 0; FreeLibrary(m);
    return n ? S_OK : (HRESULT)0x80004005L;
}
