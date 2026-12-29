/*
 * shimapi194.c - RetroExtender shim: named pipes as programs since Windows
 * Vista create them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CreateNamedPipe on every Windows NT before Vista:
 *
 *   - A security descriptor may carry an integrity label (Chromium's crash
 *     reporter, its IPC).  It stands in the audit list, and an older system
 *     takes it for one: the call fails with ERROR_PRIVILEGE_NOT_HELD (measured
 *     on NT 3.1 with Chrome 159, which ended itself: "Check failed:
 *     CreateNamedPipe").  Such entries are left out: there are no integrity
 *     levels, so there is nobody they could keep away.
 *   - PIPE_REJECT_REMOTE_CLIENTS is ERROR_INVALID_PARAMETER there.  What it is
 *     for is done the way Microsoft's documentation told before the flag
 *     existed: an entry that denies the group NETWORK comes first.
 *   - FILE_FLAG_FIRST_PIPE_INSTANCE (Windows 2000 SP2) before Windows 2000:
 *     when the new pipe is not the only instance of its name it is closed
 *     again, ERROR_ACCESS_DENIED.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
HANDLE WINAPI rex_CreateNamedPipeA(LPCSTR name, DWORD om, DWORD pm, DWORD maxi, DWORD ob, DWORD ib, DWORD tmo, LPSECURITY_ATTRIBUTES sa);       /* shimapi30.c */

typedef struct { BYTE rev, sbz; WORD size, count, sbz2; } ACL194;
typedef struct { BYTE type, flags; WORD size; DWORD mask; } ACE194;             /* then the SID */
#define FIRST194  0x00080000UL                                  /* FILE_FLAG_FIRST_PIPE_INSTANCE */
#define LOCAL194  0x00000008UL                                  /* PIPE_REJECT_REMOTE_CLIENTS */
static int nt194(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) ? 0 : LOBYTE(LOWORD(v)); }         /* the NT's major version, 0: Windows 9x */

/* a copy of an access list; label: without the entries only Vista and later know (label, attribute, policy: types 11h and up).
 * nonet: behind an entry that denies the group NETWORK everything.  *n: how many entries it has.  a NULL: everybody may */
static ACL194 *acl194(const ACL194 *a, int nonet, int *n)
{
    static const BYTE net[12] = { 1, 1, 0, 0, 0, 0, 0, 5, 2, 0, 0, 0 }, all[12] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };         /* S-1-5-2, S-1-1-0 */
    ACL194 *r = (ACL194 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r + (a ? a->size : 20) + 20); BYTE *w; const BYTE *q; ACE194 *e; int i;
    if (!r) return NULL;
    r->rev = a ? a->rev : 2; w = (BYTE *)(r + 1); *n = 0;
    if (nonet) { e = (ACE194 *)w; e->type = 1; e->size = 20; e->mask = GENERIC_ALL; memcpy(e + 1, net, 12); w += 20; r->count++; }
    if (!a) { e = (ACE194 *)w; e->type = 0; e->size = 20; e->mask = GENERIC_ALL; memcpy(e + 1, all, 12); w += 20; r->count++; *n = 1; }
    else for (i = 0, q = (const BYTE *)(a + 1); i < a->count; i++, q += ((const ACE194 *)q)->size) {
        if (((const ACE194 *)q)->type >= 0x11) continue;
        memcpy(w, q, ((const ACE194 *)q)->size); w += ((const ACE194 *)q)->size; r->count++; ++*n;
    }
    r->size = (WORD)(w - (BYTE *)r);
    return r;
}
typedef struct { SECURITY_ATTRIBUTES sa; SECURITY_DESCRIPTOR sd; ACL194 *d, *s; void *tok; } SA194;
static void free194(SA194 *t) { if (t->d) HeapFree(GetProcessHeap(), 0, t->d); if (t->s) HeapFree(GetProcessHeap(), 0, t->s); if (t->tok) HeapFree(GetProcessHeap(), 0, t->tok); }
/* the attributes to call the system with: sa itself, or t; NULL and an error: no memory */
static LPSECURITY_ATTRIBUTES sa194(LPSECURITY_ATTRIBUTES sa, int nonet, SA194 *t, int *bad)
{
    PSECURITY_DESCRIPTOR o = sa ? sa->lpSecurityDescriptor : NULL; PACL d = NULL, s = NULL; PSID who; BOOL hd = FALSE, hs = FALSE, def; int n, i, label = 0; HANDLE h; DWORD k;
    memset(t, 0, sizeof *t); *bad = 0;
    if (o) {
        if (!GetSecurityDescriptorDacl(o, &hd, &d, &def)) return sa;
        /* (a list without an entry, or no list where one is said to be, audits nothing, but asks for the privilege all the same:
         * XP's BuildSecurityDescriptor writes that into every descriptor, Chromium 126 makes its pipe with one) */
        if (GetSecurityDescriptorSacl(o, &hs, &s, &def) && hs && !s) label = 1;
        else if (hs && s && !((ACL194 *)s)->count) label = 1;
        else if (hs && s) {
            const BYTE *q = (const BYTE *)((ACL194 *)s + 1);
            for (i = 0; i < ((ACL194 *)s)->count; i++, q += ((const ACE194 *)q)->size) if (((const ACE194 *)q)->type >= 0x11) label = 1;
        }
    }
    if (!nonet && !label) return sa;
    if (!InitializeSecurityDescriptor(&t->sd, SECURITY_DESCRIPTOR_REVISION)) return sa;
    if (o) {
        if (GetSecurityDescriptorOwner(o, &who, &def) && who) SetSecurityDescriptorOwner(&t->sd, who, def);
        if (GetSecurityDescriptorGroup(o, &who, &def) && who) SetSecurityDescriptorGroup(&t->sd, who, def);
    }
    if (nonet && !hd && OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &h)) {          /* no list given: the one of the user's token, as the system takes it */
        k = 0; GetTokenInformation(h, TokenDefaultDacl, NULL, 0, &k);
        if (k && (t->tok = HeapAlloc(GetProcessHeap(), 0, k)) != NULL && GetTokenInformation(h, TokenDefaultDacl, t->tok, k, &k)) { d = *(PACL *)t->tok; hd = d != NULL; }
        CloseHandle(h);
    }
    if (nonet) { t->d = acl194((const ACL194 *)d, 1, &n); if (!t->d) { *bad = 1; return NULL; } SetSecurityDescriptorDacl(&t->sd, TRUE, (PACL)t->d, FALSE); }
    else if (hd) SetSecurityDescriptorDacl(&t->sd, TRUE, d, FALSE);
    if (hs && s) {
        t->s = acl194((const ACL194 *)s, 0, &n); if (!t->s) { *bad = 1; return NULL; }
        if (n) SetSecurityDescriptorSacl(&t->sd, TRUE, (PACL)t->s, FALSE);                /* (a real audit list stays, with its privilege) */
    }
    t->sa.nLength = sizeof t->sa; t->sa.lpSecurityDescriptor = &t->sd; t->sa.bInheritHandle = sa ? sa->bInheritHandle : FALSE;
    return &t->sa;
}
/* The pipe driver counts bytes of its own with every piece of data it keeps: 28
 * on NT 3.1 (measured: 1, 100, ... 65536 bytes each need a buffer of 28 more, a
 * pipe of 1000 takes 26 writes of 10), 24 on later ones.  A program that makes
 * a pipe as large as what it writes, and reads only then, waits for ever; so
 * the buffer becomes somewhat larger than it says. */
static DWORD more194(DWORD n) { return n && n < 0x10000000UL ? n + 28 + n / 8 : n; }
/* what a pipe made here answers when it is asked for its sizes: the ones the program gave */
DWORD rexsh_pipe194_told(DWORD q) { DWORD n; if (q < 29 || q >= 0x10000000UL) return q; for (n = (q - 28) / 9 * 8; more194(n) < q; n++) ; return more194(n) == q ? n : q; }
REXAPI BOOL WINAPI rex_CreatePipe(PHANDLE r, PHANDLE w, LPSECURITY_ATTRIBUTES sa, DWORD n)
{
    BOOL ok = CreatePipe(r, w, sa, GetVersion() & 0x80000000UL ? n : more194(n ? n : 4096)); DWORD v = GetVersion(), fl;
    /* the writing end may be asked about itself on later systems (120196h); NT 3.1 gives it 120116h */
    if (ok && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5 && !(GetNamedPipeInfo)(*w, &fl, NULL, NULL, NULL)) {
        HANDLE x = NULL;
        if (DuplicateHandle(GetCurrentProcess(), *w, GetCurrentProcess(), &x, FILE_GENERIC_WRITE | FILE_READ_ATTRIBUTES, sa ? sa->bInheritHandle : FALSE, 0)) { CloseHandle(*w); *w = x; }
    }
    if (ok) SetLastError(ERROR_SUCCESS);
    return ok;
}
/* "\\\\?\\pipe\\name", as libuv calls the pipes to its child processes (Node.js,
 * Electron), and "//./pipe/name": NT 3.1 has pipes under "\\\\.\\pipe\\" only -
 * ERROR_FILE_NOT_FOUND for the first, and WaitNamedPipe does not take the
 * second (measured, src/test/uvpipe.c; VS Code: "read ENOTCONN", no language
 * server).  buf: MAX_PATH characters; the name itself when there is nothing to do. */
#define SL194(c) ((c) == '\\' || (c) == '/')
#define PIPENAME194(T, fn, len) const T *fn(const T *n, T *buf) \
{ \
    int i, k; DWORD v = GetVersion(); \
    if (!n || !SL194(n[0]) || !SL194(n[1]) || (n[2] != '?' && n[2] != '.') || !SL194(n[3]) || (n[4] | 32) != 'p' || (n[5] | 32) != 'i' || (n[6] | 32) != 'p' || (n[7] | 32) != 'e' || !SL194(n[8])) return n; \
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4 || (k = len(n)) >= MAX_PATH) return n; \
    for (i = 0; i <= k; i++) buf[i] = n[i] == '/' && n[2] == '.' ? (T)'\\' : n[i]; \
    buf[2] = '.'; \
    return buf; \
}
PIPENAME194(WCHAR, rexsh_pipename_w, lstrlenW)
PIPENAME194(char, rexsh_pipename_a, lstrlenA)
void rexsh_pipe66_made(HANDLE h, LPCWSTR name, DWORD openmode);                    /* shimapi66.c */
REXAPI HANDLE WINAPI rex_CreateNamedPipeW(LPCWSTR name, DWORD om, DWORD pm, DWORD maxi, DWORD ob, DWORD ib, DWORD tmo, LPSECURITY_ATTRIBUTES sa)
{
    SA194 t; int bad, v = nt194(); HANDLE h; DWORD e, n = 0; LPSECURITY_ATTRIBUTES s; WCHAR pb[MAX_PATH];
    name = rexsh_pipename_w(name, pb);
    if (!v) {                                                   /* Windows 9x: REXSHIM's own pipes */
        char a[MAX_PATH];
        if (!name || !WideCharToMultiByte(CP_ACP, 0, name, -1, a, MAX_PATH, NULL, NULL)) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
        return rex_CreateNamedPipeA(a, om, pm, maxi, ob, ib, tmo, sa);
    }
    if (v >= 6) return CreateNamedPipeW(name, om, pm, maxi, ob, ib, tmo, sa);
    if (!name) { SetLastError(ERROR_PATH_NOT_FOUND); return INVALID_HANDLE_VALUE; }
    s = sa194(sa, (pm & LOCAL194) != 0, &t, &bad);
    if (bad) { free194(&t); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return INVALID_HANDLE_VALUE; }
    h = CreateNamedPipeW(name, v < 5 ? om & ~FIRST194 : om, pm & ~LOCAL194, maxi, more194(ob), more194(ib), tmo, s);
    e = GetLastError();
    free194(&t);
    if (h != INVALID_HANDLE_VALUE && v < 5 && (om & FIRST194) && GetNamedPipeHandleStateA(h, NULL, &n, NULL, NULL, NULL, 0) && n > 1) { CloseHandle(h); h = INVALID_HANDLE_VALUE; e = ERROR_ACCESS_DENIED; }
    if (h == INVALID_HANDLE_VALUE) rexsh_trace("CreateNamedPipe failed", "", e, om); else { char t[MAX_PATH]; rexsh_pipe66_made(h, name, om); if (!WideCharToMultiByte(CP_ACP, 0, name, -1, t, MAX_PATH, NULL, NULL)) t[0] = 0; rexsh_trace("CreateNamedPipe", t, (DWORD)(ULONG_PTR)h, om); }
    SetLastError(e);
    return h;
}
REXAPI BOOL WINAPI rex_CallNamedPipeW(LPCWSTR name, LPVOID in, DWORD nin, LPVOID out, DWORD nout, LPDWORD got, DWORD tmo)
{ WCHAR pb[MAX_PATH]; return CallNamedPipeW(rexsh_pipename_w(name, pb), in, nin, out, nout, got, tmo); }         /* (Windows 9x: REXUNI's) */
/* for shimapi30.c: the ANSI function on Windows NT */
HANDLE rexsh_pipe194_a(LPCSTR name, DWORD om, DWORD pm, DWORD maxi, DWORD ob, DWORD ib, DWORD tmo, LPSECURITY_ATTRIBUTES sa)
{
    WCHAR w[MAX_PATH];
    if (!name) { SetLastError(ERROR_PATH_NOT_FOUND); return INVALID_HANDLE_VALUE; }        /* (Wine's pipe test) */
    if (!MultiByteToWideChar(CP_ACP, 0, name, -1, w, MAX_PATH)) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    return rex_CreateNamedPipeW(w, om, pm, maxi, ob, ib, tmo, sa);
}
int rexsh_pipe194_override(const char *n) { int v; return n[0] == 'C' && !rexl_ncmp(n, "CreateNamedPipeW") && (v = nt194()) > 0 && v < 6 ? 1 : n[0] == 'C' && !rexl_ncmp(n, "CreateNamedPipeA") && (v = nt194()) > 0 && v < 6; }
