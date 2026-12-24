/* a wizard whose page has no caption and names the sheet itself in PSN_SETACTIVE */
#include <windows.h>
#include <prsht.h>
#include <string.h>
static BYTE T[2][256];
static void tpl(BYTE *b) { DLGTEMPLATE *t = (DLGTEMPLATE *)b; memset(b, 0, 256); t->style = WS_CHILD | WS_DISABLED | WS_CAPTION; t->cx = 200; t->cy = 100; }
static BOOL CALLBACK pg(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_NOTIFY && ((NMHDR *)l)->code == PSN_SETACTIVE) {
        SetWindowTextW(GetParent(h), GetPropA(h, "n") ? L"Second name" : L"Name from the page"); SetWindowLongA(h, 0, 0);
        PostMessageA(GetParent(h), PSM_SETWIZBUTTONS, 0, PSWIZB_NEXT | PSWIZB_BACK); return TRUE;
    }
    return FALSE;
}
int WINAPI WinMain(HINSTANCE i, HINSTANCE p, LPSTR c, int s)
{
    PROPSHEETPAGEW q[2]; PROPSHEETHEADERW h; int k;
    memset(q, 0, sizeof q); memset(&h, 0, sizeof h);
    for (k = 0; k < 2; k++) { tpl(T[k]); q[k].dwSize = PROPSHEETPAGEW_V1_SIZE; q[k].dwFlags = PSP_DLGINDIRECT; q[k].hInstance = i; q[k].pResource = (void *)T[k]; q[k].pfnDlgProc = (DLGPROC)pg; }
    h.dwSize = PROPSHEETHEADERW_V1_SIZE; h.dwFlags = PSH_PROPSHEETPAGE | PSH_WIZARD; h.hInstance = i; h.nPages = 2; h.ppsp = q;
    return PropertySheetW(&h);
}
