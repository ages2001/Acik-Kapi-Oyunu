/*
 * shimapi145.c - RetroExtender shim, batch 145: the Windows 95 colours of
 *                dialogs and controls on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A dialog of a program marked for Windows 4.0 or later has the colour of a
 * push button's face since Windows 95 / NT 4.0 (DS_3DLOOK, which the system
 * adds by itself for such programs), and so have the labels, check boxes,
 * group boxes, read-only and disabled edit fields on it.  Programs rely on
 * it: they give a rich text box or a tab control the same colour so that it
 * disappears in the dialog.  Windows NT 3.x answers WM_CTLCOLORDLG / STATIC /
 * BTN with white (COLOR_WINDOW), and those parts stood on it as grey blocks -
 * Rufus's About window, the strip beside GPU-Z's tabs.
 *
 * On NT 3.x, for a program whose own subsystem version is 4.0 or later (the
 * patcher keeps it in the DOS header's reserved words when it lowers the number,
 * rexpe_lower_subsystem), the default answers are Windows 95's:
 *   - in the relay before the program's dialog procedure (shimapi25.c), when
 *     that procedure gives no brush of its own;
 *   - in DefWindowProc (shimapi80.c) for controls on other windows.
 * A read-only or disabled edit field asks with WM_CTLCOLOREDIT on NT 3.x and
 * with WM_CTLCOLORSTATIC on later systems: the program is asked that way.
 *
 * GetWindowLong / SetWindowLong with DWL_DLGPROC: a dialog's procedure is the
 * relay there; programs that exchange their dialog procedure (ATL does with
 * every dialog) get and set the one behind it (rexsh_dlgproc, shimapi25.c),
 * so the relay stays in front.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
HBRUSH WINAPI rex_GetSysColorBrush(int i);                                    /* shimapi11.c */
int rexsh_dlgproc(HWND h, LONG set, int doset, LONG *old);                    /* shimapi25.c */

static int nt3x145(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }

/* a program made for Windows 4.0 or later, on NT 3.x */
int rexsh_app40(void)
{
    static int is = -1;
    if (is < 0) {
        const BYTE *b = (const BYTE *)GetModuleHandleA(NULL); int r = 0;
        if (nt3x145() && b && *(const WORD *)b == IMAGE_DOS_SIGNATURE) {
            const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
            const BYTE *o = (const BYTE *)&nt->OptionalHeader;
            /* (the original version, see rexpe.c; o + 52: files of an older RetroExtender) */
            r = nt->Signature == IMAGE_NT_SIGNATURE && ((*(const DWORD *)(o + 52) >> 16) >= 4 ||
                (((const IMAGE_DOS_HEADER *)b)->e_lfanew >= 0x40 && *(const WORD *)(b + 0x3A) >= 4 && *(const WORD *)(b + 0x3A) <= 10 && *(const WORD *)(b + 0x38) < 100));
        }
        is = r;
    }
    return is;
}
/* the edit field that asks with WM_CTLCOLOREDIT is one Windows 95 calls static */
int rexsh_edit_static(HWND c)
{
    char n[16];
    if (!c || !IsWindow(c)) return 0;
    if (!IsWindowEnabled(c)) return 1;
    return (GetWindowLongA(c, GWL_STYLE) & ES_READONLY) && GetClassNameA(c, n, sizeof n) && !lstrcmpiA(n, "Edit");
}
/* check boxes, radio buttons and group boxes ask with WM_CTLCOLORBTN on NT 3.x
 * and with WM_CTLCOLORSTATIC since Windows 95 (push-like ones, push buttons
 * and owner-drawn ones with BTN): Winamp's pages answer STATIC only */
int rexsh_btn_static(HWND c)
{
    DWORD st = c ? (DWORD)GetWindowLongA(c, GWL_STYLE) : 0, t = st & 0x0F;
    return t >= 2 && t != 8 && t != BS_OWNERDRAW && t < 10 && !(st & 0x1000 /* BS_PUSHLIKE */);
}
/* the default colours for a WM_CTLCOLORxxx: the brush, or NULL (leave it to the system) */
HBRUSH rexsh_look3d(UINT m, HDC dc, HWND ctl)
{
    if (m < WM_CTLCOLORMSGBOX || m > WM_CTLCOLORSTATIC || !dc || !rexsh_app40()) return NULL;
    if (m == WM_CTLCOLORLISTBOX || m == WM_CTLCOLORSCROLLBAR || (m == WM_CTLCOLOREDIT && !rexsh_edit_static(ctl))) return NULL;
    SetBkColor(dc, GetSysColor(COLOR_BTNFACE));
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    return rex_GetSysColorBrush(COLOR_BTNFACE);
}

/* the program's own procedure, not the thunk before it (shimapi80.c): ATL
 * takes its subclassing back only when it finds the procedure it set, Lazarus
 * compares it so as not to call itself */
ULONG_PTR rexsh_wndproc_unthunk(ULONG_PTR p);
int rexsh_layer_proc(HWND h, int wide, int set, ULONG_PTR nw, ULONG_PTR *inner);     /* shimapi28.c: the procedure behind the layered window's */
/* the 3D edges NT 3.x does not know, as the window was made with (REXCORE: "RexEdge") */
static LONG edge145(HWND h, LONG v) { return nt3x145() ? v | (LONG)(ULONG_PTR)GetPropA(h, "RexEdge") : v; }
REXAPI LONG WINAPI rex_GetWindowLongW(HWND h, int i) { LONG v; ULONG_PTR in; if (i == 4 && rexsh_dlgproc(h, 0, 0, &v)) return v; if (i == -4 && rexsh_layer_proc(h, 1, 0, 0, &in)) return (LONG)rexsh_wndproc_unthunk(in); v = GetWindowLongW(h, i); if (i == GWL_EXSTYLE) return edge145(h, v); return i == -4 || i == 4 ? (LONG)rexsh_wndproc_unthunk((ULONG_PTR)v) : v; }
REXAPI LONG WINAPI rex_GetWindowLongA(HWND h, int i) { LONG v; ULONG_PTR in; if (i == 4 && rexsh_dlgproc(h, 0, 0, &v)) return v; if (i == -4 && rexsh_layer_proc(h, 0, 0, 0, &in)) return (LONG)rexsh_wndproc_unthunk(in); v = GetWindowLongA(h, i); if (i == GWL_EXSTYLE) return edge145(h, v); return i == -4 || i == 4 ? (LONG)rexsh_wndproc_unthunk((ULONG_PTR)v) : v; }
