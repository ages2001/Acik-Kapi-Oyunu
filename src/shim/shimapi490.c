/*
 * shimapi490.c - RetroExtender shim, batch 490: a program that asks for the
 *                right to load device drivers on Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1 gives SeLoadDriverPrivilege to no account a user can log on
 * with, not even to administrators, although they do load drivers there,
 * through the service controller.  From NT 3.5 on administrators have it.
 * Measured on NT 3.1 with HWiNFO32 8.30: AdjustTokenPrivileges leaves error
 * 1300 (ERROR_NOT_ALL_ASSIGNED), and the program never opens the driver it has
 * just installed and started: "Cannot install the HWiNFO driver !".
 *
 * The right is the user's to give.  So on NT 3.1, and only there, REXSHIM asks
 * with a box of its own when all of this is so:
 *   - the program enables SeLoadDriverPrivilege in its own token,
 *   - the system answered 1300, and this privilege is one it left out,
 *   - the caller is an administrator and somebody is at the screen (the token
 *     has the group INTERACTIVE: a service is not asked, it gets the system's
 *     answer).
 * Yes: the call reports the privilege as assigned, and REXK is told (it answers
 * the same question of the program's driver, rexkx.c, for this process alone).
 * No, or no box possible: the system's answer stays.  Every other privilege of
 * the same call keeps the system's answer: 1300 stays when another one is
 * missing.  The answer is kept (rexdrvr.h) and can be changed with REXCFG.
 *
 * What this does not do: the token has the privilege as little as before.
 * GetTokenInformation does not list it, and NtLoadDriver called by the program
 * itself is still refused by the system.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexdrvr.h"

void rexsh_trace(const char *what, const char *s, DWORD a, DWORD b);
DWORD WINAPI rex_GetModuleFileNameA(HMODULE m, LPSTR buf, DWORD n);          /* shimapi227.c: the product's own path, long names */
#define LOADDRV490 10                                            /* SE_LOAD_DRIVER_PRIVILEGE */
#define IOCTL_REXK_DRVRIGHT 0x00222410UL                         /* rexk.c */

int rexsh_ldrdrv_override(const char *name) { return drvr_host() && !rexl_ncmp(name, "AdjustTokenPrivileges"); }

/* 0 not asked, 1 yes, 2 no (or nobody to ask) */
static LONG g_ans490, g_busy490; static int g_told490;

/* REXK hears of the Yes; it may only be started later (the program's first driver starts it: called again then, shimapi95.c) */
void rexsh_drvright_tell(void)
{
    HANDLE k; DWORD got = 0, on = 1, e;
    if (g_ans490 != 1 || g_told490) return;
    e = GetLastError();
    k = CreateFileA("\\\\.\\RexK", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (k != INVALID_HANDLE_VALUE) {
        if (DeviceIoControl(k, IOCTL_REXK_DRVRIGHT, &on, sizeof on, NULL, 0, &got, NULL)) g_told490 = 1;
        rexsh_trace("driver right: REXK told", NULL, (DWORD)g_told490, GetLastError());
        CloseHandle(k);
    }
    SetLastError(e);
}

static int in490(PTOKEN_GROUPS g, const DWORD *sid)              /* an enabled group of the token */
{
    DWORD i;
    for (i = 0; i < g->GroupCount; i++) if ((g->Groups[i].Attributes & SE_GROUP_ENABLED) && EqualSid(g->Groups[i].Sid, (PSID)sid)) return 1;
    return 0;
}
/* the token is this process's own, of an administrator who is logged on at this computer */
static int asker490(HANDLE tok)
{
    static const DWORD adm[] = { 0x00000201UL, 0x05000000UL, 32, 544 }, inter[] = { 0x00000101UL, 0x05000000UL, 4 };      /* S-1-5-32-544, S-1-5-4 */
    HANDLE own = NULL, q = NULL; TOKEN_STATISTICS a, b; DWORD n = 0; PTOKEN_GROUPS g; int ok = 0;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &own)) return 0;
    if (DuplicateHandle(GetCurrentProcess(), tok, GetCurrentProcess(), &q, TOKEN_QUERY, FALSE, 0)) {
        if (GetTokenInformation(own, TokenStatistics, &a, sizeof a, &n) && GetTokenInformation(q, TokenStatistics, &b, sizeof b, &n) &&
            !memcmp(&a.TokenId, &b.TokenId, sizeof a.TokenId)) {
            n = 0; GetTokenInformation(own, TokenGroups, NULL, 0, &n);
            g = n ? (PTOKEN_GROUPS)HeapAlloc(GetProcessHeap(), 0, n) : NULL;
            if (g) { ok = GetTokenInformation(own, TokenGroups, g, n, &n) && in490(g, adm) && in490(g, inter); HeapFree(GetProcessHeap(), 0, g); }
        }
        CloseHandle(q);
    }
    CloseHandle(own);
    return ok;
}
/* does the token hold a privilege? */
static int holds490(HANDLE tok, const LUID *l)
{
    HANDLE q; DWORD n = 0, i; PTOKEN_PRIVILEGES p; int r = 0;
    if (!DuplicateHandle(GetCurrentProcess(), tok, GetCurrentProcess(), &q, TOKEN_QUERY, FALSE, 0)) return 0;
    GetTokenInformation(q, TokenPrivileges, NULL, 0, &n);
    p = n ? (PTOKEN_PRIVILEGES)HeapAlloc(GetProcessHeap(), 0, n) : NULL;
    if (p) {
        if (GetTokenInformation(q, TokenPrivileges, p, n, &n))
            for (i = 0; i < p->PrivilegeCount; i++) if (p->Privileges[i].Luid.LowPart == l->LowPart && p->Privileges[i].Luid.HighPart == l->HighPart) r = 1;
        HeapFree(GetProcessHeap(), 0, p);
    }
    CloseHandle(q);
    return r;
}
/* REX64.EXE runs another program: that one is asked about, not REX64.EXE */
static char g_prog490[MAX_PATH];
#ifndef REXAPI
#define REXAPI
#endif
REXAPI void WINAPI RexSetProgram(LPCSTR path) { if (!path) g_ans490 = 2; /* its driver host: nobody is asked, SeDebugPrivilege will do */ else if (lstrlenA(path) < MAX_PATH) lstrcpyA(g_prog490, path); }
static int ask490(void)
{
    char real[MAX_PATH], shown[MAX_PATH], t[MAX_PATH * 2 + 700]; const char *b, *p; int r, was;
    if (!GetModuleFileNameA(NULL, real, sizeof real)) return 2;
    if (!rex_GetModuleFileNameA(NULL, shown, sizeof shown)) lstrcpyA(shown, real);
    if (g_prog490[0]) { lstrcpyA(real, g_prog490); lstrcpyA(shown, g_prog490); }
    for (p = real; *p; p++) if (!_strnicmp(p, "\\SHADOW\\", 8)) { lstrcpyA(real, shown); break; }      /* RetroExtender's copy of a program: the product's own file */
    was = drvr_get(real, NULL);
    if (was >= 0) { rexsh_trace("driver right: the user's earlier answer", real, (DWORD)was, 0); return was ? 1 : 2; }
    for (b = p = shown; *p; p++) if (*p == '\\' || *p == '/') b = p + 1;
    wsprintfA(t, "%s wants to load and use a device driver of its own.\n\n"
                 "Windows NT 3.1 does not give this right to your account, although you are an administrator. "
                 "A device driver can do everything on this computer: allow it only for a program that you trust.\n\n"
                 "Program: %s\n\n"
                 "Do you want to allow it for this program?\n\n"
                 "(RetroExtender remembers your answer. RetroExtender Compatibility changes it.)", b, shown);
    r = MessageBoxA(GetActiveWindow(), t, "RetroExtender", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | (GetActiveWindow() ? 0 : MB_SETFOREGROUND));
    rexsh_trace("driver right: the user was asked", real, (DWORD)r, GetLastError());
    if (r != IDYES && r != IDNO) return 2;                       /* no box: nobody has answered */
    drvr_set(real, r == IDYES);
    return r == IDYES ? 1 : 2;
}
BOOL rexsh_adjust490(HANDLE tok, BOOL all, PTOKEN_PRIVILEGES ns, DWORD len, PTOKEN_PRIVILEGES prev, PDWORD ret)
{
    BOOL r = AdjustTokenPrivileges(tok, all, ns, len, prev, ret); DWORD e = GetLastError(), i; int drv = 0, on = 0, other = 0;
    if (!r || e != ERROR_NOT_ALL_ASSIGNED || all || !ns || !drvr_host()) { SetLastError(e); return r; }
    for (i = 0; i < ns->PrivilegeCount; i++) {
        const LUID_AND_ATTRIBUTES *x = &ns->Privileges[i];
        if (x->Luid.LowPart == LOADDRV490 && !x->Luid.HighPart) { drv = 1; if (x->Attributes & SE_PRIVILEGE_ENABLED) on = 1; }
        else if (!holds490(tok, &x->Luid)) other = 1;
    }
    if (drv && asker490(tok)) {
        if (on && !g_ans490) {
            while (InterlockedExchange(&g_busy490, 1)) Sleep(50);       /* one box for a program with several threads */
            if (!g_ans490) g_ans490 = ask490();
            InterlockedExchange(&g_busy490, 0);
        }
        if (g_ans490 == 1) { rexsh_drvright_tell(); if (!other) e = ERROR_SUCCESS; }
    }
    SetLastError(e);
    return r;
}
