/*
 * shimapi163.c - RetroExtender shim, batch 163: files in pieces, small
 *                things Office 2007 imports
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ReadFileScatter, WriteFileGather       through one buffer
 *   Get / SetProcessWorkingSetSize         NT 3.5; the native calls are older
 *   GetCharacterPlacementA / W, GetFontLanguageInfo     left-to-right text
 *   SetICMMode                 no colour matching: asked, it says "off"
 *   SHBindToParent, WNetGetUniversalNameA, GetCurrentHwProfileW,
 *   CredUIConfirmCredentialsA / W
 *
 * Where the system has the function it is called (REXPATCH and REXCORE ask
 * the host first, and so do the ones other parts of REXSHIM call).
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "shimovl.h"

static FARPROC k163(const char *dll, const char *fn) { HMODULE m = GetModuleHandleA(dll); return m ? GetProcAddress(m, fn) : NULL; }
static BOOL bad163(DWORD e) { SetLastError(e); return FALSE; }

/* ---- files in pieces ---------------------------------------------------- */
/* seg: one 64-bit pointer for each memory page; a zero ends the list.  The data
 * goes through one buffer, with an operation of its own; the caller's OVERLAPPED
 * is finished when the data is where it belongs: numbers, event, completion port.
 * Like the system's own it answers "pending" for everything that is on its way
 * (Wine's file test waits on the port for it). */
int rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key);                          /* shimapi11.c: the ports of NT 3.1 and Windows 9x */
BOOL WINAPI rex_PostQueuedCompletionStatus(HANDLE port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov);
static BOOL seg163(HANDLE h, void *const *seg, DWORD n, LPOVERLAPPED o, int wr)
{
    typedef LONG (NTAPI *QF)(HANDLE, PVOID, PVOID, ULONG, ULONG); QF q = (QF)k163("NTDLL.DLL", "NtQueryInformationFile"); struct { ULONG_PTR a, b; } io; ULONG mode = 0;
    SYSTEM_INFO si; DWORD i, ps, done = 0, e = 0; BYTE *b; BOOL ok; OVERLAPPED t; HANDLE ev = NULL; void *port = NULL; ULONG_PTR key = 0; int own;
    if (!seg || !o) return bad163(ERROR_INVALID_PARAMETER);
    if (!(GetVersion() & 0x80000000UL) && q && q(h, &io, &mode, sizeof mode, 16 /* FileModeInformation */) >= 0 && (mode & 0x30)) return bad163(ERROR_INVALID_PARAMETER);      /* opened without FILE_FLAG_OVERLAPPED */
    GetSystemInfo(&si); ps = si.dwPageSize;
    b = (BYTE *)VirtualAlloc(NULL, n ? n : 1, MEM_COMMIT, PAGE_READWRITE);
    if (!b) return FALSE;
    if (wr) for (i = 0; i < n; i += ps) memcpy(b + i, seg[i / ps * 2], n - i < ps ? n - i : ps);
    own = !k163("NTDLL.DLL", "NtCreateIoCompletion") && !k163("NTDLL.DLL", "NtSetIoCompletion");      /* (where the system has ports of its own it posts the caller's OVERLAPPED itself) */
    if (own) { t = *o; t.hEvent = ev = CreateEventA(NULL, TRUE, FALSE, NULL); o->Internal = 0x103; }
    ok = wr ? WriteFile(h, b, n, &done, own ? &t : o) : ReadFile(h, b, n, &done, own ? &t : o);
    if (!ok && GetLastError() == ERROR_IO_PENDING) ok = GetOverlappedResult(h, own ? &t : o, &done, TRUE);
    if (!ok) e = GetLastError();
    else if (!wr && !done && n) { ok = FALSE; e = ERROR_HANDLE_EOF; if (own) t.Internal = 0xC0000011UL; }        /* (NT 3.1 reads nothing there and says it worked) */
    if (ok && !wr) for (i = 0; i < done; i += ps) memcpy(seg[i / ps * 2], b + i, done - i < ps ? done - i : ps);
    VirtualFree(b, 0, MEM_RELEASE);
    if (own) {
        o->Internal = ok ? 0 : t.Internal; o->InternalHigh = done;
        if (ev) CloseHandle(ev);
        if (ok) {
            if (o->hEvent) SetEvent(rexovl_event(h, o->hEvent));
            if (!rexovl_noport(h, o->hEvent) && rexsh_port_find(h, &port, &key) && port) rex_PostQueuedCompletionStatus((HANDLE)port, done, key, o);
        }
    }
    SetLastError(ok ? ERROR_IO_PENDING : e);
    return FALSE;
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
