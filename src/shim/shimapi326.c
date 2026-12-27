/*
 * shimapi326.c - RetroExtender shim, batch 326: a program is told when a disk or stick comes or goes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   user32  RegisterDeviceNotificationA/W UnregisterDeviceNotification
 *
 * Windows 95, 98, ME and 2000 send WM_DEVICECHANGE to every window when a drive
 * comes or goes, and from Windows 98 on to the windows that have asked for a
 * class of interfaces.  Windows NT 3.x and 4.0 send nothing.  Here a thread of
 * the program looks once a second whether the drive letters or the USB driver's
 * count of changes are others than before - two calls that touch no disk - and
 * only then looks round (dv_scan, shimapi320.c).  It sends, in Windows' order:
 *
 *   DBT_DEVICEARRIVAL / DBT_DEVICEREMOVECOMPLETE with the interface's name, to
 *       windows that have registered for its class (or for all of them)
 *   DBT_DEVNODES_CHANGED to the program's top-level windows
 *   the same two with the drive letters (DEV_BROADCAST_VOLUME) to the program's
 *       top-level windows; Windows 9x does this one itself, on NT 4.0 the USB
 *       driver's helper program does (BroadcastSystemMessage)
 *
 * The thread begins when the program registers, or asks SETUPAPI for a list of
 * disks, volumes or USB devices (Rufus registers nothing and waits for the
 * messages every window gets).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

#ifndef REXAPI
#define REXAPI
#endif
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
DWORD rexsh_usb_changes(void);                                                         /* shimapi323.c */
#define WM_DEVCHG326 0x0219
#define ARRIVAL326 0x8000
#define GONE326 0x8004
#define NODES326 0x0007
#define MAGIC326 0x44584552UL
typedef struct REG326 { DWORD magic; HWND w; GUID g; int all, wide; struct REG326 *next; } REG326;
static REG326 *g_reg; static CRITICAL_SECTION g_cs326; static long volatile g_csi326, g_run326;

static int old326(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) ? 2 : LOBYTE(LOWORD(v)) < 5; }        /* 1 Windows NT before 2000, 2 Windows 9x */
static const GUID KINDS326[6] = {
    { 0xa5dcbf10, 0x6530, 0x11d2, { 0x90, 0x1f, 0x00, 0xc0, 0x4f, 0xb9, 0x51, 0xed } }, { 0xf18a0e88, 0xc30c, 0x11d0, { 0x88, 0x15, 0x00, 0xa0, 0xc9, 0x06, 0xbe, 0xd8 } },
    { 0x53f56307, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } }, { 0x53f56308, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } },
    { 0x53f56311, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } }, { 0x53f5630d, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } } };

static void toregistered326(WPARAM what, const GUID *g, const char *path)              /* DEV_BROADCAST_DEVICEINTERFACE */
{
    REG326 *r; HWND to[32]; int wide[32], n = 0, i, L = lstrlenA(path); BYTE b[28 + 330 * 2];
    EnterCriticalSection(&g_cs326); for (r = g_reg; r && n < 32; r = r->next) if (r->all || !memcmp(&r->g, g, sizeof(GUID))) { to[n] = r->w; wide[n++] = r->wide; } LeaveCriticalSection(&g_cs326);
    for (i = 0; i < n; i++) {
        memset(b, 0, sizeof b); ((DWORD *)b)[1] = 5; memcpy(b + 12, g, sizeof(GUID));
        if (wide[i]) { MultiByteToWideChar(CP_ACP, 0, path, -1, (LPWSTR)(b + 28), 330); ((DWORD *)b)[0] = 28 + ((DWORD)L + 1) * 2; } else { lstrcpyA((char *)b + 28, path); ((DWORD *)b)[0] = 28 + (DWORD)L + 1; }
        if (IsWindow(to[i])) SendMessageA(to[i], WM_DEVCHG326, what, (LPARAM)b);
    }
}
typedef struct { HWND w[64]; int n; } TOP326;
static BOOL CALLBACK top326(HWND w, LPARAM l) { TOP326 *t = (TOP326 *)l; DWORD p = 0; GetWindowThreadProcessId(w, &p); if (p == GetCurrentProcessId() && t->n < 64) t->w[t->n++] = w; return TRUE; }
static void toall326(WPARAM what, void *b)
{ TOP326 t; int i; t.n = 0; EnumWindows((WNDENUMPROC)top326, (LPARAM)&t); for (i = 0; i < t.n; i++) if (IsWindow(t.w[i])) SendMessageA(t.w[i], WM_DEVCHG326, what, (LPARAM)b); }
static void letters326(DWORD was, DWORD is)
{
    struct { DWORD size, type, res, units; WORD flags, pad; } v; DWORD d; int k;
    for (k = 0; k < 2; k++) if ((d = k ? is & ~was : was & ~is) != 0) { memset(&v, 0, sizeof v); v.size = 18; v.type = 2; v.units = d; v.size = sizeof v; toall326(k ? ARRIVAL326 : GONE326, &v); }
}
static DWORD WINAPI watch326(LPVOID x)
{
    enum { MAXN = 512 }; static BYTE had[MAXN]; static char (*path)[330]; DWORD l0, c0, l, c; int i, k, n, os = old326(), later = 0; GUID g; char p[330];
    (void)x;
    path = (char (*)[330])HeapAlloc(GetProcessHeap(), 0, 64 * 330); if (!path) return 0;
    l0 = GetLogicalDrives(); c0 = rexsh_usb_changes();
    dv_fresh(500); dv_lock(); for (i = 0; i < dv_count() && i < MAXN; i++) had[i] = dv_node(i) != NULL; dv_unlock();
    for (;;) {
        Sleep(1000);
        l = GetLogicalDrives(); c = rexsh_usb_changes();
        if (l == l0 && c == c0 && !later) continue;
        later = later ? later - 1 : c != c0 ? 2 : 0;                                   /* (a stick just put in: its volume and letter come a moment after it) */
        rexsh_trace("devices: a change (drive letters, USB)", NULL, l, c);
        dv_scan();
        for (k = 0; k < 6; k++) for (n = 0; n < 2; n++) {                              /* what is gone, then what has come */
            int m = 0, j; g = KINDS326[k];
            dv_lock();
            for (i = 0; i < dv_count() && i < MAXN && m < 64; i++) {
                DVNODE *d = dv_any(i); int here = d->here;
                if (n == (here != 0) && here != had[i]) { d->here = 1; if (dv_ifget(i, &g, p)) lstrcpyA(path[m++], p); d->here = here; }
            }
            dv_unlock();
            for (j = 0; j < m; j++) toregistered326(n ? ARRIVAL326 : GONE326, &g, path[j]);
        }
        dv_lock(); for (n = i = 0; i < dv_count() && i < MAXN; i++) { k = dv_node(i) != NULL; n |= k != had[i]; had[i] = (BYTE)k; } dv_unlock();
        if (n && os == 1) toall326(NODES326, NULL);
        if (l != l0 && os == 1 && LOBYTE(LOWORD(GetVersion())) == 3) letters326(l0, l);
        l0 = l; c0 = c;
    }
}
void rexsh_watch_disks(void)
{
    HANDLE t; DWORD id;
    if (!old326() || g_run326 || rexl_cas(&g_run326, 1, 0) != 0) return;
    rexl_cs_once_(&g_csi326, &g_cs326);
    t = CreateThread(NULL, 0, watch326, NULL, 0, &id); if (t) { SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(t); }
}

static HANDLE register326(HANDLE w, const DWORD *f, DWORD fl, int wide)
{
    REG326 *r;
    if (!w || (!f && !(fl & 4))) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (f && (f[0] < 12 || f[1] == 2)) { SetLastError(ERROR_INVALID_DATA); return NULL; }                                    /* volumes: every window hears of them without asking */
    if (!(fl & 1) && !IsWindow((HWND)w)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    rexl_cs_once_(&g_csi326, &g_cs326);
    r = (REG326 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r); if (!r) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    r->magic = MAGIC326; r->wide = wide; r->all = (fl & 4) != 0; r->w = fl & 1 ? NULL : (HWND)w;                              /* (a service's handle: its control function of Windows 2000 does not exist here) */
    if (f && f[1] == 5 && f[0] >= 28) r->g = *(const GUID *)(f + 3); else if (!r->all) r->w = NULL;                            /* (a file's or a port's handle: nothing is known about it here) */
    EnterCriticalSection(&g_cs326); r->next = g_reg; g_reg = r; LeaveCriticalSection(&g_cs326);
    rexsh_watch_disks();
    return (HANDLE)r;
}
#define U326(P, n) P f = (P)rexl_proc("USER32.DLL", n)
REXAPI HANDLE WINAPI rex_RegisterDeviceNotificationW(HANDLE w, LPVOID flt, DWORD fl) { typedef HANDLE (WINAPI *P)(HANDLE, LPVOID, DWORD); U326(P, "RegisterDeviceNotificationW"); if (f && !(GetVersion() & 0x80000000UL)) return f(w, flt, fl); return register326(w, (const DWORD *)flt, fl, 1); }
REXAPI HANDLE WINAPI rex_RegisterDeviceNotificationA(HANDLE w, LPVOID flt, DWORD fl) { typedef HANDLE (WINAPI *P)(HANDLE, LPVOID, DWORD); U326(P, "RegisterDeviceNotificationA"); return f ? f(w, flt, fl) : register326(w, (const DWORD *)flt, fl, 0); }
REXAPI BOOL WINAPI rex_UnregisterDeviceNotification(HANDLE n)
{
    typedef BOOL (WINAPI *P)(HANDLE); U326(P, "UnregisterDeviceNotification"); REG326 **q, *r = (REG326 *)n;
    if (r && !IsBadReadPtr(r, sizeof *r) && r->magic == MAGIC326 && g_csi326 == 2) {
        EnterCriticalSection(&g_cs326); for (q = &g_reg; *q && *q != r; q = &(*q)->next) ; if (*q) *q = r->next; LeaveCriticalSection(&g_cs326);
        r->magic = 0; HeapFree(GetProcessHeap(), 0, r);
        return TRUE;
    }
    if (f) return f(n);
    SetLastError(ERROR_INVALID_HANDLE);
    return FALSE;
}
