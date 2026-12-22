/*
 * fdtest.c - the Open dialog three ways, and why one does not come up
 * by ages2001 (RetroExtender)
 *
 *   FDTEST [-]a|w|c|s ...  (-: without the common controls)
 *    a: GetOpenFileNameA, w: GetOpenFileNameW, c: the COM
 *                         object of Windows Vista (IFileOpenDialog), s: GetSaveFileNameW
 *   Each dialog waits for the user (Esc); C:\FD.TXT gets what the call gave.
 */
#include <windows.h>
#include <commdlg.h>
#include <stdio.h>

static void out(const char *f, ...) { FILE *o = fopen("C:\\FD.TXT", "a"); va_list a; if (!o) return; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
typedef HRESULT (WINAPI *P3)(void *, const GUID *, void **); typedef HRESULT (WINAPI *P2)(void *, HWND);
int WINAPI WinMain(HINSTANCE hi, HINSTANCE pi, LPSTR cl, int sh)
{
    static char fa[1024]; static WCHAR fw[1024]; OPENFILENAMEA a; OPENFILENAMEW w; HWND h; BOOL r; HMODULE cc = *cl == '-' ? NULL : LoadLibraryA("COMCTL32.DLL"), ol; WNDCLASSA c;
    typedef BOOL (WINAPI *ICX)(void *); DWORD icx[2]; ICX ic = cc ? (ICX)GetProcAddress(cc, "InitCommonControlsEx") : NULL;
    icx[0] = 8; icx[1] = 0xFFFF; out("common controls %d", ic ? ic(icx) : -1);
    memset(&c, 0, sizeof c); c.lpfnWndProc = DefWindowProcA; c.hInstance = hi; c.lpszClassName = "FdTest"; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); c.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&c); h = CreateWindowA("FdTest", "FDTEST", WS_OVERLAPPEDWINDOW, 20, 20, 500, 380, NULL, NULL, hi, NULL); ShowWindow(h, sh); UpdateWindow(h);
    for (; *cl; cl++) {
        SetLastError(0);
        if (*cl == 'a') {
            memset(&a, 0, sizeof a); a.lStructSize = 76; a.hwndOwner = h; a.lpstrFilter = "All files\0*.*\0"; a.lpstrFile = fa; a.nMaxFile = sizeof fa; a.Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | 0x80000;
            r = GetOpenFileNameA(&a); out("GetOpenFileNameA %d, extended error %04lx, last error %lu, file '%s'", r, CommDlgExtendedError(), GetLastError(), fa);
        } else if (*cl == 'w' || *cl == 's') {
            memset(&w, 0, sizeof w); w.lStructSize = 76; w.hwndOwner = h; w.lpstrFilter = L"All files\0*.*\0"; w.lpstrFile = fw; w.nMaxFile = 1024; w.Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | 0x80000;
            r = *cl == 'w' ? GetOpenFileNameW(&w) : GetSaveFileNameW(&w); wsprintfA(fa, "%ls", fw); out("Get%sFileNameW %d, extended error %04lx, last error %lu, file '%s'", *cl == 'w' ? "Open" : "Save", r, CommDlgExtendedError(), GetLastError(), fa);
        } else if (*cl == 'c' && (ol = LoadLibraryA("OLE32.DLL")) != NULL) {
            static const GUID cls = { 0xdc1c5a9c, 0xe88a, 0x4dde, { 0xa5,0xa1,0x60,0xf8,0x2a,0x20,0xae,0xf7 } }, iid = { 0xd57c7288, 0xd4ad, 0x4768, { 0xbe,0x02,0x9d,0x96,0x95,0x32,0xd9,0x60 } };
            typedef HRESULT (WINAPI *CI)(void *); typedef HRESULT (WINAPI *CC)(const GUID *, void *, DWORD, const GUID *, void **);
            CI in = (CI)GetProcAddress(ol, "CoInitialize"); CC cr = (CC)GetProcAddress(ol, "CoCreateInstance"); void *d = NULL; HRESULT x = in(NULL), y = cr(&cls, NULL, 1, &iid, &d);
            out("CoInitialize %08lx CoCreateInstance %08lx", x, y);
            if (d) { x = ((P2)(*(void ***)d)[3])(d, h); out("Show %08lx, extended error %04lx, last error %lu", x, CommDlgExtendedError(), GetLastError()); }
        }
    }
    {   static const char *const n[] = { "COMCTL32.DLL", "RXCOMCTL.DLL", "SHELL32.DLL" }; int i; WNDCLASSA k;
        for (i = 0; i < 3; i++) out("%s %p", n[i], (void *)GetModuleHandleA(n[i]));
        if (GetClassInfoA(hi, "SysListView32", &k)) out("SysListView32: procedure %p", (void *)k.lpfnWndProc); else out("no SysListView32");
    }
    out("end");
    return 0;
}
