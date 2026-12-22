/*
 * shimapi215.c - RetroExtender shim, batch 215: DLLs of later systems a program is bound to
 * by ages2001
 *
 * A program that names D2D1.DLL, DXVA2.DLL, WINSCARD.DLL ... in its import
 * table does not start at all where the file is not there, whether it needs
 * the thing behind it or not.  REXLDR and REXSETUP bind such imports to
 * REXSHIM (rexdlls.h, REX_ABSENT_DLLS; a program that only looks whether the
 * DLL can be loaded still finds that it cannot).  What can be computed is
 * computed here; where a device, a driver or a service is not there the
 * answer is the one a later Windows gives without it: no TPM, no smart card
 * service, no Bluetooth radio, no filter driver.  Everything else fails with
 * "not implemented".  Never a success for something that did not happen.
 *
 *   rstrtmgr  RmStartSession RmJoinSession RmRegisterResources RmGetList
 *             RmShutdown RmRestart RmCancelCurrentTask RmEndSession
 *   authz     resource managers, client contexts, AuthzAccessCheck
 *   dxva2     the physical monitors of a display (none has DDC/CI here)
 *   d2d1      the matrix, trigonometry and colour functions
 *   avicap32  the capture window (no driver connects), capGetDriverDescription
 *   fontsub   CreateFontPackage: the whole font (a package may be larger than it has to)
 *   cfgmgr32  CM_MapCrToWin32Err, notifications, software devices
 *   evr       MFGetStrideForBitmapInfoHeader
 *   d3d12 dcomp bthprops.cpl bluetoothapis tbs winscard wevtapi fltlib ksuser
 *   newdev tdh vssapi dbgeng mfplay rometadata wintypes wlanapi
 */
#include <windows.h>
#include <string.h>
#include <math.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
static BOOL no215(DWORD e) { SetLastError(e); return FALSE; }
static void *mem215(size_t n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n ? n : 1); }
static void free215(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static WCHAR *dup215(LPCWSTR s) { size_t n; WCHAR *w; if (!s) return NULL; n = (size_t)lstrlenW(s) + 1; w = (WCHAR *)mem215(n * sizeof(WCHAR)); if (w) memcpy(w, s, n * sizeof(WCHAR)); return w; }
#define ENOTIMPL_ ((HRESULT)0x80004001L)
#define P_ ULONG_PTR

/* ======================================================================== */
/*  Restart Manager (Windows Vista)                                         */
/* ======================================================================== */
/* The programs that use a set of files, for an installer: the processes named
 * by number and those that have one of the files loaded (files a process only
 * holds open are not seen).  Sessions belong to this process. */
typedef struct { DWORD pid; FILETIME start; } RMU215;
typedef struct { RMU215 u; WCHAR app[256], svc[64]; int type; ULONG status; DWORD session; BOOL restart; } RMP215;
#define RM_MAX 16
static struct { BOOL on; WCHAR key[33]; WCHAR **file; UINT nfile; RMU215 *proc; UINT nproc; BOOL shut; volatile LONG stop; } g_rm[RM_MAX];
static CRITICAL_SECTION g_rmcs; static LONG g_rmi;
static int rm215(DWORD h) { rexl_cs_once(&g_rmi, &g_rmcs); return h < RM_MAX && g_rm[h].on; }
HANDLE WINAPI rex_CreateToolhelp32Snapshot(DWORD fl, DWORD pid); BOOL WINAPI rex_Process32FirstW(HANDLE s, PVOID pe); BOOL WINAPI rex_Process32NextW(HANDLE s, PVOID pe); BOOL WINAPI rex_Module32FirstW(HANDLE s, LPVOID me); BOOL WINAPI rex_Module32NextW(HANDLE s, LPVOID me);   /* shimapi29.c */
typedef struct { DWORD size, usage, pid; ULONG_PTR heap; DWORD module, threads, parent; LONG pri; DWORD fl; WCHAR exe[MAX_PATH]; } PE215;
typedef struct { DWORD size, module, pid, gl, pr; BYTE *base; DWORD cb; HMODULE h; WCHAR name[256], path[MAX_PATH]; } ME215;
static BOOL times215(DWORD pid, FILETIME *c) { HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid); FILETIME a, b, d; BOOL r; memset(c, 0, sizeof *c); if (!h) return FALSE; r = GetProcessTimes(h, c, &a, &b, &d); CloseHandle(h); return r; }
typedef struct { DWORD pid; HWND w; } WN215;
static BOOL CALLBACK win215(HWND w, LPARAM p) { WN215 *n = (WN215 *)p; DWORD pid = 0; GetWindowThreadProcessId(w, &pid); if (pid == n->pid && IsWindowVisible(w) && !GetWindow(w, GW_OWNER)) { n->w = w; return FALSE; } return TRUE; }
static const WCHAR *leaf215(const WCHAR *p) { const WCHAR *b = p; for (; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1; return b; }
REXAPI DWORD WINAPI rex_RmStartSession(DWORD *h, DWORD fl, WCHAR *key)
{
    int i, k; static LONG n; DWORD v;
    if (!h || !key || fl) return ERROR_BAD_ARGUMENTS;
    rm215(0); EnterCriticalSection(&g_rmcs);
    for (i = 0; i < RM_MAX && g_rm[i].on; i++) ;
    if (i < RM_MAX) {
        memset(&g_rm[i], 0, sizeof g_rm[i]); g_rm[i].on = TRUE;
        v = GetTickCount() ^ GetCurrentProcessId() << 12;
        for (k = 0; k < 32; k++) { if (k && !(k & 7)) v = v * 1664525UL + 1013904223UL + (DWORD)InterlockedIncrement(&n); g_rm[i].key[k] = (WCHAR)"0123456789abcdef"[v >> ((k & 7) * 4) & 15]; }
        memcpy(key, g_rm[i].key, sizeof g_rm[i].key); *h = (DWORD)i;
    }
    LeaveCriticalSection(&g_rmcs);
    return i < RM_MAX ? ERROR_SUCCESS : ERROR_MAX_SESSIONS_REACHED;
}
REXAPI DWORD WINAPI rex_RmJoinSession(DWORD *h, const WCHAR *key)
{ int i; if (!h || !key) return ERROR_BAD_ARGUMENTS; for (i = 0; i < RM_MAX; i++) if (rm215((DWORD)i) && !lstrcmpW(g_rm[i].key, key)) { *h = (DWORD)i; return ERROR_SUCCESS; } return ERROR_SESSION_CREDENTIAL_CONFLICT; }
REXAPI DWORD WINAPI rex_RmRegisterResources(DWORD h, UINT nf, LPCWSTR *f, UINT np, RMU215 *p, UINT ns, LPCWSTR *s)
{
    WCHAR **nw; RMU215 *pw; UINT i; DWORD e = ERROR_SUCCESS;
    if (!rm215(h)) return ERROR_INVALID_HANDLE;
    if ((nf && !f) || (np && !p) || (ns && !s)) return ERROR_BAD_ARGUMENTS;
    EnterCriticalSection(&g_rmcs);
    nw = (WCHAR **)mem215((g_rm[h].nfile + nf) * sizeof *nw); pw = (RMU215 *)mem215((g_rm[h].nproc + np) * sizeof *pw);
    if (!nw || !pw) { free215(nw); free215(pw); e = ERROR_OUTOFMEMORY; }
    else {
        if (g_rm[h].nfile) memcpy(nw, g_rm[h].file, g_rm[h].nfile * sizeof *nw);
        if (g_rm[h].nproc) memcpy(pw, g_rm[h].proc, g_rm[h].nproc * sizeof *pw);
        for (i = 0; i < nf; i++) if (f[i]) nw[g_rm[h].nfile++] = dup215(f[i]);
        for (i = 0; i < np; i++) pw[g_rm[h].nproc++] = p[i];
        free215(g_rm[h].file); free215(g_rm[h].proc); g_rm[h].file = nw; g_rm[h].proc = pw;
    }
    LeaveCriticalSection(&g_rmcs);
    return e;                                             /* (services: Windows' own ones are not closed for an installer) */
}
/* the processes a session means; list may be NULL; the number found */
static UINT users215(DWORD h, RMP215 *list, UINT cap)
{
    HANDLE s = rex_CreateToolhelp32Snapshot(2 /* TH32CS_SNAPPROCESS */, 0), m; PE215 *pe; ME215 *me; UINT n = 0, i; BOOL ok, hit; FILETIME t; WN215 w; DWORD self = GetCurrentProcessId();
    if (s == INVALID_HANDLE_VALUE) return 0;
    pe = (PE215 *)mem215(sizeof *pe); me = (ME215 *)mem215(sizeof *me);
    if (pe && me) for (pe->size = sizeof *pe, ok = rex_Process32FirstW(s, pe); ok; pe->size = sizeof *pe, ok = rex_Process32NextW(s, pe)) {
        if (!pe->pid || pe->pid == self) continue;
        times215(pe->pid, &t); hit = FALSE;
        for (i = 0; i < g_rm[h].nproc && !hit; i++) if (g_rm[h].proc[i].pid == pe->pid && !CompareFileTime(&g_rm[h].proc[i].start, &t)) hit = TRUE;
        if (!hit && g_rm[h].nfile && (m = rex_CreateToolhelp32Snapshot(8 /* TH32CS_SNAPMODULE */, pe->pid)) != INVALID_HANDLE_VALUE) {
            for (me->size = sizeof *me, ok = rex_Module32FirstW(m, me); ok && !hit; me->size = sizeof *me, ok = rex_Module32NextW(m, me))
                for (i = 0; i < g_rm[h].nfile && !hit; i++) if (g_rm[h].file[i] && !lstrcmpiW(g_rm[h].file[i], me->path)) hit = TRUE;
            CloseHandle(m);
        }
        if (!hit) continue;
        if (list && n < cap) {
            RMP215 *r = list + n; const WCHAR *l = leaf215(pe->exe); int k;
            memset(r, 0, sizeof *r); r->u.pid = pe->pid; r->u.start = t; r->status = 1 /* RmStatusRunning */;
            for (k = 0; k < 255 && l[k]; k++) r->app[k] = l[k];
            w.pid = pe->pid; w.w = NULL; EnumWindows(win215, (LPARAM)&w); r->type = w.w ? 1 /* RmMainWindow */ : 0 /* RmUnknownApp */;
        }
        n++;
    }
    free215(pe); free215(me); CloseHandle(s);
    return n;
}
REXAPI DWORD WINAPI rex_RmGetList(DWORD h, UINT *need, UINT *cnt, RMP215 *list, LPDWORD why)
{
    UINT n;
    if (!rm215(h)) return ERROR_INVALID_HANDLE;
    if (!need || !cnt || !why || (*cnt && !list)) return ERROR_BAD_ARGUMENTS;
    n = users215(h, list, list ? *cnt : 0); *need = n; *why = 0;                        /* RmRebootReasonNone */
    if (n > *cnt) return ERROR_MORE_DATA;
    *cnt = n;
    return ERROR_SUCCESS;
}
/* ask each of them to close, as at the end of a session; force: end it */
REXAPI DWORD WINAPI rex_RmShutdown(DWORD h, ULONG fl, void (CALLBACK *fn)(UINT))
{
    RMP215 *l; UINT n, i, bad = 0; DWORD_PTR r; WN215 w; HANDLE p; DWORD t0;
    if (!rm215(h)) return ERROR_INVALID_HANDLE;
    n = users215(h, NULL, 0); l = (RMP215 *)mem215((n + 4) * sizeof *l); if (!l) return ERROR_OUTOFMEMORY;
    n = users215(h, l, n + 4); g_rm[h].stop = 0; g_rm[h].shut = TRUE;
    for (i = 0; i < n; i++) {
        if (g_rm[h].stop) { free215(l); return ERROR_CANCELLED; }
        w.pid = l[i].u.pid; w.w = NULL; EnumWindows(win215, (LPARAM)&w); p = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, l[i].u.pid);
        if (w.w && SendMessageTimeoutA(w.w, WM_QUERYENDSESSION, 0, 1 /* ENDSESSION_CLOSEAPP */, SMTO_ABORTIFHUNG, 5000, &r) && r) PostMessageA(w.w, WM_CLOSE, 0, 0);
        for (t0 = GetTickCount(); p && WaitForSingleObject(p, 200) == WAIT_TIMEOUT && GetTickCount() - t0 < (w.w ? 30000UL : 200UL) && !g_rm[h].stop; ) ;
        if (p && WaitForSingleObject(p, 0) == WAIT_TIMEOUT && (fl & 1 /* RmForceShutdown */)) { TerminateProcess(p, 1); WaitForSingleObject(p, 5000); }
        if (!p || WaitForSingleObject(p, 0) == WAIT_TIMEOUT) bad++;
        if (p) CloseHandle(p);
        if (fn) fn((i + 1) * 100 / n);
    }
    free215(l);
    return bad ? 351 /* ERROR_FAIL_SHUTDOWN */ : ERROR_SUCCESS;
}
/* no program of these systems says that it can be started again */
REXAPI DWORD WINAPI rex_RmRestart(DWORD h, DWORD fl, void (CALLBACK *fn)(UINT)) { if (!rm215(h)) return ERROR_INVALID_HANDLE; if (fl) return ERROR_BAD_ARGUMENTS; if (!g_rm[h].shut) return 776 /* ERROR_REQUEST_OUT_OF_SEQUENCE */; if (fn) fn(100); return ERROR_SUCCESS; }
REXAPI DWORD WINAPI rex_RmCancelCurrentTask(DWORD h) { if (!rm215(h)) return ERROR_INVALID_HANDLE; g_rm[h].stop = 1; return ERROR_SUCCESS; }
REXAPI DWORD WINAPI rex_RmEndSession(DWORD h)
{ UINT i; if (!rm215(h)) return ERROR_INVALID_HANDLE; EnterCriticalSection(&g_rmcs); for (i = 0; i < g_rm[h].nfile; i++) free215(g_rm[h].file[i]); free215(g_rm[h].file); free215(g_rm[h].proc); g_rm[h].file = NULL; g_rm[h].proc = NULL; g_rm[h].nfile = g_rm[h].nproc = 0; g_rm[h].on = FALSE; LeaveCriticalSection(&g_rmcs); return ERROR_SUCCESS; }

/* ======================================================================== */
/*  Authz (Windows XP): access checks for a user without a token            */
/* ======================================================================== */
#define AZR 0x4D525A41UL                                  /* "AZRM" */
#define AZC 0x58435A41UL
typedef struct { DWORD magic; void *cb[3]; } RM215;
typedef struct { DWORD magic; RM215 *rm; UINT n; PSID *sid; DWORD *attr; LUID id; PSID owner; } CX215;     /* sid[0]: the user */
typedef struct { ACCESS_MASK want; PSID self; void *types; DWORD ntypes; void *arg; } AQ215;
typedef struct { DWORD n; ACCESS_MASK *got; DWORD *sacl, *err; } AR215;
REXAPI BOOL WINAPI rex_AuthzInitializeResourceManager(DWORD fl, void *check, void *groups, void *freeg, PCWSTR name, void **out)
{
    typedef BOOL (WINAPI *P)(DWORD, void *, void *, void *, PCWSTR, void **); P f = (P)rexl_proc("AUTHZ.DLL", "AuthzInitializeResourceManager"); RM215 *r;
    if (f) return f(fl, check, groups, freeg, name, out);
    if (!out || (fl & ~7UL)) return no215(ERROR_INVALID_PARAMETER);
    r = (RM215 *)mem215(sizeof *r); if (!r) return no215(ERROR_NOT_ENOUGH_MEMORY);
    r->magic = AZR; r->cb[0] = check; r->cb[1] = groups; r->cb[2] = freeg; *out = r;
    return TRUE;
}
REXAPI BOOL WINAPI rex_AuthzFreeResourceManager(void *h) { typedef BOOL (WINAPI *P)(void *); P f = (P)rexl_proc("AUTHZ.DLL", "AuthzFreeResourceManager"); RM215 *r = (RM215 *)h; if (f) return f(h); if (!r || r->magic != AZR) return no215(ERROR_INVALID_PARAMETER); r->magic = 0; free215(r); return TRUE; }
static BOOL add215(CX215 *c, PSID s, DWORD attr)
{
    PSID *n; DWORD *a, L; UINT i;
    if (!s || !IsValidSid(s)) return FALSE;
    for (i = 0; i < c->n; i++) if (EqualSid(c->sid[i], s)) return TRUE;
    n = (PSID *)mem215((c->n + 1) * sizeof *n); a = (DWORD *)mem215((c->n + 1) * sizeof *a); L = GetLengthSid(s);
    if (n && a && (n[c->n] = mem215(L)) != NULL) { if (c->n) { memcpy(n, c->sid, c->n * sizeof *n); memcpy(a, c->attr, c->n * sizeof *a); } CopySid(L, n[c->n], s); a[c->n] = attr; free215(c->sid); free215(c->attr); c->sid = n; c->attr = a; c->n++; return TRUE; }
    free215(n); free215(a); return FALSE;
}
static void drop215(CX215 *c) { UINT i; if (!c) return; for (i = 0; i < c->n; i++) free215(c->sid[i]); free215(c->sid); free215(c->attr); c->magic = 0; free215(c); }
static const BYTE EVERY215[] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 }, AUTHU215[] = { 1, 1, 0, 0, 0, 0, 0, 5, 11, 0, 0, 0 };
REXAPI BOOL WINAPI rex_AuthzInitializeContextFromToken(DWORD fl, HANDLE tok, void *rm, PLARGE_INTEGER exp, LUID id, void *arg, void **out)
{
    typedef BOOL (WINAPI *P)(DWORD, HANDLE, void *, PLARGE_INTEGER, LUID, void *, void **); P f = (P)rexl_proc("AUTHZ.DLL", "AuthzInitializeContextFromToken"); CX215 *c; DWORD n = 0; TOKEN_USER *u; TOKEN_GROUPS *g; DWORD i, e;
    if (f) return f(fl, tok, rm, exp, id, arg, out);
    if (!out || !rm || ((RM215 *)rm)->magic != AZR) return no215(ERROR_INVALID_PARAMETER);
    GetTokenInformation(tok, TokenUser, NULL, 0, &n); if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) return FALSE;
    u = (TOKEN_USER *)mem215(n); c = (CX215 *)mem215(sizeof *c); if (!u || !c) { free215(u); free215(c); return no215(ERROR_NOT_ENOUGH_MEMORY); }
    c->magic = AZC; c->rm = (RM215 *)rm; c->id = id;
    if (!GetTokenInformation(tok, TokenUser, u, n, &n) || !add215(c, u->User.Sid, 0)) { e = GetLastError(); free215(u); drop215(c); return no215(e); }
    free215(u); n = 0; GetTokenInformation(tok, TokenGroups, NULL, 0, &n); g = (TOKEN_GROUPS *)mem215(n);
    if (g && GetTokenInformation(tok, TokenGroups, g, n, &n)) for (i = 0; i < g->GroupCount; i++) if (g->Groups[i].Attributes & (SE_GROUP_ENABLED | 0x10 /* SE_GROUP_USE_FOR_DENY_ONLY */)) add215(c, g->Groups[i].Sid, g->Groups[i].Attributes);
    free215(g); *out = c;
    return TRUE;
}
/* a user by SID: everyone, authenticated users and the local groups it is in */
REXAPI BOOL WINAPI rex_AuthzInitializeContextFromSid(DWORD fl, PSID sid, void *rm, PLARGE_INTEGER exp, LUID id, void *arg, void **out)
{
    typedef BOOL (WINAPI *P)(DWORD, PSID, void *, PLARGE_INTEGER, LUID, void *, void **); P f = (P)rexl_proc("AUTHZ.DLL", "AuthzInitializeContextFromSid"); CX215 *c;
    typedef DWORD (WINAPI *PG)(LPCWSTR, LPCWSTR, DWORD, DWORD, LPBYTE *, DWORD, LPDWORD, LPDWORD); typedef DWORD (WINAPI *PF)(LPVOID);
    WCHAR u[600], nm[256], dm[256]; DWORD n = 256, d = 256, i, got = 0, all = 0, sl, dl; SID_NAME_USE use; LPBYTE b = NULL; HMODULE m; PG lg; PF nf; BYTE sb[80];
    if (f) return f(fl, sid, rm, exp, id, arg, out);
    if (!out || !rm || ((RM215 *)rm)->magic != AZR || !sid || !IsValidSid(sid)) return no215(ERROR_INVALID_PARAMETER);
    c = (CX215 *)mem215(sizeof *c); if (!c) return no215(ERROR_NOT_ENOUGH_MEMORY);
    c->magic = AZC; c->rm = (RM215 *)rm; c->id = id;
    if (!add215(c, sid, 0)) { drop215(c); return no215(ERROR_NOT_ENOUGH_MEMORY); }
    if (!(fl & 2 /* AUTHZ_SKIP_TOKEN_GROUPS */)) {
        add215(c, (PSID)EVERY215, SE_GROUP_ENABLED); add215(c, (PSID)AUTHU215, SE_GROUP_ENABLED);
        if (LookupAccountSidW(NULL, sid, nm, &n, dm, &d, &use) && (m = LoadLibraryA("NETAPI32.DLL")) != NULL && (lg = (PG)GetProcAddress(m, "NetUserGetLocalGroups")) != NULL && (nf = (PF)GetProcAddress(m, "NetApiBufferFree")) != NULL) {
            if (dm[0]) { lstrcpyW(u, dm); i = (DWORD)lstrlenW(u); u[i] = '\\'; lstrcpyW(u + i + 1, nm); } else lstrcpyW(u, nm);
            if (!lg(NULL, u, 0, 1 /* LG_INCLUDE_INDIRECT */, &b, 0xFFFFFFFFUL, &got, &all) || !lg(NULL, nm, 0, 1, &b, 0xFFFFFFFFUL, &got, &all)) {
                for (i = 0; b && i < got; i++) { sl = sizeof sb; dl = 256; if (LookupAccountNameW(NULL, ((LPWSTR *)b)[i], (PSID)sb, &sl, dm, &dl, &use)) add215(c, (PSID)sb, SE_GROUP_ENABLED); }
                if (b) nf(b);
            }
        }
    }
    *out = c;
    return TRUE;
}
REXAPI BOOL WINAPI rex_AuthzFreeContext(void *h) { typedef BOOL (WINAPI *P)(void *); P f = (P)rexl_proc("AUTHZ.DLL", "AuthzFreeContext"); CX215 *c = (CX215 *)h; if (f) return f(h); if (!c || c->magic != AZC) return no215(ERROR_INVALID_PARAMETER); drop215(c); return TRUE; }
static int in215(CX215 *c, PSID s, PSID self, int deny)      /* does the context have this SID (deny: also groups for denial only) */
{
    static const BYTE SELF[] = { 1, 1, 0, 0, 0, 0, 0, 5, 10, 0, 0, 0 }; UINT i;
    if (EqualSid(s, (PSID)SELF)) { if (!self) return 0; s = self; }
    for (i = 0; i < c->n; i++) if (EqualSid(c->sid[i], s)) return !(c->attr[i] & 0x10) || deny;
    return 0;
}
/* The DACL from the top: what a denying entry takes and no entry before it gave
 * is refused, what an allowing one gives is given */
static ACCESS_MASK dacl215(CX215 *c, PSECURITY_DESCRIPTOR sd, ACCESS_MASK want, PSID self, DWORD *err)
{
    PACL a = NULL; BOOL has = FALSE, def; PSID own = NULL; ACCESS_MASK got = 0, no = 0, all = want & 0x02000000UL /* MAXIMUM_ALLOWED */ ? 0x001F01FFUL | 0xFFFF : want; DWORD i; ACE_HEADER *h;
    *err = ERROR_SUCCESS; want &= ~0x02000000UL;
    if (!GetSecurityDescriptorDacl(sd, &has, &a, &def)) { *err = GetLastError(); return 0; }
    if (!has || !a) return all;
    if (GetSecurityDescriptorOwner(sd, &own, &def) && own && in215(c, own, self, 0)) got |= READ_CONTROL | WRITE_DAC;
    for (i = 0; i < a->AceCount; i++) {
        ACCESS_MASK m; PSID s; int type;
        if (!GetAce(a, i, (LPVOID *)&h)) break;
        if (h->AceFlags & INHERIT_ONLY_ACE) continue;
        type = h->AceType; if (type != 0 && type != 1 && type != 5 && type != 6) continue;
        m = *(ACCESS_MASK *)(h + 1);
        if (type >= 5) { DWORD fl = *(DWORD *)((BYTE *)h + 8); if (fl & 1) continue; s = (PSID)((BYTE *)h + 12 + (fl & 2 ? 16 : 0)); }   /* an entry for one kind of child or property */
        else s = (PSID)((BYTE *)h + 8);
        if (!in215(c, s, self, type == 1 || type == 6)) continue;
        if (type == 0 || type == 5) got |= m & ~no; else no |= m & ~got;
    }
    if (all != want && !want) return got;
    if (want & ~got) *err = ERROR_ACCESS_DENIED;
    return all != want ? got : got & want;
}
REXAPI BOOL WINAPI rex_AuthzAccessCheck(DWORD fl, void *h, AQ215 *q, void *audit, PSECURITY_DESCRIPTOR sd, PSECURITY_DESCRIPTOR *more, DWORD nmore, AR215 *r, void **cache)
{
    typedef BOOL (WINAPI *P)(DWORD, void *, AQ215 *, void *, PSECURITY_DESCRIPTOR, PSECURITY_DESCRIPTOR *, DWORD, AR215 *, void **); P f = (P)rexl_proc("AUTHZ.DLL", "AuthzAccessCheck"); CX215 *c = (CX215 *)h; DWORD e, i; ACCESS_MASK g;
    if (f) return f(fl, h, q, audit, sd, more, nmore, r, cache);
    if (!c || c->magic != AZC || !q || !sd || !r || !r->got || !r->err || !r->n) return no215(ERROR_INVALID_PARAMETER);
    if (nmore) return no215(ERROR_NOT_SUPPORTED);
    g = dacl215(c, sd, q->want, q->self, &e);
    for (i = 0; i < r->n; i++) { r->got[i] = g; r->err[i] = e; if (r->sacl) r->sacl[i] = 0; }
    if (cache) *cache = NULL;                                                               /* nothing is kept for a second question */
    return TRUE;
}
REXAPI BOOL WINAPI rex_AuthzFreeHandle(void *h) { typedef BOOL (WINAPI *P)(void *); P f = (P)rexl_proc("AUTHZ.DLL", "AuthzFreeHandle"); if (f) return f(h); return no215(ERROR_INVALID_PARAMETER); }
/* the user (1), the groups (2) */
REXAPI BOOL WINAPI rex_AuthzGetInformationFromContext(void *h, int cls, DWORD cb, PDWORD need, PVOID out)
{
    typedef BOOL (WINAPI *P)(void *, int, DWORD, PDWORD, PVOID); P f = (P)rexl_proc("AUTHZ.DLL", "AuthzGetInformationFromContext"); CX215 *c = (CX215 *)h; DWORD n, i, L, at; TOKEN_GROUPS *g; BYTE *p;
    if (f) return f(h, cls, cb, need, out);
    if (!c || c->magic != AZC || !need) return no215(ERROR_INVALID_PARAMETER);
    if (cls == 1) {
        L = GetLengthSid(c->sid[0]); n = (DWORD)sizeof(TOKEN_USER) + L; *need = n; if (cb < n || !out) return no215(ERROR_INSUFFICIENT_BUFFER);
        ((TOKEN_USER *)out)->User.Attributes = 0; ((TOKEN_USER *)out)->User.Sid = (PSID)((BYTE *)out + sizeof(TOKEN_USER)); CopySid(L, ((TOKEN_USER *)out)->User.Sid, c->sid[0]);
        return TRUE;
    }
    if (cls == 2) {
        n = at = (DWORD)(sizeof(TOKEN_GROUPS) + (c->n ? c->n - 1 : 0) * sizeof(SID_AND_ATTRIBUTES)); for (i = 1; i < c->n; i++) n += (GetLengthSid(c->sid[i]) + 3) & ~3UL;
        *need = n; if (cb < n || !out) return no215(ERROR_INSUFFICIENT_BUFFER);
        g = (TOKEN_GROUPS *)out; g->GroupCount = c->n - 1; p = (BYTE *)out + at;
        for (i = 1; i < c->n; i++) { L = GetLengthSid(c->sid[i]); CopySid(L, (PSID)p, c->sid[i]); g->Groups[i - 1].Sid = (PSID)p; g->Groups[i - 1].Attributes = c->attr[i]; p += (L + 3) & ~3UL; }
        return TRUE;
    }
    return no215(ERROR_NOT_SUPPORTED);
}

/* ======================================================================== */
/*  Physical monitors (DXVA2): one behind each display, without DDC/CI      */
/* ======================================================================== */
#define NODDC 0xC0262580UL                                /* ERROR_GRAPHICS_I2C_NOT_SUPPORTED */
typedef struct { HANDLE h; WCHAR name[128]; } PM215;
static BOOL ismon215(HANDLE m) { typedef BOOL (WINAPI *P)(HANDLE, PVOID); P f = (P)rexl_proc("USER32.DLL", "GetMonitorInfoA"); struct { DWORD cb; RECT a, b; DWORD fl; } i; if (!m) return FALSE; if (!f) return TRUE; i.cb = sizeof i; return f(m, &i); }
REXAPI BOOL WINAPI rex_GetNumberOfPhysicalMonitorsFromHMONITOR(HANDLE m, LPDWORD n) { if (!n) return no215(ERROR_INVALID_PARAMETER); *n = 0; if (!ismon215(m)) return no215(0xC026258CUL /* ERROR_GRAPHICS_INVALID_PHYSICAL_MONITOR_HANDLE */); *n = 1; return TRUE; }
REXAPI BOOL WINAPI rex_GetPhysicalMonitorsFromHMONITOR(HANDLE m, DWORD n, PM215 *p)
{ static const char nm[] = "Generic Monitor"; int i; if (!p || !n) return no215(ERROR_INVALID_PARAMETER); if (n != 1) return no215(ERROR_INVALID_PARAMETER); if (!ismon215(m)) return no215(0xC026258CUL); memset(p, 0, sizeof *p); p->h = (HANDLE)((ULONG_PTR)m ^ 0x5A5A0000UL); for (i = 0; nm[i]; i++) p->name[i] = (WCHAR)nm[i]; return TRUE; }
REXAPI BOOL WINAPI rex_DestroyPhysicalMonitor(HANDLE h) { return h ? TRUE : no215(0xC026258CUL); }
REXAPI BOOL WINAPI rex_DestroyPhysicalMonitors(DWORD n, PM215 *p) { return n && p ? TRUE : no215(ERROR_INVALID_PARAMETER); }
#define MON1(n) REXAPI BOOL WINAPI rex_##n(HANDLE h) { return no215(h ? NODDC : 0xC026258CUL); }
#define MON2(n) REXAPI BOOL WINAPI rex_##n(HANDLE h, P_ a) { (void)a; return no215(h ? NODDC : 0xC026258CUL); }
#define MON3(n) REXAPI BOOL WINAPI rex_##n(HANDLE h, P_ a, P_ b) { (void)a; (void)b; return no215(h ? NODDC : 0xC026258CUL); }
#define MON4(n) REXAPI BOOL WINAPI rex_##n(HANDLE h, P_ a, P_ b, P_ c) { (void)a; (void)b; (void)c; return no215(h ? NODDC : 0xC026258CUL); }
#define MON5(n) REXAPI BOOL WINAPI rex_##n(HANDLE h, P_ a, P_ b, P_ c, P_ d) { (void)a; (void)b; (void)c; (void)d; return no215(h ? NODDC : 0xC026258CUL); }
MON1(DegaussMonitor) MON1(RestoreMonitorFactoryColorDefaults) MON1(RestoreMonitorFactoryDefaults) MON1(SaveCurrentMonitorSettings) MON1(SaveCurrentSettings)
MON2(GetCapabilitiesStringLength) MON2(GetMonitorColorTemperature) MON2(GetMonitorTechnologyType) MON2(GetTimingReport) MON2(SetMonitorBrightness) MON2(SetMonitorColorTemperature) MON2(SetMonitorContrast)
MON3(CapabilitiesRequestAndCapabilitiesReply) MON3(GetMonitorCapabilities) MON3(SetMonitorDisplayAreaPosition) MON3(SetMonitorDisplayAreaSize) MON3(SetMonitorRedGreenOrBlueDrive) MON3(SetMonitorRedGreenOrBlueGain) MON3(SetVCPFeature)
MON4(GetMonitorBrightness) MON4(GetMonitorContrast)
MON5(GetMonitorDisplayAreaPosition) MON5(GetMonitorDisplayAreaSize) MON5(GetMonitorRedGreenOrBlueDrive) MON5(GetMonitorRedGreenOrBlueGain) MON5(GetVCPFeatureAndVCPFeatureReply)
REXAPI HRESULT WINAPI rex_DXVA2CreateDirect3DDeviceManager9(UINT *tok, void **out) { if (!tok || !out) return E_POINTER; *tok = 0; *out = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_DXVA2CreateVideoService(void *dev, REFIID iid, void **out) { (void)dev; (void)iid; if (!out) return E_POINTER; *out = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_DXVAHD_CreateDevice(void *dev, const void *desc, int use, void *sw, void **out) { (void)dev; (void)desc; (void)use; (void)sw; if (!out) return E_POINTER; *out = NULL; return ENOTIMPL_; }

/* ======================================================================== */
/*  Direct2D without a device: its arithmetic                               */
/* ======================================================================== */
typedef struct { float x, y; } PT215; typedef struct { float m11, m12, m21, m22, dx, dy; } M215; typedef struct { float r, g, b, a; } C215;
#define DEG215 0.017453292519943295
REXAPI void WINAPI rex_D2D1MakeRotateMatrix(float ang, PT215 c, M215 *m)
{ double t = ang * DEG215, s = sin(t), k = cos(t); m->m11 = (float)k; m->m12 = (float)s; m->m21 = (float)-s; m->m22 = (float)k; m->dx = (float)(c.x - k * c.x + s * c.y); m->dy = (float)(c.y - k * c.y - s * c.x); }
REXAPI void WINAPI rex_D2D1MakeSkewMatrix(float ax, float ay, PT215 c, M215 *m)
{ double tx = tan(ax * DEG215), ty = tan(ay * DEG215); m->m11 = 1; m->m12 = (float)ty; m->m21 = (float)tx; m->m22 = 1; m->dx = (float)(-tx * c.y); m->dy = (float)(-ty * c.x); }
REXAPI BOOL WINAPI rex_D2D1IsMatrixInvertible(const M215 *m) { return m->m11 * m->m22 - m->m12 * m->m21 != 0; }
REXAPI BOOL WINAPI rex_D2D1InvertMatrix(M215 *m)
{ M215 a = *m; double d = (double)a.m11 * a.m22 - (double)a.m12 * a.m21; if (d == 0) return FALSE; m->m11 = (float)(a.m22 / d); m->m12 = (float)(-a.m12 / d); m->m21 = (float)(-a.m21 / d); m->m22 = (float)(a.m11 / d); m->dx = (float)(((double)a.m21 * a.dy - (double)a.m22 * a.dx) / d); m->dy = (float)(((double)a.m12 * a.dx - (double)a.m11 * a.dy) / d); return TRUE; }
REXAPI void WINAPI rex_D2D1SinCos(float a, float *s, float *c) { *s = (float)sin(a); *c = (float)cos(a); }
REXAPI float WINAPI rex_D2D1Tan(float a) { return (float)tan(a); }
REXAPI float WINAPI rex_D2D1Vec3Length(float x, float y, float z) { return (float)sqrt((double)x * x + (double)y * y + (double)z * z); }
REXAPI float WINAPI rex_D2D1ComputeMaximumScaleFactor(const M215 *m)
{ double p = (double)m->m11 * m->m11 + (double)m->m12 * m->m12, q = (double)m->m21 * m->m21 + (double)m->m22 * m->m22, r = (double)m->m11 * m->m21 + (double)m->m12 * m->m22; return (float)sqrt((p + q + sqrt((p - q) * (p - q) + 4 * r * r)) / 2); }
static float lin215(float c) { return c <= 0 ? 0 : c >= 1 ? 1 : (float)(c <= 0.04045f ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4)); }
static float srgb215(float c) { return c <= 0 ? 0 : c >= 1 ? 1 : (float)(c <= 0.0031308f ? c * 12.92 : 1.055 * pow(c, 1 / 2.4) - 0.055); }
REXAPI C215 *WINAPI rex_D2D1ConvertColorSpace(C215 *out, int from, int to, const C215 *c)             /* (a structure is returned through a pointer in front) */
{
    C215 r = *c;
    if (from != to) { if (from == 1 && to == 2) { r.r = lin215(c->r); r.g = lin215(c->g); r.b = lin215(c->b); } else if (from == 2 && to == 1) { r.r = srgb215(c->r); r.g = srgb215(c->g); r.b = srgb215(c->b); } else { r.r = r.g = r.b = 0; r.a = 0; } }
    *out = r; return out;
}
REXAPI HRESULT WINAPI rex_D2D1CreateFactory(int type, REFIID iid, const void *opt, void **out) { (void)type; (void)iid; (void)opt; if (!out) return E_INVALIDARG; *out = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_D2D1CreateDevice(void *dxgi, const void *props, void **out) { (void)dxgi; (void)props; if (!out) return E_INVALIDARG; *out = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_D2D1CreateDeviceContext(void *surf, const void *props, void **out) { (void)surf; (void)props; if (!out) return E_INVALIDARG; *out = NULL; return ENOTIMPL_; }

/* ---- Direct3D 12, DirectComposition: no adapter for them --------------------- */
#define UNSUP ((HRESULT)0x887A0004L)                      /* DXGI_ERROR_UNSUPPORTED */
REXAPI HRESULT WINAPI rex_D3D12CreateDevice(void *ad, int lv, REFIID iid, void **dev) { (void)ad; (void)lv; (void)iid; if (dev) *dev = NULL; return UNSUP; }
REXAPI HRESULT WINAPI rex_D3D12GetDebugInterface(REFIID iid, void **p) { (void)iid; if (p) *p = NULL; return (HRESULT)0x887A002DL; /* DXGI_ERROR_SDK_COMPONENT_MISSING */ }
REXAPI HRESULT WINAPI rex_D3D12GetInterface(REFIID cls, REFIID iid, void **p) { (void)cls; (void)iid; if (p) *p = NULL; return UNSUP; }
REXAPI HRESULT WINAPI rex_D3D12EnableExperimentalFeatures(UINT n, const IID *iid, void *cfg, UINT *cb) { (void)n; (void)iid; (void)cfg; (void)cb; return UNSUP; }
REXAPI HRESULT WINAPI rex_D3D12SerializeRootSignature(const void *d, int ver, void **blob, void **err) { (void)d; (void)ver; if (blob) *blob = NULL; if (err) *err = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_D3D12SerializeVersionedRootSignature(const void *d, void **blob, void **err) { (void)d; if (blob) *blob = NULL; if (err) *err = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_D3D12CreateRootSignatureDeserializer(const void *d, SIZE_T n, REFIID iid, void **p) { (void)d; (void)n; (void)iid; if (p) *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_D3D12CreateVersionedRootSignatureDeserializer(const void *d, SIZE_T n, REFIID iid, void **p) { (void)d; (void)n; (void)iid; if (p) *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_DCompositionCreateDevice(void *dxgi, REFIID iid, void **p) { (void)dxgi; (void)iid; if (p) *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_DCompositionCreateDevice2(void *dev, REFIID iid, void **p) { (void)dev; (void)iid; if (p) *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_DCompositionCreateDevice3(void *dev, REFIID iid, void **p) { (void)dev; (void)iid; if (p) *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_DCompositionCreateSurfaceHandle(DWORD acc, SECURITY_ATTRIBUTES *sa, HANDLE *h) { (void)acc; (void)sa; if (h) *h = NULL; return ENOTIMPL_; }

/* ======================================================================== */
/*  Video capture without a driver                                          */
/* ======================================================================== */
static LRESULT CALLBACK capproc215(HWND w, UINT m, WPARAM wp, LPARAM lp) { if (m >= WM_USER && m < WM_USER + 200) return 0; return DefWindowProcA(w, m, wp, lp); }     /* WM_CAP_...: no driver, nothing connected */
REXAPI HWND WINAPI rex_capCreateCaptureWindowA(LPCSTR name, DWORD st, int x, int y, int cx, int cy, HWND par, int id)
{
    static ATOM a; WNDCLASSA c;
    if (!a) { memset(&c, 0, sizeof c); c.style = CS_HREDRAW | CS_VREDRAW; c.lpfnWndProc = capproc215; c.hInstance = GetModuleHandleA(NULL); c.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW); c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); c.lpszClassName = "ClsCapWin"; a = RegisterClassA(&c); if (!a && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return NULL; a = 1; }
    return CreateWindowExA(0, "ClsCapWin", name, st, x, y, cx, cy, par, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
}
REXAPI HWND WINAPI rex_capCreateCaptureWindowW(LPCWSTR name, DWORD st, int x, int y, int cx, int cy, HWND par, int id) { char b[256]; b[0] = 0; if (name && !WideCharToMultiByte(CP_ACP, 0, name, -1, b, sizeof b, NULL, NULL)) b[0] = 0; return rex_capCreateCaptureWindowA(name ? b : NULL, st, x, y, cx, cy, par, id); }
REXAPI BOOL WINAPI rex_capGetDriverDescriptionA(UINT i, LPSTR name, int n, LPSTR ver, int v) { (void)i; if (name && n > 0) name[0] = 0; if (ver && v > 0) ver[0] = 0; return FALSE; }
REXAPI BOOL WINAPI rex_capGetDriverDescriptionW(UINT i, LPWSTR name, int n, LPWSTR ver, int v) { (void)i; if (name && n > 0) name[0] = 0; if (ver && v > 0) ver[0] = 0; return FALSE; }

/* ---- a font for embedding: all of it ------------------------------------------- */
typedef void *(__cdecl *AL215)(size_t);
REXAPI ULONG __cdecl rex_CreateFontPackage(const BYTE *src, ULONG n, BYTE **out, ULONG *cb, ULONG *wr, USHORT fl, USHORT ttc, USHORT fmt, USHORT lang, USHORT plat, USHORT enc, const USHORT *keep, USHORT nkeep, AL215 al, void *re, void *fr, void *res)
{
    (void)fl; (void)ttc; (void)lang; (void)plat; (void)enc; (void)keep; (void)nkeep; (void)re; (void)fr; (void)res;
    if (!src || !n || !out || !cb || !wr || !al || fmt != 0 /* TTFCFP_SUBSET */) return 1000;                     /* ERR_GENERIC */
    *out = (BYTE *)al(n); if (!*out) return 1005;                                                                  /* ERR_MEM */
    memcpy(*out, src, n); *cb = *wr = n;
    return 0;
}
REXAPI ULONG __cdecl rex_MergeFontPackage(P_ a) { (void)a; return 1000; }

/* ======================================================================== */
/*  Devices                                                                 */
/* ======================================================================== */
REXAPI DWORD WINAPI rex_CM_MapCrToWin32Err(DWORD cr, DWORD other)
{
    static const BYTE t[][2] = { { 0, 0 }, { 2, 1 }, { 3, 2 }, { 4, 3 }, { 5, 4 }, { 0x1E, 4 }, { 0x2F, 4 }, { 0x35, 4 }, { 0x38, 4 }, { 0xD, 5 }, { 0x25, 5 }, { 0x37, 5 }, { 0x10, 6 }, { 0x1A, 7 }, { 0x1C, 8 }, { 0x1D, 9 }, { 0x2E, 10 }, { 0x2D, 11 }, { 0x30, 11 }, { 0x31, 11 }, { 0x33, 12 }, { 0x20, 13 } };
    static const DWORD e[] = { ERROR_SUCCESS, ERROR_NOT_ENOUGH_MEMORY, ERROR_INVALID_USER_BUFFER, ERROR_INVALID_FLAGS, ERROR_INVALID_DATA, 1168 /* ERROR_NOT_FOUND */, ERROR_ALREADY_EXISTS, ERROR_INSUFFICIENT_BUFFER, ERROR_INVALID_HANDLE, ERROR_REGISTRY_CORRUPT, ERROR_FILE_NOT_FOUND, ERROR_SERVICE_NOT_ACTIVE, ERROR_ACCESS_DENIED, ERROR_CALL_NOT_IMPLEMENTED };
    int i; for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++) if (t[i][0] == cr) return e[t[i][1]];
    return other;
}
REXAPI DWORD WINAPI rex_CM_Register_Notification(void *flt, void *ctx, void *fn, void **h) { (void)ctx; if (!flt || !fn || !h) return 3 /* CR_INVALID_POINTER */; *h = NULL; return 0x20; /* CR_CALL_NOT_IMPLEMENTED */ }
REXAPI DWORD WINAPI rex_CM_Unregister_Notification(void *h) { return h ? 0x1F /* CR_INVALID_DATA */ : 3; }
REXAPI DWORD WINAPI rex_CM_Get_Device_Interface_PropertyW(LPCWSTR id, const void *key, ULONG *type, PBYTE b, PULONG n, ULONG fl) { (void)b; (void)fl; if (!id || !key || !type || !n) return 3; return 0x37; /* CR_NO_SUCH_DEVICE_INTERFACE */ }
REXAPI HRESULT WINAPI rex_SwDeviceCreate(PCWSTR en, PCWSTR par, const void *ci, ULONG np, const void *pr, void *fn, void *ctx, void **h) { (void)en; (void)par; (void)ci; (void)np; (void)pr; (void)fn; (void)ctx; if (!h) return E_INVALIDARG; *h = NULL; return ENOTIMPL_; }
REXAPI void WINAPI rex_SwDeviceClose(void *h) { (void)h; }
REXAPI HRESULT WINAPI rex_DevCreateObjectQuery(int type, ULONG fl, ULONG np, const void *pr, ULONG nf, const void *flt, void *fn, void *ctx, void **h) { (void)type; (void)fl; (void)np; (void)pr; (void)nf; (void)flt; (void)fn; (void)ctx; if (!h) return E_INVALIDARG; *h = NULL; return ENOTIMPL_; }
REXAPI void WINAPI rex_DevCloseObjectQuery(void *h) { (void)h; }
/* no Bluetooth: the search for a radio finds none */
#define NOMORE ERROR_NO_MORE_ITEMS
REXAPI HANDLE WINAPI rex_BluetoothFindFirstRadio(const DWORD *p, HANDLE *r) { if (r) *r = NULL; SetLastError(!p || !r ? ERROR_INVALID_PARAMETER : p[0] != 4 ? 1306 /* ERROR_REVISION_MISMATCH */ : NOMORE); return NULL; }
REXAPI BOOL WINAPI rex_BluetoothFindNextRadio(HANDLE h, HANDLE *r) { (void)r; return no215(h ? NOMORE : ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_BluetoothFindRadioClose(HANDLE h) { (void)h; return no215(ERROR_INVALID_HANDLE); }
REXAPI HANDLE WINAPI rex_BluetoothFindFirstDevice(const DWORD *p, DWORD *d) { SetLastError(!p || !d ? ERROR_INVALID_PARAMETER : NOMORE); return NULL; }
REXAPI BOOL WINAPI rex_BluetoothFindNextDevice(HANDLE h, void *d) { (void)d; return no215(h ? NOMORE : ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_BluetoothFindDeviceClose(HANDLE h) { (void)h; return no215(ERROR_INVALID_HANDLE); }
REXAPI DWORD WINAPI rex_BluetoothGetRadioInfo(HANDLE h, void *i) { (void)h; return i ? ERROR_INVALID_HANDLE : ERROR_INVALID_PARAMETER; }
REXAPI DWORD WINAPI rex_BluetoothGetDeviceInfo(HANDLE h, void *i) { (void)h; return i ? 1168 : ERROR_INVALID_PARAMETER; }
REXAPI BOOL WINAPI rex_BluetoothIsConnectable(HANDLE h) { (void)h; return FALSE; }
REXAPI BOOL WINAPI rex_BluetoothIsDiscoverable(HANDLE h) { (void)h; return FALSE; }
REXAPI BOOL WINAPI rex_BluetoothEnableDiscovery(HANDLE h, BOOL on) { (void)h; (void)on; return FALSE; }
REXAPI BOOL WINAPI rex_BluetoothEnableIncomingConnections(HANDLE h, BOOL on) { (void)h; (void)on; return FALSE; }
REXAPI BOOL WINAPI rex_BluetoothIsVersionAvailable(UCHAR a, UCHAR b) { (void)a; (void)b; return FALSE; }
REXAPI BOOL WINAPI rex_BluetoothSelectDevices(void *p) { return no215(p ? NOMORE : ERROR_INVALID_PARAMETER); }
REXAPI BOOL WINAPI rex_BluetoothSelectDevicesFree(void *p) { (void)p; return TRUE; }
REXAPI DWORD WINAPI rex_BluetoothRemoveDevice(const void *a) { (void)a; return 1168; /* ERROR_NOT_FOUND */ }
REXAPI DWORD WINAPI rex_BluetoothSdpGetContainerElementData(LPBYTE s, ULONG n, HANDLE *el, void *d) { (void)s; (void)n; (void)el; (void)d; return ERROR_INVALID_PARAMETER; }
REXAPI DWORD WINAPI rex_BluetoothSdpGetAttributeValue(LPBYTE s, ULONG n, USHORT id, void *d) { (void)id; if (!s || !n || !d) return ERROR_INVALID_PARAMETER; return ERROR_FILE_NOT_FOUND; }
/* no TPM, no filter manager, no kernel streaming, no driver store */
#define NOTPM ((HRESULT)0x8028400FL)
REXAPI HRESULT WINAPI rex_Tbsi_Context_Create(const void *p, void **c) { if (!p || !c) return (HRESULT)0x80284002L; *c = NULL; return NOTPM; }
REXAPI HRESULT WINAPI rex_Tbsi_GetDeviceInfo(UINT n, void *i) { if (!i || !n) return (HRESULT)0x80284002L; return NOTPM; }
REXAPI HRESULT WINAPI rex_Tbsip_Submit_Command(void *c, UINT loc, UINT pri, const BYTE *cmd, UINT ncmd, BYTE *res, UINT *nres) { (void)c; (void)loc; (void)pri; (void)cmd; (void)ncmd; (void)res; (void)nres; return NOTPM; }
REXAPI HRESULT WINAPI rex_Tbsip_Context_Close(void *c) { (void)c; return (HRESULT)0x80284003L; /* TBS_E_INVALID_CONTEXT */ }
REXAPI HRESULT WINAPI rex_Tbsip_Cancel_Commands(void *c) { (void)c; return (HRESULT)0x80284003L; }
REXAPI HRESULT WINAPI rex_Tbsi_Get_TCG_Log(void *c, BYTE *b, UINT *n) { (void)c; (void)b; (void)n; return (HRESULT)0x80284003L; }
REXAPI HRESULT WINAPI rex_FilterConnectCommunicationPort(LPCWSTR port, DWORD opt, LPCVOID ctx, WORD n, LPSECURITY_ATTRIBUTES sa, HANDLE *h) { (void)opt; (void)ctx; (void)n; (void)sa; if (!port || !h) return E_INVALIDARG; *h = INVALID_HANDLE_VALUE; return (HRESULT)0x80070002L; }
REXAPI HRESULT WINAPI rex_FilterGetMessage(HANDLE h, void *m, DWORD n, LPOVERLAPPED ov) { (void)h; (void)m; (void)n; (void)ov; return (HRESULT)0x80070006L; }
REXAPI HRESULT WINAPI rex_FilterReplyMessage(HANDLE h, void *m, DWORD n) { (void)h; (void)m; (void)n; return (HRESULT)0x80070006L; }
REXAPI HRESULT WINAPI rex_FilterSendMessage(HANDLE h, void *in, DWORD nin, void *out, DWORD nout, LPDWORD got) { (void)h; (void)in; (void)nin; (void)out; (void)nout; if (got) *got = 0; return (HRESULT)0x80070006L; }
REXAPI HRESULT WINAPI rex_FilterLoad(LPCWSTR n) { (void)n; return (HRESULT)0x80070424L; /* ERROR_SERVICE_DOES_NOT_EXIST */ }
REXAPI HRESULT WINAPI rex_FilterUnload(LPCWSTR n) { (void)n; return (HRESULT)0x80070424L; }
REXAPI DWORD WINAPI rex_KsCreatePin(HANDLE f, void *c, ACCESS_MASK a, HANDLE *h) { (void)f; (void)c; (void)a; if (h) *h = INVALID_HANDLE_VALUE; return ERROR_NOT_SUPPORTED; }
REXAPI BOOL WINAPI rex_UpdateDriverForPlugAndPlayDevicesW(HWND w, LPCWSTR id, LPCWSTR inf, DWORD fl, BOOL *re) { (void)w; (void)fl; if (!id || !inf) return no215(ERROR_INVALID_PARAMETER); if (re) *re = FALSE; return no215(0xE000020BUL); /* ERROR_NO_SUCH_DEVINST: no device with that identifier */ }
REXAPI BOOL WINAPI rex_UpdateDriverForPlugAndPlayDevicesA(HWND w, LPCSTR id, LPCSTR inf, DWORD fl, BOOL *re) { return rex_UpdateDriverForPlugAndPlayDevicesW(w, id ? L"" : NULL, inf ? L"" : NULL, fl, re); }
REXAPI BOOL WINAPI rex_DiInstallDriverW(HWND w, LPCWSTR inf, DWORD fl, BOOL *re) { (void)w; (void)fl; if (!inf) return no215(ERROR_INVALID_PARAMETER); if (re) *re = FALSE; return no215(ERROR_NOT_SUPPORTED); }
REXAPI BOOL WINAPI rex_DiInstallDriverA(HWND w, LPCSTR inf, DWORD fl, BOOL *re) { return rex_DiInstallDriverW(w, inf ? L"" : NULL, fl, re); }

/* ======================================================================== */
/*  Services that are not there                                             */
/* ======================================================================== */
/* the event log of Windows Vista: its service cannot be reached */
#define NOSRV 1722                                        /* RPC_S_SERVER_UNAVAILABLE */
#define EVTH(n, args, use) REXAPI HANDLE WINAPI rex_##n args { use; SetLastError(NOSRV); return NULL; }
EVTH(EvtOpenSession, (int c, void *l, DWORD t, DWORD f), (void)c; (void)l; (void)t; (void)f)
EVTH(EvtQuery, (HANDLE s, LPCWSTR p, LPCWSTR q, DWORD f), (void)s; (void)p; (void)q; (void)f)
EVTH(EvtOpenLog, (HANDLE s, LPCWSTR p, DWORD f), (void)s; (void)p; (void)f)
EVTH(EvtOpenChannelEnum, (HANDLE s, DWORD f), (void)s; (void)f)
EVTH(EvtOpenChannelConfig, (HANDLE s, LPCWSTR p, DWORD f), (void)s; (void)p; (void)f)
EVTH(EvtOpenPublisherEnum, (HANDLE s, DWORD f), (void)s; (void)f)
EVTH(EvtOpenPublisherMetadata, (HANDLE s, LPCWSTR id, LPCWSTR l, LCID lc, DWORD f), (void)s; (void)id; (void)l; (void)lc; (void)f)
EVTH(EvtSubscribe, (HANDLE s, HANDLE ev, LPCWSTR p, LPCWSTR q, HANDLE b, PVOID ctx, void *cb, DWORD f), (void)s; (void)ev; (void)p; (void)q; (void)b; (void)ctx; (void)cb; (void)f)
REXAPI BOOL WINAPI rex_EvtClearLog(HANDLE s, LPCWSTR c, LPCWSTR p, DWORD f) { (void)s; (void)c; (void)p; (void)f; return no215(NOSRV); }
REXAPI BOOL WINAPI rex_EvtExportLog(HANDLE s, LPCWSTR p, LPCWSTR q, LPCWSTR t, DWORD f) { (void)s; (void)p; (void)q; (void)t; (void)f; return no215(NOSRV); }
REXAPI BOOL WINAPI rex_EvtArchiveExportedLog(HANDLE s, LPCWSTR p, LCID l, DWORD f) { (void)s; (void)p; (void)l; (void)f; return no215(NOSRV); }
REXAPI BOOL WINAPI rex_EvtClose(HANDLE h) { (void)h; return no215(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_EvtCancel(HANDLE h) { (void)h; return no215(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_EvtNext(HANDLE h, DWORD n, HANDLE *e, DWORD t, DWORD f, PDWORD got) { (void)h; (void)n; (void)e; (void)t; (void)f; if (got) *got = 0; return no215(ERROR_INVALID_HANDLE); }
/* no event of these systems has a description of its fields */
REXAPI ULONG WINAPI rex_TdhGetEventInformation(void *ev, ULONG n, void *ctx, void *b, PULONG cb) { (void)n; (void)ctx; (void)b; if (!ev || !cb) return ERROR_INVALID_PARAMETER; *cb = 0; return 1168; }
REXAPI ULONG WINAPI rex_TdhGetPropertySize(void *ev, ULONG n, void *ctx, ULONG np, void *p, PULONG cb) { (void)n; (void)ctx; (void)np; (void)p; if (!ev || !cb) return ERROR_INVALID_PARAMETER; *cb = 0; return 1168; }
/* smart cards: the resource manager does not run; the protocol records are constants */
typedef struct { DWORD proto, cb; } SCIO215;
const SCIO215 rex_g_rgSCardT0Pci = { 1, 8 }, rex_g_rgSCardT1Pci = { 2, 8 }, rex_g_rgSCardRawPci = { 0x10000UL, 8 };
REXAPI void WINAPI rex_SCardReleaseStartedEvent(void) { }
/* the debugger's engine, shadow copies, the player, metadata: no such component */
#define NOCLASS_ ((HRESULT)0x80040154L)                   /* REGDB_E_CLASSNOTREG */
REXAPI HRESULT WINAPI rex_DebugCreate(REFIID iid, void **p) { (void)iid; if (!p) return E_POINTER; *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_DebugConnect(PCSTR opt, REFIID iid, void **p) { (void)opt; (void)iid; if (!p) return E_POINTER; *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_DebugConnectWide(PCWSTR opt, REFIID iid, void **p) { (void)opt; (void)iid; if (!p) return E_POINTER; *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_CreateVssBackupComponentsInternal(void **p) { if (!p) return E_INVALIDARG; *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_MFPCreateMediaPlayer(LPCWSTR url, BOOL start, DWORD opt, void *cb, HWND w, void **p) { (void)url; (void)start; (void)opt; (void)cb; (void)w; if (p) *p = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_MetaDataGetDispenser(REFCLSID c, REFIID iid, void **p) { (void)c; (void)iid; if (!p) return E_POINTER; *p = NULL; return NOCLASS_; }
REXAPI HRESULT WINAPI rex_Windowing_DllGetActivationFactory(void *cls, void **p) { (void)cls; if (!p) return E_POINTER; *p = NULL; return (HRESULT)0x80040111L; /* CLASS_E_CLASSNOTAVAILABLE */ }
REXAPI HRESULT WINAPI rex_RoIsApiContractPresent(LPCWSTR n, USHORT maj, USHORT min, BOOL *yes) { (void)maj; (void)min; if (!n || !yes) return E_INVALIDARG; *yes = FALSE; return S_OK; }
REXAPI HRESULT WINAPI rex_RoIsApiContractMajorVersionPresent(LPCWSTR n, USHORT maj, BOOL *yes) { (void)maj; if (!n || !yes) return E_INVALIDARG; *yes = FALSE; return S_OK; }
/* memory the wireless functions would have given out */
REXAPI PVOID WINAPI rex_WlanAllocateMemory(DWORD n) { return HeapAlloc(GetProcessHeap(), 0, n); }
REXAPI void WINAPI rex_WlanFreeMemory(PVOID p) { free215(p); }

/* ---- bytes from one line of a picture to the next ----------------------------------- */
REXAPI HRESULT WINAPI rex_MFGetStrideForBitmapInfoHeader(DWORD fmt, DWORD w, LONG *st)
{
    static const struct { DWORD f; BYTE bpp, al, up; } t[] = {
        { 20, 24, 3, 1 }, { 21, 32, 3, 1 }, { 22, 32, 3, 1 }, { 23, 16, 3, 1 }, { 24, 16, 3, 1 }, { 32, 32, 3, 1 }, { 35, 32, 3, 1 }, { 31, 32, 3, 1 }, { 41, 8, 3, 1 }, { 50, 8, 3, 1 }, { 80, 16, 3, 0 }, { 81, 16, 3, 0 }, { 113, 64, 3, 1 },
        { 0x56555941UL /* AYUV */, 32, 3, 0 }, { 0x30323449UL /* I420 */, 12, 0, 0 }, { 0x31434D49UL, 16, 3, 0 }, { 0x32434D49UL, 12, 0, 0 }, { 0x33434D49UL, 16, 3, 0 }, { 0x34434D49UL, 12, 0, 0 }, { 0x56555949UL /* IYUV */, 12, 0, 0 },
        { 0x3131564EUL, 12, 0, 0 }, { 0x3231564EUL /* NV12 */, 12, 0, 0 }, { 0x59565955UL /* UYVY */, 16, 0, 0 }, { 0x32595559UL /* YUY2 */, 16, 0, 0 }, { 0x32315659UL /* YV12 */, 12, 0, 0 }, { 0x55595659UL, 16, 0, 0 } };
    int i; LONG s;
    if (!st) return E_POINTER;
    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++) if (t[i].f == fmt) { s = (LONG)((w * (DWORD)(t[i].bpp / 8) + t[i].al) & ~(DWORD)t[i].al); *st = t[i].up ? -s : s; return S_OK; }
    *st = 0;
    return (HRESULT)0xC00D36B4L;                                                             /* MF_E_INVALIDMEDIATYPE */
}
REXAPI HRESULT WINAPI rex_MFCreateVideoSampleFromSurface(void *s, void **out) { (void)s; if (!out) return E_POINTER; *out = NULL; return ENOTIMPL_; }
REXAPI HRESULT WINAPI rex_MFCreateDXSurfaceBuffer(REFIID iid, void *s, BOOL up, void **out) { (void)iid; (void)s; (void)up; if (!out) return E_POINTER; *out = NULL; return ENOTIMPL_; }
