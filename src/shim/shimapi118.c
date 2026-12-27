/*
 * shimapi118.c - RetroExtender shim, batch 118: what else a service is told
 *                (ChangeServiceConfig2, QueryServiceConfig2) before Windows 2000
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A service's description and what is to happen when its program fails.
 * Windows 2000 keeps both in the service's key; so does this, under the same
 * names and in the same form:
 *
 *   Description       text
 *   FailureActions    the time after which failures are counted anew, then the
 *                     actions: start it again, restart the computer, run a program
 *   RebootMessage, FailureCommand
 *
 * The service controller of Windows NT 3.x and 4.0 does not act on them.  For a
 * service that runs through RetroExtender its REXLDR does (src/loader/rexwatch.c):
 * a service program with such actions has one started beside it when it reports to
 * the controller (rexsh_svcwatch, from StartServiceCtrlDispatcher); it waits for
 * the program's end and, when the controller calls that a failure, does what is
 * written here.
 *
 * The other levels came with Windows Vista and are refused with
 * ERROR_INVALID_LEVEL, as Windows 2000 and XP refuse them.
 * (Measured: the setup of the .NET Framework 3.0 gives its font cache failure
 * actions, and took "not implemented" for the end of the installation.)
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

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);        /* shimapi25.c */
HKEY rexsh_svckey(SC_HANDLE s, REGSAM acc);                                      /* shimapi95.c: the service's key */

typedef struct { int Type; DWORD Delay; } ACT118;                               /* SC_ACTION */
typedef struct { DWORD reset; void *msg, *cmd; DWORD n; ACT118 *act; } FAIL118;    /* SERVICE_FAILURE_ACTIONS */
#define HEAD118 20                                                              /* in the key: five numbers, the last one 20, then the actions */
#define MOST118 100

static BOOL no118(DWORD e) { SetLastError(e); return FALSE; }
/* a text: NULL = as it is, "" = gone */
static LONG text118(HKEY k, const WCHAR *name, const void *t, int wide)
{
    LONG r; WCHAR *w; int n;
    if (!t) return ERROR_SUCCESS;
    if (wide ? !*(const WCHAR *)t : !*(const char *)t) { r = RegDeleteValueW(k, name); return r == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : r; }
    if (wide) return RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)t, (DWORD)(lstrlenW((LPCWSTR)t) + 1) * sizeof(WCHAR));
    n = lstrlenA((LPCSTR)t) + 1; w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(WCHAR));
    if (!w) return ERROR_NOT_ENOUGH_MEMORY;
    n = MultiByteToWideChar(CP_ACP, 0, (LPCSTR)t, -1, w, n);
    r = RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)w, (DWORD)n * sizeof(WCHAR));
    HeapFree(GetProcessHeap(), 0, w);
    return r;
}
static BOOL change118(SC_HANDLE s, DWORD lv, void *info, int wide)
{
    HKEY k; LONG r = ERROR_SUCCESS; DWORD i;
    if (lv != SERVICE_CONFIG_DESCRIPTION && lv != SERVICE_CONFIG_FAILURE_ACTIONS) return no118(ERROR_INVALID_LEVEL);
    if (!info) return TRUE;                                /* (nothing changes) */
    k = rexsh_svckey(s, KEY_SET_VALUE);
    if (!k) return FALSE;
    if (lv == SERVICE_CONFIG_DESCRIPTION) r = text118(k, L"Description", *(void **)info, wide);
    else {
        const FAIL118 *f = (const FAIL118 *)info;
        if (f->act && f->n > MOST118) { RegCloseKey(k); return no118(ERROR_INVALID_PARAMETER); }
        for (i = 0; f->act && i < f->n; i++) if (f->act[i].Type < 0 || f->act[i].Type > 3) { RegCloseKey(k); return no118(ERROR_INVALID_PARAMETER); }
        r = text118(k, L"RebootMessage", f->msg, wide);
        if (r == ERROR_SUCCESS) r = text118(k, L"FailureCommand", f->cmd, wide);
        if (r == ERROR_SUCCESS && f->act) {
            if (!f->n) { r = RegDeleteValueW(k, L"FailureActions"); if (r == ERROR_FILE_NOT_FOUND) r = ERROR_SUCCESS; }
            else {
                DWORD b[5 + 2 * MOST118];
                b[0] = f->reset; b[1] = f->msg != NULL; b[2] = f->cmd != NULL; b[3] = f->n; b[4] = HEAD118;
                for (i = 0; i < f->n; i++) { b[5 + 2 * i] = (DWORD)f->act[i].Type; b[6 + 2 * i] = f->act[i].Delay; }
                r = RegSetValueExW(k, L"FailureActions", 0, REG_BINARY, (const BYTE *)b, HEAD118 + f->n * 8);
            }
        }
    }
    RegCloseKey(k);
    rexsh_trace("ChangeServiceConfig2: into the service's key", NULL, lv, (DWORD)r);
    return r == ERROR_SUCCESS ? TRUE : no118((DWORD)r);
}
REXAPI BOOL WINAPI rex_ChangeServiceConfig2W(SC_HANDLE s, DWORD lv, LPVOID info)
{
    typedef BOOL (WINAPI *P)(SC_HANDLE, DWORD, LPVOID); P f = (P)rexl_proc("ADVAPI32.DLL", "ChangeServiceConfig2W");
    return f ? f(s, lv, info) : change118(s, lv, info, 1);
}
REXAPI BOOL WINAPI rex_ChangeServiceConfig2A(SC_HANDLE s, DWORD lv, LPVOID info)
{
    typedef BOOL (WINAPI *P)(SC_HANDLE, DWORD, LPVOID); P f = (P)rexl_proc("ADVAPI32.DLL", "ChangeServiceConfig2A");
    return f ? f(s, lv, info) : change118(s, lv, info, 0);
}

/* what the key has, into the caller's buffer: the structure, the actions, the texts */
static WCHAR *get118(HKEY k, const WCHAR *name, DWORD *cb)
{
    DWORD t, n = 0; WCHAR *w = NULL;
    if (RegQueryValueExW(k, name, NULL, &t, NULL, &n) == ERROR_SUCCESS && n >= sizeof(WCHAR) && (w = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n + 2 * sizeof(WCHAR))) != NULL &&
        RegQueryValueExW(k, name, NULL, &t, (BYTE *)w, &n) != ERROR_SUCCESS) { HeapFree(GetProcessHeap(), 0, w); w = NULL; }
    *cb = w ? (DWORD)(lstrlenW(w) + 1) : 0;
    return w;
}
static BYTE *put118(BYTE *p, const WCHAR *w, DWORD n, int wide, void **at)
{
    *at = NULL;
    if (!w) return p;
    *at = p;
    if (wide) { memcpy(p, w, n * sizeof(WCHAR)); return p + n * sizeof(WCHAR); }
    return p + WideCharToMultiByte(CP_ACP, 0, w, -1, (char *)p, (int)n * 2, NULL, NULL);
}
BOOL rexsh_svcconf2(SC_HANDLE s, DWORD lv, BYTE *b, DWORD n, DWORD *need, int wide)
{
    HKEY k; WCHAR *t[2] = { NULL, NULL }; DWORD c[2] = { 0, 0 }, a[5 + 2 * MOST118], an = 0, ty, cb, sz, cw = wide ? sizeof(WCHAR) : 2; BYTE *p; BOOL ok = FALSE;
    if (!need) return no118(ERROR_INVALID_ADDRESS);
    if (lv != SERVICE_CONFIG_DESCRIPTION && lv != SERVICE_CONFIG_FAILURE_ACTIONS) return no118(ERROR_INVALID_LEVEL);
    k = rexsh_svckey(s, KEY_READ);
    if (!k) return FALSE;
    memset(a, 0, sizeof a);
    if (lv == SERVICE_CONFIG_DESCRIPTION) { t[0] = get118(k, L"Description", &c[0]); sz = sizeof(void *); }
    else {
        cb = sizeof a;
        if (RegQueryValueExW(k, L"FailureActions", NULL, &ty, (BYTE *)a, &cb) == ERROR_SUCCESS && cb >= HEAD118) { an = (cb - HEAD118) / 8; if (a[3] < an) an = a[3]; } else memset(a, 0, sizeof a);
        t[0] = get118(k, L"RebootMessage", &c[0]); t[1] = get118(k, L"FailureCommand", &c[1]);
        sz = sizeof(FAIL118) + an * sizeof(ACT118);
    }
    RegCloseKey(k);
    *need = sz + (c[0] + c[1]) * cw;
    if (!b || n < *need) SetLastError(ERROR_INSUFFICIENT_BUFFER);
    else {
        memset(b, 0, sz); p = b + sz; ok = TRUE;
        if (lv == SERVICE_CONFIG_DESCRIPTION) put118(p, t[0], c[0], wide, (void **)b);
        else {
            FAIL118 *f = (FAIL118 *)b;
            f->reset = a[0]; f->n = an; f->act = an ? (ACT118 *)(b + sizeof *f) : NULL;
            memcpy(b + sizeof *f, a + 5, an * sizeof(ACT118));
            p = put118(p, t[0], c[0], wide, &f->msg); put118(p, t[1], c[1], wide, &f->cmd);
        }
    }
    if (t[0]) HeapFree(GetProcessHeap(), 0, t[0]);
    if (t[1]) HeapFree(GetProcessHeap(), 0, t[1]);
    return ok;
}

/* This process is the program of the service name: is there something to do when
 * it fails, REXLDR stays and looks. */
int rexsh_ldrpath(char *out);                                                    /* shimapi95.c: where REXLDR.EXE is */
void rexsh_svcwatch(LPCWSTR name)
{
    DWORD v = GetVersion(), a[5], cb = sizeof a, t; HKEY k; WCHAR key[300]; char ldr[MAX_PATH], n[260], cmd[2 * MAX_PATH + 64]; STARTUPINFOA si; PROCESS_INFORMATION pi; LONG r;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5 || !name || !*name || lstrlenW(name) > 200) return;
    lstrcpyW(key, L"SYSTEM\\CurrentControlSet\\Services\\"); lstrcatW(key, name);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k) != ERROR_SUCCESS) return;
    memset(a, 0, sizeof a);
    r = RegQueryValueExW(k, L"FailureActions", NULL, &t, (BYTE *)a, &cb);
    RegCloseKey(k);
    if ((r != ERROR_SUCCESS && r != ERROR_MORE_DATA) || cb < HEAD118 + 8 || !rexsh_ldrpath(ldr) || !WideCharToMultiByte(CP_ACP, 0, name, -1, n, sizeof n, NULL, NULL)) return;
    wsprintfA(cmd, "\"%s\" /SVCWATCH %lu %s", ldr, GetCurrentProcessId(), n);
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(ldr, cmd, NULL, NULL, FALSE, DETACHED_PROCESS, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); rexsh_trace("service: its failure actions are looked after", n, pi.dwProcessId, 0); }
}
