/*
 * shimapi76.c - RetroExtender shim, batch 76: the keyboard in dialogs that
 *               hold other dialogs, on Windows NT 3.x
 * by ages2001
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
 * A modal dialog's loop is the system's own; it offers every message to the
 * thread's WH_MSGFILTER hooks first (MSGF_DIALOGBOX).  REXSHIM sets such a
 * hook while a modal dialog it created runs, and handles the keys above for
 * dialogs that hold child dialogs; a program's own loop gets the same through
 * IsDialogMessage (bound to REXSHIM on these systems).  Every other dialog
 * and every other key is left to the system.  Windows NT 3.x only.
 */
#define REXAPI
#include <windows.h>
#include "../common/rexlegacy.h"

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
    SendMessageA(b, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1, 1));
    SendMessageA(b, WM_LBUTTONUP, 0, MAKELPARAM(1, 1));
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
                    SendMessageA(GetParent(f), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(f), BN_CLICKED), (LPARAM)f);
                return 1;
            }
            d = SendMessageA(top, DM_GETDEFID, 0, 0);
            if (HIWORD(d) == DC_HASDEFID) id = LOWORD(d);
            b = GetDlgItem(top, id);
            if (!b || IsWindowEnabled(b)) SendMessageA(top, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM)b);
            return 1;
        }
        case VK_ESCAPE: case VK_CANCEL: {
            HWND b = GetDlgItem(top, IDCANCEL);
            if (!b || IsWindowEnabled(b)) SendMessageA(top, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), (LPARAM)b);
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

/* The hook lives only while a modal dialog that REXSHIM created runs on the
 * thread (one hook however deep the dialogs nest).  A hook left on a thread
 * for good was fatal on NT 3.1: a thread that ended with it (the "please
 * wait" banner thread of an NSIS installer) took the whole process along,
 * without an exception (measured: Mozilla's installer vanished after the
 * banner). */
static DWORD g_hslot = 0xFFFFFFFFUL, g_dslot = 0xFFFFFFFFUL;
static long g_slots;

static LRESULT CALLBACK hook76(int code, WPARAM wp, LPARAM lp)
{
    HHOOK h = (HHOOK)TlsGetValue(g_hslot);
    if (code == MSGF_DIALOGBOX && lp && nav76((MSG *)lp)) return 1;
    return h ? CallNextHookEx(h, code, wp, lp) : 0;
}
static int on76(void)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    if (g_slots != 2) {
        if (rexl_cas(&g_slots, 1, 0) == 0) { g_hslot = TlsAlloc(); g_dslot = TlsAlloc(); rexl_cas(&g_slots, 2, 1); }
        else while (g_slots != 2) Sleep(0);
    }
    return g_hslot != 0xFFFFFFFFUL && g_dslot != 0xFFFFFFFFUL;
}
/* around a modal dialog (shimapi25.c) */
void rexsh_dlgnav_begin(void)
{
    DWORD d;
    if (!on76()) return;
    d = (DWORD)(ULONG_PTR)TlsGetValue(g_dslot);
    if (d == 0) TlsSetValue(g_hslot, (LPVOID)SetWindowsHookExA(WH_MSGFILTER, hook76, NULL, GetCurrentThreadId()));
    TlsSetValue(g_dslot, (LPVOID)(ULONG_PTR)(d + 1));
}
void rexsh_dlgnav_end(void)
{
    DWORD d;
    if (!on76()) return;
    d = (DWORD)(ULONG_PTR)TlsGetValue(g_dslot);
    if (d == 0) return;
    TlsSetValue(g_dslot, (LPVOID)(ULONG_PTR)(d - 1));
    if (d == 1) {
        HHOOK h = (HHOOK)TlsGetValue(g_hslot);
        TlsSetValue(g_hslot, NULL);
        if (h) UnhookWindowsHookEx(h);
    }
}

/* a program's own message loop: the same keys, then the system's function */
REXAPI BOOL WINAPI rex_IsDialogMessageA(HWND dlg, LPMSG m)
{
    if (m && on76() && nav76(m)) return TRUE;
    return IsDialogMessageA(dlg, m);
}
REXAPI BOOL WINAPI rex_IsDialogMessageW(HWND dlg, LPMSG m)
{
    if (m && on76() && nav76(m)) return TRUE;
    return IsDialogMessageW(dlg, m);
}
int rexsh_dlgnav_override(const char *name)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    return !lstrcmpA(name, "IsDialogMessageA") || !lstrcmpA(name, "IsDialogMessageW") || !lstrcmpA(name, "IsDialogMessage");
}
