/* lvtest.c - does a report-mode list view show its labels?
 *
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test)
 *
 * An ANSI program in the style of a VCL application: list views in report
 * mode whose labels and images are supplied through LVN_GETDISPINFOA, one of
 * them a virtual (LVS_OWNERDATA) list.  After painting, the label area of
 * each row is read back from the screen and the rows that carry text are
 * counted.  The first part probes DrawTextW with the format bits the list
 * view and the header control use.  Writes LVTEST.TXT next to the program
 * (C:\REXT\LVTEST.TXT when that folder exists).
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

#ifndef LVS_OWNERDATA
#define LVS_OWNERDATA 0x1000
#endif
#ifndef LVM_SETITEMCOUNT
#define LVM_SETITEMCOUNT (LVM_FIRST + 47)
#endif
#ifndef NF_QUERY
#define NF_QUERY 3
#define NF_REQUERY 4
#endif
#ifndef WM_NOTIFYFORMAT
#define WM_NOTIFYFORMAT 0x0055
#endif

static FILE *g_f;
static HWND g_lv[4];
static int g_codes[4][8];                     /* notification counts: A text, W text, other */
static int g_answer;                          /* what the parent answers to WM_NOTIFYFORMAT: 0 = DefWindowProc */

static int inked(HDC dc, int l, int t, int r, int b)
{
    int x, y, n = 0; COLORREF bg = GetPixel(dc, r - 1, t);
    for (y = t; y < b; y++) for (x = l; x < r; x++) if (GetPixel(dc, x, y) != bg) n++;
    return n;
}

static void probe(void)
{
    static const struct { UINT f; const char *what; } t[] = {
        { 0x00000024, "DT_VCENTER|DT_SINGLELINE" },
        { 0x00000824, "+DT_NOPREFIX" },
        { 0x00002824, "+DT_EDITCONTROL" },
        { 0x00008824, "+DT_END_ELLIPSIS" },
        { 0x00004824, "+DT_PATH_ELLIPSIS" },
        { 0x00040824, "+DT_WORD_ELLIPSIS" },
        { 0x00010824, "+DT_MODIFYSTRING" },
        { 0x00020824, "+DT_RTLREADING" },
        { 0x00100824, "+DT_HIDEPREFIX" },
        { 0x0004a824, "list view label (report)" },
        { 0x00008024, "header label" },
        { 0x00000c24, "+DT_CALCRECT|DT_NOPREFIX" },
    };
    HDC sc = GetDC(NULL), dc = CreateCompatibleDC(sc);
    HBITMAP bm = CreateCompatibleBitmap(sc, 200, 24), ob;
    HFONT of; int i;
    ob = (HBITMAP)SelectObject(dc, bm);
    of = (HFONT)SelectObject(dc, GetStockObject(ANSI_VAR_FONT));
    fprintf(g_f, "DrawTextW probe (200x24 bitmap, text \"Sample label\")\r\n");
    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++) {
        RECT r; int rv; DWORD e; WCHAR s[32];
        lstrcpyW(s, L"Sample label");
        SetRect(&r, 0, 0, 200, 24); FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
        SetRect(&r, 2, 2, 198, 22); SetLastError(0);
        rv = DrawTextW(dc, s, -1, &r, t[i].f); e = GetLastError();
        fprintf(g_f, "  %08x %-28s ret=%d err=%lu ink=%d rect=(%ld,%ld,%ld,%ld)\r\n", t[i].f, t[i].what, rv, e,
                inked(dc, 0, 0, 200, 24), r.left, r.top, r.right, r.bottom);
    }
    {
        RECT r; int rv; SetRect(&r, 0, 0, 200, 24); FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
        SetRect(&r, 2, 2, 60, 22);
        rv = DrawTextW(dc, L"A label that is far too long for its rectangle", -1, &r, 0x8824);
        fprintf(g_f, "  end ellipsis in a 58 pixel rectangle: ret=%d ink=%d, ink right of the rectangle=%d\r\n", rv,
                inked(dc, 0, 0, 200, 24), inked(dc, 61, 0, 200, 24));
    }
    SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc); ReleaseDC(NULL, sc);
}

static const char *const g_name[6] = { "ALPHA.TXT", "BRAVO.ISO", "CHARLIE.BIN", "DELTA", "ECHO.DAT", "FOXTROT.IMG" };

static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_NOTIFYFORMAT && g_answer) return g_answer;
    if (m == WM_NOTIFY) {
        NMHDR *n = (NMHDR *)l; int k;
        for (k = 0; k < 4; k++) if (n->hwndFrom == g_lv[k]) break;
        if (k < 4) {
            if (n->code == LVN_GETDISPINFOA) {
                LV_DISPINFOA *d = (LV_DISPINFOA *)l;
                g_codes[k][0]++;
                if (d->item.mask & LVIF_TEXT) {
                    if (d->item.iSubItem == 0) lstrcpynA(d->item.pszText, g_name[d->item.iItem % 6], d->item.cchTextMax);
                    else wsprintfA(d->item.pszText, "%d KB", 100 + d->item.iItem);
                    g_codes[k][3]++;
                }
                if (d->item.mask & LVIF_IMAGE) d->item.iImage = d->item.iItem & 1;
                return 0;
            }
            if (n->code == LVN_GETDISPINFOW) {
                LV_DISPINFOW *d = (LV_DISPINFOW *)l;
                g_codes[k][1]++;
                if (d->item.mask & LVIF_TEXT) {
                    WCHAR b[40];
                    if (d->item.iSubItem == 0) MultiByteToWideChar(CP_ACP, 0, g_name[d->item.iItem % 6], -1, b, 40);
                    else { char a[40]; wsprintfA(a, "%d KB", 100 + d->item.iItem); MultiByteToWideChar(CP_ACP, 0, a, -1, b, 40); }
                    lstrcpynW(d->item.pszText, b, d->item.cchTextMax);
                }
                if (d->item.mask & LVIF_IMAGE) d->item.iImage = d->item.iItem & 1;
                return 0;
            }
            g_codes[k][2]++;
        }
    }
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcA(h, m, w, l);
}

static void pump(DWORD ms)
{
    DWORD t = GetTickCount(); MSG m;
    while (GetTickCount() - t < ms) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        Sleep(10);
    }
}

static HWND mklist(HWND par, HINSTANCE hi, int k, int x, int y, DWORD style, HIMAGELIST il, int mode)
{
    HWND lv = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | LVS_REPORT | style,
                              x, y, 300, 150, par, (HMENU)(INT_PTR)(100 + k), hi, NULL);
    LV_COLUMNA c; int i;
    g_lv[k] = lv; if (!lv) return NULL;
    if (il) SendMessageA(lv, LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM)il);
    memset(&c, 0, sizeof c); c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
    c.pszText = (LPSTR)"Filename"; c.cx = 170; SendMessageA(lv, LVM_INSERTCOLUMNA, 0, (LPARAM)&c);
    c.pszText = (LPSTR)"Size"; c.cx = 90; c.fmt = LVCFMT_RIGHT; c.iSubItem = 1; SendMessageA(lv, LVM_INSERTCOLUMNA, 1, (LPARAM)&c);
    if (mode == 2) { SendMessageA(lv, LVM_SETITEMCOUNT, 6, 0); return lv; }
    for (i = 0; i < 6; i++) {
        LV_ITEMA it; char size[24];
        memset(&it, 0, sizeof it); it.mask = LVIF_TEXT | LVIF_IMAGE; it.iItem = i;
        it.pszText = mode ? LPSTR_TEXTCALLBACKA : (LPSTR)g_name[i]; it.iImage = mode ? I_IMAGECALLBACK : (i & 1);
        SendMessageA(lv, LVM_INSERTITEMA, 0, (LPARAM)&it);
        if (!mode) {
            wsprintfA(size, "%d KB", 100 + i);
            memset(&it, 0, sizeof it); it.mask = LVIF_TEXT; it.iItem = i; it.iSubItem = 1; it.pszText = size;
            SendMessageA(lv, LVM_SETITEMA, 0, (LPARAM)&it);
        } else {
            memset(&it, 0, sizeof it); it.mask = LVIF_TEXT; it.iItem = i; it.iSubItem = 1; it.pszText = LPSTR_TEXTCALLBACKA;
            SendMessageA(lv, LVM_SETITEMA, 0, (LPARAM)&it);
        }
    }
    return lv;
}

static void report(int k, const char *what)
{
    HWND lv = g_lv[k]; HDC dc; int i, rows = 0, sub = 0, head; RECT rc;
    if (!lv) { fprintf(g_f, "  %-34s NOT CREATED (err %lu)\r\n", what, GetLastError()); return; }
    InvalidateRect(lv, NULL, TRUE); UpdateWindow(lv); pump(300);
    dc = GetDC(lv);
    for (i = 0; i < 6; i++) {
        memset(&rc, 0, sizeof rc); rc.left = LVIR_LABEL;
        if (!SendMessageA(lv, LVM_GETITEMRECT, i, (LPARAM)&rc)) continue;
        if (inked(dc, rc.left + 2, rc.top + 1, rc.right - 2, rc.bottom - 1) > 8) rows++;
        if (inked(dc, 172, rc.top + 1, 258, rc.bottom - 1) > 8) sub++;
    }
    ReleaseDC(lv, dc);
    {
        HWND hd = GetWindow(lv, GW_CHILD); HDC hdc; RECT hr;
        head = -1;
        if (hd) { GetClientRect(hd, &hr); hdc = GetDC(hd); head = inked(hdc, 4, 2, 160, hr.bottom - 3); ReleaseDC(hd, hdc); }
    }
    fprintf(g_f, "  %-34s labels %d/6  subitems %d/6  header ink %d  GETDISPINFOA %d (text %d)  GETDISPINFOW %d  other %d  format(NF_QUERY)=%ld\r\n",
            what, rows, sub, head, g_codes[k][0], g_codes[k][3], g_codes[k][1], g_codes[k][2],
            (long)SendMessageA(lv, WM_NOTIFYFORMAT, 0, NF_QUERY));
    fflush(g_f);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cl, int sh)
{
    WNDCLASSA wc; HWND w; HIMAGELIST il; HICON ic; char path[MAX_PATH], *p; int pass;
    (void)hp; (void)cl; (void)sh;
    g_f = fopen("C:\\REXT\\LVTEST.TXT", "wb");
    if (!g_f) {
        GetModuleFileNameA(NULL, path, sizeof path); p = strrchr(path, '\\'); if (p) lstrcpyA(p + 1, "LVTEST.TXT");
        g_f = fopen(path, "wb"); if (!g_f) return 1;
    }
    fprintf(g_f, "GetVersion=%08lx\r\n", GetVersion());
    probe(); fflush(g_f);
    InitCommonControls();
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = hi; wc.lpszClassName = "RexLvTest";
    wc.hbrBackground = (HBRUSH)GetStockObject(LTGRAY_BRUSH); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    il = ImageList_Create(16, 16, ILC_COLOR | ILC_MASK, 2, 2);
    ic = LoadIcon(NULL, IDI_APPLICATION); ImageList_AddIcon(il, ic); ic = LoadIcon(NULL, IDI_ASTERISK); ImageList_AddIcon(il, ic);
    for (pass = 0; pass < 3; pass++) {
        static const char *const pn[3] = { "parent leaves WM_NOTIFYFORMAT to DefWindowProc", "parent answers NFR_ANSI",
                                           "parent answers NFR_UNICODE" };
        int k;
        g_answer = pass; memset(g_codes, 0, sizeof g_codes);
        w = CreateWindowExA(0, "RexLvTest", "list view test", WS_OVERLAPPEDWINDOW, 10, 10, 660, 380, NULL, NULL, hi, NULL);
        ShowWindow(w, SW_SHOW); SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); UpdateWindow(w);
        mklist(w, hi, 0, 10, 10, 0, il, 0);
        mklist(w, hi, 1, 330, 10, 0, il, 1);
        mklist(w, hi, 2, 10, 180, LVS_OWNERDATA, il, 2);
        mklist(w, hi, 3, 330, 180, 0, il, 1);
        pump(600);
        fprintf(g_f, "pass %d: %s (DefWindowProc gives %ld)\r\n", pass, pn[pass],
                (long)DefWindowProcA(w, WM_NOTIFYFORMAT, (WPARAM)g_lv[0], NF_QUERY));
        report(0, "static text");
        report(1, "callback text and image");
        report(2, "virtual list (LVS_OWNERDATA)");
        if (g_lv[3]) {
            long rq = (long)SendMessageA(g_lv[3], WM_NOTIFYFORMAT, (WPARAM)w, NF_REQUERY);
            fprintf(g_f, "  NF_REQUERY sent to the fourth list returned %ld\r\n", rq);
            memset(g_codes[3], 0, sizeof g_codes[3]);
        }
        report(3, "callback text after NF_REQUERY");
        for (k = 0; k < 4; k++) g_lv[k] = NULL;
        if (pass < 2) { DestroyWindow(w); { MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) ; } }
    }
    fprintf(g_f, "done\r\n"); fclose(g_f);
    pump(cl && cl[0] ? 8000 : 2500);
    return 0;
}
