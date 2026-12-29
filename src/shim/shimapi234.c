/*
 * shimapi234.c - RetroExtender shim, batch 234: functions that only failed, or only said "yes", before
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   advapi32  QueryServiceStatusEx (Windows 2000)
 *   user32    GetComboBoxInfo GetScrollBarInfo (Windows 98 / NT 4.0 SP6)
 *             GetMenuDefaultItem SetMenuDefaultItem (Windows NT 3.5; what is set is remembered)
 *   kernel32  SetThreadStackGuarantee: the bytes are really kept for a stack overflow's handler
 *             AreFileApisANSI SetFileApisToOEM: the one knows of the other
 *   psapi     QueryWorkingSet QueryWorkingSetEx (K32...)
 *   shlwapi   PathUnExpandEnvStringsA/W
 *
 * tools: lst of the corpus - these were "there" for the counts, and 8 to 46 of
 * 114 programs are bound to them.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#ifndef REXAPI
#define REXAPI
#endif
static BOOL no234(DWORD e) { SetLastError(e); return FALSE; }
static int nine234(void) { return (GetVersion() & 0x80000000UL) != 0; }
#define U234(P, n) P f = (P)rexl_proc("USER32.DLL", n)
#define K234(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)

/* ======================================================================== */
/*  Services                                                                */
/* ======================================================================== */
/* SERVICE_STATUS_PROCESS: the state every Windows NT tells, and the process.
 * The old service manager does not say which one that is: it is told when the
 * service has a program of its own and exactly one process runs it, else 0. */
typedef struct { SERVICE_STATUS st; DWORD pid, fl; } SSP234;
typedef struct { DWORD cb, usage, pid; ULONG_PTR heap; DWORD mod, threads, parent; LONG prio; DWORD fl; char exe[MAX_PATH]; } PE234;
HANDLE WINAPI rex_CreateToolhelp32Snapshot(DWORD fl, DWORD pid); BOOL WINAPI rex_Process32First(HANDLE h, LPVOID pe); BOOL WINAPI rex_Process32Next(HANDLE h, LPVOID pe);
static DWORD process234(SC_HANDLE h)
{
    BYTE b[4096]; QUERY_SERVICE_CONFIGA *q = (QUERY_SERVICE_CONFIGA *)b; DWORD x, hit = 0; char *p, *e, *s, end; HANDLE t; PE234 pe; int n = 0;
    if (!QueryServiceConfigA(h, q, sizeof b, &x) || !(q->dwServiceType & SERVICE_WIN32_OWN_PROCESS) || !q->lpBinaryPathName) return 0;
    p = q->lpBinaryPathName; end = ' '; if (*p == '"') { p++; end = '"'; }
    for (e = p; *e && *e != end; e++) ;
    *e = 0; for (s = e; s > p && s[-1] != '\\' && s[-1] != '/'; s--) ;
    if (!*s) return 0;
    t = rex_CreateToolhelp32Snapshot(2 /* TH32CS_SNAPPROCESS */, 0); if (t == INVALID_HANDLE_VALUE) return 0;
    pe.cb = sizeof pe;
    if (rex_Process32First(t, &pe)) do {
        char *a = pe.exe, *c; int k = lstrlenA(s);
        for (c = a; *c; c++) if (*c == '\\' || *c == '/') a = c + 1;
        if (!rexl_strnicmp(a, s, k) && (!a[k] || (!rexl_strnicmp(a + k, ".exe", 5)))) { n++; hit = pe.pid; }
        pe.cb = sizeof pe;
    } while (rex_Process32Next(t, &pe));
    CloseHandle(t);
    return n == 1 ? hit : 0;
}
int rexsh_rpcss_state(SC_HANDLE h, SERVICE_STATUS *s);         /* shimapi360.c */
REXAPI BOOL WINAPI rex_QueryServiceStatusEx(SC_HANDLE h, int lv, LPBYTE b, DWORD n, LPDWORD need)
{
    typedef BOOL (WINAPI *P)(SC_HANDLE, int, LPBYTE, DWORD, LPDWORD); P f = (P)rexl_proc("ADVAPI32.DLL", "QueryServiceStatusEx"); SSP234 *s = (SSP234 *)b; SERVICE_STATUS st;
    if (f) return f(h, lv, b, n, need);
    if (nine234() && !rexsh_rpcss_state(h, &st)) return no234(ERROR_CALL_NOT_IMPLEMENTED);       /* (the one service there: RetroExtender's RpcSs) */
    if (lv != 0) return no234(ERROR_INVALID_LEVEL);
    if (!need || (n && !b)) return no234(ERROR_INVALID_ADDRESS);
    if (!rexsh_rpcss_state(h, &st) && !QueryServiceStatus(h, &st)) return FALSE;
    *need = sizeof *s; if (n < sizeof *s) return no234(ERROR_INSUFFICIENT_BUFFER);
    s->st = st; s->fl = 0; s->pid = st.dwCurrentState == SERVICE_STOPPED || nine234() ? 0 : process234(h);
    return TRUE;
}

/* ======================================================================== */
/*  Controls                                                                */
/* ======================================================================== */
static int cls234(HWND w, const char *n) { char c[32]; c[0] = 0; GetClassNameA(w, c, sizeof c); return !lstrcmpiA(c, n); }
typedef struct { DWORD cb; RECT item, button; DWORD st; HWND combo, edit, list; } CBI234;
typedef struct { HWND combo, own, same, any, all[32]; int n; RECT r; } FL234;
static BOOL CALLBACK list234(HWND w, LPARAM l)
{
    FL234 *f = (FL234 *)l; RECT r;
    if (!cls234(w, "ComboLBox")) return TRUE;
    if (f->n < 32) f->all[f->n] = w; f->n++; f->any = w; if (GetWindow(w, GW_OWNER) == f->combo || GetParent(w) == f->combo) f->own = w;
    if (GetWindowRect(w, &r) && EqualRect(&r, &f->r)) f->same = w;
    return TRUE;
}
/* NT 3.1's lists know nothing of their combo box: no owner, the desktop for a
 * parent, and until they are shown for the first time a place counted from the
 * box; what the box knows of its list lies in the server's memory (measured:
 * the window's own words read 0).  But what is said to the box about its
 * entries goes on to the list: it is given another language for a moment, and
 * the list whose language changes with it is the one.  Nothing is drawn. */
static HWND kept234(HWND h, const FL234 *f)
{
    LRESULT was[32], old = SendMessageA(h, CB_GETLOCALE, 0, 0), l; int k, n = f->n < 32 ? f->n : 32; HWND w = NULL; LCID other = LOWORD(old) == 0x409 ? 0x407 : 0x409;
    if (!n || old == 0 || old == CB_ERR) return NULL;
    for (k = 0; k < n; k++) was[k] = SendMessageA(f->all[k], LB_GETLOCALE, 0, 0);
    l = SendMessageA(h, CB_SETLOCALE, (WPARAM)other, 0); if (l == CB_ERR) return NULL;
    for (k = 0; k < n && !w; k++) if (SendMessageA(f->all[k], LB_GETLOCALE, 0, 0) != was[k]) w = f->all[k];
    SendMessageA(h, CB_SETLOCALE, (WPARAM)old, 0);
    return w;
}
REXAPI BOOL WINAPI rex_GetComboBoxInfo(HWND h, CBI234 *o)
{
    typedef BOOL (WINAPI *P)(HWND, CBI234 *); U234(P, "GetComboBoxInfo"); LONG style; HWND c; RECT r; int cx = GetSystemMetrics(SM_CXVSCROLL), kind; FL234 fl;
    if (f) return f(h, o);
    if (!IsWindow(h)) return no234(ERROR_INVALID_WINDOW_HANDLE);
    if (!o || o->cb != sizeof *o) return no234(ERROR_INVALID_PARAMETER);
    style = GetWindowLongA(h, GWL_STYLE); kind = (int)(style & 3); GetClientRect(h, &r);
    o->combo = h; o->edit = NULL; o->list = NULL;
    for (c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) { if (cls234(c, "Edit")) o->edit = c; else if (cls234(c, "ComboLBox") || cls234(c, "ListBox")) o->list = c; }
    if (!o->list) {      /* it lies on the desktop: this one's by its owner, or by the place the control names */
        DWORD tid = GetWindowThreadProcessId(h, NULL);
        memset(&fl, 0, sizeof fl); fl.combo = h; SendMessageA(h, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&fl.r);
        for (c = GetWindow(GetDesktopWindow(), GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) if (GetWindowThreadProcessId(c, NULL) == tid) list234(c, (LPARAM)&fl);         /* (a child of the desktop, not a top-level window: EnumThreadWindows leaves it out on NT 3.1) */
        o->list = kept234(h, &fl); if (!o->list) o->list = fl.own ? fl.own : fl.same ? fl.same : fl.n == 1 ? fl.any : NULL;
    }
    if (o->edit) { GetWindowRect(o->edit, &o->item); MapWindowPoints(NULL, h, (POINT *)&o->item, 2); }
    else { o->item = r; o->item.right -= cx; InflateRect(&o->item, -1, -1); if (kind == CBS_DROPDOWNLIST) o->edit = h; }
    if (kind == CBS_SIMPLE) { SetRectEmpty(&o->button); o->st = 0x8000 /* STATE_SYSTEM_INVISIBLE */; }
    else { o->button = r; o->button.left = r.right - cx; if (kind == CBS_DROPDOWN && o->edit && o->item.right < o->button.left) o->button.left = o->item.right;      /* NT 3.x leaves a gap between the field and the arrow: it is the button's, or a program makes the box too narrow for its text */
        o->st = SendMessageA(h, CB_GETDROPPEDSTATE, 0, 0) ? 8 /* STATE_SYSTEM_PRESSED */ : 0; }
    return TRUE;
}
typedef struct { DWORD cb; RECT rc; int line, top, bottom, res; DWORD st[6]; } SBI234;
typedef struct { UINT cb, mask; int min, max; UINT page; int pos, track; } SI234;
BOOL WINAPI rex_GetScrollInfo(HWND h, int bar, SI234 *si);
REXAPI BOOL WINAPI rex_GetScrollBarInfo(HWND h, LONG id, SBI234 *o)
{
    typedef BOOL (WINAPI *P)(HWND, LONG, SBI234 *); U234(P, "GetScrollBarInfo"); LONG style; int bar, vert, there = 1, len, range, track, i; RECT c; SI234 si;
    if (f) return f(h, id, o);
    if (!IsWindow(h)) return no234(ERROR_INVALID_WINDOW_HANDLE);
    if (!o || o->cb != sizeof *o || (id != -4 && id != -5 && id != -6)) return no234(ERROR_INVALID_PARAMETER);      /* OBJID_CLIENT, OBJID_VSCROLL, OBJID_HSCROLL */
    style = GetWindowLongA(h, GWL_STYLE); bar = id == -4 ? SB_CTL : id == -5 ? SB_VERT : SB_HORZ;
    if (bar == SB_CTL) { if (!cls234(h, "ScrollBar")) return no234(ERROR_INVALID_PARAMETER); vert = (style & SBS_VERT) != 0; GetWindowRect(h, &o->rc); }
    else {
        vert = bar == SB_VERT; there = (style & (vert ? WS_VSCROLL : WS_HSCROLL)) != 0; GetClientRect(h, &c); MapWindowPoints(h, NULL, (POINT *)&c, 2);
        if (vert) { c.left = c.right; c.right += GetSystemMetrics(SM_CXVSCROLL); } else { c.top = c.bottom; c.bottom += GetSystemMetrics(SM_CYHSCROLL); }
        if (!there) SetRectEmpty(&c);
        o->rc = c;
    }
    len = vert ? o->rc.bottom - o->rc.top : o->rc.right - o->rc.left; o->line = GetSystemMetrics(vert ? SM_CYVSCROLL : SM_CXHSCROLL); if (2 * o->line > len) o->line = len / 2;
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.mask = 7; rex_GetScrollInfo(h, bar, &si);
    range = si.max - si.min - (si.page ? (int)si.page - 1 : 0); i = GetSystemMetrics(vert ? SM_CYVTHUMB : SM_CXHTHUMB); track = len - 2 * o->line - i;
    o->top = o->bottom = 0; o->res = 0;
    if (there && range > 0 && track > 0) { o->top = o->line + MulDiv(track, si.pos - si.min, range); o->bottom = o->top + i; }
    o->st[0] = !there ? 0x8000 : range <= 0 ? 1 /* STATE_SYSTEM_UNAVAILABLE */ : 0; for (i = 1; i < 6; i++) o->st[i] = o->st[0];
    return TRUE;
}

/* The default item of a menu.  Before Windows NT 3.5 a menu has none (it is
 * drawn like the others); what a program sets is remembered, for those that
 * ask and then send its command themselves on a double click. */
static struct { HMENU h; UINT id; } g_md234[64]; static int g_mdn234;
static UINT key234(HMENU h, int pos) { HMENU s = GetSubMenu(h, pos); return s ? (UINT)(UINT_PTR)s : GetMenuItemID(h, pos); }
static int pos234(HMENU h, UINT id) { int i, n = GetMenuItemCount(h); for (i = 0; i < n; i++) if (key234(h, i) == id) return i; return -1; }
REXAPI BOOL WINAPI rex_SetMenuDefaultItem(HMENU h, UINT item, UINT bypos)
{
    typedef BOOL (WINAPI *P)(HMENU, UINT, UINT); U234(P, "SetMenuDefaultItem"); int i, p = -1;
    if (f) return f(h, item, bypos);
    if (!IsMenu(h)) return no234(1401 /* ERROR_INVALID_MENU_HANDLE */);
    if (item != (UINT)-1) { p = bypos ? ((int)item < GetMenuItemCount(h) ? (int)item : -1) : pos234(h, item); if (p < 0) return no234(1456 /* ERROR_MENU_ITEM_NOT_FOUND */); }
    for (i = 0; i < 64 && g_md234[i].h != h; i++) ;
    if (p < 0) { if (i < 64) g_md234[i].h = NULL; return TRUE; }
    if (i == 64) { for (i = 0; i < 64 && g_md234[i].h && IsMenu(g_md234[i].h); i++) ; if (i == 64) i = g_mdn234++ & 63; }
    g_md234[i].h = h; g_md234[i].id = key234(h, p);
    return TRUE;
}
REXAPI UINT WINAPI rex_GetMenuDefaultItem(HMENU h, UINT bypos, UINT fl)
{
    typedef UINT (WINAPI *P)(HMENU, UINT, UINT); U234(P, "GetMenuDefaultItem"); int i, p; HMENU s; UINT r;
    if (f) return f(h, bypos, fl);
    if (!IsMenu(h)) { SetLastError(1401); return (UINT)-1; }
    for (i = 0; i < 64 && g_md234[i].h != h; i++) ;
    p = i < 64 ? pos234(h, g_md234[i].id) : -1; if (p < 0) { SetLastError(1456); return (UINT)-1; }
    if (!(fl & 1 /* GMDI_USEDISABLED */) && (GetMenuState(h, (UINT)p, MF_BYPOSITION) & (MF_GRAYED | MF_DISABLED)) && !GetSubMenu(h, p)) { SetLastError(1456); return (UINT)-1; }
    if ((fl & 2 /* GMDI_GOINTOPOPUPS */) && (s = GetSubMenu(h, p)) != NULL) { r = rex_GetMenuDefaultItem(s, bypos, fl); if (r != (UINT)-1) return r; }
    return bypos ? (UINT)p : key234(h, p);
}

/* ======================================================================== */
/*  Stack for the handler of a stack overflow                               */
/* ======================================================================== */
/* The kernel moves the guard page down as a stack grows and raises
 * STATUS_STACK_OVERFLOW when it meets the lower end, which it finds in the
 * thread's block (DeallocationStack).  Told that this end lies higher, it
 * raises the exception earlier, and the pages below it - given memory here
 * beforehand - are the handler's: that is the guarantee, as the kernels from
 * Windows XP x64 on keep it.  When the thread ends the block gets the true
 * address back, KERNEL32 frees the stack by it.  (The field is looked for: the
 * one word of the block that holds the start of the stack's allocation.) */
#if !defined(_WIN64) && defined(__WATCOMC__)
BYTE *teb234(void);
#pragma aux teb234 = "mov eax, fs:[18h]" value [eax] modify exact [eax];
typedef struct SG234 { struct SG234 *next; DWORD tid; BYTE *base; DWORD kept; int at; } SG234;
static SG234 *g_sg234; static CRITICAL_SECTION g_cs234; static LONG g_i234;
static SG234 *mine234(void)
{
    SG234 *s; DWORD me = GetCurrentThreadId();
    rexl_cs_once(&g_i234, &g_cs234); EnterCriticalSection(&g_cs234);
    for (s = g_sg234; s && s->tid != me; s = s->next) ;
    LeaveCriticalSection(&g_cs234);
    return s;
}
void rexsh_stack_thread(void)                                                         /* DllMain: a thread ends */
{
    SG234 **p, *s; BYTE **at; DWORD me = GetCurrentThreadId();
    if (!g_sg234) return;
    EnterCriticalSection(&g_cs234);
    for (p = &g_sg234; (s = *p) != NULL; p = &s->next) if (s->tid == me) { *p = s->next; at = (BYTE **)(teb234() + s->at); if (*at > s->base && *at < (BYTE *)&p && (BYTE *)&p - s->base < *(BYTE **)(teb234() + 4) - s->base) *at = s->base; HeapFree(GetProcessHeap(), 0, s); break; }
    LeaveCriticalSection(&g_cs234);
}
static void rexsh_stack_forget(void)
{
    SG234 **p, *s; DWORD me = GetCurrentThreadId();
    EnterCriticalSection(&g_cs234);
    for (p = &g_sg234; (s = *p) != NULL; p = &s->next) if (s->tid == me) { *p = s->next; HeapFree(GetProcessHeap(), 0, s); break; }
    LeaveCriticalSection(&g_cs234);
}
static BOOL keep234(PULONG sz)
{
    MEMORY_BASIC_INFORMATION mi; SYSTEM_INFO si; SG234 *s = mine234(); BYTE *teb = teb234(), *limit; DWORD want, i, at = 0, hits = 0, was, have;
    if (!sz) return no234(ERROR_INVALID_PARAMETER);
    if (!VirtualQuery(&mi, &mi, sizeof mi)) return FALSE;
    if (s && s->base != (BYTE *)mi.AllocationBase) { rexsh_stack_forget(); s = NULL; }    /* of a thread that was ended from outside: its number is used again */
    was = s ? s->kept : 0;
    want = *sz; *sz = was; if (!want || want <= was) return TRUE;                     /* a question; it is never made smaller */
    if (nine234()) return no234(ERROR_CALL_NOT_IMPLEMENTED);
    GetSystemInfo(&si);
    want = (want + si.dwPageSize - 1) & ~(si.dwPageSize - 1); limit = *(BYTE **)(teb + 8);                                    /* NT_TIB.StackLimit */
    if (!s) {
        for (i = 0x20; i < 0x1000; i += 4) if (*(PVOID *)(teb + i) == mi.AllocationBase) { hits++; at = i; }
        if (hits != 1) return no234(ERROR_CALL_NOT_IMPLEMENTED);                       /* a system that keeps it elsewhere */
    }
    have = (DWORD)(limit - (BYTE *)mi.AllocationBase);
    if (have < want + 3 * si.dwPageSize) {
        /* A stack that was given its memory from the start has its guard page at the lower end already: the kernel raises
         * the exception there, and what lies between is the handler's.  (.NET 4's finalizer thread, made with a stack of
         * 1 MB, all of it committed on Windows NT 3.1: told "no" it never ran, and NGEN waited for it for ever.) */
        if (have < want + si.dwPageSize) {
            BYTE *top = *(BYTE **)(teb + 4);                                                                                    /* NT_TIB.StackBase */
            if (want + si.dwPageSize >= (DWORD)(top - (BYTE *)mi.AllocationBase)) return no234(ERROR_INVALID_PARAMETER);        /* more than the whole stack */
            /* A thread whose stack has all its memory from the start and no guard page (NT 3.x makes it so when the size asked
             * for is the whole reserve; REXCORE's stack_res leaves room): nothing can be kept back there.  "Not on this system"
             * is the answer programs know - Rust's threads end the program for every other one. */
            rexsh_trace("SetThreadStackGuarantee: this thread's stack cannot keep a part back", "", have, want);
            return no234(ERROR_CALL_NOT_IMPLEMENTED);
        }
        if (have > 2 * si.dwPageSize && !VirtualAlloc((BYTE *)mi.AllocationBase + si.dwPageSize, have - 2 * si.dwPageSize, MEM_COMMIT, PAGE_READWRITE)) return FALSE;
        if (s) s->kept = want;
        return TRUE;
    }
    if (!VirtualAlloc((BYTE *)mi.AllocationBase + si.dwPageSize, want + si.dwPageSize, MEM_COMMIT, PAGE_READWRITE)) return FALSE;
    if (!s) {
        s = (SG234 *)HeapAlloc(GetProcessHeap(), 0, sizeof *s); if (!s) return no234(ERROR_NOT_ENOUGH_MEMORY);
        s->tid = GetCurrentThreadId(); s->base = (BYTE *)mi.AllocationBase; s->at = (int)at;
        EnterCriticalSection(&g_cs234); s->next = g_sg234; g_sg234 = s; LeaveCriticalSection(&g_cs234);
    }
    s->kept = want; *(BYTE **)(teb + s->at) = s->base + want + si.dwPageSize;
    return TRUE;
}
#else
void rexsh_stack_thread(void) { }
static BOOL keep234(PULONG sz) { if (!sz) return no234(ERROR_INVALID_PARAMETER); if (!*sz) return TRUE; *sz = 0; return no234(ERROR_CALL_NOT_IMPLEMENTED); }
#endif
REXAPI BOOL WINAPI rex_SetThreadStackGuarantee(PULONG sz) { typedef BOOL (WINAPI *P)(PULONG); K234(P, "SetThreadStackGuarantee"); return f ? f(sz) : keep234(sz); }

/* ======================================================================== */
/*  File names: ANSI or OEM                                                 */
/* ======================================================================== */
/* (Windows NT 3.1 has SetFileApisToOEM only: no way back and no question) */
static int g_oem234;
REXAPI void WINAPI rex_SetFileApisToOEM(void) { typedef void (WINAPI *P)(void); K234(P, "SetFileApisToOEM"); if (f) { f(); g_oem234 = 1; } else SetLastError(ERROR_CALL_NOT_IMPLEMENTED); }
REXAPI void WINAPI rex_SetFileApisToANSI(void) { typedef void (WINAPI *P)(void); K234(P, "SetFileApisToANSI"); if (f) { f(); g_oem234 = 0; } else if (g_oem234) SetLastError(ERROR_CALL_NOT_IMPLEMENTED); }
REXAPI BOOL WINAPI rex_AreFileApisANSI(void) { typedef BOOL (WINAPI *P)(void); K234(P, "AreFileApisANSI"); return f ? f() : !g_oem234; }

/* ======================================================================== */
/*  Pages in memory                                                         */
/* ======================================================================== */
typedef LONG (WINAPI *QV234)(HANDLE, PVOID, int, PVOID, ULONG, PULONG);
static DWORD nterr234(LONG st) { typedef ULONG (WINAPI *P)(LONG); P f = (P)rexl_proc("NTDLL.DLL", "RtlNtStatusToDosError"); return f ? f(st) : ERROR_GEN_FAILURE; }
REXAPI BOOL WINAPI rex_K32QueryWorkingSet(HANDLE p, PVOID b, DWORD cb)
{
    typedef BOOL (WINAPI *P)(HANDLE, PVOID, DWORD); P f = (P)rexl_proc("PSAPI.DLL", "QueryWorkingSet"); QV234 q; LONG st; ULONG n = 0;
    if (f) return f(p, b, cb);
    q = nine234() ? NULL : (QV234)rexl_proc("NTDLL.DLL", "NtQueryVirtualMemory"); if (!q) return no234(ERROR_CALL_NOT_IMPLEMENTED);
    st = q(p, NULL, 1 /* MemoryWorkingSetList */, b, cb, &n);
    if (st == (LONG)0xC0000003L || st == (LONG)0xC000000DL) return no234(ERROR_NOT_SUPPORTED);      /* NT 3.1 has no such list */
    return st < 0 ? no234(nterr234(st)) : TRUE;
}
/* One block for each address asked about: whether it is in memory, how often
 * it is shared, its protection - looked up in the list above. */
typedef struct { PVOID va; ULONG_PTR a; } WSX234;
static const WORD PROT234[8] = { 0, PAGE_READONLY, PAGE_EXECUTE, PAGE_EXECUTE_READ, PAGE_READWRITE, PAGE_WRITECOPY, PAGE_EXECUTE_READWRITE, PAGE_EXECUTE_WRITECOPY };
REXAPI BOOL WINAPI rex_K32QueryWorkingSetEx(HANDLE p, WSX234 *x, DWORD cb)
{
    typedef BOOL (WINAPI *P)(HANDLE, PVOID, DWORD); P f = (P)rexl_proc("PSAPI.DLL", "QueryWorkingSetEx"); ULONG_PTR *l = NULL, v; DWORD n = 4096, i, k; BOOL ok = FALSE;
    if (f) return f(p, x, cb);
    if (!x || cb < sizeof *x) return no234(ERROR_BAD_LENGTH);
    for (i = 0; i < 6 && !ok; i++) {                                                  /* [0]: how many there are */
        l = (ULONG_PTR *)HeapAlloc(GetProcessHeap(), 0, n * sizeof *l); if (!l) return no234(ERROR_NOT_ENOUGH_MEMORY);
        l[0] = 0; ok = rex_K32QueryWorkingSet(p, l, n * sizeof *l); if (ok) break;
        k = GetLastError(); v = l[0]; HeapFree(GetProcessHeap(), 0, l); l = NULL; if (k != ERROR_BAD_LENGTH && k != ERROR_INSUFFICIENT_BUFFER) return no234(k);
        n = v > n ? (DWORD)v + 512 : n * 4;
    }
    if (!ok) return no234(ERROR_BAD_LENGTH);
    for (i = 0; i < cb / sizeof *x; i++) {
        x[i].a = 0; v = (ULONG_PTR)x[i].va >> 12;
        for (k = 1; k <= l[0] && k < n; k++) if ((l[k] >> 12) == v) { x[i].a = 1 | (((l[k] >> 5) & 7) << 1) | ((ULONG_PTR)(PROT234[l[k] & 7] & 0x7FF) << 4) | (((l[k] >> 8) & 1) << 15); break; }
    }
    HeapFree(GetProcessHeap(), 0, l);
    return TRUE;
}

/* ======================================================================== */
/*  Paths                                                                   */
/* ======================================================================== */
/* the first variable whose value the path begins with takes its place, in this order (SHLWAPI) */
static const char *const VAR234[7] = { "ALLUSERSPROFILE", "APPDATA", "ProgramFiles", "SystemRoot", "SystemDrive", "USERPROFILE", NULL };
REXAPI BOOL WINAPI rex_PathUnExpandEnvStringsW(LPCWSTR p, LPWSTR out, UINT cch)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPWSTR, UINT); P f = (P)rexl_proc("SHLWAPI.DLL", "PathUnExpandEnvStringsW"); WCHAR v[MAX_PATH], n[24]; int i, k, L, N;
    if (f) return f(p, out, cch);
    if (!p || !out) return FALSE;
    L = lstrlenW(p);
    for (i = 0; VAR234[i]; i++) {
        N = MultiByteToWideChar(CP_ACP, 0, VAR234[i], -1, n, 24) - 1; k = (int)GetEnvironmentVariableW(n, v, MAX_PATH); if (k <= 0 || k >= MAX_PATH || k > L) continue;
        { WCHAR a[MAX_PATH]; memcpy(a, p, (size_t)k * sizeof(WCHAR)); a[k] = 0; if (lstrcmpiW(a, v)) continue; }
        if ((UINT)(L - k + N + 3) > cch) return FALSE;
        out[0] = '%'; memcpy(out + 1, n, (size_t)N * sizeof(WCHAR)); out[N + 1] = '%'; memcpy(out + N + 2, p + k, (size_t)(L - k + 1) * sizeof(WCHAR));
        return TRUE;
    }
    return FALSE;
}
REXAPI BOOL WINAPI rex_PathUnExpandEnvStringsA(LPCSTR p, LPSTR out, UINT cch)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPSTR, UINT); P f = (P)rexl_proc("SHLWAPI.DLL", "PathUnExpandEnvStringsA"); WCHAR a[MAX_PATH], b[MAX_PATH];
    if (f) return f(p, out, cch);
    if (!p || !out || !MultiByteToWideChar(CP_ACP, 0, p, -1, a, MAX_PATH) || !rex_PathUnExpandEnvStringsW(a, b, MAX_PATH)) return FALSE;
    return WideCharToMultiByte(CP_ACP, 0, b, -1, out, (int)cch, NULL, NULL) != 0;
}
