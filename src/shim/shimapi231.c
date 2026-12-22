/*
 * shimapi231.c - RetroExtender shim, batch 231: tokens, programs as another user, services, encrypted files, levels of trust, event tracing sessions
 * by ages2001
 *
 *   tokens      DuplicateTokenEx ImpersonateLoggedOnUser (Windows NT 3.51 / 4.0) LogonUserA LogonUserExA
 *               GetWindowsAccountDomainSid CreatePrivateObjectSecurityEx / ...WithMultipleInheritance
 *               Get/SetSecurityDescriptorRMControl LsaLookupNames2
 *   programs    CreateProcessAsUserA CreateProcessWithTokenW CreateProcessWithLogonW
 *   services    ChangeServiceConfig2A/W ControlServiceExA/W, the text rex_QueryServiceConfig2 tells
 *   event log   NotifyChangeEventLog (Windows NT 3.5)
 *   files       EncryptFileA/W DecryptFileA/W FileEncryptionStatusA/W QueryUsersOnEncryptedFile
 *               QueryRecoveryAgentsOnEncryptedFile FreeEncryptionCertificateHashList
 *   memory      SystemFunction040 SystemFunction041 (RtlEncryptMemory, RtlDecryptMemory)
 *   registry    RegCreateKeyTransactedA RegOpenKeyTransactedA RegDeleteKeyTransactedA
 *               RegSetKeyValueA RegDeleteKeyValueA RegQueryMultipleValuesA/W
 *   levels      SaferCreateLevel SaferCloseLevel SaferIdentifyLevel SaferComputeTokenFromLevel
 *               SaferGetLevelInformation SaferGetPolicyInformation
 *   tracing     StartTrace ControlTrace QueryTrace StopTrace UpdateTrace FlushTrace QueryAllTraces
 *               EnableTrace(Ex, Ex2) EnumerateTraceGuids(Ex) ProcessTrace CloseTrace TraceSetInformation
 *               TraceEventInstance SetTraceCallback RemoveTraceCallback RegisterTraceGuidsA
 *
 * Event tracing: the kernel of these systems has no trace sessions.  A question
 * about sessions is answered as it is - there are none, no session has that
 * name; starting one fails.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
static BOOL no231(DWORD e) { SetLastError(e); return FALSE; }
static int nine231(void) { return (GetVersion() & 0x80000000UL) != 0; }
static HANDLE ph231(void) { return GetProcessHeap(); }
static WCHAR *wide231(const char *s)                                                   /* NULL stays NULL */
{ int n; WCHAR *w; if (!s) return NULL; n = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0); w = (WCHAR *)HeapAlloc(ph231(), 0, (DWORD)(n + 1) * sizeof(WCHAR)); if (w) { w[0] = 0; MultiByteToWideChar(CP_ACP, 0, s, -1, w, n); } return w; }
static void drop231(void *p) { if (p) { DWORD e = GetLastError(); HeapFree(ph231(), 0, p); SetLastError(e); } }
static DWORD nterr231(LONG st)
{ typedef ULONG (WINAPI *P)(LONG); P f = (P)rexl_proc("NTDLL.DLL", "RtlNtStatusToDosError"); return f ? f(st) : ERROR_GEN_FAILURE; }

/* ======================================================================== */
/*  Tokens                                                                  */
/* ======================================================================== */
typedef struct { ULONG len; HANDLE root; PVOID name; ULONG attr; PVOID sd; PVOID qos; } OA231;
typedef struct { DWORD len; int level; BOOLEAN dyn, eff; } QOS231;
/* NtDuplicateToken makes a token of either kind from the first Windows NT on;
 * ADVAPI32 of NT 3.x only has DuplicateToken, for tokens to impersonate with */
REXAPI BOOL WINAPI rex_DuplicateTokenEx(HANDLE t, DWORD acc, LPSECURITY_ATTRIBUTES sa, int level, int type, PHANDLE out)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, LPSECURITY_ATTRIBUTES, int, int, PHANDLE); typedef LONG (WINAPI *PN)(HANDLE, ACCESS_MASK, OA231 *, BOOLEAN, int, PHANDLE);
    P f = (P)rexl_proc("ADVAPI32.DLL", "DuplicateTokenEx"); PN n; OA231 oa; QOS231 q; HANDLE h = NULL; LONG st;
    if (f) return f(t, acc, sa, level, type, out);
    n = nine231() ? NULL : (PN)rexl_proc("NTDLL.DLL", "NtDuplicateToken"); if (!n) { if (out) *out = NULL; return no231(ERROR_CALL_NOT_IMPLEMENTED); }
    if (!out) return no231(ERROR_INVALID_PARAMETER);
    q.len = sizeof q; q.level = level; q.dyn = FALSE; q.eff = FALSE;
    memset(&oa, 0, sizeof oa); oa.len = sizeof oa; oa.qos = &q; if (sa) { oa.sd = sa->lpSecurityDescriptor; if (sa->bInheritHandle) oa.attr = 2; }
    *out = NULL; st = n(t, acc, &oa, FALSE, type, &h); if (st < 0) return no231(nterr231(st));
    *out = h;
    return TRUE;
}
REXAPI BOOL WINAPI rex_ImpersonateLoggedOnUser(HANDLE t)
{
    typedef BOOL (WINAPI *P)(HANDLE); typedef BOOL (WINAPI *PS)(PHANDLE, HANDLE); P f = (P)rexl_proc("ADVAPI32.DLL", "ImpersonateLoggedOnUser"); PS s; DWORD type = 0, n; HANDLE h = NULL; BOOL r;
    if (f) return f(t);
    s = nine231() ? NULL : (PS)rexl_proc("ADVAPI32.DLL", "SetThreadToken"); if (!s) return no231(ERROR_CALL_NOT_IMPLEMENTED);
    if (!GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)8 /* TokenType */, &type, sizeof type, &n)) return FALSE;
    if (type != 1) return s(NULL, t);
    if (!rex_DuplicateTokenEx(t, 0xC /* TOKEN_IMPERSONATE | TOKEN_QUERY */, NULL, 2 /* SecurityImpersonation */, 2, &h)) return FALSE;
    r = s(NULL, h); n = GetLastError(); CloseHandle(h); SetLastError(n);
    return r;
}
BOOL WINAPI rex_LogonUserW(LPCWSTR u, LPCWSTR d, LPCWSTR p, DWORD t, DWORD pr, PHANDLE h); BOOL WINAPI rex_LogonUserExW(LPWSTR u, LPWSTR d, LPWSTR p, DWORD t, DWORD pr, PHANDLE tok, PSID *sid, PVOID *prof, LPDWORD nprof, PVOID q);
REXAPI BOOL WINAPI rex_LogonUserExA(LPCSTR u, LPCSTR d, LPCSTR p, DWORD t, DWORD pr, PHANDLE tok, PSID *sid, PVOID *prof, LPDWORD nprof, PVOID q)
{
    WCHAR *a = wide231(u), *b = wide231(d), *c = wide231(p); BOOL r = rex_LogonUserExW(a, b, c, t, pr, tok, sid, prof, nprof, q); int i;
    if (c) for (i = 0; c[i]; i++) c[i] = 0;
    drop231(a); drop231(b); drop231(c);
    return r;
}
REXAPI BOOL WINAPI rex_LogonUserA(LPCSTR u, LPCSTR d, LPCSTR p, DWORD t, DWORD pr, PHANDLE h) { return rex_LogonUserExA(u, d, p, t, pr, h, NULL, NULL, NULL, NULL); }

/* ---- security ids and descriptors ------------------------------------------ */
REXAPI BOOL WINAPI rex_GetWindowsAccountDomainSid(PSID sid, PSID dom, LPDWORD n)
{
    const BYTE *s = (const BYTE *)sid; static const BYTE nt[6] = { 0, 0, 0, 0, 0, 5 }; DWORD need = 8 + 4 * 4;
    if (!sid || !IsValidSid(sid)) return no231(ERROR_INVALID_SID);
    if (!n) return no231(ERROR_INVALID_PARAMETER);
    if (memcmp(s + 2, nt, 6) || s[1] < 4 || *(const DWORD *)(s + 8) != 21) return no231(1257 /* ERROR_NON_ACCOUNT_SID */);
    if (*n < need || !dom) { *n = need; return no231(dom ? ERROR_INSUFFICIENT_BUFFER : ERROR_INVALID_PARAMETER); }
    memcpy(dom, s, need); ((BYTE *)dom)[1] = 4; *n = need;
    return TRUE;
}
REXAPI DWORD WINAPI rex_GetSecurityDescriptorRMControl(PSECURITY_DESCRIPTOR sd, PUCHAR rm)
{ BYTE *b = (BYTE *)sd; if (!(*(WORD *)(b + 2) & 0x4000)) { *rm = 0; return ERROR_INVALID_DATA; } *rm = b[1]; return ERROR_SUCCESS; }
REXAPI DWORD WINAPI rex_SetSecurityDescriptorRMControl(PSECURITY_DESCRIPTOR sd, PUCHAR rm)
{ BYTE *b = (BYTE *)sd; if (rm) { *(WORD *)(b + 2) |= 0x4000; b[1] = *rm; } else { *(WORD *)(b + 2) &= ~0x4000; b[1] = 0; } return ERROR_SUCCESS; }

/* A private object's descriptor from its parent's and its creator's.  The old
 * function takes either what the creator says or what the parent hands down;
 * with SEF_DACL_AUTO_INHERIT it is both, what came from the parent marked so. */
static int handsdown231(PACL a) { ACE_HEADER *h; DWORD i; if (!a) return 0; for (i = 0; i < a->AceCount; i++) if (GetAce(a, i, (LPVOID *)&h) && (h->AceFlags & 3)) return 1; return 0; }
static PSECURITY_DESCRIPTOR join231(PSECURITY_DESCRIPTOR own, PSECURITY_DESCRIPTOR inh, int marks)
{   /* own's owner, group, SACL and rights, the rights of inh behind them */
    SECURITY_DESCRIPTOR sd; PSID o = NULL, g = NULL; PACL d1 = NULL, d2 = NULL, sa = NULL, d; BOOL def, p1 = FALSE, p2 = FALSE, ps = FALSE; DWORD n, i, k; ACE_HEADER *h; PSECURITY_DESCRIPTOR r = NULL; BYTE *at;
    if (!GetSecurityDescriptorOwner(own, &o, &def) || !GetSecurityDescriptorGroup(own, &g, &def) || !GetSecurityDescriptorDacl(own, &p1, &d1, &def) || !GetSecurityDescriptorSacl(own, &ps, &sa, &def) || !GetSecurityDescriptorDacl(inh, &p2, &d2, &def)) return NULL;
    if (!p1 || !d1) return NULL;                                                       /* everything allowed: nothing to add */
    n = d1->AclSize + (p2 && d2 ? d2->AclSize : 0); d = (PACL)HeapAlloc(ph231(), HEAP_ZERO_MEMORY, n); if (!d) return NULL;
    memcpy(d, d1, sizeof(ACL)); d->AclSize = (WORD)n; d->AceCount = 0; at = (BYTE *)(d + 1);
    for (k = 0; k < 2; k++) { PACL s = k ? (p2 ? d2 : NULL) : d1; if (s) for (i = 0; i < s->AceCount; i++) if (GetAce(s, i, (LPVOID *)&h)) { memcpy(at, h, h->AceSize); if (k && marks) ((ACE_HEADER *)at)->AceFlags |= 0x10; at += h->AceSize; d->AceCount++; } }
    if (InitializeSecurityDescriptor(&sd, 1) && SetSecurityDescriptorOwner(&sd, o, FALSE) && SetSecurityDescriptorGroup(&sd, g, FALSE) && SetSecurityDescriptorDacl(&sd, TRUE, d, FALSE) && (!ps || SetSecurityDescriptorSacl(&sd, TRUE, sa, FALSE))) {
        n = 0; MakeSelfRelativeSD(&sd, NULL, &n); r = n ? HeapAlloc(ph231(), 0, n) : NULL;         /* (DestroyPrivateObjectSecurity gives it back to the process heap) */
        if (r && !MakeSelfRelativeSD(&sd, r, &n)) { HeapFree(ph231(), 0, r); r = NULL; }
    }
    HeapFree(ph231(), 0, d);
    return r;
}
REXAPI BOOL WINAPI rex_CreatePrivateObjectSecurityEx(PSECURITY_DESCRIPTOR par, PSECURITY_DESCRIPTOR cre, PSECURITY_DESCRIPTOR *out, const GUID *type, BOOL dir, ULONG fl, HANDLE tok, PGENERIC_MAPPING map)
{
    SECURITY_DESCRIPTOR c, c0; PSECURITY_DESCRIPTOR r = NULL, r2 = NULL, j; PSID s = NULL; PACL a = NULL, pa = NULL; BOOL def = FALSE, pres = FALSE, pp = FALSE; WORD ctl = 0; DWORD rev;
    (void)type;
    if (!out || !map) return no231(ERROR_INVALID_PARAMETER);
    *out = NULL;
    if (!InitializeSecurityDescriptor(&c, 1)) return FALSE;
    if (cre) {
        if (!GetSecurityDescriptorControl(cre, &ctl, &rev)) return FALSE;
        if (GetSecurityDescriptorOwner(cre, &s, &def) && s) SetSecurityDescriptorOwner(&c, s, def);
        s = NULL; if (GetSecurityDescriptorGroup(cre, &s, &def) && s) SetSecurityDescriptorGroup(&c, s, def);
        if (GetSecurityDescriptorDacl(cre, &pres, &a, &def) && pres) SetSecurityDescriptorDacl(&c, TRUE, a, def || (fl & 4));          /* SEF_DEFAULT_DESCRIPTOR_FOR_OBJECT: only when the parent hands nothing down */
        { BOOL q = FALSE; PACL sa = NULL; if (GetSecurityDescriptorSacl(cre, &q, &sa, &def) && q) SetSecurityDescriptorSacl(&c, TRUE, sa, def || (fl & 4)); }
    }
    if (par) {
        if ((fl & 0x20) && !c.Owner) { s = NULL; if (GetSecurityDescriptorOwner(par, &s, &def) && s) SetSecurityDescriptorOwner(&c, s, FALSE); }
        if ((fl & 0x40) && !c.Group) { s = NULL; if (GetSecurityDescriptorGroup(par, &s, &def) && s) SetSecurityDescriptorGroup(&c, s, FALSE); }
        GetSecurityDescriptorDacl(par, &pp, &pa, &def);
    }
    if (!CreatePrivateObjectSecurity(par, &c, &r, dir, tok, map)) return FALSE;
    if ((fl & 1) && !(ctl & 0x1000 /* SE_DACL_PROTECTED */)) {
        if (pp && handsdown231(pa)) {
            c0 = c; c0.Control &= ~(SE_DACL_PRESENT | SE_DACL_DEFAULTED); c0.Dacl = NULL;
            if (pres && !(c.Control & SE_DACL_DEFAULTED)) { if (CreatePrivateObjectSecurity(par, &c0, &r2, dir, tok, map)) { j = join231(r, r2, 1); if (j) { DestroyPrivateObjectSecurity(&r); r = j; } DestroyPrivateObjectSecurity(&r2); } }
            else { BOOL q = FALSE; PACL d = NULL; ACE_HEADER *h; DWORD i; if (GetSecurityDescriptorDacl(r, &q, &d, &def) && q && d) for (i = 0; i < d->AceCount; i++) if (GetAce(d, i, (LPVOID *)&h)) h->AceFlags |= 0x10; }
        }
        ((SECURITY_DESCRIPTOR *)r)->Control |= 0x0400;                                 /* SE_DACL_AUTO_INHERITED (the word is at the same place in both forms) */
    }
    if (ctl & 0x1000) ((SECURITY_DESCRIPTOR *)r)->Control |= 0x1000;
    if (fl & 2) ((SECURITY_DESCRIPTOR *)r)->Control |= 0x0800;
    *out = r;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CreatePrivateObjectSecurityWithMultipleInheritance(PSECURITY_DESCRIPTOR par, PSECURITY_DESCRIPTOR cre, PSECURITY_DESCRIPTOR *out, GUID **types, ULONG n, BOOL dir, ULONG fl, HANDLE tok, PGENERIC_MAPPING map)
{ return rex_CreatePrivateObjectSecurityEx(par, cre, out, types && n ? types[0] : NULL, dir, fl, tok, map); }

/* LsaLookupNames2: accounts' security ids - LookupAccountName tells the same */
typedef struct { USHORT len, max; PWSTR s; } US231; typedef struct { US231 name; PSID sid; } TI231; typedef struct { ULONG n; TI231 *d; } RD231; typedef struct { int use; PSID sid; LONG dom; ULONG fl; } TS231;
REXAPI LONG WINAPI rex_LsaLookupNames2(PVOID pol, ULONG fl, ULONG n, US231 *names, RD231 **doms, TS231 **sids)
{
    typedef LONG (WINAPI *P)(PVOID, ULONG, ULONG, US231 *, RD231 **, TS231 **); P f = (P)rexl_proc("ADVAPI32.DLL", "LsaLookupNames2");
    RD231 *rd; TS231 *ts; ULONG i, j, got = 0; BYTE *sp; WCHAR *dp;
    if (f) return f(pol, fl, n, names, doms, sids);
    if (nine231()) return (LONG)0xC0000002L;
    if (!doms || !sids || (n && !names)) return (LONG)0xC000000DL;
    *doms = NULL; *sids = NULL; if (!n) return (LONG)0xC0000073L;
    if (n > 1000) return (LONG)0xC000009AL;
    /* each result is one piece of the process heap: LsaFreeMemory gives it back whole (NT 3.1: MIDL_user_free, that heap) */
    rd = (RD231 *)HeapAlloc(ph231(), HEAP_ZERO_MEMORY, sizeof *rd + n * (sizeof(TI231) + 68 + 260 * sizeof(WCHAR))); ts = (TS231 *)HeapAlloc(ph231(), HEAP_ZERO_MEMORY, n * (sizeof *ts + 68));
    if (!rd || !ts) { if (rd) HeapFree(ph231(), 0, rd); if (ts) HeapFree(ph231(), 0, ts); return (LONG)0xC0000017L; }
    rd->d = (TI231 *)(rd + 1); sp = (BYTE *)(ts + n); dp = (WCHAR *)(rd->d + n);
    for (i = 0; i < n; i++) {
        WCHAR nm[300], dom[260]; BYTE sid[68], dsid[68]; DWORD cs = sizeof sid, cd = 260, k = names[i].len / sizeof(WCHAR); SID_NAME_USE use = SidTypeUnknown;
        ts[i].use = SidTypeUnknown; ts[i].dom = -1; if (k >= 300) continue;
        memcpy(nm, names[i].s, k * sizeof(WCHAR)); nm[k] = 0; dom[0] = 0;
        if (!LookupAccountNameW(NULL, nm, sid, &cs, dom, &cd, &use)) continue;
        got++; ts[i].use = use; ts[i].sid = (PSID)(sp + i * 68); memcpy(ts[i].sid, sid, GetLengthSid(sid));
        /* its domain's id: the account's without the last number; a domain's own is itself */
        memcpy(dsid, sid, sizeof sid); if (use != SidTypeDomain && dsid[1] > 1) dsid[1]--;
        for (j = 0; j < rd->n; j++) if (!lstrcmpiW(rd->d[j].name.s, dom)) break;
        if (j == rd->n) {
            BYTE *q = (BYTE *)dp + j * (68 + 260 * sizeof(WCHAR)); int L = lstrlenW(dom);
            rd->d[j].sid = (PSID)q; memcpy(q, dsid, 68); rd->d[j].name.s = (PWSTR)(q + 68); memcpy(q + 68, dom, (size_t)(L + 1) * sizeof(WCHAR)); rd->d[j].name.len = (USHORT)(L * sizeof(WCHAR)); rd->d[j].name.max = (USHORT)((L + 1) * sizeof(WCHAR)); rd->n++;
        }
        ts[i].dom = (LONG)j;
    }
    *doms = rd; *sids = ts;
    return got == n ? 0 : got ? 0x00000107L : (LONG)0xC0000073L;
}

/* ======================================================================== */
/*  Programs as another user                                                */
/* ======================================================================== */
BOOL WINAPI rex_CreateProcessAsUserW(HANDLE tok, LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD f, LPVOID env, LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi);
REXAPI BOOL WINAPI rex_CreateProcessAsUserA(HANDLE tok, LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD f, LPVOID env, LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi)
{
    WCHAR *a, *c, *d, *dk, *ti; STARTUPINFOW w; BOOL r;
    if (!si || !pi) return no231(ERROR_INVALID_PARAMETER);
    a = wide231(app); c = wide231(cmd); d = wide231(dir); dk = wide231(si->lpDesktop); ti = wide231(si->lpTitle);
    memset(&w, 0, sizeof w); memcpy(&w, si, si->cb < sizeof w ? si->cb : sizeof w); w.lpReserved = NULL; w.lpDesktop = dk; w.lpTitle = ti;
    r = rex_CreateProcessAsUserW(tok, a, c, pa, ta, inh, f, env, d, &w, pi);
    drop231(a); drop231(c); drop231(d); drop231(dk); drop231(ti);
    return r;
}
/* the same user, the same logon, the same groups in effect: such a token asks for nothing but a child of this program */
static void *info231(HANDLE t, int cls) { DWORD n = 0; void *p; GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)cls, NULL, 0, &n); if (!n) return NULL; p = HeapAlloc(ph231(), 0, n); if (p && !GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)cls, p, n, &n)) { drop231(p); p = NULL; } return p; }
static int same231(HANDLE t)
{
    HANDLE me = NULL; TOKEN_USER *a, *b; TOKEN_GROUPS *g, *h; TOKEN_STATISTICS x, y; DWORD n, i; int r = 0;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &me)) return 0;
    a = (TOKEN_USER *)info231(t, 1); b = (TOKEN_USER *)info231(me, 1); g = (TOKEN_GROUPS *)info231(t, 2); h = (TOKEN_GROUPS *)info231(me, 2);
    if (a && b && g && h && EqualSid(a->User.Sid, b->User.Sid) && g->GroupCount == h->GroupCount && GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)10, &x, sizeof x, &n) && GetTokenInformation(me, (TOKEN_INFORMATION_CLASS)10, &y, sizeof y, &n)
        && !memcmp(&x.AuthenticationId, &y.AuthenticationId, sizeof(LUID))) {
        for (i = 0; i < g->GroupCount; i++) if (!EqualSid(g->Groups[i].Sid, h->Groups[i].Sid) || ((g->Groups[i].Attributes ^ h->Groups[i].Attributes) & 4 /* SE_GROUP_ENABLED */)) break;
        r = i == g->GroupCount;
    }
    drop231(a); drop231(b); drop231(g); drop231(h); CloseHandle(me);
    return r;
}
#define NOSERVICE231 1058UL                                                           /* ERROR_SERVICE_DISABLED: what Windows says without its "Secondary Logon" service */
#define NEWCON231 (CREATE_NEW_CONSOLE | CREATE_NEW_PROCESS_GROUP | CREATE_DEFAULT_ERROR_MODE)                 /* both functions always */
REXAPI BOOL WINAPI rex_CreateProcessWithTokenW(HANDLE tok, DWORD lf, LPCWSTR app, LPWSTR cmd, DWORD cf, LPVOID env, LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, LPCWSTR, LPWSTR, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION); P f = (P)rexl_proc("ADVAPI32.DLL", "CreateProcessWithTokenW"); DWORD n, type;
    if (f) return f(tok, lf, app, cmd, cf, env, dir, si, pi);
    if (nine231()) return no231(ERROR_CALL_NOT_IMPLEMENTED);
    if ((!app && !cmd) || !si || !pi || lf > 2) return no231(ERROR_INVALID_PARAMETER);
    if (!GetTokenInformation(tok, (TOKEN_INFORMATION_CLASS)8, &type, sizeof type, &n)) return FALSE;
    if (same231(tok)) return rex_CreateProcessAsUserW(NULL, app, cmd, NULL, NULL, FALSE, cf | NEWCON231, env, dir, si, pi);
    if (!rexl_proc("ADVAPI32.DLL", "CreateProcessAsUserW")) return no231(NOSERVICE231);
    return rex_CreateProcessAsUserW(tok, app, cmd, NULL, NULL, FALSE, cf | NEWCON231, env, dir, si, pi);
}
REXAPI BOOL WINAPI rex_CreateProcessWithLogonW(LPCWSTR u, LPCWSTR d, LPCWSTR p, DWORD lf, LPCWSTR app, LPWSTR cmd, DWORD cf, LPVOID env, LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{   /* with the right to act as part of the system (NT 3.51 and later ask for it) the two functions it is made of; for everybody else a service does it, from Windows 2000 on */
    typedef BOOL (WINAPI *PL)(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, DWORD, PHANDLE); PL l; HANDLE t = NULL; BOOL r; DWORD e;
    if (nine231()) return no231(ERROR_CALL_NOT_IMPLEMENTED);
    if (!u || !u[0] || (!app && !cmd) || !si || !pi || lf > 2) return no231(ERROR_INVALID_PARAMETER);
    l = (PL)rexl_proc("ADVAPI32.DLL", "LogonUserW"); if (!l || lf == 2) return no231(NOSERVICE231);
    if (!l(u, d, p, 2 /* LOGON32_LOGON_INTERACTIVE */, 0, &t)) return GetLastError() == ERROR_PRIVILEGE_NOT_HELD ? no231(NOSERVICE231) : FALSE;
    r = rex_CreateProcessAsUserW(t, app, cmd, NULL, NULL, FALSE, cf | NEWCON231, env, dir, si, pi); e = GetLastError(); CloseHandle(t); SetLastError(e);
    return r;
}

/* ======================================================================== */
/*  Services, the event log                                                 */
/* ======================================================================== */
/* the registry key of a service; Windows 2000 keeps its description there, and shows what it finds */
static HKEY key231(SC_HANDLE h, REGSAM sam)
{
    BYTE b[4096]; QUERY_SERVICE_CONFIGW *q = (QUERY_SERVICE_CONFIGW *)b; WCHAR k[300], n[256]; DWORD c = 256, x; SC_HANDLE m; HKEY r = NULL; BOOL ok;
    static const WCHAR root[] = L"SYSTEM\\CurrentControlSet\\Services\\";
    if (!QueryServiceConfigW(h, q, sizeof b, &x) || !q->lpDisplayName) return NULL;
    m = OpenSCManagerW(NULL, NULL, 1 /* SC_MANAGER_CONNECT */); if (!m) return NULL;
    ok = GetServiceKeyNameW(m, q->lpDisplayName, n, &c); CloseServiceHandle(m); if (!ok) return NULL;
    lstrcpyW(k, root); lstrcatW(k, n);
    x = (DWORD)RegOpenKeyExW(HKEY_LOCAL_MACHINE, k, 0, sam, &r); if (x) { SetLastError(x); return NULL; }
    return r;
}
int rexsh_svc_text(SC_HANDLE h, WCHAR *t, DWORD cch)                                  /* a service's description, 0: it has none (shimapi211.c) */
{
    HKEY k; DWORD ty = 0, n = (cch - 1) * sizeof(WCHAR); LONG r;
    if (nine231() || (k = key231(h, KEY_READ)) == NULL) return 0;
    r = RegQueryValueExW(k, L"Description", NULL, &ty, (LPBYTE)t, &n); RegCloseKey(k);
    if (r || ty != REG_SZ || n < 2) return 0;
    t[n / sizeof(WCHAR)] = 0;
    return lstrlenW(t);
}
typedef struct { DWORD reset; PVOID msg, cmd; DWORD n; PVOID act; } SFA231;
REXAPI BOOL WINAPI rex_ChangeServiceConfig2W(SC_HANDLE h, DWORD lv, LPVOID info)
{
    typedef BOOL (WINAPI *P)(SC_HANDLE, DWORD, LPVOID); P f = (P)rexl_proc("ADVAPI32.DLL", "ChangeServiceConfig2W"); SERVICE_STATUS st; HKEY k; LPCWSTR s; LONG r;
    if (f) return f(h, lv, info);
    if (nine231()) return no231(ERROR_CALL_NOT_IMPLEMENTED);
    if (lv != 1 && lv != 2) return no231(ERROR_INVALID_LEVEL);
    if (!QueryServiceStatus(h, &st) && GetLastError() == ERROR_INVALID_HANDLE) return FALSE;
    if (!info) return TRUE;
    if (lv == 2) return ((SFA231 *)info)->n ? no231(ERROR_NOT_SUPPORTED) : TRUE;      /* this service manager does nothing when a service fails */
    s = *(LPCWSTR *)info; if (!s) return TRUE;
    k = key231(h, KEY_SET_VALUE); if (!k) return FALSE;
    r = s[0] ? RegSetValueExW(k, L"Description", 0, REG_SZ, (const BYTE *)s, (DWORD)(lstrlenW(s) + 1) * sizeof(WCHAR)) : RegDeleteValueW(k, L"Description"); RegCloseKey(k);
    if (!s[0] && r == ERROR_FILE_NOT_FOUND) r = 0;
    return r ? no231((DWORD)r) : TRUE;
}
REXAPI BOOL WINAPI rex_ChangeServiceConfig2A(SC_HANDLE h, DWORD lv, LPVOID info)
{
    typedef BOOL (WINAPI *P)(SC_HANDLE, DWORD, LPVOID); P f = (P)rexl_proc("ADVAPI32.DLL", "ChangeServiceConfig2A"); WCHAR *w; BOOL r;
    if (f) return f(h, lv, info);
    if (lv != 1 || !info) return rex_ChangeServiceConfig2W(h, lv, info);
    w = wide231(*(LPCSTR *)info); r = rex_ChangeServiceConfig2W(h, 1, &w); drop231(w);
    return r;
}
typedef struct { DWORD reason; PVOID comment; SERVICE_STATUS st; DWORD pid, fl; } SCR231;
BOOL WINAPI rex_QueryServiceStatusEx(SC_HANDLE h, int lv, LPBYTE b, DWORD n, LPDWORD need);
REXAPI BOOL WINAPI rex_ControlServiceExW(SC_HANDLE h, DWORD c, DWORD lv, PVOID p)
{
    SCR231 *r = (SCR231 *)p; SERVICE_STATUS st; DWORD e, n; BOOL ok; struct { SERVICE_STATUS st; DWORD pid, fl; } x;
    if (lv != 1) return no231(ERROR_INVALID_LEVEL);
    if (!r) return no231(ERROR_INVALID_PARAMETER);
    memset(&st, 0, sizeof st); ok = ControlService(h, c, &st); e = GetLastError();
    if (ok || e == ERROR_SERVICE_NOT_ACTIVE || e == ERROR_INVALID_SERVICE_CONTROL || e == ERROR_SERVICE_CANNOT_ACCEPT_CTRL) { r->st = st; r->pid = r->fl = 0; if (rex_QueryServiceStatusEx(h, 0, (LPBYTE)&x, sizeof x, &n)) { r->pid = x.pid; r->fl = x.fl; } }
    SetLastError(e);
    return ok;
}
REXAPI BOOL WINAPI rex_ControlServiceExA(SC_HANDLE h, DWORD c, DWORD lv, PVOID p) { return rex_ControlServiceExW(h, c, lv, p); }          /* (only the comment differs, it goes to a log these systems do not keep) */

/* "an event was written": Windows says so at most every five seconds, with PulseEvent; here a thread looks that often */
typedef struct { HANDLE log, ev; } LG231;
static DWORD WINAPI log231(LPVOID a)
{
    LG231 l = *(LG231 *)a; DWORD n0 = 0, o0 = 0, n = 0, o = 0;
    HeapFree(ph231(), 0, a); GetNumberOfEventLogRecords(l.log, &n0); GetOldestEventLogRecord(l.log, &o0);
    for (;;) {
        Sleep(5000); if (!GetNumberOfEventLogRecords(l.log, &n) || !GetOldestEventLogRecord(l.log, &o)) break;          /* closed */
        if (n + o != n0 + o0) { n0 = n; o0 = o; if (!PulseEvent(l.ev) && GetLastError() == ERROR_INVALID_HANDLE) break; }
    }
    return 0;
}
REXAPI BOOL WINAPI rex_NotifyChangeEventLog(HANDLE log, HANDLE ev)
{
    typedef BOOL (WINAPI *P)(HANDLE, HANDLE); P f = (P)rexl_proc("ADVAPI32.DLL", "NotifyChangeEventLog"); LG231 *l; DWORD id, n; HANDLE t;
    if (f) return f(log, ev);
    if (!GetNumberOfEventLogRecords(log, &n)) return FALSE;
    if (WaitForSingleObject(ev, 0) == WAIT_FAILED) return FALSE;
    l = (LG231 *)HeapAlloc(ph231(), 0, sizeof *l); if (!l) return no231(ERROR_NOT_ENOUGH_MEMORY);
    l->log = log; l->ev = ev; t = CreateThread(NULL, 0, log231, l, 0, &id); if (!t) { drop231(l); return FALSE; }
    CloseHandle(t);
    return TRUE;
}

/* ======================================================================== */
/*  Encrypted files (Windows 2000's NTFS), encrypted memory                 */
/* ======================================================================== */
static DWORD plain231(const WCHAR *f) { DWORD a = f ? GetFileAttributesW(f) : 0; if (!f) { SetLastError(ERROR_INVALID_PARAMETER); return 0; } return a == 0xFFFFFFFFUL ? 0 : 1; }
REXAPI BOOL WINAPI rex_DecryptFileW(LPCWSTR f, DWORD res)
{ typedef BOOL (WINAPI *P)(LPCWSTR, DWORD); P h = (P)rexl_proc("ADVAPI32.DLL", "DecryptFileW"); if (h) return h(f, res); return plain231(f) ? TRUE : FALSE; }        /* nothing is encrypted: Windows calls that done */
REXAPI BOOL WINAPI rex_EncryptFileW(LPCWSTR f)
{ typedef BOOL (WINAPI *P)(LPCWSTR); P h = (P)rexl_proc("ADVAPI32.DLL", "EncryptFileW"); if (h) return h(f); return plain231(f) ? no231(6014 /* ERROR_VOLUME_NOT_SUPPORT_EFS */) : FALSE; }
REXAPI BOOL WINAPI rex_FileEncryptionStatusW(LPCWSTR f, LPDWORD st)
{ typedef BOOL (WINAPI *P)(LPCWSTR, LPDWORD); P h = (P)rexl_proc("ADVAPI32.DLL", "FileEncryptionStatusW"); if (h) return h(f, st); if (!st) return no231(ERROR_INVALID_PARAMETER); if (!plain231(f)) return FALSE; *st = 6 /* FILE_SYSTEM_NOT_SUPPORT */; return TRUE; }
REXAPI BOOL WINAPI rex_DecryptFileA(LPCSTR f, DWORD res) { WCHAR *w = wide231(f); BOOL r = rex_DecryptFileW(w, res); drop231(w); return r; }
REXAPI BOOL WINAPI rex_EncryptFileA(LPCSTR f) { WCHAR *w = wide231(f); BOOL r = rex_EncryptFileW(w); drop231(w); return r; }
REXAPI BOOL WINAPI rex_FileEncryptionStatusA(LPCSTR f, LPDWORD st) { WCHAR *w = wide231(f); BOOL r = rex_FileEncryptionStatusW(w, st); drop231(w); return r; }
static DWORD users231(LPCWSTR f, PVOID *o) { if (!o) return ERROR_INVALID_PARAMETER; *o = NULL; return plain231(f) ? 6007 /* ERROR_FILE_NOT_ENCRYPTED */ : GetLastError(); }
REXAPI DWORD WINAPI rex_QueryUsersOnEncryptedFile(LPCWSTR f, PVOID *o) { return users231(f, o); }
REXAPI DWORD WINAPI rex_QueryRecoveryAgentsOnEncryptedFile(LPCWSTR f, PVOID *o) { return users231(f, o); }
REXAPI void WINAPI rex_FreeEncryptionCertificateHashList(PVOID p) { (void)p; }                                                     /* (no function above ever made one) */
BOOL rexsh_memcrypt(PVOID p, DWORD n, DWORD fl);                                      /* shimapi39.c */
REXAPI LONG WINAPI rex_SystemFunction040(PVOID p, ULONG n, ULONG fl) { return n % 8 || !p ? (LONG)0xC000000DL : rexsh_memcrypt(p, n, fl) ? 0 : GetLastError() == ERROR_INVALID_PARAMETER ? (LONG)0xC000000DL : (LONG)0xC0000022L; }
REXAPI LONG WINAPI rex_SystemFunction041(PVOID p, ULONG n, ULONG fl) { return rex_SystemFunction040(p, n, fl); }                           /* (the same stream of bits both ways) */

/* ======================================================================== */
/*  Registry                                                                */
/* ======================================================================== */
LONG WINAPI rex_RegSetKeyValueW(HKEY key, LPCWSTR sub, LPCWSTR val, DWORD type, LPCVOID data, DWORD cb); LONG WINAPI rex_RegDeleteKeyValueW(HKEY key, LPCWSTR sub, LPCWSTR val);
LONG WINAPI rex_RegOpenKeyTransactedW(HKEY key, LPCWSTR sub, DWORD opt, REGSAM sam, PHKEY out, HANDLE tr, PVOID ex); LONG WINAPI rex_RegDeleteKeyTransactedW(HKEY key, LPCWSTR sub, REGSAM sam, DWORD res, HANDLE tr, PVOID ex);
LONG WINAPI rex_RegCreateKeyTransactedW(HKEY key, LPCWSTR sub, DWORD res, LPWSTR cls, DWORD opt, REGSAM sam, LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp, HANDLE tr, PVOID ex);
REXAPI LONG WINAPI rex_RegOpenKeyTransactedA(HKEY k, LPCSTR s, DWORD o, REGSAM sam, PHKEY out, HANDLE tr, PVOID ex) { WCHAR *w = wide231(s); LONG r = rex_RegOpenKeyTransactedW(k, w, o, sam, out, tr, ex); drop231(w); return r; }
REXAPI LONG WINAPI rex_RegDeleteKeyTransactedA(HKEY k, LPCSTR s, REGSAM sam, DWORD res, HANDLE tr, PVOID ex) { WCHAR *w = wide231(s); LONG r = rex_RegDeleteKeyTransactedW(k, w, sam, res, tr, ex); drop231(w); return r; }
REXAPI LONG WINAPI rex_RegCreateKeyTransactedA(HKEY k, LPCSTR s, DWORD res, LPSTR cls, DWORD o, REGSAM sam, LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp, HANDLE tr, PVOID ex)
{ WCHAR *w = wide231(s), *c = wide231(cls); LONG r = rex_RegCreateKeyTransactedW(k, w, res, c, o, sam, sa, out, disp, tr, ex); drop231(w); drop231(c); return r; }
REXAPI LONG WINAPI rex_RegDeleteKeyValueA(HKEY k, LPCSTR s, LPCSTR v) { WCHAR *a = wide231(s), *b = wide231(v); LONG r = rex_RegDeleteKeyValueW(k, a, b); drop231(a); drop231(b); return r; }
REXAPI LONG WINAPI rex_RegSetKeyValueA(HKEY k, LPCSTR s, LPCSTR v, DWORD type, LPCVOID d, DWORD n)
{
    HKEY h = k; LONG r = 0;
    if (s && s[0]) { r = RegCreateKeyExA(k, s, 0, NULL, 0, KEY_SET_VALUE, NULL, &h, NULL); if (r) return r; }
    r = RegSetValueExA(h, v, 0, type, (const BYTE *)d, n); if (h != k) RegCloseKey(h);
    return r;
}
/* several values with one call: the data one behind the other, each on a 32-bit boundary */
typedef struct { PVOID name; DWORD len; DWORD_PTR ptr; DWORD type; } VE231;
#define MULTI231(X, CH) \
REXAPI LONG WINAPI rex_RegQueryMultipleValues##X(HKEY k, VE231 *v, DWORD n, CH *buf, LPDWORD tot) \
{ \
    typedef LONG (WINAPI *P)(HKEY, VE231 *, DWORD, CH *, LPDWORD); P f = (P)rexl_proc("ADVAPI32.DLL", "RegQueryMultipleValues" #X); DWORD i, at = 0, cap; LONG r; \
    if (f) return f(k, v, n, buf, tot); \
    if (!v || !tot) return ERROR_INVALID_PARAMETER; \
    cap = buf ? *tot : 0; \
    for (i = 0; i < n; i++) { v[i].len = 0; r = RegQueryValueEx##X(k, (CH *)v[i].name, NULL, &v[i].type, NULL, &v[i].len); if (r) return r; at = (at + 3) & ~3UL; at += v[i].len; } \
    if (at > cap) { *tot = at; return ERROR_MORE_DATA; } \
    *tot = at; \
    for (i = 0, at = 0; i < n; i++) { DWORD c; at = (at + 3) & ~3UL; c = v[i].len; v[i].ptr = (DWORD_PTR)((BYTE *)buf + at); r = RegQueryValueEx##X(k, (CH *)v[i].name, NULL, &v[i].type, (BYTE *)buf + at, &c); if (r) return r; at += v[i].len; } \
    return ERROR_SUCCESS; \
}
MULTI231(A, char)
MULTI231(W, WCHAR)

/* ======================================================================== */
/*  Levels of trust (software restriction policies, Windows XP)             */
/* ======================================================================== */
/* No policy restricts anything here: every program is fully trusted. */
typedef struct { DWORD magic, scope, level; } LV231;
#define LVM231 0x53414652UL
static LV231 g_lv231[] = { { LVM231, 1, 0 }, { LVM231, 1, 0x1000 }, { LVM231, 1, 0x10000 }, { LVM231, 1, 0x20000 }, { LVM231, 1, 0x40000 }, { LVM231, 2, 0 }, { LVM231, 2, 0x1000 }, { LVM231, 2, 0x10000 }, { LVM231, 2, 0x20000 }, { LVM231, 2, 0x40000 } };
#define LVN231 (sizeof g_lv231 / sizeof g_lv231[0])
static LV231 *lv231(HANDLE h) { size_t i; for (i = 0; i < LVN231; i++) if (h == (HANDLE)&g_lv231[i]) return &g_lv231[i]; SetLastError(ERROR_INVALID_HANDLE); return NULL; }
REXAPI BOOL WINAPI rex_SaferCreateLevel(DWORD scope, DWORD level, DWORD fl, HANDLE *h, PVOID res)
{ size_t i; (void)res; if (!h || fl != 1 /* SAFER_LEVEL_OPEN */ || scope < 1 || scope > 2) return no231(ERROR_INVALID_PARAMETER); for (i = 0; i < LVN231; i++) if (g_lv231[i].scope == scope && g_lv231[i].level == level) { *h = (HANDLE)&g_lv231[i]; return TRUE; } return no231(1168 /* ERROR_NOT_FOUND */); }
REXAPI BOOL WINAPI rex_SaferCloseLevel(HANDLE h) { return lv231(h) != NULL; }
REXAPI BOOL WINAPI rex_SaferIdentifyLevel(DWORD n, PVOID code, HANDLE *h, PVOID res) { (void)res; if (!h || (n && !code)) return no231(ERROR_INVALID_PARAMETER); *h = (HANDLE)&g_lv231[4]; return TRUE; }
REXAPI BOOL WINAPI rex_SaferComputeTokenFromLevel(HANDLE h, HANDLE in, PHANDLE out, DWORD fl, LPVOID res)
{
    LV231 *l = lv231(h); HANDLE me = NULL; BOOL r;
    if (!l) return FALSE;
    if (!out && !(fl & 2)) return no231(ERROR_INVALID_PARAMETER);
    if (l->level != 0x40000) return no231(l->level ? ERROR_NOT_SUPPORTED : 1260 /* ERROR_ACCESS_DISABLED_BY_POLICY */);                /* restricted tokens: Windows 2000 */
    if (fl & 2) { if (res) *(DWORD *)res = 0; return TRUE; }                          /* SAFER_TOKEN_COMPARE_ONLY: nothing to take away */
    if (fl & 1) { *out = NULL; return TRUE; }                                         /* SAFER_TOKEN_NULL_IF_EQUAL */
    if (!in) { if (!OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_QUERY, &me)) return FALSE; in = me; }
    r = rex_DuplicateTokenEx(in, 0x02000000UL /* MAXIMUM_ALLOWED */, NULL, 0, 1, out); if (me) { DWORD e = GetLastError(); CloseHandle(me); SetLastError(e); }
    return r;
}
static BOOL put231(const void *d, DWORD n, PVOID b, DWORD cap, LPDWORD need) { if (need) *need = n; if (cap < n || !b) return no231(ERROR_INSUFFICIENT_BUFFER); memcpy(b, d, n); return TRUE; }
REXAPI BOOL WINAPI rex_SaferGetLevelInformation(HANDLE h, int cls, PVOID b, DWORD cap, LPDWORD need)
{
    LV231 *l = lv231(h); DWORD v; LPCWSTR s;
    if (!l) return FALSE;
    switch (cls) {
    case 1: v = l->level; break;
    case 2: v = l->scope; break;
    case 3: s = l->level == 0x40000 ? L"Unrestricted" : l->level == 0x20000 ? L"Basic User" : l->level == 0x10000 ? L"Restricted" : l->level ? L"Untrusted" : L"Disallowed"; return put231(s, (DWORD)(lstrlenW(s) + 1) * sizeof(WCHAR), b, cap, need);
    case 4: s = l->level == 0x40000 ? L"Software access rights are determined by the access rights of the user." : l->level ? L"Programs run with fewer rights than the user has." : L"Software will not run, regardless of the access rights of the user."; return put231(s, (DWORD)(lstrlenW(s) + 1) * sizeof(WCHAR), b, cap, need);
    case 5: v = TRUE; break;
    case 6: v = l->level == 0; break;
    default: return no231(ERROR_INVALID_PARAMETER);
    }
    return put231(&v, sizeof v, b, cap, need);
}
REXAPI BOOL WINAPI rex_SaferGetPolicyInformation(DWORD scope, int cls, DWORD cap, PVOID b, PDWORD need, LPVOID res)
{
    static const DWORD all[3] = { 0, 0x20000, 0x40000 }; DWORD v;
    (void)res; if (scope < 1 || scope > 2) return no231(ERROR_INVALID_PARAMETER);
    if (cls == 1) return put231(all, sizeof all, b, cap, need);
    if (cls == 2) v = 0; else if (cls == 3) v = 0x40000; else if (cls == 4) v = 1; else if (cls == 5) v = 0; else return no231(ERROR_INVALID_PARAMETER);
    return put231(&v, sizeof v, b, cap, need);
}

/* ======================================================================== */
/*  Event tracing sessions                                                  */
/* ======================================================================== */
#define NOSESSION231 4201UL                                                           /* ERROR_WMI_INSTANCE_NOT_FOUND */
#define PROPS231 120                                                                  /* EVENT_TRACE_PROPERTIES, 32 and 64 bits */
static ULONG props231(const void *p) { return !p ? ERROR_INVALID_PARAMETER : *(const ULONG *)p < PROPS231 ? ERROR_BAD_LENGTH : 0; }
static ULONG start231(ULONGLONG *h, const void *name, const void *p)
{ ULONG r; if (!h || !name) return ERROR_INVALID_PARAMETER; *h = 0; r = props231(p); return r ? r : !(((const ULONG *)p)[11] & 0x20000UL /* WNODE_FLAG_TRACED_GUID */) ? ERROR_INVALID_PARAMETER : ERROR_NOT_SUPPORTED; }
static ULONG ctl231(ULONGLONG h, const void *name, const void *p) { ULONG r = props231(p); return r ? r : !h && !name ? ERROR_INVALID_PARAMETER : NOSESSION231; }
REXAPI ULONG WINAPI rex_StartTraceA(ULONGLONG *h, LPCSTR name, PVOID p) { return start231(h, name, p); }
REXAPI ULONG WINAPI rex_StartTraceW(ULONGLONG *h, LPCWSTR name, PVOID p) { return start231(h, name, p); }
REXAPI ULONG WINAPI rex_ControlTraceA(ULONGLONG h, LPCSTR name, PVOID p, ULONG c) { return c > 5 ? ERROR_INVALID_PARAMETER : ctl231(h, name, p); }
REXAPI ULONG WINAPI rex_ControlTraceW(ULONGLONG h, LPCWSTR name, PVOID p, ULONG c) { return c > 5 ? ERROR_INVALID_PARAMETER : ctl231(h, name, p); }
#define ONE231(what) REXAPI ULONG WINAPI rex_##what##TraceA(ULONGLONG h, LPCSTR name, PVOID p) { return ctl231(h, name, p); } REXAPI ULONG WINAPI rex_##what##TraceW(ULONGLONG h, LPCWSTR name, PVOID p) { return ctl231(h, name, p); }
ONE231(Query)
ONE231(Stop)
ONE231(Update)
ONE231(Flush)
static ULONG none231(const void *a, ULONG n, PULONG got) { if (!a || !n || n > 64 || !got) return ERROR_INVALID_PARAMETER; *got = 0; return ERROR_SUCCESS; }
REXAPI ULONG WINAPI rex_QueryAllTracesA(PVOID *a, ULONG n, PULONG got) { return none231(a, n, got); }
REXAPI ULONG WINAPI rex_QueryAllTracesW(PVOID *a, ULONG n, PULONG got) { return none231(a, n, got); }
REXAPI ULONG WINAPI rex_EnumerateTraceGuids(PVOID *a, ULONG n, PULONG got) { if (!got || (n && !a)) return ERROR_INVALID_PARAMETER; *got = 0; return ERROR_SUCCESS; }
REXAPI ULONG WINAPI rex_EnumerateTraceGuidsEx(int cls, PVOID in, ULONG nin, PVOID out, ULONG nout, PULONG ret)
{
    (void)out; (void)nout;
    if (!ret) return ERROR_INVALID_PARAMETER;
    *ret = 0; if (cls == 0) return ERROR_SUCCESS;                                     /* the list of providers: empty */
    if (cls == 1) return !in || nin < sizeof(GUID) ? ERROR_INVALID_PARAMETER : 4200 /* ERROR_WMI_GUID_NOT_FOUND */;
    return ERROR_NOT_SUPPORTED;
}
REXAPI ULONG WINAPI rex_EnableTrace(ULONG on, ULONG fl, ULONG lv, const GUID *g, ULONGLONG h) { (void)on; (void)fl; (void)lv; return !g || !h ? ERROR_INVALID_PARAMETER : NOSESSION231; }
REXAPI ULONG WINAPI rex_EnableTraceEx(const GUID *g, const GUID *src, ULONGLONG h, ULONG on, UCHAR lv, ULONGLONG any, ULONGLONG all, ULONG prop, PVOID flt) { (void)src; (void)on; (void)lv; (void)any; (void)all; (void)prop; (void)flt; return !g || !h ? ERROR_INVALID_PARAMETER : NOSESSION231; }
REXAPI ULONG WINAPI rex_EnableTraceEx2(ULONGLONG h, const GUID *g, ULONG c, UCHAR lv, ULONGLONG any, ULONGLONG all, ULONG tmo, PVOID prm) { (void)c; (void)lv; (void)any; (void)all; (void)tmo; (void)prm; return !g || !h ? ERROR_INVALID_PARAMETER : NOSESSION231; }
REXAPI ULONG WINAPI rex_ProcessTrace(const ULONGLONG *h, ULONG n, LPFILETIME a, LPFILETIME b) { (void)a; (void)b; return !h || !n || n > 64 ? ERROR_INVALID_PARAMETER : ERROR_INVALID_HANDLE; }      /* (OpenTrace gave none: shimapi78.c) */
REXAPI ULONG WINAPI rex_CloseTrace(ULONGLONG h) { (void)h; return ERROR_INVALID_HANDLE; }
REXAPI ULONG WINAPI rex_TraceSetInformation(ULONGLONG h, int cls, PVOID p, ULONG n) { (void)h; (void)cls; return n && !p ? ERROR_INVALID_PARAMETER : ERROR_NOT_SUPPORTED; }
REXAPI ULONG WINAPI rex_TraceQueryInformation(ULONGLONG h, int cls, PVOID p, ULONG n, PULONG ret) { (void)h; (void)cls; if (ret) *ret = 0; return n && !p ? ERROR_INVALID_PARAMETER : ERROR_NOT_SUPPORTED; }
REXAPI ULONG WINAPI rex_TraceEventInstance(ULONGLONG h, PVOID e, PVOID i, PVOID par) { (void)h; (void)par; return !e || !i ? ERROR_INVALID_PARAMETER : ERROR_INVALID_HANDLE; }
/* functions a program wants called for the events of a class while it reads a trace */
typedef struct C231 { struct C231 *next; GUID g; PVOID fn; } C231;
static C231 *g_c231; static CRITICAL_SECTION g_cs231; static LONG g_i231;
REXAPI ULONG WINAPI rex_RemoveTraceCallback(const GUID *g)
{
    C231 **q, *o; ULONG r = 4200;
    if (!g) return ERROR_INVALID_PARAMETER;
    rexl_cs_once(&g_i231, &g_cs231); EnterCriticalSection(&g_cs231);
    for (q = &g_c231; (o = *q) != NULL; q = &o->next) if (!memcmp(&o->g, g, sizeof *g)) { *q = o->next; HeapFree(ph231(), 0, o); r = ERROR_SUCCESS; break; }
    LeaveCriticalSection(&g_cs231);
    return r;
}
REXAPI ULONG WINAPI rex_SetTraceCallback(const GUID *g, PVOID fn)
{
    C231 *n;
    if (!g || !fn) return ERROR_INVALID_PARAMETER;
    rex_RemoveTraceCallback(g); n = (C231 *)HeapAlloc(ph231(), 0, sizeof *n); if (!n) return ERROR_NOT_ENOUGH_MEMORY;
    n->g = *g; n->fn = fn; EnterCriticalSection(&g_cs231); n->next = g_c231; g_c231 = n; LeaveCriticalSection(&g_cs231);
    return ERROR_SUCCESS;
}
/* a provider of the older kind: noted, and no session ever turns it on (as rex_EventRegister, shimapi211.c) */
static ULONG reg231(PVOID fn, const GUID *g, ULONG n, PVOID guids, ULONGLONG *h)
{
    static LONG id; ULONG i; PVOID *t = (PVOID *)guids;                               /* TRACE_GUID_REGISTRATION: class, handle */
    if (!fn || !g || !h) return ERROR_INVALID_PARAMETER;
    if (t) for (i = 0; i < n; i++) t[2 * i + 1] = (PVOID)(ULONG_PTR)(0x31000000UL + (ULONG)rexl_add(&id, 1));
    *h = 0x31000000UL + (ULONG)rexl_add(&id, 1);
    return ERROR_SUCCESS;
}
REXAPI ULONG WINAPI rex_RegisterTraceGuidsA(PVOID fn, PVOID ctx, const GUID *g, ULONG n, PVOID guids, LPCSTR m, LPCSTR r, ULONGLONG *h) { (void)ctx; (void)m; (void)r; return reg231(fn, g, n, guids, h); }
REXAPI ULONG WINAPI rex_RegisterTraceGuidsW(PVOID fn, PVOID ctx, const GUID *g, ULONG n, PVOID guids, LPCWSTR m, LPCWSTR r, ULONGLONG *h) { (void)ctx; (void)m; (void)r; return reg231(fn, g, n, guids, h); }
