/*
 * shimapi78.c - RetroExtender shim, batch 78: what Process Explorer and
 *               SumatraPDF import that the old systems lack
 * by ages2001
 *
 *   ntdll     NtSuspendProcess / NtResumeProcess (Windows XP+): every thread
 *             of the process, with the toolhelp snapshot of shimapi29.c and
 *             OpenThread of shimapi10.c.  For Windows 9x, which has no
 *             ntdll exports: NtOpenThread, NtSuspendThread, NtResumeThread,
 *             NtOpenKey / NtCreateKey (\Registry\Machine, \Registry\User),
 *             the object queries (NtQueryEvent ...), which answer
 *             STATUS_NOT_IMPLEMENTED there, and the debug buffer functions
 *             (Rtl*QueryDebugBuffer / RtlQueryProcessDebugInformation),
 *             which exist from NT 3.5 on.
 *   advapi32  OpenTraceW / OpenTraceA: Event Tracing for Windows came with
 *             Windows 2000; INVALID_PROCESSTRACE_HANDLE, ERROR_NOT_SUPPORTED
 *             (what Windows answers when no such session exists).
 *             GetServiceDisplayNameW, RegUnLoadKeyW for Windows 9x (whose
 *             W forms are stubs), through the A forms.
 *   credui    CredUIPromptForCredentialsW/A (Windows XP+): a dialog of its
 *             own with user name, password and (when asked for) "Remember".
 *   aclui     CreateSecurityPage / EditSecurity (Windows 2000+; ordinals 1
 *             and 2, read from XP's aclui.dll): EditSecurity shows the
 *             owner and the access entries of the object read-only, with
 *             the access names the caller's ISecurityInformation gives.
 *             No ACL editor exists on these systems; CreateSecurityPage
 *             answers NULL, ERROR_NOT_SUPPORTED.
 *   urlmon    CoInternetGetSession (IE 4+; NT 3.x has no urlmon): E_NOTIMPL,
 *             as for a system without Internet Explorer.
 *   winsta    WinStationGetProcessSid (the user of a process, from its
 *             token), WinStationConnectW / WinStationShadow (one console
 *             session only: ERROR_NOT_SUPPORTED) - Terminal Services came
 *             with NT 4.0 TSE; Process Explorer requires the names.
 *   user32    IsCharUpperW for Windows 9x.
 *   shell32   ExtractAssociatedIconW for Windows 9x.
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"

#ifndef IS_INTRESOURCE
#define IS_INTRESOURCE(p) ((((ULONG_PTR)(p)) >> 16) == 0)
#endif
#ifndef DWLP_USER
#define DWLP_USER DWL_USER
#define GetWindowLongPtrW GetWindowLongW
#define SetWindowLongPtrW SetWindowLongW
#endif

typedef LONG RXST;
#define ST_OK            0
#define ST_NOTIMPL       ((RXST)0xC0000002L)
#define ST_INVHANDLE     ((RXST)0xC0000008L)
#define ST_ACCESS        ((RXST)0xC0000022L)
#define ST_NOTFOUND      ((RXST)0xC0000034L)
#define ST_NOMEM         ((RXST)0xC0000017L)

REXAPI DWORD WINAPI rex_GetProcessId(HANDLE h);                         /* shimapi.c */
REXAPI HANDLE WINAPI rex_OpenThread(DWORD access, BOOL inh, DWORD tid);  /* shimapi10.c */
REXAPI HANDLE WINAPI rex_CreateToolhelp32Snapshot(DWORD flags, DWORD pid);   /* shimapi29.c */
REXAPI BOOL WINAPI rex_Thread32First(HANDLE s, LPVOID te);
REXAPI BOOL WINAPI rex_Thread32Next(HANDLE s, LPVOID te);
REXAPI INT_PTR WINAPI rex_DialogBoxIndirectParamW(HINSTANCE, LPCDLGTEMPLATEW, HWND, DLGPROC, LPARAM);  /* shimapi25.c */
REXAPI BOOL WINAPI rex_EndDialog(HWND h, INT_PTR result);      /* (the loop of a dialog shown by it runs in shimapi25.c on NT 3.x: the system's would only hide the dialog) */

typedef struct { DWORD dwSize, cntUsage, th32ThreadID, th32OwnerProcessID; LONG tpBasePri, tpDeltaPri; DWORD dwFlags; } TE78;

/* lstrcpynW: not in NT 3.1's kernel32 */
static WCHAR *cpyn78(WCHAR *d, const WCHAR *s, int n)
{
    int i;
    if (n <= 0) return d;
    for (i = 0; i < n - 1 && s && s[i]; i++) d[i] = s[i];
    d[i] = 0;
    return d;
}

static int is9x78(void) { return (GetVersion() & 0x80000000UL) != 0; }

static FARPROC nt78(const char *n)
{
    HMODULE m = GetModuleHandleA("ntdll.dll");
    return m ? GetProcAddress(m, n) : NULL;
}

/* ---- ntdll: the threads of a process ------------------------------------ */

static RXST each_thread78(HANDLE proc, int resume)
{
    DWORD pid = rex_GetProcessId(proc), self = GetCurrentThreadId();
    HANDLE s; TE78 te; int seen = 0, fail = 0;
    if (!pid) return ST_INVHANDLE;
    s = rex_CreateToolhelp32Snapshot(4 /* TH32CS_SNAPTHREAD */, 0);
    if (s == INVALID_HANDLE_VALUE) return ST_NOMEM;
    te.dwSize = sizeof te;
    if (rex_Thread32First(s, &te)) do {
        HANDLE t;
        if (te.th32OwnerProcessID != pid) continue;
        seen++;
        if (!resume && te.th32ThreadID == self) continue;   /* the caller suspends itself last */
        t = rex_OpenThread(0x0002 /* THREAD_SUSPEND_RESUME */, FALSE, te.th32ThreadID);
        if (!t) { fail++; continue; }
        if ((resume ? ResumeThread(t) : SuspendThread(t)) == (DWORD)-1) fail++;
        CloseHandle(t);
        te.dwSize = sizeof te;
    } while (rex_Thread32Next(s, &te));
    CloseHandle(s);
    if (!seen) return ST_INVHANDLE;
    if (fail == seen) return ST_ACCESS;
    if (!resume && pid == GetCurrentProcessId()) SuspendThread(GetCurrentThread());
    return ST_OK;
}

REXAPI RXST WINAPI rex_NtSuspendProcess(HANDLE p) { return each_thread78(p, 0); }
REXAPI RXST WINAPI rex_NtResumeProcess(HANDLE p)  { return each_thread78(p, 1); }

typedef struct { HANDLE UniqueProcess, UniqueThread; } CID78;

DWORD rexsh_rights195(DWORD a, int thread);      /* shimapi195.c: rights since Vista */
REXAPI RXST WINAPI rex_NtOpenThread(PHANDLE out, DWORD access, PVOID oa, CID78 *cid)
{
    typedef RXST (WINAPI *F)(PHANDLE, DWORD, PVOID, CID78 *);
    F f = (F)nt78("NtOpenThread");
    (void)oa;
    if (f) return f(out, rexsh_rights195(access, 1), oa, cid);
    if (!out || !cid) return ST_ACCESS;
    *out = rex_OpenThread(access, FALSE, (DWORD)(ULONG_PTR)cid->UniqueThread);
    return *out ? ST_OK : ST_INVHANDLE;
}

REXAPI RXST WINAPI rex_NtSuspendThread(HANDLE t, PULONG prev)
{
    typedef RXST (WINAPI *F)(HANDLE, PULONG);
    F f = (F)nt78("NtSuspendThread"); DWORD r;
    if (f) return f(t, prev);
    r = SuspendThread(t);
    if (r == (DWORD)-1) return ST_INVHANDLE;
    if (prev) *prev = r;
    return ST_OK;
}

REXAPI RXST WINAPI rex_NtResumeThread(HANDLE t, PULONG prev)
{
    typedef RXST (WINAPI *F)(HANDLE, PULONG);
    F f = (F)nt78("NtResumeThread"); DWORD r;
    if (f) return f(t, prev);
    r = ResumeThread(t);
    if (r == (DWORD)-1) return ST_INVHANDLE;
    if (prev) *prev = r;
    return ST_OK;
}

/* ---- ntdll: registry keys by their NT name, for Windows 9x --------------- */

typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } US78;
typedef struct { ULONG Length; HANDLE RootDirectory; US78 *ObjectName; ULONG Attributes; PVOID sd, sqos; } OA78;

static RXST key78(PHANDLE out, DWORD access, OA78 *oa, int create, PULONG disp)
{
    char path[520]; const char *p; HKEY root = NULL, k; LONG r; int n; DWORD d = 0;
    if (!out || !oa || !oa->ObjectName || !oa->ObjectName->Buffer) return ST_ACCESS;
    n = WideCharToMultiByte(CP_ACP, 0, oa->ObjectName->Buffer, oa->ObjectName->Length / 2, path, sizeof path - 1, NULL, NULL);
    path[n > 0 ? n : 0] = 0; p = path;
    if (oa->RootDirectory) root = (HKEY)oa->RootDirectory;
    else if (!rexl_strnicmp(p, "\\Registry\\Machine", 17)) { root = HKEY_LOCAL_MACHINE; p += 17; }
    else if (!rexl_strnicmp(p, "\\Registry\\User", 14)) { root = HKEY_USERS; p += 14; }
    else return ST_NOTFOUND;
    if (*p == '\\') p++;
    if (create) r = RegCreateKeyExA(root, p, 0, NULL, 0, access ? access : KEY_ALL_ACCESS, NULL, &k, &d);
    else r = RegOpenKeyExA(root, p, 0, access ? access : KEY_READ, &k);
    if (r != ERROR_SUCCESS) return r == ERROR_ACCESS_DENIED ? ST_ACCESS : ST_NOTFOUND;
    if (disp) *disp = d;
    *out = (HANDLE)k;
    return ST_OK;
}

REXAPI RXST WINAPI rex_NtOpenKey(PHANDLE out, DWORD access, PVOID oa)
{
    typedef RXST (WINAPI *F)(PHANDLE, DWORD, PVOID);
    F f = (F)nt78("NtOpenKey");
    return f ? f(out, access, oa) : key78(out, access, (OA78 *)oa, 0, NULL);
}

REXAPI RXST WINAPI rex_NtCreateKey(PHANDLE out, DWORD access, PVOID oa, ULONG ti, PVOID cls, ULONG opt, PULONG disp)
{
    typedef RXST (WINAPI *F)(PHANDLE, DWORD, PVOID, ULONG, PVOID, ULONG, PULONG);
    F f = (F)nt78("NtCreateKey");
    return f ? f(out, access, oa, ti, cls, opt, disp) : key78(out, access, (OA78 *)oa, 1, disp);
}

/* ---- ntdll: what Windows 9x has no objects for ---------------------------- */

#define PASS78(name, decl, args) \
    REXAPI RXST WINAPI rex_##name decl \
    { typedef RXST (WINAPI *F) decl; F f = (F)nt78(#name); return f ? f args : ST_NOTIMPL; }

PASS78(NtQueryEvent, (HANDLE h, int c, PVOID b, ULONG l, PULONG r), (h, c, b, l, r))
PASS78(NtQueryMutant, (HANDLE h, int c, PVOID b, ULONG l, PULONG r), (h, c, b, l, r))
PASS78(NtQuerySemaphore, (HANDLE h, int c, PVOID b, ULONG l, PULONG r), (h, c, b, l, r))
PASS78(NtQueryInformationThread, (HANDLE h, int c, PVOID b, ULONG l, PULONG r), (h, c, b, l, r))
PASS78(NtSetInformationProcess, (HANDLE h, int c, PVOID b, ULONG l), (h, c, b, l))
PASS78(NtOpenSymbolicLinkObject, (PHANDLE h, DWORD a, PVOID oa), (h, a, oa))
PASS78(NtQuerySymbolicLinkObject, (HANDLE h, PVOID s, PULONG r), (h, s, r))
/* NtLoadDriver / NtUnloadDriver: shimapi95.c (a program's kernel driver) */

/* the debug buffer: NT 3.5+ have the real ones; elsewhere an empty buffer
 * (the RTL_DEBUG_INFORMATION header is zero: no modules, heaps or locks) */
REXAPI PVOID WINAPI rex_RtlCreateQueryDebugBuffer(ULONG size, BOOLEAN ev)
{
    typedef PVOID (WINAPI *F)(ULONG, BOOLEAN);
    F f = (F)nt78("RtlCreateQueryDebugBuffer");
    if (f) return f(size, ev);
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size > 0x100 ? size : 0x100);
}

REXAPI RXST WINAPI rex_RtlDestroyQueryDebugBuffer(PVOID b)
{
    typedef RXST (WINAPI *F)(PVOID);
    F f = (F)nt78("RtlDestroyQueryDebugBuffer");
    if (f) return f(b);
    return b && HeapFree(GetProcessHeap(), 0, b) ? ST_OK : ST_INVHANDLE;
}

REXAPI RXST WINAPI rex_RtlQueryProcessDebugInformation(HANDLE pid, ULONG flags, PVOID b)
{
    typedef RXST (WINAPI *F)(HANDLE, ULONG, PVOID);
    F f = (F)nt78("RtlQueryProcessDebugInformation");
    return f ? f(pid, flags, b) : ST_NOTIMPL;
}

/* ---- advapi32 ------------------------------------------------------------ */

REXAPI ULONGLONG WINAPI rex_OpenTraceW(PVOID log)
{
    typedef ULONGLONG (WINAPI *F)(PVOID);
    HMODULE m = GetModuleHandleA("advapi32.dll"); F f = m ? (F)GetProcAddress(m, "OpenTraceW") : NULL;
    if (f) return f(log);
    SetLastError(ERROR_NOT_SUPPORTED);
    return (ULONGLONG)-1;
}

REXAPI ULONGLONG WINAPI rex_OpenTraceA(PVOID log)
{
    typedef ULONGLONG (WINAPI *F)(PVOID);
    HMODULE m = GetModuleHandleA("advapi32.dll"); F f = m ? (F)GetProcAddress(m, "OpenTraceA") : NULL;
    if (f) return f(log);
    SetLastError(ERROR_NOT_SUPPORTED);
    return (ULONGLONG)-1;
}

static char *w2a78(LPCWSTR w)
{
    int n; char *a;
    if (!w) return NULL;
    n = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL);
    a = (char *)HeapAlloc(GetProcessHeap(), 0, n > 0 ? n : 1);
    if (a) { a[0] = 0; WideCharToMultiByte(CP_ACP, 0, w, -1, a, n, NULL, NULL); }
    return a;
}
static void fr78(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

REXAPI BOOL WINAPI rex_GetServiceDisplayNameW(SC_HANDLE sc, LPCWSTR svc, LPWSTR out, LPDWORD cch)
{
    char buf[512], *a; DWORD n = sizeof buf; BOOL ok; int w;
    if (!is9x78()) return GetServiceDisplayNameW(sc, svc, out, cch);
    a = w2a78(svc);
    ok = GetServiceDisplayNameA(sc, a, buf, &n);
    fr78(a);
    if (!ok) return FALSE;
    w = MultiByteToWideChar(CP_ACP, 0, buf, -1, NULL, 0);
    if (!cch || (DWORD)w > *cch || !out) { if (cch) *cch = w - 1; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    MultiByteToWideChar(CP_ACP, 0, buf, -1, out, *cch);
    *cch = w - 1;
    return TRUE;
}

REXAPI LONG WINAPI rex_RegUnLoadKeyW(HKEY k, LPCWSTR sub)
{
    char *a; LONG r;
    if (!is9x78()) return RegUnLoadKeyW(k, sub);
    a = w2a78(sub); r = RegUnLoadKeyA(k, a); fr78(a);
    return r;
}

/* ---- user32 / shell32 for Windows 9x ------------------------------------- */

REXAPI BOOL WINAPI rex_IsCharUpperW(WCHAR c)
{
    char b[4]; BOOL bad = FALSE; int n;
    if (!is9x78()) return IsCharUpperW(c);
    if (c < 0x80) return c >= 'A' && c <= 'Z';
    n = WideCharToMultiByte(CP_ACP, 0, &c, 1, b, sizeof b, NULL, &bad);
    if (n == 1 && !bad) return IsCharUpperA(b[0]);
    /* outside the code page: the cased ranges of Greek and Cyrillic */
    if (c >= 0x0391 && c <= 0x03AB) return TRUE;
    if (c >= 0x0400 && c <= 0x042F) return TRUE;
    if (c >= 0x0100 && c <= 0x017F) return !(c & 1);    /* Latin Extended-A pairs */
    return FALSE;
}

REXAPI HICON WINAPI rex_ExtractAssociatedIconW(HINSTANCE hi, LPWSTR path, LPWORD idx)
{
    typedef HICON (WINAPI *FA)(HINSTANCE, LPSTR, LPWORD);
    typedef HICON (WINAPI *FW)(HINSTANCE, LPWSTR, LPWORD);
    HMODULE m = GetModuleHandleA("shell32.dll"); char a[MAX_PATH]; HICON h; FA fa;
    if (!m) m = LoadLibraryA("shell32.dll");
    if (!is9x78()) { FW fw = m ? (FW)GetProcAddress(m, "ExtractAssociatedIconW") : NULL; if (fw) return fw(hi, path, idx); }
    fa = m ? (FA)GetProcAddress(m, "ExtractAssociatedIconA") : NULL;
    if (!fa || !path) return NULL;
    a[0] = 0; WideCharToMultiByte(CP_ACP, 0, path, -1, a, MAX_PATH, NULL, NULL);
    h = fa(hi, a, idx);
    MultiByteToWideChar(CP_ACP, 0, a, -1, path, MAX_PATH);    /* the file the icon came from */
    return h;
}

/* ---- urlmon --------------------------------------------------------------- */

REXAPI HRESULT WINAPI rex_CoInternetGetSession(DWORD mode, PVOID *sess, DWORD res)
{
    typedef HRESULT (WINAPI *F)(DWORD, PVOID *, DWORD);
    HMODULE m = LoadLibraryA("urlmon.dll"); F f = m ? (F)GetProcAddress(m, "CoInternetGetSession") : NULL;
    if (f) return f(mode, sess, res);
    if (sess) *sess = NULL;
    return (HRESULT)0x80004001L;    /* E_NOTIMPL */
}

/* ---- a dialog in memory --------------------------------------------------- */

typedef struct { WORD *p, *base; int cap; } DT78;

static void dw78(DT78 *t, WORD w) { if (t->p - t->base < t->cap) *t->p++ = w; }
static void ds78(DT78 *t, const WCHAR *s) { do dw78(t, *s); while (*s++); }
static void dal78(DT78 *t) { while (((ULONG_PTR)t->p) & 3) dw78(t, 0); }

static void item78(DT78 *t, DWORD st, short x, short y, short cx, short cy, WORD id, WORD cls, const WCHAR *txt)
{
    dal78(t);
    dw78(t, LOWORD(st)); dw78(t, HIWORD(st)); dw78(t, 0); dw78(t, 0);
    dw78(t, (WORD)x); dw78(t, (WORD)y); dw78(t, (WORD)cx); dw78(t, (WORD)cy); dw78(t, id);
    dw78(t, 0xFFFF); dw78(t, cls);
    ds78(t, txt ? txt : L"");
    dw78(t, 0);
}

static WORD *head78(DT78 *t, WORD *buf, int cap, DWORD st, int items, short cx, short cy, const WCHAR *title)
{
    t->p = t->base = buf; t->cap = cap;
    dw78(t, LOWORD(st)); dw78(t, HIWORD(st)); dw78(t, 0); dw78(t, 0);
    dw78(t, (WORD)items); dw78(t, 0); dw78(t, 0); dw78(t, (WORD)cx); dw78(t, (WORD)cy);
    dw78(t, 0); dw78(t, 0); ds78(t, title);
    dw78(t, 8); ds78(t, L"MS Sans Serif");
    return buf;
}

/* ---- credui --------------------------------------------------------------- */

typedef struct { DWORD cbSize; HWND hwndParent; PCWSTR pszMessageText, pszCaptionText; HBITMAP hbmBanner; } CUIW78;
typedef struct { LPCWSTR msg; LPWSTR user, pass; ULONG nu, np; BOOL *save; int showsave; } CRED78;

static INT_PTR CALLBACK cred78(HWND d, UINT m, WPARAM w, LPARAM l)
{
    CRED78 *c = (CRED78 *)GetWindowLongPtrW(d, DWLP_USER);
    if (m == WM_INITDIALOG) {
        c = (CRED78 *)l; SetWindowLongPtrW(d, DWLP_USER, l);
        if (c->msg) SetDlgItemTextW(d, 100, c->msg);
        SetDlgItemTextW(d, 101, c->user);
        SendDlgItemMessageW(d, 101, EM_LIMITTEXT, c->nu ? c->nu - 1 : 0, 0);
        SendDlgItemMessageW(d, 102, EM_LIMITTEXT, c->np ? c->np - 1 : 0, 0);
        if (c->save && c->showsave) CheckDlgButton(d, 103, *c->save ? BST_CHECKED : BST_UNCHECKED);
        if (!c->showsave) ShowWindow(GetDlgItem(d, 103), SW_HIDE);
        SetFocus(GetDlgItem(d, c->user[0] ? 102 : 101));
        return FALSE;
    }
    if (m == WM_COMMAND && (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL)) {
        if (LOWORD(w) == IDOK && c) {
            GetDlgItemTextW(d, 101, c->user, (int)c->nu);
            GetDlgItemTextW(d, 102, c->pass, (int)c->np);
            if (c->save && c->showsave) *c->save = IsDlgButtonChecked(d, 103) == BST_CHECKED;
        }
        rex_EndDialog(d, LOWORD(w));
        return TRUE;
    }
    return FALSE;
}

#define CREDUI_FLAGS_DO_NOT_PERSIST     0x00000002
#define CREDUI_FLAGS_SHOW_SAVE_CHECK_BOX 0x00000040

REXAPI DWORD WINAPI rex_CredUIPromptForCredentialsW(CUIW78 *ui, PCWSTR target, PVOID ctx, DWORD err,
    PWSTR user, ULONG nu, PWSTR pass, ULONG np, BOOL *save, DWORD flags)
{
    typedef DWORD (WINAPI *F)(CUIW78 *, PCWSTR, PVOID, DWORD, PWSTR, ULONG, PWSTR, ULONG, BOOL *, DWORD);
    HMODULE m = LoadLibraryA("credui.dll"); F f = NULL;
    WORD buf[1024]; DT78 t; CRED78 c; WCHAR title[160], msg[300]; INT_PTR r;
    if (m) f = (F)GetProcAddress(m, "CredUIPromptForCredentialsW");
    if (f && (FARPROC)f != (FARPROC)rex_CredUIPromptForCredentialsW)
        return f(ui, target, ctx, err, user, nu, pass, np, save, flags);
    (void)ctx; (void)err;
    if (!user || !pass || !nu || !np) return ERROR_INVALID_PARAMETER;
    cpyn78(title, ui && ui->pszCaptionText ? ui->pszCaptionText : L"Connect", 160);
    if (ui && ui->pszMessageText) cpyn78(msg, ui->pszMessageText, 300);
    else { lstrcpyW(msg, L"Connecting to "); cpyn78(msg + 14, target ? target : L"", 280); }
    c.msg = msg; c.user = user; c.pass = pass; c.nu = nu; c.np = np; c.save = save;
    c.showsave = save && (flags & CREDUI_FLAGS_SHOW_SAVE_CHECK_BOX) && !(flags & CREDUI_FLAGS_DO_NOT_PERSIST);
    head78(&t, buf, 1024, DS_MODALFRAME | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU, 8, 220, 106, title);
    item78(&t, WS_CHILD | WS_VISIBLE | SS_LEFT, 8, 6, 204, 20, 100, 0x0082, L"");
    item78(&t, WS_CHILD | WS_VISIBLE | SS_LEFT, 8, 31, 54, 9, 0xFFFF, 0x0082, L"&User name:");
    item78(&t, WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 64, 29, 148, 12, 101, 0x0081, L"");
    item78(&t, WS_CHILD | WS_VISIBLE | SS_LEFT, 8, 49, 54, 9, 0xFFFF, 0x0082, L"&Password:");
    item78(&t, WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, 64, 47, 148, 12, 102, 0x0081, L"");
    item78(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 64, 64, 148, 10, 103, 0x0080, L"&Remember my password");
    item78(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 104, 84, 50, 14, IDOK, 0x0080, L"OK");
    item78(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 162, 84, 50, 14, IDCANCEL, 0x0080, L"Cancel");
    r = rex_DialogBoxIndirectParamW(GetModuleHandleA(NULL), (LPCDLGTEMPLATEW)buf, ui ? ui->hwndParent : NULL, cred78, (LPARAM)&c);
    if (r == IDOK) return NO_ERROR;
    return r == -1 ? GetLastError() : ERROR_CANCELLED;
}

typedef struct { DWORD cbSize; HWND hwndParent; PCSTR pszMessageText, pszCaptionText; HBITMAP hbmBanner; } CUIA78;

REXAPI DWORD WINAPI rex_CredUIPromptForCredentialsA(CUIA78 *ui, PCSTR target, PVOID ctx, DWORD err,
    PSTR user, ULONG nu, PSTR pass, ULONG np, BOOL *save, DWORD flags)
{
    WCHAR wu[514], wp[514], wt[260], wm[300], wc[160]; CUIW78 w; DWORD r;
    ULONG mu = nu < 514 ? nu : 514, mp = np < 514 ? np : 514;
    if (!user || !pass || !nu || !np) return ERROR_INVALID_PARAMETER;
    MultiByteToWideChar(CP_ACP, 0, user, -1, wu, 514); wu[513] = 0;
    MultiByteToWideChar(CP_ACP, 0, pass, -1, wp, 514); wp[513] = 0;
    wt[0] = 0; if (target) MultiByteToWideChar(CP_ACP, 0, target, -1, wt, 260);
    memset(&w, 0, sizeof w); w.cbSize = sizeof w;
    if (ui) {
        w.hwndParent = ui->hwndParent; w.hbmBanner = ui->hbmBanner;
        if (ui->pszMessageText) { MultiByteToWideChar(CP_ACP, 0, ui->pszMessageText, -1, wm, 300); wm[299] = 0; w.pszMessageText = wm; }
        if (ui->pszCaptionText) { MultiByteToWideChar(CP_ACP, 0, ui->pszCaptionText, -1, wc, 160); wc[159] = 0; w.pszCaptionText = wc; }
    }
    r = rex_CredUIPromptForCredentialsW(&w, target ? wt : NULL, ctx, err, wu, mu, wp, mp, save, flags);
    if (r == NO_ERROR) {
        WideCharToMultiByte(CP_ACP, 0, wu, -1, user, (int)nu, NULL, NULL); user[nu - 1] = 0;
        WideCharToMultiByte(CP_ACP, 0, wp, -1, pass, (int)np, NULL, NULL); pass[np - 1] = 0;
    }
    { volatile WCHAR *z = wp; int i; for (i = 0; i < 514; i++) z[i] = 0; }
    return r;
}

/* ---- aclui ---------------------------------------------------------------- */

typedef struct { DWORD dwFlags; HINSTANCE hInstance; LPWSTR pszServerName, pszObjectName, pszPageTitle; GUID guidObjectType; } SIOI78;
typedef struct { const GUID *pguid; ACCESS_MASK mask; LPCWSTR pszName; DWORD dwFlags; } SIA78;
typedef struct SI78 SI78;
typedef struct {
    HRESULT (WINAPI *QueryInterface)(SI78 *, REFIID, void **);
    ULONG (WINAPI *AddRef)(SI78 *);
    ULONG (WINAPI *Release)(SI78 *);
    HRESULT (WINAPI *GetObjectInformation)(SI78 *, SIOI78 *);
    HRESULT (WINAPI *GetSecurity)(SI78 *, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR *, BOOL);
    HRESULT (WINAPI *SetSecurity)(SI78 *, SECURITY_INFORMATION, PSECURITY_DESCRIPTOR);
    HRESULT (WINAPI *GetAccessRights)(SI78 *, const GUID *, DWORD, SIA78 **, ULONG *, ULONG *);
} SIV78;
struct SI78 { SIV78 *v; };

static void sidname78(PSID sid, WCHAR *out, int cap)
{
    WCHAR n[128], dm[128]; DWORD nn = 128, nd = 128; SID_NAME_USE u; int i, k;
    out[0] = 0;
    if (!sid || !IsValidSid(sid)) { cpyn78(out, L"(none)", cap); return; }
    if (!is9x78() && LookupAccountSidW(NULL, sid, n, &nn, dm, &nd, &u)) {
        if (dm[0]) { cpyn78(out, dm, cap); lstrcatW(out, L"\\"); }
        cpyn78(out + lstrlenW(out), n, cap - lstrlenW(out));
        return;
    }
    /* S-R-I-S-S... */
    {
        PSID_IDENTIFIER_AUTHORITY a = GetSidIdentifierAuthority(sid); WCHAR t[24];
        wsprintfW(out, L"S-%u-%u", (unsigned)((SID *)sid)->Revision, (unsigned)a->Value[5]);
        k = *GetSidSubAuthorityCount(sid);
        for (i = 0; i < k && lstrlenW(out) < cap - 12; i++) { wsprintfW(t, L"-%lu", (unsigned long)*GetSidSubAuthority(sid, i)); lstrcatW(out, t); }
    }
}

REXAPI BOOL WINAPI rex_EditSecurity(HWND owner, SI78 *si)
{
    SIOI78 oi; PSECURITY_DESCRIPTOR sd = NULL; SIA78 *acc = NULL; ULONG nacc = 0, def = 0;
    WCHAR *txt, title[200], who[260]; int cap = 8192, i; HRESULT hr;
    if (!si || !si->v) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(&oi, 0, sizeof oi);
    si->v->GetObjectInformation(si, &oi);
    si->v->GetAccessRights(si, &oi.guidObjectType, 0, &acc, &nacc, &def);
    hr = si->v->GetSecurity(si, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &sd, FALSE);
    txt = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cap * sizeof(WCHAR));
    if (!txt) return FALSE;
    lstrcpyW(title, L"Permissions");
    if (oi.pszObjectName) { lstrcatW(title, L" for "); cpyn78(title + lstrlenW(title), oi.pszObjectName, 160); }
    if (FAILED(hr) || !sd) {
        wsprintfW(txt, L"The security information of this object could not be read (0x%08lX).", (unsigned long)hr);
    } else {
        PSID o = NULL; BOOL od, has = FALSE, dd; PACL dacl = NULL;
        GetSecurityDescriptorOwner(sd, &o, &od);
        sidname78(o, who, 260);
        wsprintfW(txt, L"Owner: %s\r\n\r\n", who);
        GetSecurityDescriptorDacl(sd, &has, &dacl, &dd);
        if (!has || !dacl) lstrcatW(txt, L"No access list: everyone has full access.\r\n");
        else if (!dacl->AceCount) lstrcatW(txt, L"Empty access list: nobody has access.\r\n");
        for (i = 0; has && dacl && i < dacl->AceCount && lstrlenW(txt) < cap - 600; i++) {
            ACCESS_ALLOWED_ACE *a; ULONG j; WCHAR line[512], names[300];
            if (!GetAce(dacl, i, (LPVOID *)&a)) continue;
            if (a->Header.AceType != ACCESS_ALLOWED_ACE_TYPE && a->Header.AceType != ACCESS_DENIED_ACE_TYPE) continue;
            sidname78((PSID)&a->SidStart, who, 260);
            names[0] = 0;
            for (j = 0; acc && j < nacc; j++)
                if (acc[j].pszName && !IS_INTRESOURCE(acc[j].pszName) && acc[j].mask && (a->Mask & acc[j].mask) == acc[j].mask
                    && lstrlenW(names) + lstrlenW(acc[j].pszName) < 280) {
                    if (names[0]) lstrcatW(names, L", ");
                    lstrcatW(names, acc[j].pszName);
                }
            wsprintfW(line, L"%s  %s  0x%08lX%s%s\r\n", a->Header.AceType == ACCESS_ALLOWED_ACE_TYPE ? L"Allow" : L"Deny",
                      who, (unsigned long)a->Mask, names[0] ? L"  " : L"", names);
            lstrcatW(txt, line);
        }
        LocalFree(sd);
    }
    lstrcatW(txt, L"\r\nThis system has no access control editor; the permissions are shown read-only.");
    MessageBoxW(owner, txt, title, MB_OK | MB_ICONINFORMATION);
    HeapFree(GetProcessHeap(), 0, txt);
    return TRUE;
}

REXAPI HPROPSHEETPAGE WINAPI rex_CreateSecurityPage(SI78 *si)
{
    (void)si;
    SetLastError(ERROR_NOT_SUPPORTED);
    return NULL;
}

/* ---- winsta ---------------------------------------------------------------- */

REXAPI BOOLEAN WINAPI rex_WinStationConnectW(HANDLE srv, ULONG id, ULONG target, PCWSTR pw, BOOLEAN wait)
{
    (void)srv; (void)id; (void)target; (void)pw; (void)wait;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

REXAPI BOOLEAN WINAPI rex_WinStationShadow(HANDLE srv, PWSTR name, ULONG id, BYTE hot, USHORT mod)
{
    (void)srv; (void)name; (void)id; (void)hot; (void)mod;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

REXAPI BOOLEAN WINAPI rex_WinStationGetProcessSid(HANDLE srv, DWORD pid, FILETIME start, PVOID sid, PDWORD cb)
{
    HANDLE p, t; BYTE buf[256]; DWORD n = 0, need; BOOLEAN ok = FALSE; PSID s;
    (void)srv; (void)start;
    if (!cb) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (is9x78()) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    p = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!p) return FALSE;
    if (OpenProcessToken(p, TOKEN_QUERY, &t)) {
        if (GetTokenInformation(t, TokenUser, buf, sizeof buf, &n)) {
            s = ((TOKEN_USER *)buf)->User.Sid;
            need = GetLengthSid(s);
            if (!sid || *cb < need) SetLastError(ERROR_INSUFFICIENT_BUFFER);
            else ok = (BOOLEAN)CopySid(*cb, sid, s);
            *cb = need;
        }
        CloseHandle(t);
    }
    CloseHandle(p);
    return ok;
}

/* ---- ole32 IsEqualGUID (an export as well as the macro) --------------------- */
REXAPI BOOL WINAPI rex_IsEqualGUID(REFGUID a, REFGUID b)
{
    return a && b && !memcmp(a, b, sizeof(GUID));
}

/* ---- wininet: dial-up and the error dialog ------------------------------------ */
/* No dial-up connection manager on these systems: the network is there or
 * not, nothing to attempt. */
REXAPI DWORD WINAPI rex_InternetAttemptConnect(DWORD res) { (void)res; return ERROR_SUCCESS; }

/* the error, told in a message box; ERROR_CANCELLED as when the user closes
 * the real dialog without retrying */
REXAPI DWORD WINAPI rex_InternetErrorDlg(HWND h, HANDLE req, DWORD err, DWORD fl, LPVOID *data)
{
    char t[300];
    (void)req; (void)data;
    if (fl & 0x8 /* FLAGS_ERROR_UI_FLAGS_NO_UI */) return ERROR_CANCELLED;
    if (!FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, err, 0, t, sizeof t, NULL))
        wsprintfA(t, "The Internet request failed (error %lu).", (unsigned long)err);
    MessageBoxA(h, t, "Internet", MB_OK | MB_ICONEXCLAMATION);
    return ERROR_CANCELLED;
}
