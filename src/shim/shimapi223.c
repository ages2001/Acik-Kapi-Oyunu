/*
 * shimapi223.c - RetroExtender shim, batch 223: what today's Chrome, Chromium and Supermium are bound to and nobody had
 * by ages2001
 *
 *   user32    IsWindowArranged GetCurrentInputMessageSource SetWindowDisplayAffinity GetWindowDisplayAffinity
 *             DefRawInputProc DisableProcessWindowsGhosting SetWindowCompositionAttribute MessageBoxTimeoutA/W
 *             pointers: GetPointerDevices GetPointerDevice GetPointerDeviceProperties GetPointerDeviceCursors
 *             GetPointerDeviceRects RegisterPointerDeviceNotifications GetPointerType GetPointerCursorId
 *             GetPointerInfo GetPointerInfoHistory GetPointerFrameInfo GetPointerFrameInfoHistory
 *             GetPointerPenInfo GetPointerPenInfoHistory GetPointerFramePenInfo GetPointerFramePenInfoHistory
 *             GetPointerTouchInfo GetPointerTouchInfoHistory GetPointerFrameTouchInfo
 *             GetPointerFrameTouchInfoHistory GetPointerInputTransform SkipPointerFrameMessages
 *             EnableMouseInPointer IsMouseInPointerEnabled RegisterTouchHitTestingWindow
 *             InitializeTouchInjection InjectTouchInput CreateSyntheticPointerDevice
 *             InjectSyntheticPointerInput DestroySyntheticPointerDevice
 *   netapi32  DsRoleGetPrimaryDomainInformation DsRoleFreeMemory NetGetAadJoinInformation NetFreeAadJoinInformation
 *   powrprof  PowerGetActiveScheme PowerReadACValue PowerReadDCValue PowerReadFriendlyName
 *             PowerRegisterForEffectivePowerModeNotifications PowerUnregisterFromEffectivePowerModeNotifications
 *   userenv   EnterCriticalPolicySection LeaveCriticalPolicySection RegisterGPNotification UnregisterGPNotification
 *   propsys   InitPropVariantFromStringVector PropVariantToStringWithDefault
 *   dxgi      CreateDXGIFactory2 DXGIGetDebugInterface1
 *   rpcrt4    I_RpcOpenClientProcess
 *   uiautomationcore  UiaClientsAreListening UiaDisconnectProvider UiaDisconnectAllProviders
 *             UiaRaiseNotificationEvent UiaRaiseTextEditTextChangedEvent UiaRaiseChangesEvent
 *             UiaRaiseAsyncContentLoadedEvent
 *   kernel32  CreateFileMappingFromApp MapViewOfFileFromApp OpenFileMappingFromApp VirtualAllocFromApp
 *             VirtualProtectFromApp CreateFileMappingNumaA/W CreateFileMapping2 IsEnclaveTypeSupported
 *
 * Where a system has no such thing the answer says that and no more: there is no
 * touch or pen device (the list is empty, a pointer's number is unknown), nobody
 * listens through UI Automation, no policy is ever applied anew, the machine is
 * in no cloud directory.  What asks for something this system cannot do -
 * keeping a window out of screenshots, making up touches - fails.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexpid.h"

#ifndef REXAPI
#define REXAPI
#endif
#define H223(P, dll, n) P f = (P)rexl_proc(dll, n)
static BOOL no223(DWORD e) { SetLastError(e); return FALSE; }
static int nine223(void) { return (GetVersion() & 0x80000000UL) != 0; }

/* ======================================================================== */
/*  Windows and input                                                       */
/* ======================================================================== */
/* no window is in a snapped arrangement: that came with Windows 7 */
REXAPI BOOL WINAPI rex_IsWindowArranged(HWND w)
{
    typedef BOOL (WINAPI *P)(HWND); H223(P, "USER32.DLL", "IsWindowArranged");
    if (f) return f(w);
    return IsWindow(w) ? FALSE : no223(ERROR_INVALID_WINDOW_HANDLE);
}
/* { device, origin }: 0, 0 is "the source of the message is not known" */
REXAPI BOOL WINAPI rex_GetCurrentInputMessageSource(DWORD *src)
{
    typedef BOOL (WINAPI *P)(DWORD *); H223(P, "USER32.DLL", "GetCurrentInputMessageSource");
    if (f) return f(src);
    if (!src) return no223(ERROR_INVALID_PARAMETER);
    src[0] = src[1] = 0;
    return TRUE;
}
/* a window kept out of screenshots (Windows 7): "shown everywhere" is what it is here */
REXAPI BOOL WINAPI rex_SetWindowDisplayAffinity(HWND w, DWORD a)
{
    typedef BOOL (WINAPI *P)(HWND, DWORD); H223(P, "USER32.DLL", "SetWindowDisplayAffinity");
    if (f) return f(w, a);
    if (!IsWindow(w)) return no223(ERROR_INVALID_WINDOW_HANDLE);
    if (a != 0 && a != 1 && a != 0x11) return no223(ERROR_INVALID_PARAMETER);
    return a ? no223(ERROR_NOT_SUPPORTED) : TRUE;
}
REXAPI BOOL WINAPI rex_GetWindowDisplayAffinity(HWND w, DWORD *a)
{
    typedef BOOL (WINAPI *P)(HWND, DWORD *); H223(P, "USER32.DLL", "GetWindowDisplayAffinity");
    if (f) return f(w, a);
    if (!IsWindow(w)) return no223(ERROR_INVALID_WINDOW_HANDLE);
    if (!a) return no223(ERROR_INVALID_PARAMETER);
    *a = 0;
    return TRUE;
}
REXAPI LRESULT WINAPI rex_DefRawInputProc(PVOID *raw, int n, UINT head)
{
    typedef LRESULT (WINAPI *P)(PVOID *, int, UINT); H223(P, "USER32.DLL", "DefRawInputProc");
    if (f) return f(raw, n, head);
    return head == 8 + 2 * sizeof(void *) ? 0 : -1;                          /* RAWINPUTHEADER */
}
/* a program that does not answer gets no ghost window before Windows XP */
REXAPI void WINAPI rex_DisableProcessWindowsGhosting(void)
{
    typedef void (WINAPI *P)(void); H223(P, "USER32.DLL", "DisableProcessWindowsGhosting");
    if (f) f();
}
/* blur, acrylic, dark title bars: the desktop composition of Windows 10 */
REXAPI BOOL WINAPI rex_SetWindowCompositionAttribute(HWND w, PVOID d)
{
    typedef BOOL (WINAPI *P)(HWND, PVOID); H223(P, "USER32.DLL", "SetWindowCompositionAttribute");
    if (f) return f(w, d);
    return no223(!IsWindow(w) ? ERROR_INVALID_WINDOW_HANDLE : !d ? ERROR_INVALID_PARAMETER : ERROR_NOT_SUPPORTED);
}

/* a message box that goes away after a time: 32000 is the answer then */
typedef struct { DWORD tid, ms; HANDLE stop; HWND w, before; int hit; } BOX223;
static BOOL CALLBACK box223(HWND w, LPARAM lp)
{
    BOX223 *b = (BOX223 *)lp; char c[16];
    if (w != b->before && IsWindowVisible(w) && GetClassNameA(w, c, sizeof c) && !lstrcmpA(c, "#32770")) { b->w = w; return FALSE; }
    return TRUE;
}
static DWORD WINAPI wait223(LPVOID p)
{
    static const int IDS[] = { IDCANCEL, IDOK, IDNO, IDIGNORE, IDABORT, IDYES, IDRETRY }; BOX223 *b = (BOX223 *)p; int i, k;
    if (WaitForSingleObject(b->stop, b->ms) != WAIT_TIMEOUT) return 0;
    for (k = 0; k < 50; k++) {                                               /* (it may not be on the screen yet) */
        b->w = NULL; EnumThreadWindows(b->tid, (WNDENUMPROC)box223, (LPARAM)b);
        if (b->w) {
            for (i = 0; i < 7 && !GetDlgItem(b->w, IDS[i]); i++) ;
            b->hit = 1; PostMessageA(b->w, WM_COMMAND, i < 7 ? IDS[i] : IDOK, 0);
        }
        if (WaitForSingleObject(b->stop, 100) != WAIT_TIMEOUT) break;
    }
    return 0;
}
static HANDLE begin223(BOX223 *b, DWORD ms)
{
    DWORD id; HANDLE t;
    memset(b, 0, sizeof *b); b->tid = GetCurrentThreadId(); b->ms = ms;
    EnumThreadWindows(b->tid, (WNDENUMPROC)box223, (LPARAM)b); b->before = b->w;      /* (a dialog box of the program's own) */
    b->stop = CreateEventW(NULL, TRUE, FALSE, NULL); if (!b->stop) return NULL;
    t = CreateThread(NULL, 0, wait223, b, 0, &id);
    if (!t) CloseHandle(b->stop);
    return t;
}
static int end223(BOX223 *b, HANDLE t, int r)
{
    DWORD e = GetLastError();
    SetEvent(b->stop); WaitForSingleObject(t, INFINITE); CloseHandle(t); CloseHandle(b->stop);
    SetLastError(e);
    return b->hit ? 32000 : r;
}
REXAPI int WINAPI rex_MessageBoxTimeoutW(HWND w, LPCWSTR text, LPCWSTR cap, UINT type, WORD lang, DWORD ms)
{
    typedef int (WINAPI *P)(HWND, LPCWSTR, LPCWSTR, UINT, WORD, DWORD); H223(P, "USER32.DLL", "MessageBoxTimeoutW"); BOX223 b; HANDLE t;
    if (f) return f(w, text, cap, type, lang, ms);
    if (!ms || ms == INFINITE || (t = begin223(&b, ms)) == NULL) return MessageBoxW(w, text, cap, type);
    return end223(&b, t, MessageBoxW(w, text, cap, type));
}
REXAPI int WINAPI rex_MessageBoxTimeoutA(HWND w, LPCSTR text, LPCSTR cap, UINT type, WORD lang, DWORD ms)
{
    typedef int (WINAPI *P)(HWND, LPCSTR, LPCSTR, UINT, WORD, DWORD); H223(P, "USER32.DLL", "MessageBoxTimeoutA"); BOX223 b; HANDLE t;
    if (f) return f(w, text, cap, type, lang, ms);
    if (!ms || ms == INFINITE || (t = begin223(&b, ms)) == NULL) return MessageBoxA(w, text, cap, type);
    return end223(&b, t, MessageBoxA(w, text, cap, type));
}

/* ---- pointers (Windows 8): no such device, no such pointer ---- */
#define U223(ret, name, params, args, body) \
    REXAPI ret WINAPI rex_##name params { typedef ret (WINAPI *P) params; H223(P, "USER32.DLL", #name); if (f) return f args; body }
#define NOPTR223 return no223(ERROR_INVALID_PARAMETER);
U223(BOOL, GetPointerDevices, (DWORD *n, PVOID d), (n, d), if (!n) NOPTR223 *n = 0; return TRUE;)
U223(BOOL, GetPointerDevice, (HANDLE h, PVOID d), (h, d), NOPTR223)
U223(BOOL, GetPointerDeviceProperties, (HANDLE h, DWORD *n, PVOID d), (h, n, d), NOPTR223)
U223(BOOL, GetPointerDeviceCursors, (HANDLE h, DWORD *n, PVOID d), (h, n, d), NOPTR223)
U223(BOOL, GetPointerDeviceRects, (HANDLE h, RECT *a, RECT *b), (h, a, b), NOPTR223)
U223(BOOL, RegisterPointerDeviceNotifications, (HWND w, BOOL range), (w, range), return IsWindow(w) ? TRUE : no223(ERROR_INVALID_WINDOW_HANDLE);)      /* (none ever comes) */
U223(BOOL, GetPointerType, (DWORD id, DWORD *t), (id, t), NOPTR223)
U223(BOOL, GetPointerCursorId, (DWORD id, DWORD *c), (id, c), NOPTR223)
U223(BOOL, GetPointerInfo, (DWORD id, PVOID p), (id, p), NOPTR223)
U223(BOOL, GetPointerInfoHistory, (DWORD id, DWORD *n, PVOID p), (id, n, p), NOPTR223)
U223(BOOL, GetPointerFrameInfo, (DWORD id, DWORD *n, PVOID p), (id, n, p), NOPTR223)
U223(BOOL, GetPointerFrameInfoHistory, (DWORD id, DWORD *e, DWORD *n, PVOID p), (id, e, n, p), NOPTR223)
U223(BOOL, GetPointerPenInfo, (DWORD id, PVOID p), (id, p), NOPTR223)
U223(BOOL, GetPointerPenInfoHistory, (DWORD id, DWORD *n, PVOID p), (id, n, p), NOPTR223)
U223(BOOL, GetPointerFramePenInfo, (DWORD id, DWORD *n, PVOID p), (id, n, p), NOPTR223)
U223(BOOL, GetPointerFramePenInfoHistory, (DWORD id, DWORD *e, DWORD *n, PVOID p), (id, e, n, p), NOPTR223)
U223(BOOL, GetPointerTouchInfo, (DWORD id, PVOID p), (id, p), NOPTR223)
U223(BOOL, GetPointerTouchInfoHistory, (DWORD id, DWORD *n, PVOID p), (id, n, p), NOPTR223)
U223(BOOL, GetPointerFrameTouchInfo, (DWORD id, DWORD *n, PVOID p), (id, n, p), NOPTR223)
U223(BOOL, GetPointerFrameTouchInfoHistory, (DWORD id, DWORD *e, DWORD *n, PVOID p), (id, e, n, p), NOPTR223)
U223(BOOL, GetPointerInputTransform, (DWORD id, DWORD n, PVOID m), (id, n, m), NOPTR223)
U223(BOOL, SkipPointerFrameMessages, (DWORD id), (id), NOPTR223)
U223(BOOL, EnableMouseInPointer, (BOOL on), (on), return on ? no223(ERROR_NOT_SUPPORTED) : TRUE;)      /* (the mouse sends mouse messages) */
U223(BOOL, IsMouseInPointerEnabled, (void), (), return FALSE;)
U223(BOOL, RegisterTouchHitTestingWindow, (HWND w, ULONG v), (w, v), return !IsWindow(w) ? no223(ERROR_INVALID_WINDOW_HANDLE) : v > 2 ? no223(ERROR_INVALID_PARAMETER) : TRUE;)
U223(BOOL, InitializeTouchInjection, (DWORD n, DWORD mode), (n, mode), return no223(!n || n > 256 || !mode || mode > 3 ? ERROR_INVALID_PARAMETER : ERROR_NOT_SUPPORTED);)
U223(BOOL, InjectTouchInput, (DWORD n, const void *c), (n, c), return no223(ERROR_NOT_SUPPORTED);)
U223(HANDLE, CreateSyntheticPointerDevice, (DWORD type, ULONG n, DWORD mode), (type, n, mode), SetLastError(ERROR_NOT_SUPPORTED); return NULL;)
U223(BOOL, InjectSyntheticPointerInput, (HANDLE d, const void *p, DWORD n), (d, p, n), return no223(ERROR_INVALID_HANDLE);)
REXAPI void WINAPI rex_DestroySyntheticPointerDevice(HANDLE d) { typedef void (WINAPI *P)(HANDLE); H223(P, "USER32.DLL", "DestroySyntheticPointerDevice"); if (f) f(d); }

/* ======================================================================== */
/*  The machine's domain                                                    */
/* ======================================================================== */
typedef struct { USHORT n, max; WCHAR *s; } US223;
typedef struct { ULONG len; HANDLE root; PVOID name; ULONG attr; PVOID sd, sqos; } LOA223;
static BOOL reg223(const char *key, const char *val, char *out, DWORD cap)
{
    HKEY k; DWORD n = cap - 1, ty = 0; LONG r;
    memset(out, 0, cap);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k)) return FALSE;
    r = RegQueryValueExA(k, val, NULL, &ty, (BYTE *)out, &n); RegCloseKey(k);
    return !r && ty == REG_SZ && out[0];
}
/* the name of its domain or workgroup; *in: it is a domain's member; *primary: a domain controller, the first one */
static void domain223(WCHAR *name, int cap, int *in, int *primary)
{
    typedef LONG (WINAPI *PO)(US223 *, LOA223 *, DWORD, HANDLE *); typedef LONG (WINAPI *PQ)(HANDLE, int, PVOID *); typedef LONG (WINAPI *PF)(PVOID); typedef LONG (WINAPI *PC)(HANDLE);
    PO op; PQ q; PF fr; PC cl; LOA223 oa; HANDLE h; PVOID b = NULL; char a[64];
    name[0] = 0; *in = 0; *primary = 1;
    if (!nine223()) {
        op = (PO)rexl_proc("ADVAPI32.DLL", "LsaOpenPolicy"); q = (PQ)rexl_proc("ADVAPI32.DLL", "LsaQueryInformationPolicy"); fr = (PF)rexl_proc("ADVAPI32.DLL", "LsaFreeMemory"); cl = (PC)rexl_proc("ADVAPI32.DLL", "LsaClose");
        memset(&oa, 0, sizeof oa); oa.len = sizeof oa;
        if (op && q && fr && cl && op(NULL, &oa, 1 /* POLICY_VIEW_LOCAL_INFORMATION */, &h) >= 0) {
            if (q(h, 3 /* PolicyPrimaryDomainInformation */, &b) >= 0 && b) {
                US223 *u = (US223 *)b; int n = u->n / 2; if (n > cap - 1) n = cap - 1;
                memcpy(name, u->s, (size_t)n * sizeof(WCHAR)); name[n] = 0; *in = *(PVOID *)(u + 1) != NULL; fr(b);
            }
            b = NULL;
            if (q(h, 6 /* PolicyLsaServerRoleInformation */, &b) >= 0 && b) { *primary = *(int *)b == 3; fr(b); }
            cl(h);
            return;
        }
        if (!reg223("SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon", "DefaultDomainName", a, sizeof a)) return;
    } else if (!reg223("System\\CurrentControlSet\\Services\\VxD\\VNETSUP", "Workgroup", a, sizeof a)) return;
    MultiByteToWideChar(CP_ACP, 0, a, -1, name, cap); name[cap - 1] = 0;
}
typedef struct { int role; ULONG flags; WCHAR *flat, *dns, *forest; GUID id; } ROLE223;
REXAPI DWORD WINAPI rex_DsRoleGetPrimaryDomainInformation(LPCWSTR server, int level, BYTE **out)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, int, BYTE **); H223(P, "NETAPI32.DLL", "DsRoleGetPrimaryDomainInformation");
    WCHAR nm[256]; char ty[32]; int in, first, n; ROLE223 *r; DWORD *d;
    if (f) return f(server, level, out);
    if (!out || level < 1 || level > 3) return ERROR_INVALID_PARAMETER;
    *out = NULL;
    if (server && *server) return ERROR_NOT_SUPPORTED;                       /* another machine: a service it is asked through came with Windows 2000 */
    if (level != 1) {                                                        /* no upgrade is under way, the server is idle */
        d = (DWORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8); if (!d) return ERROR_NOT_ENOUGH_MEMORY;
        *out = (BYTE *)d;
        return ERROR_SUCCESS;
    }
    domain223(nm, 256, &in, &first); n = lstrlenW(nm);
    r = (ROLE223 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r + ((SIZE_T)n + 1) * sizeof(WCHAR)); if (!r) return ERROR_NOT_ENOUGH_MEMORY;
    if (nine223() || !reg223("SYSTEM\\CurrentControlSet\\Control\\ProductOptions", "ProductType", ty, sizeof ty) || !lstrcmpiA(ty, "WinNT")) r->role = in ? 1 : 0;      /* DsRole_RoleMember / StandaloneWorkstation */
    else if (!lstrcmpiA(ty, "LanmanNT")) r->role = first ? 5 : 4;            /* PrimaryDomainController, BackupDomainController */
    else r->role = in ? 3 : 2;
    if (n) { r->flat = (WCHAR *)(r + 1); lstrcpyW(r->flat, nm); }
    *out = (BYTE *)r;
    return ERROR_SUCCESS;
}
REXAPI void WINAPI rex_DsRoleFreeMemory(PVOID p)
{
    typedef void (WINAPI *P)(PVOID); H223(P, "NETAPI32.DLL", "DsRoleFreeMemory");
    if (f) f(p); else if (p) HeapFree(GetProcessHeap(), 0, p);
}
/* joined to a cloud directory (Windows 10): no, which is a NULL */
REXAPI HRESULT WINAPI rex_NetGetAadJoinInformation(LPCWSTR tenant, PVOID *info)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, PVOID *); H223(P, "NETAPI32.DLL", "NetGetAadJoinInformation");
    if (f) return f(tenant, info);
    if (!info) return E_INVALIDARG;
    *info = NULL;
    return S_OK;
}
REXAPI void WINAPI rex_NetFreeAadJoinInformation(PVOID info) { typedef void (WINAPI *P)(PVOID); H223(P, "NETAPI32.DLL", "NetFreeAadJoinInformation"); if (f) f(info); }

/* ======================================================================== */
/*  Power schemes (Windows Vista: by GUID)                                  */
/* ======================================================================== */
static const GUID PLAN223[3] = {
    { 0x381b4222, 0xf694, 0x41f0, { 0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e } },       /* Balanced */
    { 0xa1841308, 0x3541, 0x4fab, { 0xbc, 0x81, 0xf7, 0x15, 0x56, 0xf2, 0x0b, 0x4a } },       /* Power saver */
    { 0x8c5e7fda, 0xe8bf, 0x4a96, { 0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c } } };     /* High performance */
static const struct { GUID g; int at; } SET223[4] = {                        /* a setting's place in Windows 98's POWER_POLICY, plugged in; on battery: 4 further on */
    { { 0x3c0bc021, 0xc8a8, 0x4e07, { 0xa9, 0x73, 0x6b, 0x14, 0xcb, 0xcb, 0x2b, 0x7e } }, 56 },      /* the screen off after */
    { { 0x6738e2c4, 0xe8a5, 0x4a42, { 0xb1, 0x6a, 0xe0, 0x40, 0xe7, 0x69, 0x75, 0x6e } }, 64 },      /* the disk off after */
    { { 0x29f6c1db, 0x86da, 0x48c5, { 0x9f, 0xdb, 0xf2, 0xb6, 0x7b, 0x1f, 0x44, 0xda } }, 28 },      /* sleep after */
    { { 0, 0, 0, { 0 } }, 0 } };
/* the plan of Windows 98 - XP and its settings; 0: this system manages no power */
static int plan223(BYTE *pol)                                                /* pol: 1024, or NULL */
{
    typedef BOOLEAN (WINAPI *PG)(UINT *); typedef BOOLEAN (WINAPI *PR)(UINT, PVOID); PG g = (PG)rexl_proc("POWRPROF.DLL", "GetActivePwrScheme"); PR r = (PR)rexl_proc("POWRPROF.DLL", "ReadPwrScheme"); UINT id = 0;
    if (!g || !g(&id)) return -1;
    if (pol && (!r || !r(id, pol))) return -1;
    return id == 5 || id == 1 ? 1 : id == 3 || id == 4 || id == 2 ? 2 : 0;   /* Max Battery, Portable; Always On, Minimal Power Management, Presentation; Home/Office Desk */
}
REXAPI DWORD WINAPI rex_PowerGetActiveScheme(HKEY root, GUID **out)
{
    typedef DWORD (WINAPI *P)(HKEY, GUID **); H223(P, "POWRPROF.DLL", "PowerGetActiveScheme"); int i;
    if (f) return f(root, out);
    if (!out) return ERROR_INVALID_PARAMETER;
    *out = NULL; i = plan223(NULL); if (i < 0) return ERROR_NOT_SUPPORTED;
    *out = (GUID *)LocalAlloc(LMEM_FIXED, sizeof(GUID)); if (!*out) return ERROR_NOT_ENOUGH_MEMORY;
    **out = PLAN223[i];
    return ERROR_SUCCESS;
}
static DWORD read223(const GUID *plan, const GUID *what, DWORD *type, BYTE *buf, DWORD *cb, int more)
{
    BYTE pol[1024]; int i, k; DWORD v;
    if (!what || (buf && !cb)) return ERROR_INVALID_PARAMETER;
    i = plan223(pol); if (i < 0) return ERROR_NOT_SUPPORTED;
    if (plan && memcmp(plan, &PLAN223[i], sizeof(GUID))) return ERROR_FILE_NOT_FOUND;
    for (k = 0; SET223[k].at && memcmp(what, &SET223[k].g, sizeof(GUID)); k++) ;
    if (!SET223[k].at) return ERROR_FILE_NOT_FOUND;
    v = *(DWORD *)(pol + SET223[k].at + more);
    if (type) *type = REG_DWORD;
    if (!cb) return ERROR_SUCCESS;
    if (!buf) { *cb = 4; return ERROR_SUCCESS; }
    if (*cb < 4) { *cb = 4; return ERROR_MORE_DATA; }
    memcpy(buf, &v, 4); *cb = 4;
    return ERROR_SUCCESS;
}
typedef DWORD (WINAPI *PRV223)(HKEY, const GUID *, const GUID *, const GUID *, DWORD *, BYTE *, DWORD *);
REXAPI DWORD WINAPI rex_PowerReadACValue(HKEY root, const GUID *plan, const GUID *sub, const GUID *what, DWORD *type, BYTE *buf, DWORD *cb)
{ H223(PRV223, "POWRPROF.DLL", "PowerReadACValue"); return f ? f(root, plan, sub, what, type, buf, cb) : read223(plan, what, type, buf, cb, 0); }
REXAPI DWORD WINAPI rex_PowerReadDCValue(HKEY root, const GUID *plan, const GUID *sub, const GUID *what, DWORD *type, BYTE *buf, DWORD *cb)
{ H223(PRV223, "POWRPROF.DLL", "PowerReadDCValue"); return f ? f(root, plan, sub, what, type, buf, cb) : read223(plan, what, type, buf, cb, 4); }
REXAPI DWORD WINAPI rex_PowerReadFriendlyName(HKEY root, const GUID *plan, const GUID *sub, const GUID *what, BYTE *buf, DWORD *cb)
{
    typedef DWORD (WINAPI *P)(HKEY, const GUID *, const GUID *, const GUID *, BYTE *, DWORD *); H223(P, "POWRPROF.DLL", "PowerReadFriendlyName"); static const WCHAR *const N[3] = { L"Balanced", L"Power saver", L"High performance" }; int i; DWORD n;
    if (f) return f(root, plan, sub, what, buf, cb);
    if (!cb) return ERROR_INVALID_PARAMETER;
    i = plan223(NULL); if (i < 0) return ERROR_NOT_SUPPORTED;
    if (what || sub || !plan || memcmp(plan, &PLAN223[i], sizeof(GUID))) return ERROR_FILE_NOT_FOUND;
    n = ((DWORD)lstrlenW(N[i]) + 1) * sizeof(WCHAR);
    if (!buf || *cb < n) { DWORD had = buf ? ERROR_MORE_DATA : ERROR_SUCCESS; *cb = n; return had; }
    memcpy(buf, N[i], n); *cb = n;
    return ERROR_SUCCESS;
}
/* the mode is told once when somebody asks to be told: balanced, and it does not change here */
typedef void (WINAPI *PCB223)(int, PVOID);
typedef struct { PCB223 fn; PVOID ctx; HANDLE t; } EFF223;
static DWORD WINAPI eff223(LPVOID p) { EFF223 *e = (EFF223 *)p; e->fn(2 /* EffectivePowerModeBalanced */, e->ctx); return 0; }
REXAPI HRESULT WINAPI rex_PowerRegisterForEffectivePowerModeNotifications(ULONG ver, PCB223 fn, PVOID ctx, PVOID *h)
{
    typedef HRESULT (WINAPI *P)(ULONG, PCB223, PVOID, PVOID *); H223(P, "POWRPROF.DLL", "PowerRegisterForEffectivePowerModeNotifications"); EFF223 *e; DWORD id;
    if (f) return f(ver, fn, ctx, h);
    if (!fn || !h || ver < 1 || ver > 2) return E_INVALIDARG;
    e = (EFF223 *)HeapAlloc(GetProcessHeap(), 0, sizeof *e); if (!e) return E_OUTOFMEMORY;
    e->fn = fn; e->ctx = ctx; e->t = CreateThread(NULL, 0, eff223, e, 0, &id);
    if (!e->t) { HeapFree(GetProcessHeap(), 0, e); return E_OUTOFMEMORY; }
    *h = e;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_PowerUnregisterFromEffectivePowerModeNotifications(PVOID h)
{
    typedef HRESULT (WINAPI *P)(PVOID); H223(P, "POWRPROF.DLL", "PowerUnregisterFromEffectivePowerModeNotifications"); EFF223 *e = (EFF223 *)h;
    if (f) return f(h);
    if (!e) return E_INVALIDARG;
    WaitForSingleObject(e->t, INFINITE); CloseHandle(e->t); HeapFree(GetProcessHeap(), 0, e);
    return S_OK;
}

/* ======================================================================== */
/*  Group policy (Windows 2000): nothing here ever applies one              */
/* ======================================================================== */
REXAPI HANDLE WINAPI rex_EnterCriticalPolicySection(BOOL machine)
{
    typedef HANDLE (WINAPI *P)(BOOL); H223(P, "USERENV.DLL", "EnterCriticalPolicySection"); HANDLE m; DWORD r;
    if (f) return f(machine);
    m = CreateMutexA(NULL, FALSE, machine ? "RexPolicyMachine" : "RexPolicyUser"); if (!m) return NULL;
    r = WaitForSingleObject(m, 600000);
    if (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED) return m;
    CloseHandle(m); SetLastError(r == WAIT_TIMEOUT ? WAIT_TIMEOUT : GetLastError());
    return NULL;
}
REXAPI BOOL WINAPI rex_LeaveCriticalPolicySection(HANDLE m)
{
    typedef BOOL (WINAPI *P)(HANDLE); H223(P, "USERENV.DLL", "LeaveCriticalPolicySection");
    if (f) return f(m);
    if (!ReleaseMutex(m)) return FALSE;
    return CloseHandle(m);
}
REXAPI BOOL WINAPI rex_RegisterGPNotification(HANDLE ev, BOOL machine)
{
    typedef BOOL (WINAPI *P)(HANDLE, BOOL); H223(P, "USERENV.DLL", "RegisterGPNotification"); HANDLE x;
    if (f) return f(ev, machine);
    if (!DuplicateHandle(GetCurrentProcess(), ev, GetCurrentProcess(), &x, EVENT_MODIFY_STATE, FALSE, 0)) return FALSE;      /* (no event) */
    CloseHandle(x);
    return TRUE;
}
REXAPI BOOL WINAPI rex_UnregisterGPNotification(HANDLE ev) { typedef BOOL (WINAPI *P)(HANDLE); H223(P, "USERENV.DLL", "UnregisterGPNotification"); return f ? f(ev) : TRUE; }

/* ======================================================================== */
/*  PROPVARIANT, DXGI, RPC, UI Automation                                   */
/* ======================================================================== */
typedef struct { WORD vt, r1, r2, r3; union { struct { ULONG n; LPWSTR *p; } v; LPWSTR s; LONGLONG q; } u; } PV223;
typedef LPVOID (WINAPI *PCO223)(SIZE_T); typedef void (WINAPI *PCF223)(LPVOID);
REXAPI HRESULT WINAPI rex_InitPropVariantFromStringVector(LPCWSTR *s, ULONG n, PV223 *pv)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR *, ULONG, PV223 *); H223(P, "PROPSYS.DLL", "InitPropVariantFromStringVector"); PCO223 al; PCF223 fr; ULONG i, k;
    if (f) return f(s, n, pv);
    if (!pv) return E_INVALIDARG;
    memset(pv, 0, sizeof *pv);
    if (n && !s) return E_INVALIDARG;
    al = (PCO223)rexl_proc("OLE32.DLL", "CoTaskMemAlloc"); fr = (PCF223)rexl_proc("OLE32.DLL", "CoTaskMemFree"); if (!al || !fr) return E_FAIL;
    pv->u.v.p = (LPWSTR *)al(((SIZE_T)n + 1) * sizeof(LPWSTR)); if (!pv->u.v.p) return E_OUTOFMEMORY;
    for (i = 0; i < n; i++) {
        k = s[i] ? (ULONG)lstrlenW(s[i]) + 1 : 1; pv->u.v.p[i] = (LPWSTR)al(k * sizeof(WCHAR));
        if (!pv->u.v.p[i]) { while (i) fr(pv->u.v.p[--i]); fr(pv->u.v.p); memset(pv, 0, sizeof *pv); return E_OUTOFMEMORY; }
        if (s[i]) memcpy(pv->u.v.p[i], s[i], k * sizeof(WCHAR)); else pv->u.v.p[i][0] = 0;
    }
    pv->vt = VT_VECTOR | VT_LPWSTR; pv->u.v.n = n;
    return S_OK;
}
REXAPI LPCWSTR WINAPI rex_PropVariantToStringWithDefault(const PV223 *pv, LPCWSTR def)
{
    typedef LPCWSTR (WINAPI *P)(const PV223 *, LPCWSTR); H223(P, "PROPSYS.DLL", "PropVariantToStringWithDefault");
    if (f) return f(pv, def);
    if (!pv) return def;
    if (pv->vt == VT_LPWSTR || pv->vt == VT_BSTR) return pv->u.s ? pv->u.s : L"";
    return def;
}
HRESULT WINAPI rex_CreateDXGIFactory1(REFIID r, void **o);                   /* shimapi9.c */
REXAPI HRESULT WINAPI rex_CreateDXGIFactory2(UINT flags, REFIID r, void **o)
{
    typedef HRESULT (WINAPI *P)(UINT, REFIID, void **); typedef HRESULT (WINAPI *P1)(REFIID, void **); H223(P, "DXGI.DLL", "CreateDXGIFactory2"); P1 g;
    if (f) return f(flags, r, o);
    if (o) *o = NULL;
    if (flags & ~1U) return (HRESULT)0x887A0001L;                            /* DXGI_ERROR_INVALID_CALL */
    g = (P1)rexl_proc("DXGI.DLL", "CreateDXGIFactory1");
    return g ? g(r, o) : rex_CreateDXGIFactory1(r, o);
}
/* the debug layer is an extra package on every Windows */
REXAPI HRESULT WINAPI rex_DXGIGetDebugInterface1(UINT flags, REFIID r, void **o)
{
    typedef HRESULT (WINAPI *P)(UINT, REFIID, void **); H223(P, "DXGI.DLL", "DXGIGetDebugInterface1");
    if (f) return f(flags, r, o);
    if (o) *o = NULL;
    return (HRESULT)0x887A002DL;                                             /* DXGI_ERROR_SDK_COMPONENT_MISSING */
}
/* the process at the other end of a call on this machine */
REXAPI LONG WINAPI rex_I_RpcOpenClientProcess(PVOID binding, DWORD access, PVOID *proc)
{
    typedef LONG (WINAPI *P)(PVOID, DWORD, PVOID *); typedef LONG (WINAPI *PI)(PVOID, DWORD *); H223(P, "RPCRT4.DLL", "I_RpcOpenClientProcess"); PI q; DWORD pid = 0; LONG r; HANDLE h;
    HANDLE WINAPI rex_OpenProcess(DWORD, BOOL, DWORD);
    if (f) return f(binding, access, proc);
    if (!proc) return 87;
    *proc = NULL;
    q = (PI)rexl_proc("RPCRT4.DLL", "I_RpcBindingInqLocalClientPID"); if (!q) return 1764;                      /* RPC_S_CANNOT_SUPPORT */
    r = q(binding, &pid); if (r) return r;
    h = rex_OpenProcess(access, FALSE, rexpid_flip(pid)); if (!h) return (LONG)GetLastError();
    *proc = h;
    return 0;
}
/* no client of UI Automation can be there: the core that would carry its questions is not */
#define A223(name, params, args, first) \
    REXAPI HRESULT WINAPI rex_##name params { typedef HRESULT (WINAPI *P) params; H223(P, "UIAUTOMATIONCORE.DLL", #name); if (f) return f args; return first ? S_OK : E_INVALIDARG; }
REXAPI BOOL WINAPI rex_UiaClientsAreListening(void) { typedef BOOL (WINAPI *P)(void); H223(P, "UIAUTOMATIONCORE.DLL", "UiaClientsAreListening"); return f ? f() : FALSE; }
A223(UiaDisconnectProvider, (PVOID p), (p), p)
A223(UiaDisconnectAllProviders, (void), (), 1)
A223(UiaRaiseNotificationEvent, (PVOID p, int kind, int proc, LPCWSTR text, LPCWSTR id), (p, kind, proc, text, id), p)
A223(UiaRaiseTextEditTextChangedEvent, (PVOID p, int type, PVOID arr), (p, type, arr), p)
A223(UiaRaiseChangesEvent, (PVOID p, int n, PVOID c), (p, n, c), p)
A223(UiaRaiseAsyncContentLoadedEvent, (PVOID p, int st, double pc), (p, st, pc), p)

/* ======================================================================== */
/*  Memory                                                                  */
/* ======================================================================== */
HANDLE WINAPI rex_CreateFileMappingW(HANDLE f, LPSECURITY_ATTRIBUTES sa, DWORD prot, DWORD hi, DWORD lo, LPCWSTR n);      /* shimapi96.c: names with "Local\" */
HANDLE WINAPI rex_CreateFileMappingA(HANDLE f, LPSECURITY_ATTRIBUTES sa, DWORD prot, DWORD hi, DWORD lo, LPCSTR n);
HANDLE WINAPI rex_OpenFileMappingW(DWORD acc, BOOL inh, LPCWSTR n);
#define X223(p) ((p) & 0xF0)                                                 /* PAGE_EXECUTE...: not for the "FromApp" functions */
REXAPI HANDLE WINAPI rex_CreateFileMappingFromApp(HANDLE file, LPSECURITY_ATTRIBUTES sa, ULONG prot, ULONGLONG max, LPCWSTR name)
{
    typedef HANDLE (WINAPI *P)(HANDLE, LPSECURITY_ATTRIBUTES, ULONG, ULONGLONG, LPCWSTR); H223(P, "KERNEL32.DLL", "CreateFileMappingFromApp");
    if (f) return f(file, sa, prot, max, name);
    if (X223(prot)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return rex_CreateFileMappingW(file, sa, prot, (DWORD)(max >> 32), (DWORD)max, name);
}
REXAPI PVOID WINAPI rex_MapViewOfFileFromApp(HANDLE m, ULONG acc, ULONGLONG off, SIZE_T n)
{
    typedef PVOID (WINAPI *P)(HANDLE, ULONG, ULONGLONG, SIZE_T); H223(P, "KERNEL32.DLL", "MapViewOfFileFromApp");
    if (f) return f(m, acc, off, n);
    if (acc & 0x20) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }  /* FILE_MAP_EXECUTE */
    return MapViewOfFile(m, acc, (DWORD)(off >> 32), (DWORD)off, n);
}
REXAPI HANDLE WINAPI rex_OpenFileMappingFromApp(ULONG acc, BOOL inh, LPCWSTR name)
{ typedef HANDLE (WINAPI *P)(ULONG, BOOL, LPCWSTR); H223(P, "KERNEL32.DLL", "OpenFileMappingFromApp"); return f ? f(acc, inh, name) : rex_OpenFileMappingW(acc, inh, name); }
REXAPI PVOID WINAPI rex_VirtualAllocFromApp(PVOID at, SIZE_T n, ULONG type, ULONG prot)
{
    typedef PVOID (WINAPI *P)(PVOID, SIZE_T, ULONG, ULONG); H223(P, "KERNEL32.DLL", "VirtualAllocFromApp");
    if (f) return f(at, n, type, prot);
    if (X223(prot)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return VirtualAlloc(at, n, type, prot);
}
REXAPI BOOL WINAPI rex_VirtualProtectFromApp(PVOID at, SIZE_T n, ULONG prot, ULONG *old)
{
    typedef BOOL (WINAPI *P)(PVOID, SIZE_T, ULONG, ULONG *); H223(P, "KERNEL32.DLL", "VirtualProtectFromApp"); DWORD o = 0; BOOL r;
    if (f) return f(at, n, prot, old);
    if (!old) return no223(ERROR_NOACCESS);
    r = VirtualProtect(at, n, prot, &o); if (r) *old = o;
    return r;
}
/* (one node, number 0) */
REXAPI HANDLE WINAPI rex_CreateFileMappingNumaW(HANDLE file, LPSECURITY_ATTRIBUTES sa, DWORD prot, DWORD hi, DWORD lo, LPCWSTR name, DWORD node)
{
    typedef HANDLE (WINAPI *P)(HANDLE, LPSECURITY_ATTRIBUTES, DWORD, DWORD, DWORD, LPCWSTR, DWORD); H223(P, "KERNEL32.DLL", "CreateFileMappingNumaW");
    if (f) return f(file, sa, prot, hi, lo, name, node);
    if (node && node != 0xFFFFFFFFUL) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return rex_CreateFileMappingW(file, sa, prot, hi, lo, name);
}
REXAPI HANDLE WINAPI rex_CreateFileMappingNumaA(HANDLE file, LPSECURITY_ATTRIBUTES sa, DWORD prot, DWORD hi, DWORD lo, LPCSTR name, DWORD node)
{
    typedef HANDLE (WINAPI *P)(HANDLE, LPSECURITY_ATTRIBUTES, DWORD, DWORD, DWORD, LPCSTR, DWORD); H223(P, "KERNEL32.DLL", "CreateFileMappingNumaA");
    if (f) return f(file, sa, prot, hi, lo, name, node);
    if (node && node != 0xFFFFFFFFUL) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return rex_CreateFileMappingA(file, sa, prot, hi, lo, name);
}
typedef struct { ULONGLONG type, v; } EXT223;                                /* MEM_EXTENDED_PARAMETER: 1 address requirements, 2 NUMA node, 3 partition, 4 user physical handle, 5 attributes */
REXAPI HANDLE WINAPI rex_CreateFileMapping2(HANDLE file, LPSECURITY_ATTRIBUTES sa, ULONG acc, ULONG prot, ULONG attr, ULONGLONG max, LPCWSTR name, EXT223 *x, ULONG n)
{
    typedef HANDLE (WINAPI *P)(HANDLE, LPSECURITY_ATTRIBUTES, ULONG, ULONG, ULONG, ULONGLONG, LPCWSTR, EXT223 *, ULONG); H223(P, "KERNEL32.DLL", "CreateFileMapping2"); ULONG i; HANDLE h, c;
    if (f) return f(file, sa, acc, prot, attr, max, name, x, n);
    for (i = 0; i < n; i++) if (!x || (x[i].type & 0xFF) != 2 || (DWORD)x[i].v) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    h = rex_CreateFileMappingW(file, sa, prot | (attr & 0xFF800000UL), (DWORD)(max >> 32), (DWORD)max, name);
    if (h && acc && (acc & 0xF001F) != 0xF001F && GetLastError() != ERROR_ALREADY_EXISTS) {                       /* fewer rights than all */
        if (DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &c, acc, sa && sa->bInheritHandle, 0)) { CloseHandle(h); h = c; SetLastError(0); }
    }
    return h;
}
REXAPI BOOL WINAPI rex_IsEnclaveTypeSupported(DWORD type) { typedef BOOL (WINAPI *P)(DWORD); H223(P, "KERNEL32.DLL", "IsEnclaveTypeSupported"); return f ? f(type) : no223(ERROR_NOT_SUPPORTED); }
