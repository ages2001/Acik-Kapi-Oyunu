/*
 * shimapi76.c - RetroExtender shim, batch 76: the keyboard in dialogs that
 *               hold other dialogs, on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Since Windows 95 a dialog can hold child dialogs (DS_CONTROL,
 * WS_EX_CONTROLPARENT): Tab walks through the controls of all of them,
 * Enter presses the outer dialog's default button, Esc its Cancel button, and
 * Alt+letter finds its control wherever it is.  Installer wizards are built
 * that way - an outer dialog with Back / Next / Cancel and one child dialog
 * per page.  Windows NT 3.x looks at the direct children of one dialog only:
 * with the focus inside a page, Enter and Alt+N did nothing and Tab never
 * left the page (measured: Mozilla's Firefox installer on NT 3.1 - the mouse
 * was the only way to "Next").
 *
 * REXSHIM handles the keys above for dialogs that hold child dialogs, in
 * IsDialogMessage (bound to REXSHIM on these systems) - a program's own
 * message loop calls it, and so does the loop of a modal dialog, which
 * REXSHIM runs itself there (shimapi25.c, with EndDialog).  Every other
 * dialog and every other key is left to the system.  Windows NT 3.x only.
 *
 * (A WH_MSGFILTER hook would reach the system's own modal loop too, but it is
 * not safe on NT 3.1: with the hook on the installer's thread, the process
 * vanished - no exception, no exit code - as soon as a second thread put its
 * "please wait" dialog on top of the wizard.  Measured twice, with the hook
 * set per thread and set only around the modal dialog.)
 */
#define REXAPI
#include <windows.h>
#include "rex.h"
#include "../common/rexlegacy.h"
int rexsh_cmpia(LPCSTR a, LPCSTR b);            /* shimhost.h */
#define lstrcmpiA(a, b) rexsh_cmpia(a, b)

#define MAXC 256
typedef struct { HWND w[MAXC]; int n, nested; } LIST76;

static int isdlg76(HWND w)
{
    char c[16];
    return GetClassNameA(w, c, sizeof c) == 6 && !lstrcmpA(c, "#32770");
}
static HWND top76(HWND w)
{
    while (w && (GetWindowLongA(w, GWL_STYLE) & WS_CHILD)) w = GetParent(w);
    return w;
}
/* the controls of dlg and of its child dialogs, in tab (z) order */
static void list76(HWND dlg, LIST76 *l, int depth)
{
    HWND c;
    for (c = GetWindow(dlg, GW_CHILD); c && l->n < MAXC; c = GetWindow(c, GW_HWNDNEXT)) {
        LONG st = GetWindowLongA(c, GWL_STYLE);
        if (!(st & WS_VISIBLE) || (st & WS_DISABLED)) continue;
        if (depth < 6 && isdlg76(c)) { l->nested = 1; list76(c, l, depth + 1); }
        else l->w[l->n++] = c;
    }
}
/* index of w (or of the listed control it belongs to: a combo box's edit field), -1 */
static int find76(const LIST76 *l, HWND w)
{
    int i;
    for (; w; w = (GetWindowLongA(w, GWL_STYLE) & WS_CHILD) ? GetParent(w) : NULL)
        for (i = 0; i < l->n; i++) if (l->w[i] == w) return i;
    return -1;
}
static void focus76(HWND top, HWND w) { SendMessageA(top, WM_NEXTDLGCTL, (WPARAM)w, 1); }
static void click76(HWND b)
{
    PostMessageA(b, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1, 1));     /* (through the queue, as the mouse does it) */
    PostMessageA(b, WM_LBUTTONUP, 0, MAKELPARAM(1, 1));
}
static int class76(HWND w, const char *name)
{
    char c[24];
    return GetClassNameA(w, c, sizeof c) && !lstrcmpiA(c, name);
}
/* the letter after a single '&' in a control's text, upper case; 0 = none */
static int mnem76(HWND w)
{
    char t[160], u[2]; int i;
    if (!GetWindowTextA(w, t, sizeof t)) return 0;
    for (i = 0; t[i]; i++) {
        if (t[i] != '&') { if (IsDBCSLeadByte((BYTE)t[i]) && t[i + 1]) i++; continue; }
        if (t[i + 1] == '&') { i++; continue; }
        if (!t[i + 1]) return 0;
        u[0] = t[i + 1]; u[1] = 0; CharUpperA(u);
        return (BYTE)u[0];
    }
    return 0;
}
static HWND tabstop76(const LIST76 *l, int from, int step)
{
    int i, k;
    for (k = 0, i = from; k < l->n; k++) {
        i += step;
        if (i >= l->n) i = 0;
        if (i < 0) i = l->n - 1;
        if (GetWindowLongA(l->w[i], GWL_STYLE) & WS_TABSTOP) return l->w[i];
    }
    return NULL;
}

/* 1 = the message was a key this file handles, and it is done */
static int nav76(MSG *m)
{
    HWND ctl = m->hwnd, top; LIST76 l; LRESULT code; int cur;
    if (m->message != WM_KEYDOWN && m->message != WM_SYSCHAR && m->message != WM_CHAR) return 0;
    if (!ctl || !(GetWindowLongA(ctl, GWL_STYLE) & WS_CHILD)) return 0;
    top = top76(ctl);
    if (!top || !isdlg76(top)) return 0;
    l.n = 0; l.nested = 0;
    list76(top, &l, 0);
    if (!l.nested || !l.n) return 0;                      /* a plain dialog: the system's own rules */
    cur = find76(&l, ctl);
    code = SendMessageA(ctl, WM_GETDLGCODE, m->message == WM_KEYDOWN ? m->wParam : 0, (LPARAM)m);
    if (m->message == WM_KEYDOWN) {
        if (code & (DLGC_WANTALLKEYS | DLGC_WANTMESSAGE)) return 0;
        switch (m->wParam) {
        case VK_TAB: {
            HWND nx;
            if (code & DLGC_WANTTAB) return 0;
            nx = tabstop76(&l, cur < 0 ? (GetKeyState(VK_SHIFT) < 0 ? 0 : l.n - 1) : cur, GetKeyState(VK_SHIFT) < 0 ? -1 : 1);
            if (nx) focus76(top, nx);
            return 1;
        }
        case VK_RETURN: case VK_EXECUTE: {
            HWND f = GetFocus(), b; LRESULT d; int id = IDOK;
            if (f && top76(f) == top && (SendMessageA(f, WM_GETDLGCODE, 0, 0) & (DLGC_DEFPUSHBUTTON | DLGC_UNDEFPUSHBUTTON))) {
                if (IsWindowEnabled(f))
                    PostMessageA(GetParent(f), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(f), BN_CLICKED), (LPARAM)f);
                return 1;
            }
            d = SendMessageA(top, DM_GETDEFID, 0, 0);
            if (HIWORD(d) == DC_HASDEFID) id = LOWORD(d);
            b = GetDlgItem(top, id);
            /* as a click on the default button would do it: the focus goes to
             * the button, and the command arrives through the message queue.
             * (Sent from here, with the focus left inside the page, Mozilla's
             * installer never came back from its "please wait" banner on
             * NT 3.1 - measured; with a mouse click on Next it did.) */
            if (b && IsWindowEnabled(b)) { focus76(top, b); PostMessageA(top, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM)b); }
            else if (!b) PostMessageA(top, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), 0);
            return 1;
        }
        case VK_ESCAPE: case VK_CANCEL: {
            HWND b = GetDlgItem(top, IDCANCEL);
            if (!b || IsWindowEnabled(b)) PostMessageA(top, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), (LPARAM)b);
            return 1;
        }
        }
        return 0;                                         /* arrows, the rest: the system, inside the control's own dialog */
    }
    /* a letter: with Alt always, without it when the control takes no text */
    if (m->message == WM_CHAR && (code & (DLGC_WANTCHARS | DLGC_WANTMESSAGE | DLGC_WANTALLKEYS))) return 0;
    if (m->wParam <= ' ' || m->wParam > 255) return 0;
    {
        char u[2]; int want, k, i;
        u[0] = (char)m->wParam; u[1] = 0; CharUpperA(u); want = (BYTE)u[0];
        for (k = 1, i = cur; k <= l.n; k++) {
            HWND w; int st;
            i = (cur < 0 ? k - 1 : cur + k) % l.n;
            w = l.w[i];
            if (!class76(w, "Button") && !class76(w, "Static")) continue;
            if (mnem76(w) != want) continue;
            st = (int)(GetWindowLongA(w, GWL_STYLE) & 0x0F);
            if (class76(w, "Static") || st == BS_GROUPBOX) {         /* a label: the control after it */
                HWND nx = tabstop76(&l, i, 1);
                if (nx) focus76(top, nx);
                return 1;
            }
            focus76(top, w);
            click76(w);
            return 1;
        }
    }
    return 0;
}

static int on76(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}
/* A window that is no dialog box but uses IsDialogMessage (the set-ups made
 * with WiX): since Windows 95 Enter presses the push button that has the
 * focus; NT 3.x asks the window for its default button only, and an ordinary
 * window has none (Python's set-up on NT 3.51: Enter on "Close" did nothing). */
static int enter76(HWND dlg, MSG *m)
{
    HWND b = m->hwnd, top; LRESULT c;
    if (m->message != WM_KEYDOWN || m->wParam != VK_RETURN || !dlg || !b || b == dlg || !IsChild(dlg, b)) return 0;
    top = top76(b);
    if (!top || isdlg76(top) || isdlg76(dlg)) return 0;
    c = SendMessageA(b, WM_GETDLGCODE, m->wParam, (LPARAM)m);
    if ((c & (DLGC_WANTALLKEYS | DLGC_WANTMESSAGE)) || !(c & (DLGC_DEFPUSHBUTTON | DLGC_UNDEFPUSHBUTTON))) return 0;
    if (IsWindowEnabled(b)) PostMessageA(GetParent(b), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(b), BN_CLICKED), (LPARAM)b);
    return 1;
}
int rexsh_dlgnav_on(void) { return on76(); }
int rexsh_dlgnav_msg(MSG *m) { return m && nav76(m); }

/* a program's own message loop: the same keys, then the system's function, which sends the message on (shimapi452.c: the right button) */
void rexsh_ctx_sent(const MSG *m);
int rexsh_turn_in(const MSG *m, DWORD *t); void rexsh_turn_out(DWORD t);     /* shimapi470.c */
REXAPI BOOL WINAPI rex_IsDialogMessageA(HWND dlg, LPMSG m)
{
    DWORD t; int in; BOOL r;
    if (m && on76() && (nav76(m) || enter76(dlg, m))) return TRUE;
    { MSG c; if (m) c = *m; in = m && rexsh_turn_in(m, &t); r = IsDialogMessageA(dlg, m); if (in) rexsh_turn_out(t); if (r && m) rexsh_ctx_sent(&c); return r; }      /* (it dispatches itself: Chrome's updater) */
}
REXAPI BOOL WINAPI rex_IsDialogMessageW(HWND dlg, LPMSG m)
{
    DWORD t; int in; BOOL r;
    if (m && on76() && (nav76(m) || enter76(dlg, m))) return TRUE;
    { MSG c; if (m) c = *m; in = m && rexsh_turn_in(m, &t); r = IsDialogMessageW(dlg, m); if (in) rexsh_turn_out(t); if (r && m) rexsh_ctx_sent(&c); return r; }      /* (it dispatches itself: Chrome's updater) */
}
int rexsh_dlgnav_override(const char *name)
{
    if (!on76()) return 0;
    return !rexl_ncmp(name, "IsDialogMessageA") || !rexl_ncmp(name, "IsDialogMessageW") || !rexl_ncmp(name, "IsDialogMessage") ||
           !rexl_ncmp(name, "EndDialog");
}
