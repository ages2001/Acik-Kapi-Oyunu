/*
 * shimapi80.c - RetroExtender shim, batch 80: window procedures that leave
 *               the stack as they found it on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A window procedure is __stdcall: it removes its four arguments.  Some
 * programs subclass with a function of another convention behind a cast
 * (SetWindowLong(h, GWL_WNDPROC, (LONG)proc)).  Later Windows call window
 * procedures through a helper that saves and restores the stack pointer,
 * so such a program works there.  Windows NT 3.51's USER32 does not:
 * Process Explorer 17's filter edit box (its subclass procedure ends with
 * a plain RET) returned into USER32 with the stack 16 bytes off, and the
 * next RET went to address 0x30 - the message number (measured with gdb,
 * instruction by instruction, from CallWindowProcW to the fault).
 *
 * On Windows NT 3.x, procedures a program installs with SetWindowLong /
 * SetClassLong (GWL_WNDPROC, GCL_WNDPROC, a dialog's DWL_DLGPROC) are
 * called through a small thunk that does what the later systems do:
 *
 *     push ebp / mov ebp,esp / push the 4 arguments / call proc /
 *     mov esp,ebp / pop ebp / ret 16
 *
 * CallWindowProc through one of USER32's A/W translation handles
 * (0xFFFFxxxx): WM_PAINT's wParam arrives as a number that is no DC (sent
 * 00230014, received 005d0004, measured on NT 3.1 - the other messages with
 * a DC are translated right).  The common controls draw into the DC they get
 * there; Delphi's VCL paints every
 * control that has others in it that way (BeginPaint, SaveDC, ExcludeClipRect,
 * CallWindowProcA(.., WM_PAINT, dc, 0)), and its page controls and tool bars
 * drew nothing (measured on NT 3.1: UltraISO's Configuration dialog without
 * tabs; TABP).  REXSHIM's CallWindowProc remembers the DC, the thunk of the
 * procedure at the other end puts it back.
 *
 * RegisterClass / RegisterClassEx on Windows NT 3.x keep a class whose
 * hInstance is NULL under NULL; CreateWindowEx with the program's module
 * then does not find it (ERROR_CANNOT_FIND_WND_CLASS - Process Explorer 17
 * registers its main class so; measured with CWTEST).  Later Windows take
 * the program's module, which REXSHIM fills in there.
 *
 * Windows NT 4.0's USER32 calls procedures the same way as NT 3.x's
 * (measured on SP1, USER32+12EDh: call edx / pop ebp / ret 20 - Process
 * Explorer 17 ended there, at address 7, when its filter box got the focus):
 * the thunk stands there too, without the parts for NT 3.x.
 *
 * Procedures of the system's own DLLs, the A/W translation handles USER32
 * gives out (0xFFFFxxxx) and thunks already made are passed unchanged.  What a
 * program reads as a window procedure (SetWindowLong's answer, GetWindowLong)
 * is its own one, not the thunk: Lazarus's widget set compares it with its own
 * procedure so as not to call itself - PeaZip did until its stack was full.
 * CallWindowProc finds the thunk of a procedure again.
 * Bound only there (rexh_wndproc in rexhost.h, rexsh_wndproc_override).
 */
#define REXAPI
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"

#define TH80 128                      /* bytes per thunk */
#define AT80 55                       /* where the procedure's address is in it */
typedef struct pg80 { struct pg80 *next; int used; } PG80;
static PG80 *g_pg80;
static CRITICAL_SECTION g_cs80; static long volatile g_csinit80;   /* 0 none, 1 being made, 2 ready */

static int nt3x80(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}

/* systems whose USER32 leaves the stack pointer to the procedure */
static int stack80(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) <= 4;
}

static void lock80(void)
{
    if (rexl_cas(&g_csinit80, 1, 0) == 0) { InitializeCriticalSection(&g_cs80); g_csinit80 = 2; }
    while (g_csinit80 != 2) Sleep(0);
    EnterCriticalSection(&g_cs80);
}

static int in_pages80(ULONG_PTR a)
{
    PG80 *p;
    for (p = g_pg80; p; p = p->next) if (a >= (ULONG_PTR)p && a < (ULONG_PTR)p + 4096) return 1;
    return 0;
}

/* a procedure of a DLL in the system folder: the system's own, correct */
static int system80(ULONG_PTR a)
{
    MEMORY_BASIC_INFORMATION mi; char f[MAX_PATH], s[MAX_PATH]; int n, k;
    if (!VirtualQuery((LPCVOID)a, &mi, sizeof mi) || !mi.AllocationBase) return 0;
    if (!GetModuleFileNameA((HMODULE)mi.AllocationBase, f, MAX_PATH)) return 0;
    n = (int)GetSystemDirectoryA(s, MAX_PATH);
    if (n <= 0 || n >= MAX_PATH || lstrlenA(f) <= n || f[n] != '\\') return 0;
    for (k = n + 1; f[k]; k++) if (f[k] == '\\') return 0;      /* not in a subfolder */
    f[n] = 0;
    return !lstrcmpiA(f, s);
}
int rexsh_sysproc(ULONG_PTR a) { return system80(a); }              /* shimapi22.c */

/* WM_PAINT's DC on its way through CallWindowProc, one per thread that paints */
static struct { HWND h; HDC dc; DWORD tid; } g_pdc80[8];
int rexsh_app40(void); int rexsh_btn_static(HWND c); int rexsh_edit_static(HWND c);        /* shimapi145.c */
/* windows moved with SWP_NOSENDCHANGING right now (shimapi158.c): such a
 * window's procedure is not to hear of it before - it gets WM_NULL instead */
static HWND volatile g_quiet80[8];
void rexsh_quiet_pos(HWND h, int on)
{
    int i;
    lock80();
    for (i = 0; i < 8 && g_quiet80[i] != (on ? NULL : h); i++) ;
    if (i < 8) g_quiet80[i] = on ? h : NULL;
    LeaveCriticalSection(&g_cs80);
}
/* The closed field of a combo box its owner draws: since Windows 95 the DC lets nothing out of the item's rectangle, NT 3.x
 * gives one for the whole control - CrystalDiskMark copies a picture as large as the control, and frame and arrow were gone.
 * (The items of the open list begin at 0.) */
static void field80(const DRAWITEMSTRUCT *d)
{
    char c[16];
    if (d && d->CtlType == ODT_COMBOBOX && d->rcItem.left > 0 && d->hDC && GetClassNameA(d->hwndItem, c, sizeof c) && !lstrcmpiA(c, "ComboBox"))
        IntersectClipRect(d->hDC, d->rcItem.left, d->rcItem.top, d->rcItem.right, d->rcItem.bottom);
}
static void __cdecl paint80(ULONG_PTR *f)            /* f: the thunk's frame - hwnd, msg, wParam, lParam at f + 2 */
{
    int i; DWORD t;
    if (f[3] == WM_DRAWITEM) { field80((const DRAWITEMSTRUCT *)f[5]); return; }
    if (f[3] == 0x0046 /* WM_WINDOWPOSCHANGING */) { for (i = 0; i < 8; i++) if (g_quiet80[i] == (HWND)f[2]) { f[3] = WM_NULL; break; } return; }
    if (f[3] != WM_PAINT) {                          /* the colours of a control Windows 95 asks for with WM_CTLCOLORSTATIC (shimapi145.c) */
        if (rexsh_app40() && ((f[3] == WM_CTLCOLORBTN && rexsh_btn_static((HWND)f[5])) || (f[3] == WM_CTLCOLOREDIT && rexsh_edit_static((HWND)f[5])))) f[3] = WM_CTLCOLORSTATIC;
        return;
    }
    t = GetCurrentThreadId();
    for (i = 0; i < 8; i++) if (g_pdc80[i].h == (HWND)f[2] && g_pdc80[i].tid == t) { f[4] = (ULONG_PTR)g_pdc80[i].dc; g_pdc80[i].h = NULL; return; }
}
/* A parent that paints its own background into the control when it is asked for
 * the colours, and answers with the hollow brush: a check box or radio button
 * whose state changes paints its box alone, so its text is gone until the next
 * WM_PAINT.  (The licence page of Visual C# 2008's set-up; Windows XP's own
 * classic buttons do the same, those of the themed look paint themselves whole
 * each time - src/test/rbtest.c.)  Such a button is painted again.  g_hol80:
 * the ones that wait for it; asked again with nothing left to be painted, they
 * are being painted right now. */
static struct { HWND h; DWORD t; int n, wait; } g_hol80[16];     /* n: how often since t - one that asks for the colours twice while it paints would go on for ever */
extern int rexsh_eb331; void rexsh_ask331(HWND h, UINT m, HWND ctl);  /* shimapi331.c */
int rexsh_ml85(HWND h);                                             /* shimapi85.c: it paints such a button whole each time */
/* The text field of common controls 6 lets its window paint what is behind it before each text, when that window answers
 * with the hollow brush.  NT 3.x's writes on: the new text stood on the old one (the updater of Google Chrome,
 * "Connecting to the Internet..." on "Initializing..."; src/test/sttrans.c). */
LONG WINAPI rex_DrawThemeParentBackground(HWND h, HDC dc, const RECT *r);   /* shimapi5.c */
int rexsh_cc6(void);                                                       /* shimapi74.c */
static void static80(HWND h, HDC dc)
{
    static LONG volatile in; char c[16]; LONG st; DWORD e = GetLastError();
    if (!dc || !GetClassNameA(h, c, sizeof c) || lstrcmpiA(c, "Static") || !rexsh_cc6()) return;
    st = GetWindowLongA(h, GWL_STYLE) & 0x1F;
    if (st > SS_RIGHT && st != SS_SIMPLE && st != SS_LEFTNOWORDWRAP) return;
    if (GetWindowLongA(h, GWL_EXSTYLE) & WS_EX_TRANSPARENT) return;       /* painted after what lies under it, by the system itself: the window's ground would cover the picture
                                                                           * there (grey blocks on the pages of Windows Installer; src/test/trsib.c) */
    if (rexl_cas(&in, 1, 0) == 0) { rex_DrawThemeParentBackground(h, dc, NULL); in = 0; }
    SetLastError(e);
}
static LRESULT __cdecl post80(ULONG_PTR *f, LRESULT r)
{
    HWND h = (HWND)f[5]; char c[16]; int i, k = -1, go = 0; RECT u; DWORD now;
    if (rexsh_eb331) rexsh_ask331((HWND)f[2], (UINT)f[3], h);
    if (f[3] != WM_CTLCOLORSTATIC) return r;
    if (r && (HGDIOBJ)r == GetStockObject(NULL_BRUSH)) static80(h, (HDC)f[4]);
    now = GetTickCount();
    if (!r || (HGDIOBJ)r != GetStockObject(NULL_BRUSH) || !GetClassNameA(h, c, sizeof c) || lstrcmpiA(c, "Button") || !rexsh_btn_static(h) || rexsh_ml85(h)) return r;
    lock80();
    for (i = 0; i < 16 && g_hol80[i].h != h; i++) if (k < 0 && (!g_hol80[i].h || !IsWindow(g_hol80[i].h))) k = i;
    if (i == 16 && k < 0) k = (int)(now >> 4) & 15;
    if (i == 16) { i = k; g_hol80[i].h = h; g_hol80[i].t = now; g_hol80[i].n = 0; g_hol80[i].wait = 0; }
    if (now - g_hol80[i].t > 2000) { g_hol80[i].t = now; g_hol80[i].n = 0; }
    if (g_hol80[i].wait) { if (!GetUpdateRect(h, &u, FALSE)) g_hol80[i].wait = 0; }
    else if (g_hol80[i].n < 24) { g_hol80[i].n++; g_hol80[i].wait = go = 1; }
    LeaveCriticalSection(&g_cs80);
    if (go) InvalidateRect(h, NULL, FALSE);
    return r;
}
/* the thunk made for a procedure, if there is one (the last ones asked for are kept at hand) */
static WNDPROC again80(WNDPROC w)
{
    static struct { ULONG_PTR p, t; } c[64]; ULONG_PTR a = (ULONG_PTR)w, r = a; PG80 *p; int i, k = (int)(a >> 4) & 63;
#ifdef _WIN64
    return w;
#endif
    if (!a || a >= 0xFFFF0000UL || !g_pg80) return w;
    lock80();
    if (c[k].p == a) r = c[k].t;
    else if (!in_pages80(a)) {
        for (p = g_pg80; p && r == a; p = p->next)
            for (i = 1; i <= p->used; i++) if (*(ULONG_PTR *)((BYTE *)p + i * TH80 + AT80) == a) { r = (ULONG_PTR)p + i * TH80; c[k].p = a; c[k].t = r; break; }
    }
    LeaveCriticalSection(&g_cs80);
    return (WNDPROC)r;
}
/* A group box that holds controls of its own (SWT, Visual Basic) hands their
 * question for colours to the system's button procedure, and that one asks
 * NT 3.x's DefWindowProc, not REXSHIM's: check boxes and radio buttons in it
 * were white on grey (Eclipse, seen on NT 3.1). */
HBRUSH rexsh_look3d(UINT m, HDC dc, HWND ctl);
static int groupbox80(WNDPROC p, HWND h)
{
    static WNDPROC sysw, sysa; WNDCLASSA a; WNDCLASSW w;
    if (!nt3x80() || (GetWindowLongA(h, GWL_STYLE) & 0x0F) != BS_GROUPBOX) return 0;
    if (!sysw && GetClassInfoW(NULL, L"BUTTON", &w)) sysw = w.lpfnWndProc;
    if (!sysa && GetClassInfoA(NULL, "BUTTON", &a)) sysa = a.lpfnWndProc;
    return p && (p == sysw || p == sysa);
}
/* A message with a DC the system's own procedure draws into: WM_ERASEBKGND of
 * DefWindowProc fills a memory DC behind the back of REXSHIM's DIB sections
 * (shimapi17.c), and what the section had been before came back with the
 * next line drawn (black beside the tabs of Notepad++). */
void *rexsh_dib_pre(HDC dc); void rexsh_dib_post(void *d);
static void *dibmsg80(UINT m, WPARAM w)
{
    return w && (m == WM_ERASEBKGND || m == WM_PAINT || m == 0x0317 || m == 0x0318 || m == WM_ICONERASEBKGND) ? rexsh_dib_pre((HDC)w) : NULL;
}
int rexsh_dlgerase(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r);     /* shimapi22.c: a dialog paints into the DC that was sent */
void rexsh_editrect(HWND h, UINT m, LPARAM *l, RECT *r, int sys);                 /* shimapi404.c: no rectangle is the whole field */
void rexsh_ctx_called(WNDPROC to, HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r);       /* shimapi452.c */
static LRESULT callwp80(WNDPROC p, HWND h, UINT m, WPARAM w, LPARAM l, int wide)
{
    LRESULT r; int i = 8; RECT er;
    p = again80(p);
    if (m >= WM_CTLCOLORMSGBOX && m <= WM_CTLCOLORSTATIC && nt3x80() && ((ULONG_PTR)p >= 0xFFFF0000UL || system80((ULONG_PTR)p)) && GetClassLongA(h, GCW_ATOM) != 32770) {
        HBRUSH b = rexsh_look3d(m, (HDC)w, (HWND)l);        /* a question the parent handed back to the control: its own procedure would give white (Windows Installer's dialogs) */
        if (b) return (LRESULT)b;
    }
    if (m == EM_SETRECT || m == EM_SETRECTNP) rexsh_editrect(h, m, &l, &er, (ULONG_PTR)p >= 0xFFFF0000UL || system80((ULONG_PTR)p));
    if ((m == WM_ERASEBKGND || m == WM_ICONERASEBKGND) && w && nt3x80() && ((ULONG_PTR)p >= 0xFFFF0000UL || system80((ULONG_PTR)p)) && rexsh_dlgerase(h, m, w, l, &r)) return r;
    if (m == WM_PAINT && w && h && (ULONG_PTR)p >= 0xFFFF0000UL && nt3x80()) {
        lock80();
        for (i = 0; i < 8 && g_pdc80[i].h; i++) ;
        if (i < 8) { g_pdc80[i].tid = GetCurrentThreadId(); g_pdc80[i].dc = (HDC)w; g_pdc80[i].h = h; }
        LeaveCriticalSection(&g_cs80);
    }
    { void *d = dibmsg80(m, w); r = wide ? CallWindowProcW(p, h, m, w, l) : CallWindowProcA(p, h, m, w, l); if (d) rexsh_dib_post(d); }
    if (i < 8) g_pdc80[i].h = NULL;
    if (m >= WM_CTLCOLORMSGBOX && m <= WM_CTLCOLORSTATIC && w && groupbox80(p, h)) { HBRUSH b = rexsh_look3d(m, (HDC)w, (HWND)l); if (b) r = (LRESULT)b; }
    rexsh_ctx_called(p, h, m, w, l, &r);
    return r;
}
REXAPI LRESULT WINAPI rex_CallWindowProcW(WNDPROC p, HWND h, UINT m, WPARAM w, LPARAM l) { return callwp80(p, h, m, w, l, 1); }
REXAPI LRESULT WINAPI rex_CallWindowProcA(WNDPROC p, HWND h, UINT m, WPARAM w, LPARAM l) { return callwp80(p, h, m, w, l, 0); }

/* the thunk calling `proc`, made once per procedure */
ULONG_PTR rexsh_wndproc_thunk(ULONG_PTR proc)
{
    PG80 *p; BYTE *t; int i;
#ifdef _WIN64
    return proc;               /* x86 thunks; no 64-bit NT 3.x */
#endif
    if (!proc || proc >= 0xFFFF0000UL || !stack80()) return proc;
    lock80();
    if (in_pages80(proc)) { LeaveCriticalSection(&g_cs80); return proc; }
    for (p = g_pg80; p; p = p->next)
        for (i = 1; i <= p->used; i++) {
            t = (BYTE *)p + i * TH80;
            if (*(ULONG_PTR *)(t + AT80) == proc) { LeaveCriticalSection(&g_cs80); return (ULONG_PTR)t; }
        }
    if (system80(proc)) { LeaveCriticalSection(&g_cs80); return proc; }
    for (p = g_pg80; p && p->used >= 4096 / TH80 - 1; p = p->next) ;
    if (!p) {
        p = (PG80 *)VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (!p) { LeaveCriticalSection(&g_cs80); return proc; }
        p->used = 0; p->next = g_pg80; g_pg80 = p;
    }
    t = (BYTE *)p + (++p->used) * TH80;
    i = 0;
    t[i++] = 0x55;                                   /* push ebp          */
    t[i++] = 0x8B; t[i++] = 0xEC;                    /* mov ebp,esp       */
    t[i++] = 0x53; t[i++] = 0x56; t[i++] = 0x57;     /* push ebx, esi, edi: kept around every procedure since Windows 2000; NT 3.1's USER32 lives on them (src/test/regtest.c) */
    if (!nt3x80()) { t[i] = 0xEB; t[i + 1] = (BYTE)(42 - (i + 2)); i = 42; goto args; }       /* jmp to the arguments: nothing to change in the messages */
    t[i++] = 0x8B; t[i++] = 0x45; t[i++] = 0x0C;     /* mov eax,[ebp+0Ch] */
    t[i++] = 0x83; t[i++] = 0xF8; t[i++] = WM_PAINT; /* cmp eax, WM_PAINT */
    t[i++] = 0x74; t[i++] = 0x13;                    /* je +19            */
    t[i++] = 0x0C; t[i++] = 0x06;                    /* or al, 6          */
    t[i++] = 0x83; t[i++] = 0xF8; t[i++] = 0x46;     /* cmp eax, 46h: WM_WINDOWPOSCHANGING (and 40h, 42h, 44h) */
    t[i++] = 0x74; t[i++] = 0x0C;                    /* je +12            */
    t[i++] = 0x83; t[i++] = 0xF8; t[i++] = 0x2F;     /* cmp eax, 2Fh: WM_DRAWITEM 2Bh (and 29h, 2Dh, 2Fh) */
    t[i++] = 0x74; t[i++] = 0x07;                    /* je +7             */
    t[i++] = 0x3D; *(DWORD *)(t + i) = 0x137; i += 4;      /* cmp eax, 137h: WM_CTLCOLOREDIT 133h, WM_CTLCOLORBTN 135h (and 131h, 137h) */
    t[i++] = 0x75; t[i++] = 0x09;                    /* jne +9            */
    t[i++] = 0x55;                                   /* push ebp          */
    t[i++] = 0xB8; *(ULONG_PTR *)(t + i) = (ULONG_PTR)paint80; i += 4;    /* mov eax, paint80 */
    t[i++] = 0xFF; t[i++] = 0xD0;                    /* call eax          */
    t[i++] = 0x59;                                   /* pop ecx           */
args:                                                /* (offset 42)       */
    t[i++] = 0xFF; t[i++] = 0x75; t[i++] = 0x14;     /* push [ebp+14h]    */
    t[i++] = 0xFF; t[i++] = 0x75; t[i++] = 0x10;     /* push [ebp+10h]    */
    t[i++] = 0xFF; t[i++] = 0x75; t[i++] = 0x0C;     /* push [ebp+0Ch]    */
    t[i++] = 0xFF; t[i++] = 0x75; t[i++] = 0x08;     /* push [ebp+08h]    */
    t[i++] = 0xB8;                                   /* mov eax, proc     */
    *(ULONG_PTR *)(t + i) = proc; i += 4;            /* (at offset AT80)  */
    t[i++] = 0xFF; t[i++] = 0xD0;                    /* call eax          */
    t[i++] = 0x8B; t[i++] = 0x4D; t[i++] = 0x0C;     /* mov ecx,[ebp+0Ch] */
    t[i++] = 0x81; t[i++] = 0xE9; *(DWORD *)(t + i) = WM_CTLCOLOREDIT; i += 4;    /* sub ecx, WM_CTLCOLOREDIT */
    t[i++] = 0x83; t[i++] = 0xF9; t[i++] = 0x05;     /* cmp ecx, 5: up to WM_CTLCOLORSTATIC */
    t[i++] = 0x77; t[i++] = 0x0B;                    /* ja +11            */
    t[i++] = 0x50; t[i++] = 0x55;                    /* push eax, ebp     */
    t[i++] = 0xB8; *(ULONG_PTR *)(t + i) = (ULONG_PTR)post80; i += 4;     /* mov eax, post80 */
    t[i++] = 0xFF; t[i++] = 0xD0;                    /* call eax          */
    t[i++] = 0x59; t[i++] = 0x59;                    /* pop ecx, ecx      */
    t[i++] = 0x8D; t[i++] = 0x65; t[i++] = 0xF4;     /* lea esp,[ebp-0Ch] */
    t[i++] = 0x5F; t[i++] = 0x5E; t[i++] = 0x5B;     /* pop edi, esi, ebx */
    t[i++] = 0x5D;                                   /* pop ebp           */
    t[i++] = 0xC2; t[i++] = 0x10; t[i++] = 0x00;     /* ret 16            */
    FlushInstructionCache(GetCurrentProcess(), t, TH80);
    LeaveCriticalSection(&g_cs80);
    return (ULONG_PTR)t;
}

static int isdlg80(HWND h)
{
    char c[16];
    return GetClassNameA(h, c, sizeof c) && !lstrcmpA(c, "#32770");
}

static LONG fix80(HWND h, int i, LONG v, int cls)
{
    if (!stack80()) return v;
    if (cls ? i == -24 /* GCL_WNDPROC */ : (i == -4 /* GWL_WNDPROC */ || (i == 4 /* DWL_DLGPROC */ && isdlg80(h))))
        return (LONG)rexsh_wndproc_thunk((ULONG_PTR)v);
    return v;
}

int rexsh_dlgproc(HWND h, LONG set, int doset, LONG *old);     /* shimapi25.c: the procedure behind the dialog relay */
/* A window hears of a new style since Windows 95 / NT 3.51: WM_STYLECHANGING,
 * WM_STYLECHANGED.  The common controls live on it - a list set from "List"
 * to "Details" with SetWindowLong(GWL_STYLE) stayed as it was on NT 3.1.
 * (NT 3.51 sends them itself.) */
static int styles80(HWND h, int i)
{
    DWORD v = GetVersion(), pid = 0;
    if ((i != GWL_STYLE && i != GWL_EXSTYLE) || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 51) return 0;
    GetWindowThreadProcessId(h, &pid);
    return pid == GetCurrentProcessId();                             /* the message carries a pointer */
}
void rexsh_ownbutton(HWND h);                                      /* shimapi85.c */
static LONG style80(HWND h, int i, LONG v, int wide)
{
    struct { DWORD o, n; } s; LONG r;
    s.o = (DWORD)GetWindowLongA(h, i); s.n = (DWORD)v;
    SendMessageA(h, 0x007C /* WM_STYLECHANGING */, (WPARAM)i, (LPARAM)&s);
    r = wide ? SetWindowLongW(h, i, (LONG)s.n) : SetWindowLongA(h, i, (LONG)s.n);
    if (s.o != s.n) SendMessageA(h, 0x007D /* WM_STYLECHANGED */, (WPARAM)i, (LPARAM)&s);
    if (i == GWL_STYLE && (s.n & 0x0F) == BS_OWNERDRAW && (s.o & 0x0F) != BS_OWNERDRAW) rexsh_ownbutton(h);
    return r;
}
ULONG_PTR rexsh_wndproc_unthunk(ULONG_PTR p);
static LONG back80(int i, LONG v) { return i == -4 || i == 4 || i == -24 ? (LONG)rexsh_wndproc_unthunk((ULONG_PTR)v) : v; }
int rexsh_layer_proc(HWND h, int wide, int set, ULONG_PTR nw, ULONG_PTR *inner);     /* shimapi28.c */
int rexsh_static_pre(HWND h, DWORD to, WCHAR *t, int cap); void rexsh_static_type(HWND h, DWORD to, const WCHAR *t);                      /* shimapi94.c */
static LONG set80(HWND h, int i, LONG v, int wide) { if (styles80(h, i)) return style80(h, i, v, wide); return wide ? SetWindowLongW(h, i, v) : SetWindowLongA(h, i, v); }
static LONG style_80(HWND h, LONG v, int wide)                  /* GWL_STYLE */
{ WCHAR t[512]; LONG r; int k = rexsh_static_pre(h, (DWORD)v, t, 512); r = set80(h, GWL_STYLE, v, wide); if (k > 0) rexsh_static_type(h, (DWORD)v, t); return r; }
/* the 3D edges (REXCORE's edge_note, shimapi145.c) set later: kept, not passed on; the ones before are returned */
static LONG edge80(HWND h, int i, LONG *v)
{
    LONG o;
    if (i != GWL_EXSTYLE || !nt3x80() || !IsWindow(h)) return 0;
    o = (LONG)(ULONG_PTR)GetPropA(h, "RexEdge");
    if (!o && (o = GetWindowLongA(h, GWL_EXSTYLE) & 0x00020200L) != 0) SetPropA(h, "RexEdgeOwn", (HANDLE)1);      /* (in WM_CREATE, where MFC takes them off: REXCORE has not noted them yet, and is not to do it after this) */
    if (*v & 0x00020200L) SetPropA(h, "RexEdge", (HANDLE)(ULONG_PTR)(*v & 0x00020200L)); else if (o) RemovePropA(h, "RexEdge");
    if ((*v & 0x00020200L) != o) SetPropA(h, "RexEdgeSet", (HANDLE)1);                /* (the next SWP_FRAMECHANGED: shimapi158.c) */
    *v &= ~0x00020200L;
    return o;
}
REXAPI LONG WINAPI rex_SetWindowLongW(HWND h, int i, LONG v)  { ULONG_PTR in; LONG o, e = edge80(h, i, &v); if (i == -4 && rexsh_layer_proc(h, 1, 1, (ULONG_PTR)fix80(h, i, v, 0), &in)) return (LONG)rexsh_wndproc_unthunk(in); if (i == 4 && rexsh_dlgproc(h, v, 1, &o)) return o; if (i == GWL_STYLE) return style_80(h, v, 1); if (styles80(h, i)) return style80(h, i, v, 1) | e; return e | back80(i, SetWindowLongW(h, i, fix80(h, i, v, 0))); }
REXAPI LONG WINAPI rex_SetWindowLongA(HWND h, int i, LONG v)  { ULONG_PTR in; LONG o, e = edge80(h, i, &v); if (i == -4 && rexsh_layer_proc(h, 0, 1, (ULONG_PTR)fix80(h, i, v, 0), &in)) return (LONG)rexsh_wndproc_unthunk(in); if (i == 4 && rexsh_dlgproc(h, v, 1, &o)) return o; if (i == GWL_STYLE) return style_80(h, v, 0); if (styles80(h, i)) return style80(h, i, v, 0) | e; return e | back80(i, SetWindowLongA(h, i, fix80(h, i, v, 0))); }
#define GCL_BG80 (-10)                                       /* GCL_HBRBACKGROUND */
static HBRUSH bgset80(HBRUSH b); HBRUSH rexsh_class_bg(HBRUSH b); void rexsh_class_brush_of(HWND h, HBRUSH b);
REXAPI DWORD WINAPI rex_SetClassLongW(HWND h, int i, LONG v)  { if (i == GCL_BG80) { HBRUSH n = bgset80((HBRUSH)(ULONG_PTR)v); DWORD o = (DWORD)(ULONG_PTR)rexsh_class_bg((HBRUSH)(ULONG_PTR)SetClassLongW(h, i, (LONG)(ULONG_PTR)n)); rexsh_class_brush_of(h, n); return o; } return (DWORD)back80(i, (LONG)SetClassLongW(h, i, fix80(h, i, v, 1))); }
REXAPI DWORD WINAPI rex_SetClassLongA(HWND h, int i, LONG v)  { if (i == GCL_BG80) { HBRUSH n = bgset80((HBRUSH)(ULONG_PTR)v); DWORD o = (DWORD)(ULONG_PTR)rexsh_class_bg((HBRUSH)(ULONG_PTR)SetClassLongA(h, i, (LONG)(ULONG_PTR)n)); rexsh_class_brush_of(h, n); return o; } return (DWORD)back80(i, (LONG)SetClassLongA(h, i, fix80(h, i, v, 1))); }
/* GCL_WNDPROC is the program's own procedure, never the thunk: Excel 2007
 * knows the parts of its window by it (GetClassLongW == its procedure) and
 * gave none of them a place, 0 pixels wide each, when it read the thunk. */
REXAPI DWORD WINAPI rex_GetClassLongW(HWND h, int i)          { if (i == GCL_BG80) return (DWORD)(ULONG_PTR)rexsh_class_bg((HBRUSH)(ULONG_PTR)GetClassLongW(h, i)); return (DWORD)back80(i, (LONG)GetClassLongW(h, i)); }
REXAPI DWORD WINAPI rex_GetClassLongA(HWND h, int i)          { if (i == GCL_BG80) return (DWORD)(ULONG_PTR)rexsh_class_bg((HBRUSH)(ULONG_PTR)GetClassLongA(h, i)); return (DWORD)back80(i, (LONG)GetClassLongA(h, i)); }

/* the procedure a thunk calls (anything else unchanged): GetClassInfo
 * answers the program's own procedure - Delphi's VCL compares it with its
 * InitWndProc and otherwise unregisters and registers the class again,
 * which fails while windows of it exist (Inno Setup on NT 3.51: "Class
 * already exists", 1410) */
ULONG_PTR rexsh_wndproc_unthunk(ULONG_PTR p)
{
    ULONG_PTR r = p;
#ifndef _WIN64
    if (!p || !g_pg80) return p;
    lock80();
    if (in_pages80(p) && (p & 0xFFF) && (p & (TH80 - 1)) == 0) r = *(ULONG_PTR *)(p + AT80);   /* a thunk, not a page header */
    LeaveCriticalSection(&g_cs80);
#endif
    return r;
}

ULONG_PTR rexsh_class_proc(ULONG_PTR p, int uni);     /* shimapi94.c: the later static types for classes built on "STATIC" */
/* A class named by the atom RegisterClass gave (ATL and MFC do that): NT 3.1
 * takes it for CreateWindowEx only.  GetClassInfo answers "class does not
 * exist" and UnregisterClass ends the program - the server's thread for it
 * dies, c0000037 (measured with CLSTEST; Office 2007's setup before its first
 * window).  Class atoms are of the same table as the clipboard format names,
 * so GetClipboardFormatName tells the name, which is passed instead. */
LPCWSTR rexsh_class_name_w(LPCWSTR cls, WCHAR *b)
{
    if (((ULONG_PTR)cls >> 16) || !cls || !nt3x80() || !GetClipboardFormatNameW((UINT)(ULONG_PTR)cls, b, 256)) return cls;
    return b;
}
LPCSTR rexsh_class_name_a(LPCSTR cls, char *b)
{
    if (((ULONG_PTR)cls >> 16) || !cls || !nt3x80() || !GetClipboardFormatNameA((UINT)(ULONG_PTR)cls, b, 256)) return cls;
    return b;
}
REXAPI BOOL WINAPI rex_UnregisterClassW(LPCWSTR cls, HINSTANCE hi)
{
    WCHAR b[256]; LPCWSTR n = rexsh_class_name_w(cls, b);
    if (!((ULONG_PTR)n >> 16) && nt3x80()) { SetLastError(1411 /* ERROR_CLASS_DOES_NOT_EXIST */); return FALSE; }
    return UnregisterClassW(n, hi ? hi : GetModuleHandleA(NULL));
}
REXAPI BOOL WINAPI rex_UnregisterClassA(LPCSTR cls, HINSTANCE hi)
{
    char b[256]; LPCSTR n = rexsh_class_name_a(cls, b);
    if (!((ULONG_PTR)n >> 16) && nt3x80()) { SetLastError(1411); return FALSE; }
    return UnregisterClassA(n, hi ? hi : GetModuleHandleA(NULL));
}

/* what GetClassInfo(Ex) says of a class: the program's own procedure and background number (WNDCLASSA and WNDCLASSW have the same layout) */
void rexsh_class_told(void *wc, int uni)
{
    WNDCLASSW *c = (WNDCLASSW *)wc;
    c->lpfnWndProc = (WNDPROC)rexsh_class_proc((ULONG_PTR)c->lpfnWndProc, uni); c->hbrBackground = rexsh_class_bg(c->hbrBackground);
}
REXAPI BOOL WINAPI rex_GetClassInfoW(HINSTANCE hi, LPCWSTR cls0, LPWNDCLASSW wc)
{
    WCHAR b[256]; LPCWSTR cls = rexsh_class_name_w(cls0, b);
    BOOL r = GetClassInfoW(hi, cls, wc);
    if (r && wc) { rexsh_class_told(wc, 1); if (cls != cls0) wc->lpszClassName = cls0; }
    return r;
}
REXAPI BOOL WINAPI rex_GetClassInfoA(HINSTANCE hi, LPCSTR cls0, LPWNDCLASSA wc)
{
    char b[256]; LPCSTR cls = rexsh_class_name_a(cls0, b);
    BOOL r = GetClassInfoA(hi, cls, wc);
    if (r && wc) { rexsh_class_told(wc, 0); if (cls != cls0) wc->lpszClassName = cls0; }
    return r;
}

/* A class background given as a system colour the host does not have yet
 * (COLOR_INFOBK + 1 of a tool tip and so on): RegisterClass fails there with
 * "invalid handle" (measured on NT 3.1 with CLBTEST: 22 and up; Visual Studio
 * 2008's tip window, and with it the editor's IntelliSense).  The class gets
 * REXSHIM's brush of that colour; GetClassLong and GetClassInfo tell the
 * number again.  31 = COLOR_MENUBAR + 1 is the last one of XP. */
int rexsh_syscolors(void);                                   /* shimapi19.c */
HBRUSH WINAPI rex_GetSysColorBrush(int i);                   /* shimapi11.c */
static HBRUSH bgset80(HBRUSH b)
{
    ULONG_PTR k = (ULONG_PTR)b; HBRUSH n;
    if (k < 22 || k > 31 || (int)k <= rexsh_syscolors()) return b;
    n = rex_GetSysColorBrush((int)k - 1);
    return n ? n : b;
}
HBRUSH rexsh_class_bg(HBRUSH b)
{
    int i;
    if ((ULONG_PTR)b > 31) for (i = rexsh_syscolors(); i < 31; i++) if (rex_GetSysColorBrush(i) == b) return (HBRUSH)(ULONG_PTR)(i + 1);
    return b;
}
int rexsh_classbg_override(const char *name)
{
    DWORD v = GetVersion();
    if (rexl_ncmp(name, "RegisterClassA") && rexl_ncmp(name, "RegisterClassExA") &&
        ((v & 0x80000000UL) || (rexl_ncmp(name, "RegisterClassW") && rexl_ncmp(name, "RegisterClassExW")))) return 0;
    return rexsh_syscolors() < 31;
}

/* a window class as NT 4.0 and later read it: the program's module for a
 * NULL hInstance, the procedure behind the thunk (WNDCLASSA and WNDCLASSW
 * have the same layout) */
void rexsh_class_fix(WNDCLASSW *c)
{
    static int xp = -1;
    if (!c) return;
    /* CS_DROPSHADOW came with Windows XP; NT 4.0 refuses the class for it (error 87: the hints of a C++Builder program
     * that is told of a newer Windows, GoldWave 5.70) */
    if (xp < 0) { DWORD v = GetVersion(); xp = LOBYTE(LOWORD(v)) > 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) > 0); }
    if (!xp) c->style &= ~0x00020000U;
    c->hbrBackground = bgset80(c->hbrBackground);
    if (!stack80()) return;
    if (!c->hInstance && nt3x80()) c->hInstance = GetModuleHandleA(NULL);
    c->lpfnWndProc = (WNDPROC)rexsh_wndproc_thunk((ULONG_PTR)c->lpfnWndProc);
}

void rexsh_class_brush(ATOM a, HBRUSH b); void rexsh_class_brush_of(HWND h, HBRUSH b);       /* shimapi474.c */
REXAPI ATOM WINAPI rex_RegisterClassW(const WNDCLASSW *c)
{
    WNDCLASSW w; ATOM a;
    if (!c) return RegisterClassW(c);
    w = *c; rexsh_class_fix(&w); a = RegisterClassW(&w); if (a) rexsh_class_brush(a, w.hbrBackground);
    return a;
}
REXAPI ATOM WINAPI rex_RegisterClassA(const WNDCLASSA *c)
{
    WNDCLASSA w; ATOM a;
    if (!c) return RegisterClassA(c);
    w = *c; rexsh_class_fix((WNDCLASSW *)&w); a = RegisterClassA(&w); if (a) rexsh_class_brush(a, w.hbrBackground);
    return a;
}

/* DefWindowProc on NT 3.x: messages it predates.
 *   WM_NCCREATE with no CREATESTRUCT (lParam NULL) - NT 3.51's USER32 reads
 *     through the NULL; later systems answer TRUE.  Inno Setup's wizard
 *     forwards such a message to DefWindowProcW (CallWindowProcW, measured
 *     with gdb: the access violation at USER32+0x3A72 on NT 3.51).
 *   WM_SETICON / WM_GETICON (Windows 95 / NT 4.0) - kept per window as a
 *     property; WM_GETICON falls back on the class icon. */
static const char P_IBIG80[] = "RexIconBig", P_ISMALL80[] = "RexIconSmall";
static const char P_SIZE80[] = "RexLastSize", P_AT80[] = "RexLastPlace", P_SEEN80[] = "RexSizeSeen";
typedef LRESULT (WINAPI *RX80_SEND)(HWND, UINT, WPARAM, LPARAM);
static void shaft80(HWND h);
LRESULT rexsh_print(HWND h, HDC dc, DWORD fl, RX80_SEND send);    /* shimapi87.c */
HBRUSH rexsh_look3d(UINT m, HDC dc, HWND ctl);
/* A minimized window of NT 3.x is the icon of its class.  An icon set with
 * WM_SETICON becomes that one, for as long as the window has it; Eclipse,
 * whose class has none, was an empty white box (seen on NT 3.1). */
static const char P_ICLS80[] = "RexIconClass";
static void classicon80(HWND h, HICON now, HICON was)
{
    HICON c = (HICON)(ULONG_PTR)GetClassLongA(h, -14 /* GCL_HICON */); DWORD pid = 0;
    if ((GetWindowLongA(h, GWL_STYLE) & (WS_CHILD | WS_MINIMIZEBOX)) != WS_MINIMIZEBOX || (WORD)GetClassLongA(h, -32 /* GCW_ATOM */) == 0x8002 /* a dialog: every program's class */) return;
    GetWindowThreadProcessId(h, &pid); if (pid != GetCurrentProcessId()) return;
    if (now) {
        if (!GetPropA(h, P_ICLS80)) SetPropA(h, P_ICLS80, c ? (HANDLE)c : (HANDLE)1);
        SetClassLongA(h, -14, (LONG)(ULONG_PTR)now);
        if (IsIconic(h)) InvalidateRect(h, NULL, TRUE);
    } else {
        HANDLE o = RemovePropA(h, P_ICLS80);
        if (o && was && c == was) SetClassLongA(h, -14, o == (HANDLE)1 ? 0 : (LONG)(ULONG_PTR)o);
    }
}
int rexsh_ctx_def(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r);      /* shimapi452.c: WM_CONTEXTMENU */
static int defmsg80(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{
    if (!nt3x80()) return 0;
    if (rexsh_ctx_def(h, m, w, l, r)) return 1;
    if (m == WM_NCCREATE && !l) { *r = TRUE; return 1; }
    if (m == WM_NCPAINT) { shaft80(h); return 0; }
    if (m == WM_NCACTIVATE && l == -1L) { *r = TRUE; return 1; }     /* "do not paint": a window that draws its own title bar (Office 2007) */
    if (m == 0x0317) {                                   /* WM_PRINT: Windows 95 / NT 4.0 */
        *r = rexsh_print(h, (HDC)w, (DWORD)l, IsWindowUnicode(h) ? (RX80_SEND)SendMessageW : (RX80_SEND)SendMessageA);
        return 1;
    }
    if (m >= WM_CTLCOLORMSGBOX && m <= WM_CTLCOLORSTATIC) {      /* the colours Windows 95 gives controls (shimapi145.c) */
        HBRUSH b = rexsh_look3d(m, (HDC)w, (HWND)l);
        if (b) { *r = (LRESULT)b; return 1; }
        return 0;
    }
    if (m == 0x0080) {                                   /* WM_SETICON */
        const char *p = w ? P_IBIG80 : P_ISMALL80;
        *r = (LRESULT)GetPropA(h, p);
        if (l) SetPropA(h, p, (HANDLE)l); else RemovePropA(h, p);
        if (w == 1) classicon80(h, (HICON)l, (HICON)*r);
        return 1;
    }
    if (m == 0x007F) {                                   /* WM_GETICON */
        HANDLE i = GetPropA(h, w == 1 ? P_IBIG80 : P_ISMALL80);
        if (!i && w != 1) i = GetPropA(h, P_IBIG80);
        if (!i && w == 1) i = (HANDLE)(ULONG_PTR)GetClassLongA(h, -14 /* GCL_HICON */);
        *r = (LRESULT)i;
        return 1;
    }
    if (m == WM_ERASEBKGND && w && !GetClassLongA(h, -10 /* GCL_HBRBACKGROUND */)) {
        /* the ReactOS tab control (class brush NULL) leaves its erase to
         * DefWindowProc: the strip beside the tabs stayed black on NT 3.1
         * (Notepad++'s tab bar).  Windows' own shows the button face there. */
        char c[32];
        if (GetClassNameA(h, c, sizeof c) && !lstrcmpiA(c, "SysTabControl32")) {
            RECT rc; HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
            GetClientRect(h, &rc);
            FillRect((HDC)w, &rc, b);
            DeleteObject(b);
            *r = 1; return 1;
        }
    }
    if (m == WM_WINDOWPOSCHANGED && l) {
        /* NT 3.x's DefWindowProc answers every WM_WINDOWPOSCHANGED with
         * WM_SIZE and WM_MOVE, also when neither the client size nor the
         * place changed (a frame change from ShowScrollBar or
         * SetScrollRange).  Later systems leave them out then, and programs
         * that set their scroll bars on WM_SIZE rely on it: HxD 2.5's
         * TXmHexEdit recursed WM_SIZE -> scroll bar -> WM_WINDOWPOSCHANGED
         * -> WM_SIZE until the USER server's stack in CSRSS overflowed
         * (measured on NT 3.1 with gdb: c00000fd in winsrv.dll, then
         * STATUS_PORT_DISCONNECTED in HxD).  The size and place last passed
         * on are kept per window and an unchanged pair is not sent again.
         * Only what is really passed on counts: a message that says
         * SWP_NOCLIENTSIZE brings no WM_SIZE.  MFC shows and sizes a control
         * bar with two entries of one DeferWindowPos; the first message
         * (shown) finds the final size already, and the second, the one with
         * the WM_SIZE, was left out - Media Player Classic's volume slider
         * stayed at its place of the full screen (measured:
         * the bar 401 points wide, the slider at 580; src/test/dwptest.c). */
        const WINDOWPOS *p = (const WINDOWPOS *)l; int size = !(p->flags & 0x0800 /* SWP_NOCLIENTSIZE */), place = !(p->flags & 0x1000 /* SWP_NOCLIENTMOVE */);
        RECT c; POINT o; HANDLE sz, at; int seen;
        o.x = o.y = 0;
        if ((size || place) && GetClientRect(h, &c) && ClientToScreen(h, &o)) {
            sz = (HANDLE)(ULONG_PTR)MAKELONG((WORD)c.right, (WORD)c.bottom);
            at = (HANDLE)(ULONG_PTR)MAKELONG((WORD)o.x, (WORD)o.y);
            seen = (int)(ULONG_PTR)GetPropA(h, P_SEEN80);
            if ((!size || ((seen & 1) && GetPropA(h, P_SIZE80) == sz)) && (!place || ((seen & 2) && GetPropA(h, P_AT80) == at))) {
                *r = 0; return 1;
            }
            if (size) SetPropA(h, P_SIZE80, sz);
            if (place) SetPropA(h, P_AT80, at);
            SetPropA(h, P_SEEN80, (HANDLE)(ULONG_PTR)(seen | (size ? 1 : 0) | (place ? 2 : 0)));
        }
        return 0;
    }
    if (m == WM_NCDESTROY) {
        classicon80(h, NULL, (HICON)GetPropA(h, P_IBIG80));
        RemovePropA(h, P_IBIG80); RemovePropA(h, P_ISMALL80);
        RemovePropA(h, P_SIZE80); RemovePropA(h, P_AT80); RemovePropA(h, P_SEEN80); RemovePropA(h, "RexSbOff"); RemovePropA(h, "RexShown");
    }
    return 0;
}
/* A window's scroll bar with both arrows disabled: NT 3.1 paints its shaft
 * with the brush of the window's class (measured: white, grey, white where
 * the class has none, and not at all with NULL_BRUSH).  RichEdit's class has
 * NULL_BRUSH - what was on the screen before showed through in a Java
 * TextArea.  There the shaft is painted here, white as in the system's own
 * controls, before the system paints the frame. */
static const char P_SBOFF80[] = "RexSbOff";             /* bit 0: the horizontal bar is disabled, bit 1: the vertical one */
static int nullclass80(HWND h)
{
    LOGBRUSH b; HGDIOBJ o = (HGDIOBJ)(ULONG_PTR)GetClassLongA(h, -10 /* GCL_HBRBACKGROUND */);
    return (ULONG_PTR)o > 32 && GetObjectA(o, sizeof b, &b) && b.lbStyle == BS_NULL;
}
static void shaft80(HWND h)
{
    int off = (int)(ULONG_PTR)GetPropA(h, P_SBOFF80), k; LONG st = GetWindowLongA(h, GWL_STYLE); RECT c, w, r; POINT o; HDC dc; HBRUSH b;
    if (!off || !(st & (WS_VSCROLL | WS_HSCROLL)) || IsIconic(h) || !nullclass80(h) || !GetClientRect(h, &c) || !GetWindowRect(h, &w)) return;
    o.x = o.y = 0; ClientToScreen(h, &o); OffsetRect(&c, (int)(o.x - w.left), (int)(o.y - w.top));
    dc = GetWindowDC(h);
    if (!dc) return;
    b = CreateSolidBrush(GetSysColor(COLOR_WINDOW));
    for (k = 0; k < 2; k++) {
        if (!(off & (k ? 2 : 1)) || !(st & (k ? WS_VSCROLL : WS_HSCROLL))) continue;
        /* (the bar has a black line all round and one beside each arrow, the outer ones on the frame's) */
        if (k) SetRect(&r, c.right + 1, c.top - 1 + GetSystemMetrics(SM_CYVSCROLL), c.right + GetSystemMetrics(SM_CXVSCROLL) - 1, c.bottom + 1 - GetSystemMetrics(SM_CYVSCROLL));
        else SetRect(&r, c.left - 1 + GetSystemMetrics(SM_CXHSCROLL), c.bottom + 1, c.right + 1 - GetSystemMetrics(SM_CXHSCROLL), c.bottom + GetSystemMetrics(SM_CYHSCROLL) - 1);
        if (r.right > r.left && r.bottom > r.top) FillRect(dc, &r, b);
    }
    DeleteObject(b); ReleaseDC(h, dc);
}
REXAPI BOOL WINAPI rex_EnableScrollBar(HWND h, UINT bar, UINT arrows)
{
    typedef BOOL (WINAPI *P)(HWND, UINT, UINT);
    static P n; BOOL r; int o, m, k;
    if (!n) n = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "EnableScrollBar");
    if (!n) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    r = n(h, bar, arrows);
    if (nt3x80() && bar != SB_CTL && IsWindow(h)) {
        m = bar == SB_HORZ ? 1 : bar == SB_VERT ? 2 : 3;
        o = (int)(ULONG_PTR)GetPropA(h, P_SBOFF80); k = (arrows & 3) == 3 ? o | m : o & ~m;
        if (k != o) {
            if (k) SetPropA(h, P_SBOFF80, (HANDLE)(ULONG_PTR)k); else RemovePropA(h, P_SBOFF80);
            if ((k & ~o) && IsWindowVisible(h) && nullclass80(h)) SendMessageA(h, WM_NCPAINT, 1, 0);      /* the thumb is still there */
        }
    }
    return r;
}
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static int depth80, on80 = -1, cnt80;
static void deftrace80(HWND h, UINT m, WPARAM w, LPARAM l)
{
    char c[48];
    if (on80 < 0) { char v[4]; on80 = GetEnvironmentVariableA("REX_MSGTRACE", v, sizeof v) > 0 ? (v[0] == '2' ? 2 : 1) : 0; }
    if (on80 == 2) {                                     /* 2: what windows are drawn and changed by, while Scroll Lock is on */
        if (!(GetKeyState(VK_SCROLL) & 1) || !(m == 3 || m == 5 || m == 6 || m == 0xA || m == 0xC || m == 0xF || m == 0x14 || m == 0x18 || m == 0x1C || m == 0x46 || m == 0x47 || (m >= 0x7C && m <= 0x86))) return;
        c[0] = 0; GetClassNameA(h, c, sizeof c); lstrcatA(c, IsWindowVisible(h) ? " v" : " -");
        { char q[64]; wsprintfA(q, "%lx DEF %x w %x l %lx", (DWORD)(ULONG_PTR)h, m, (UINT)w, (DWORD)l); rexsh_trace(q, c, (m == 0x47 || m == 0x46) && l ? ((const WINDOWPOS *)l)->flags : 0, 0); }
        return;
    }
    if (!on80 || depth80 < 6 || cnt80 > 200) return;
    cnt80++; c[0] = 0; GetClassNameA(h, c, sizeof c);
    if (m == WM_WINDOWPOSCHANGED && l) {
        const WINDOWPOS *p = (const WINDOWPOS *)l;
        rexsh_trace("DefWindowProc nested WINDOWPOS", c, (DWORD)MAKELONG(p->cx, p->cy), (DWORD)p->flags);
    } else rexsh_trace("DefWindowProc nested", c, (DWORD)m, (DWORD)(m == WM_SIZE ? (DWORD)l : (DWORD)depth80));
    (void)w;
}
/* the command that opens the menu bar (SC_MOUSEMENU, SC_KEYMENU): shimapi154.c */
int rexsh_menuloop(HWND h, UINT m, WPARAM w, LPARAM l, int wide, LRESULT *r);
#define MENULOOP80(m, w) ((m) == WM_SYSCOMMAND && (((w) & 0xFFF0) == 0xF090 || ((w) & 0xFFF0) == 0xF100) && nt3x80())
/* A window that has made the room of its title bar a part of its client area
 * (WM_NCCALCSIZE: Office 2007, Chrome, Electron) and draws there itself.
 * DefWindowProc paints the system's title bar for a new text or another
 * active window at once, over the program's own; where windows are composed
 * (since Vista) it does not.  Such a window is not visible to the painting
 * code for the time of the call - what programs of that time did themselves. */
static int flat80(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 6; }          /* no windows are composed (Firefox 153 on Windows 2000) */
static LONG owncap80(HWND h, UINT m)                         /* its style if so, else 0 */
{
    LONG st; RECT r; POINT o;
    if ((m != WM_SETTEXT && m != WM_NCACTIVATE && m != 0x00AE && m != 0x00AF) || !flat80()) return 0;
    st = GetWindowLongA(h, GWL_STYLE);
    if ((st & (WS_CAPTION | WS_VISIBLE | WS_CHILD | WS_MINIMIZE)) != (WS_CAPTION | WS_VISIBLE)) return 0;
    o.x = o.y = 0;
    if (!GetWindowRect(h, &r) || !ClientToScreen(h, &o)) return 0;
    return o.y - r.top < GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) / 2 ? st : 0;
}
/* WM_NCPAINT with "all of it" (1): NT 3.1 draws the whole frame, title bar and
 * all, over the client area of such a window (measured, src/test/captst.c;
 * VS Code had the system's title bar for half a minute while it loaded).  It
 * is given what lies outside the client area.  NULL: nothing to change; *none:
 * there is nothing outside. */
static HRGN ownframe80(HWND h, UINT m, WPARAM w, int *none)
{
    RECT r, c; POINT o; HRGN a, b; LONG st; int k;
    *none = 0;
    if (m != WM_NCPAINT || w != 1 || !flat80()) return NULL;
    st = GetWindowLongA(h, GWL_STYLE);
    if ((st & (WS_CAPTION | WS_VISIBLE | WS_CHILD | WS_MINIMIZE)) != (WS_CAPTION | WS_VISIBLE)) return NULL;
    o.x = o.y = 0;
    if (!GetWindowRect(h, &r) || !GetClientRect(h, &c) || !ClientToScreen(h, &o) || o.y - r.top >= GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) / 2) return NULL;
    OffsetRect(&c, o.x, o.y); a = CreateRectRgnIndirect(&r); b = CreateRectRgnIndirect(&c);
    k = a && b ? CombineRgn(a, a, b, RGN_DIFF) : ERROR;
    if (b) DeleteObject(b);
    if (k == ERROR || k == NULLREGION) { if (a) DeleteObject(a); *none = k == NULLREGION; return NULL; }
    return a;
}
/* From NT 4.0 and 95 on a change of the style is told to the window: another window procedure stands there meanwhile, which keeps
 * it to itself.  WM_SETREDRAW would hide the window in silence, but it throws away what waits to be painted in the window and in all
 * below it (measured on NT 4.0 SP6a, src/test/vistog.c): when a dialog of Word 2007 went, its picture stayed on Word's window, because
 * the window became the active one right then.  SetWindowLong keeps all that.
 * 00AEh and 00AFh: the themes of Windows XP draw a title bar with them. */
static LRESULT CALLBACK muteW80(HWND h, UINT m, WPARAM w, LPARAM l) { return m == 0x007C || m == 0x007D ? 0 : DefWindowProcW(h, m, w, l); }
static LRESULT CALLBACK muteA80(HWND h, UINT m, WPARAM w, LPARAM l) { return m == 0x007C || m == 0x007D ? 0 : DefWindowProcA(h, m, w, l); }
static void seen80(HWND h, int on)
{
    LONG_PTR p; LONG st = GetWindowLongA(h, GWL_STYLE); BOOL u = IsWindowUnicode(h); DWORD e = GetLastError();
    st = on ? st | WS_VISIBLE : st & ~WS_VISIBLE;
    p = u ? SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)muteW80) : SetWindowLongPtrA(h, GWLP_WNDPROC, (LONG_PTR)muteA80);
    if (u) SetWindowLongW(h, GWL_STYLE, st); else SetWindowLongA(h, GWL_STYLE, st);
    if (p) { if (u) SetWindowLongPtrW(h, GWLP_WNDPROC, p); else SetWindowLongPtrA(h, GWLP_WNDPROC, p); }
    SetLastError(e);
}
static LRESULT quiet80(HWND h, UINT m, WPARAM w, LPARAM l, int wide)
{
    LRESULT r;
    if (m == 0x00AE || m == 0x00AF) return 0;
    seen80(h, 0);
    r = wide ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l);
    if (IsWindow(h)) seen80(h, 1);
    return r;
}
REXAPI LRESULT WINAPI rex_DefWindowProcW(HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r; LONG st; HRGN fr; int none;
    if (MENULOOP80(m, w) && rexsh_menuloop(h, m, w, l, 1, &r)) return r;
    if (on80 == 2) deftrace80(h, m, w, l);
    if (defmsg80(h, m, w, l, &r)) return r;
    if ((fr = ownframe80(h, m, w, &none)) != NULL) { r = DefWindowProcW(h, m, (WPARAM)fr, l); DeleteObject(fr); return r; }
    if (none) return 0;
    depth80++; if (on80 != 2) deftrace80(h, m, w, l);
    if ((st = owncap80(h, m)) != 0 && !nt3x80()) { depth80--; return quiet80(h, m, w, l, 1); }
    if (st) SetWindowLongW(h, GWL_STYLE, st & ~WS_VISIBLE);
    { void *d = nt3x80() ? dibmsg80(m, w) : NULL; r = DefWindowProcW(h, m, w, l); if (d) rexsh_dib_post(d); }
    if (st) SetWindowLongW(h, GWL_STYLE, GetWindowLongW(h, GWL_STYLE) | WS_VISIBLE);
    depth80--;
    return r;
}
REXAPI LRESULT WINAPI rex_DefWindowProcA(HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r; LONG st; HRGN fr; int none;
    if (MENULOOP80(m, w) && rexsh_menuloop(h, m, w, l, 0, &r)) return r;
    if (defmsg80(h, m, w, l, &r)) return r;
    if ((fr = ownframe80(h, m, w, &none)) != NULL) { r = DefWindowProcA(h, m, (WPARAM)fr, l); DeleteObject(fr); return r; }
    if (none) return 0;
    if ((st = owncap80(h, m)) != 0 && !nt3x80()) return quiet80(h, m, w, l, 0);
    if (st) SetWindowLongA(h, GWL_STYLE, st & ~WS_VISIBLE);
    { void *d = nt3x80() ? dibmsg80(m, w) : NULL; r = DefWindowProcA(h, m, w, l); if (d) rexsh_dib_post(d); }
    if (st) SetWindowLongA(h, GWL_STYLE, GetWindowLongA(h, GWL_STYLE) | WS_VISIBLE);
    return r;
}

int rexsh_wndproc_override(const char *name)
{
    if (rexsh_classbg_override(name)) return 1;
    if (!stack80()) return 0;
    if (!rexl_ncmp(name, "SetWindowLongW") || !rexl_ncmp(name, "SetWindowLongA") ||
           !rexl_ncmp(name, "GetWindowLongW") || !rexl_ncmp(name, "GetWindowLongA") ||
           !rexl_ncmp(name, "SetClassLongW") || !rexl_ncmp(name, "SetClassLongA") ||
           !rexl_ncmp(name, "GetClassLongW") || !rexl_ncmp(name, "GetClassLongA") ||
           !rexl_ncmp(name, "RegisterClassW") || !rexl_ncmp(name, "RegisterClassA") ||
           !rexl_ncmp(name, "RegisterClassExW") || !rexl_ncmp(name, "RegisterClassExA") ||
           !rexl_ncmp(name, "GetClassInfoW") || !rexl_ncmp(name, "GetClassInfoA") ||
           !rexl_ncmp(name, "GetClassInfoExW") || !rexl_ncmp(name, "GetClassInfoExA") ||
           !rexl_ncmp(name, "CallWindowProcW") || !rexl_ncmp(name, "CallWindowProcA")) return 1;
    if (!nt3x80()) return 0;
    return !rexl_ncmp(name, "UnregisterClassW") || !rexl_ncmp(name, "UnregisterClassA") ||
           !rexl_ncmp(name, "DefWindowProcW") || !rexl_ncmp(name, "DefWindowProcA") || !rexl_ncmp(name, "EnableScrollBar");
}
