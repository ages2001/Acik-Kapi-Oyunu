/*
 * shimapi463.c - RetroExtender shim, batch 463: the levels of integrity of Windows Vista on Windows 2000 and XP, held by the kernel
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * What a browser's sandbox asks for: a token of a low level.  Whoever runs with it may read what the user may read, and may write to
 * nothing that is not marked as low.  These kernels have no levels, but they have restricting SIDs: an access must be granted to one
 * of them as well.  The user's own files, his registry, his processes grant the user (and administrators, and the system), not
 * "Users", "Everyone", "RESTRICTED".  So
 *
 *   SetTokenInformation(TokenIntegrityLevel, low)   says yes when the token has restricting SIDs, and none of them is the user, a group
 *       of administrators or the like: the kernel holds that by itself (probe src/test/sbxask.c: HKCU, HKLM, parent and other
 *       processes closed for writing on 2000 SP4).  A token that has none, or the user among them, gets a second one beside it with
 *       our list; the program is given that one's rights wherever it uses the token (CreateProcessAsUser, a thread's token, copies).
 *       Where that token cannot be made - also for the process's own one, which nobody can exchange - the answer is no.
 *   an object labelled low    gets an entry that grants everything to S-1-16-4096, a SID that every token of a low level made here
 *       carries among the restricting ones.
 *
 * What stays different from Vista, and is said in the manual: a drive with FAT has no rights, so its files are not protected; what
 * grants "Everyone" or "Users" the right to write (Windows 2000's own rights for the root of a drive do) stays writable; and Windows
 * messages between windows are held by the job and the desktop of its own, not by the level.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI
void rexsh_trace(const char *what, const char *s, DWORD a, DWORD b);
typedef BOOL (WINAPI *CRT463)(HANDLE, DWORD, DWORD, PSID_AND_ATTRIBUTES, DWORD, PLUID_AND_ATTRIBUTES, DWORD, PSID_AND_ATTRIBUTES, PHANDLE);
typedef struct { BYTE rev, n, auth[6]; DWORD sub[15]; } S463;
/* the kernel refuses a SID at an odd address (error 998), and the compiler puts constants there: they live in a block of the heap */
static const DWORD D463[6][4] = { { 0x101, 0x10000000UL, 0x1000, 0 }, { 0x101, 0x01000000UL, 0, 0 }, { 0x101, 0x05000000UL, 12, 0 }, { 0x201, 0x05000000UL, 32, 545 }, { 0x101, 0x05000000UL, 4, 0 }, { 0x101, 0x05000000UL, 11, 0 } };
static const S463 *sid463(int k)
{
    static BYTE *g; BYTE *n;
    if (!g) { n = (BYTE *)HeapAlloc(GetProcessHeap(), 0, sizeof D463); if (!n) return (const S463 *)D463[k]; memcpy(n, D463, sizeof D463); g = n; }      /* (two at once: one block stays unused) */
    return (const S463 *)(g + 16 * k);
}
#define S_LOW (*sid463(0))
#define S_ALL (*sid463(1))
#define S_RC (*sid463(2))
#define S_USERS (*sid463(3))
#define S_INTER (*sid463(4))
#define S_AUTH (*sid463(5))
static FARPROC adv463(const char *n) { return rexl_proc("ADVAPI32.DLL", n); }
/* Windows 2000 and XP on NT's kernel; the levels are in the kernel from Vista on */
static int on463(void) { static int r = -1; if (r < 0) { DWORD v = GetVersion(); r = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 5; } return r; }
int rexsh_low_here(void) { return on463() && adv463("CreateRestrictedToken") != NULL; }
static CRT463 crt463(void) { return (CRT463)adv463("CreateRestrictedToken"); }
static void *info463(HANDLE t, int cls)                                  /* to be freed */
{
    DWORD n = 0, k; void *p; GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)cls, NULL, 0, &n); if (!n || n > 0x10000UL) return NULL;
    p = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n + 8); if (p && !GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)cls, p, n, &k)) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, p); SetLastError(e); p = NULL; }
    return p;
}
static void free463(void *p) { if (p) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, p); SetLastError(e); } }
static int is463(PSID a, const S463 *b) { return EqualSid(a, (PSID)b); }
static int logon463(PSID a) { const S463 *s = (const S463 *)a; return s->n == 3 && s->auth[5] == 5 && s->sub[0] == 5; }      /* S-1-5-5-x-y */
/* may this SID be among the restricting ones of a low token?  "Nobody" (S-1-0-0) may; the program's own ones, which stand for no account, may */
static int fine463(PSID a)
{
    const S463 *s = (const S463 *)a;
    if (is463(a, &S_LOW) || is463(a, &S_ALL) || is463(a, &S_RC) || is463(a, &S_USERS) || is463(a, &S_INTER) || is463(a, &S_AUTH) || logon463(a)) return 1;
    if (s->n == 1 && !s->auth[5] && !s->auth[4]) return 1;
    return s->n >= 4 && s->auth[5] == 5 && s->sub[0] == 21 ? 0 : s->auth[5] != 5 && s->auth[5] != 1 && s->auth[5] != 2 && s->auth[5] != 3;
}
/* 1 the kernel holds this token to a low level; 0 it does not (or cannot be asked) */
static int held463(HANDLE t)
{
    TOKEN_GROUPS *g = (TOKEN_GROUPS *)info463(t, 11 /* TokenRestrictedSids */); DWORD i; int r = 0;
    if (g) { r = g->GroupCount > 0; for (i = 0; i < g->GroupCount; i++) if (!fine463(g->Groups[i].Sid)) r = 0; free463(g); }
    return r;
}
static int id463(HANDLE t, LUID *id) { TOKEN_STATISTICS s; DWORD n; if (!GetTokenInformation(t, TokenStatistics, &s, sizeof s, &n)) return 0; *id = s.TokenId; return 1; }
/* tokens that something was asked for which the token itself does not show: sub is used in their place */
typedef struct { LUID id; HANDLE sub; DWORD level; } T463;
#define NT463 64
static T463 g_t463[NT463]; static int g_at463; static CRITICAL_SECTION g_cs463; static LONG g_i463;
static T463 *find463(HANDLE t, int make)                                 /* (g_cs463 held) */
{
    LUID id; int i; T463 *x;
    if (!id463(t, &id)) return NULL;
    for (i = 0; i < NT463; i++) if (g_t463[i].id.LowPart == id.LowPart && g_t463[i].id.HighPart == id.HighPart) return &g_t463[i];
    if (!make) return NULL;
    x = &g_t463[g_at463++ % NT463]; if (x->sub) (CloseHandle)(x->sub); memset(x, 0, sizeof *x); x->id = id; return x;
}
static int own463(HANDLE t) { LUID a, b; HANDLE m; int r; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &m)) return 1; r = !id463(m, &a) || !id463(t, &b) || (a.LowPart == b.LowPart && a.HighPart == b.HighPart); (CloseHandle)(m); return r; }
/* what the program may have changed on its token since: the rights new objects get, and who may open the token */
static void same463(HANDLE from, HANDLE to)
{
    TOKEN_DEFAULT_DACL *d = (TOKEN_DEFAULT_DACL *)info463(from, 6); BYTE sd[2048]; DWORD n;
    if (d) { SetTokenInformation(to, TokenDefaultDacl, d, sizeof *d); free463(d); }
    if (GetKernelObjectSecurity(from, DACL_SECURITY_INFORMATION, sd, sizeof sd, &n)) SetKernelObjectSecurity(to, DACL_SECURITY_INFORMATION, sd);
}
int rexsh_gone60(HANDLE tok, LUID *out, int max);                        /* shimapi60.c: privileges taken away that the system left in it */
/* a token like t, held to a low level (low), without the privileges that were taken from it.  Made of the process's own one, with the groups for denying only and without the privileges t has
 * lost: Windows starts a program only with a child of the caller's own token (a child of a child: error 1314) */
static HANDLE make463(HANDLE t, int low)
{
    SID_AND_ATTRIBUTES own[8], *a = own, *dn = NULL; LUID gone[64]; int ng = rexsh_gone60(t, gone, 64), q; TOKEN_GROUPS *rg = NULL; LUID_AND_ATTRIBUTES *lp = NULL; DWORD i, k, n = 0, nd = 0, np = 0, e; HANDLE h = NULL, me = NULL, from = t; BOOL ok = FALSE; CRT463 f = crt463();
    TOKEN_GROUPS *g = (TOKEN_GROUPS *)info463(t, TokenGroups), *mg = NULL; TOKEN_PRIVILEGES *p = (TOKEN_PRIVILEGES *)info463(t, TokenPrivileges), *mp = NULL; TOKEN_STATISTICS s1, s2; DWORD c; TOKEN_USER *u1 = (TOKEN_USER *)info463(t, TokenUser), *u2;
    if (!f || !g || !p || !u1) { e = f ? GetLastError() : ERROR_CALL_NOT_IMPLEMENTED; goto out; }
    memset(own, 0, sizeof own); if (ng > 64) { e = ERROR_NOT_SUPPORTED; goto out; }
    if (!low || held463(t)) { rg = (TOKEN_GROUPS *)info463(t, 11); if (rg) { a = rg->Groups; n = rg->GroupCount; for (i = 0; i < n; i++) a[i].Attributes = 0; } }       /* its own restricting SIDs, if it has any */
    else {
    a[n++].Sid = (PSID)&S_USERS; a[n++].Sid = (PSID)&S_ALL; a[n++].Sid = (PSID)&S_RC; a[n++].Sid = (PSID)&S_INTER; a[n++].Sid = (PSID)&S_AUTH; a[n++].Sid = (PSID)&S_LOW;
    for (i = 0; i < g->GroupCount; i++) if (logon463(g->Groups[i].Sid)) { a[n++].Sid = g->Groups[i].Sid; break; }
    }
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_ASSIGN_PRIMARY | TOKEN_QUERY | TOKEN_IMPERSONATE | TOKEN_ADJUST_DEFAULT | READ_CONTROL | WRITE_DAC, &me) &&
        GetTokenInformation(t, TokenStatistics, &s1, sizeof s1, &c) && GetTokenInformation(me, TokenStatistics, &s2, sizeof s2, &c) && !memcmp(&s1.AuthenticationId, &s2.AuthenticationId, sizeof(LUID)) &&
        (mg = (TOKEN_GROUPS *)info463(me, TokenGroups)) != NULL && (mp = (TOKEN_PRIVILEGES *)info463(me, TokenPrivileges)) != NULL) {
        dn = (SID_AND_ATTRIBUTES *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (mg->GroupCount + 2) * sizeof *dn); lp = (LUID_AND_ATTRIBUTES *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (mp->PrivilegeCount + 1) * sizeof *lp);
        if (!dn || !lp) { e = ERROR_NOT_ENOUGH_MEMORY; goto out; }
        for (i = 0; i < mg->GroupCount; i++) { for (k = 0; k < g->GroupCount; k++) if (EqualSid(g->Groups[k].Sid, mg->Groups[i].Sid)) break; if ((k == g->GroupCount || (g->Groups[k].Attributes & 0x10 /* for denying only */)) && !(mg->Groups[i].Attributes & 0x10)) dn[nd++].Sid = mg->Groups[i].Sid; }
        if ((u2 = u1)->User.Attributes & 0x10) dn[nd++].Sid = u2->User.Sid;
        for (i = 0; i < mp->PrivilegeCount; i++) { for (k = 0; k < p->PrivilegeCount; k++) if (!memcmp(&p->Privileges[k].Luid, &mp->Privileges[i].Luid, sizeof(LUID))) break; for (q = 0; q < ng; q++) if (!memcmp(&gone[q], &mp->Privileges[i].Luid, sizeof(LUID))) k = p->PrivilegeCount; if (k == p->PrivilegeCount) lp[np++].Luid = mp->Privileges[i].Luid; }
        from = me;
    }
    ok = f(from, 0, nd, nd ? dn : NULL, np, np ? lp : NULL, n, n ? a : NULL, &h); e = GetLastError();
    if (ok && ((low && !held463(h)) || (from == t && ng))) { (CloseHandle)(h); h = NULL; e = ERROR_ACCESS_DENIED; }      /* (what was asked for is looked at, not believed) */
    if (h) same463(t, h);
out:
    if (me) (CloseHandle)(me); free463(g); free463(mg); free463(p); free463(mp); free463(u1); free463(rg); free463(dn); free463(lp);
    SetLastError(h ? 0 : e); return h;
}
/* the token to use in the place of t: *mine is to be closed */
HANDLE rexsh_low_use(HANDLE t, HANDLE *mine)
{
    T463 *x; HANDLE h = NULL; DWORD e = GetLastError();
    *mine = NULL; if (!t || !on463() || (!g_i463 && !rexsh_gone60(t, NULL, 0))) return t;
    rexl_cs_once(&g_i463, &g_cs463); EnterCriticalSection(&g_cs463);
    x = find463(t, 0);
    if (x && x->sub) { if (rexsh_gone60(t, NULL, 0)) h = make463(t, 1); else DuplicateHandle(GetCurrentProcess(), x->sub, GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS); if (h) same463(t, h); rexsh_trace("token: its place takes the one that is held", "", (DWORD)(ULONG_PTR)t, (DWORD)(ULONG_PTR)h); if (!h) { LeaveCriticalSection(&g_cs463); *mine = INVALID_HANDLE_VALUE; return NULL; } }
    else if (rexsh_gone60(t, NULL, 0)) { h = make463(t, 0); rexsh_trace("token: in its place one without the privileges taken away", "", (DWORD)(ULONG_PTR)t, (DWORD)(ULONG_PTR)h); if (!h) { LeaveCriticalSection(&g_cs463); *mine = INVALID_HANDLE_VALUE; return NULL; } }
    LeaveCriticalSection(&g_cs463); SetLastError(e);
    if (!h) return t;
    *mine = h; return h;
}
void rexsh_low_done(HANDLE mine) { if (mine && mine != INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); (CloseHandle)(mine); SetLastError(e); } }

/* TokenIntegrityLevel: what is known of a token that is not ordinary.  0: nothing, the answer of before */
DWORD rexsh_low_level(HANDLE t)
{
    T463 *x; DWORD r = 0;
    if (!on463()) return 0;
    rexl_cs_once(&g_i463, &g_cs463); EnterCriticalSection(&g_cs463); x = find463(t, 0); if (x) r = x->level; LeaveCriticalSection(&g_cs463);
    return r ? r : held463(t) ? 0x1000 : 0;
}
REXAPI BOOL WINAPI rex_SetTokenInformation(HANDLE t, TOKEN_INFORMATION_CLASS cls, LPVOID p, DWORD n)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, LPVOID, DWORD); P f = (P)adv463("SetTokenInformation"); S463 *s; DWORD want; HANDLE h = NULL; T463 *x; int ok, h1;
    if ((int)cls != 25 || !on463()) { if (f) return f(t, (int)cls, p, n); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (!p || n < sizeof(SID_AND_ATTRIBUTES) || !(s = (S463 *)((SID_AND_ATTRIBUTES *)p)->Sid) || !IsValidSid(s) || s->auth[5] != 16 || s->n != 1) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    want = s->sub[0];
    if (want >= 0x2000) {                                               /* medium and more: what an ordinary token is.  Up from low goes nobody */
        if (rexsh_low_level(t) && rexsh_low_level(t) < want) { SetLastError(ERROR_PRIVILEGE_NOT_HELD); return FALSE; }
        return TRUE;
    }
    h1 = held463(t);
    if (!h1) {
        if (own463(t)) { rexsh_trace("token: the program's own one cannot be held to a low level", "", want, 0); SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
        h = make463(t, 1);
        if (!h) { DWORD e = GetLastError(); rexsh_trace("token: no low one can be made", "", want, e); SetLastError(e ? e : ERROR_ACCESS_DENIED); return FALSE; }
    }
    rexl_cs_once(&g_i463, &g_cs463); EnterCriticalSection(&g_cs463);
    x = find463(t, 1); ok = x != NULL; if (ok) { if (x->sub) (CloseHandle)(x->sub); x->sub = h; x->level = want ? want : 1; } else if (h) (CloseHandle)(h);
    LeaveCriticalSection(&g_cs463);
    rexsh_trace(h1 ? "token: a low level, its restricting SIDs hold it" : "token: a low level, by a second one with restricting SIDs", "", want, (DWORD)(ULONG_PTR)h);
    if (!ok) SetLastError(ERROR_ACCESS_DENIED);
    return ok;
}
/* a restricted token made for a sandbox also carries the SID of what is labelled low */
REXAPI BOOL WINAPI rexsh_restrict463(HANDLE t, DWORD fl, DWORD nd, PSID_AND_ATTRIBUTES d, DWORD np, PLUID_AND_ATTRIBUTES p, DWORD nr, PSID_AND_ATTRIBUTES r, PHANDLE out)
{
    CRT463 f = crt463(); SID_AND_ATTRIBUTES *q; HANDLE mine, u; BOOL ok; DWORD i, e; int all = 0;
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    u = rexsh_low_use(t, &mine); if (!u && mine) return FALSE;
    if (!on463() || !nr || !r || nr > 1000 || (q = (SID_AND_ATTRIBUTES *)HeapAlloc(GetProcessHeap(), 0, (nr + 1) * sizeof *q)) == NULL) { ok = f(u, fl, nd, d, np, p, nr, r, out); rexsh_low_done(mine); return ok; }
    memcpy(q, r, nr * sizeof *q); for (i = 0; i < nr; i++) if (is463(r[i].Sid, &S_LOW)) all = 1;
    q[nr].Sid = (PSID)&S_LOW; q[nr].Attributes = 0; ok = f(u, fl, nd, d, np, p, nr + (all ? 0 : 1), q, out); e = GetLastError(); free463(q); rexsh_low_done(mine); SetLastError(e);
    return ok;
}
REXAPI BOOL WINAPI rex_DuplicateToken(HANDLE t, SECURITY_IMPERSONATION_LEVEL l, PHANDLE out)
{ typedef BOOL (WINAPI *P)(HANDLE, int, PHANDLE); P f = (P)adv463("DuplicateToken"); HANDLE m, u = rexsh_low_use(t, &m); BOOL ok; if (!u && m) return FALSE; if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; } ok = f(u, (int)l, out); rexsh_low_done(m); return ok; }
REXAPI BOOL WINAPI rex_SetThreadToken(PHANDLE th, HANDLE t)
{ typedef BOOL (WINAPI *P)(PHANDLE, HANDLE); P f = (P)adv463("SetThreadToken"); HANDLE m, u = rexsh_low_use(t, &m); BOOL ok; if (!u && m) return FALSE; if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; } ok = f(th, u); rexsh_low_done(m); return ok; }

/* ---- labels ---- */
/* the audit list s holds a label (its own kind of entry, 11h): its level; 0xFFFFFFFF: none */
static DWORD label463(PACL s)
{
    DWORD i; BYTE *a; if (!s || !IsValidAcl(s)) return 0xFFFFFFFFUL;
    for (i = 0; i < s->AceCount; i++) if (GetAce(s, i, (LPVOID *)&a) && a[0] == 0x11) return ((S463 *)(a + 8))->sub[0];
    return 0xFFFFFFFFUL;
}
/* the list of rights d with (low) or without an entry for what is held low; to be freed.  NULL: everybody may already, nothing to write */
static PACL dacl463(PACL d, int low)
{
    ACL_SIZE_INFORMATION z; DWORD i, n, put = 0; BYTE *a; PACL o; if (!d) return NULL;
    if (!GetAclInformation(d, &z, sizeof z, AclSizeInformation)) return NULL;
    n = z.AclBytesInUse + 64; o = (PACL)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); if (!o || !InitializeAcl(o, n, d->AclRevision < 2 ? 2 : d->AclRevision)) { free463(o); return NULL; }
    for (i = 0; i <= z.AceCount; i++) {
        a = NULL; if (i < z.AceCount && !GetAce(d, i, (LPVOID *)&a)) break;
        if (low && !put && (!a || (a[1] & 0x10 /* inherited */))) {      /* before the inherited ones, after those that deny */
            put = 1; if (!AddAccessAllowedAce(o, o->AclRevision, 0x1FFFFFUL /* every right there is, by name: a general one is not looked at in a file that exists */, (PSID)&S_LOW)) { free463(o); return NULL; }
            { BYTE *e; if (GetAce(o, o->AceCount - 1, (LPVOID *)&e)) e[1] = 3; }                  /* (what is made in a folder or key has it, too) */
        }
        if (a && a[0] == 0 && is463((PSID)(a + 8), &S_LOW)) continue;
        if (a && !AddAce(o, o->AclRevision, 0xFFFFFFFFUL, a, *(WORD *)(a + 2))) { free463(o); return NULL; }
    }
    return o;
}
/* SetSecurityInfo and SetNamedSecurityInfo with LABEL_SECURITY_INFORMATION: 1 done here, *err the answer */
typedef DWORD (WINAPI *GSI463)(HANDLE, int, DWORD, PSID *, PSID *, PACL *, PACL *, PSECURITY_DESCRIPTOR *); typedef DWORD (WINAPI *SSI463)(HANDLE, int, DWORD, PSID, PSID, PACL, PACL);
typedef DWORD (WINAPI *GNI463)(LPWSTR, int, DWORD, PSID *, PSID *, PACL *, PACL *, PSECURITY_DESCRIPTOR *); typedef DWORD (WINAPI *SNI463)(LPWSTR, int, DWORD, PSID, PSID, PACL, PACL);
int rexsh_label463(HANDLE h, LPWSTR name, int type, DWORD si, PSID o, PSID g, PACL d, PACL s, DWORD *err)
{
    GSI463 gs = (GSI463)adv463("GetSecurityInfo"); SSI463 ss = (SSI463)adv463("SetSecurityInfo"); GNI463 gn = (GNI463)adv463("GetNamedSecurityInfoW"); SNI463 sn = (SNI463)adv463("SetNamedSecurityInfoW");
    DWORD lv, e; PACL now = NULL, nw; PSECURITY_DESCRIPTOR sd = NULL;
    if (!(si & 0x10) || !on463() || !gs || !ss || !gn || !sn) return 0;
    lv = label463(s); if (lv == 0xFFFFFFFFUL) lv = 0x2000;               /* no label: medium */
    if (si & 4) now = d; else { e = name ? gn(name, type, 4, NULL, NULL, &now, NULL, &sd) : gs(h, type, 4, NULL, NULL, &now, NULL, &sd); if (e) { *err = e; return 1; } }
    nw = dacl463(now, lv < 0x2000);
    if (now && !nw) e = ERROR_INVALID_ACL;
    else e = name ? sn(name, type, (si & ~0x18UL) | 4, o, g, nw, NULL) : ss(h, type, (si & ~0x18UL) | 4, o, g, nw, NULL);
    rexsh_trace("label of an object, as a right of its own SID", "", lv, e);
    free463(nw); if (sd) LocalFree(sd);
    *err = e; return 1;
}
