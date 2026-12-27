/*
 * fdtest.c - the Open dialog three ways, and why one does not come up
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender)
 *
 *   FDTEST [-]a|w|c|s ...  (-: without the common controls)
 *    a: GetOpenFileNameA, w: GetOpenFileNameW, c: the COM
 *                         object of Windows Vista (IFileOpenDialog), s: GetSaveFileNameW
 *    x, y: the object with every kind of control of its own and events (open, save), f: a folder
 *   Each dialog waits for the user (Esc); C:\FD.TXT gets what the call gave.
 */
#include <windows.h>
#include <commdlg.h>
#include <stdio.h>

static void out(const char *f, ...) { FILE *o = fopen("C:\\FD.TXT", "a"); va_list a; if (!o) return; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
typedef HRESULT (WINAPI *P3)(void *, const GUID *, void **); typedef HRESULT (WINAPI *P2)(void *, HWND);

/* ---- the object's events (IFileDialogEvents, IFileDialogControlEvents) ---- */
#define M(p, n) ((*(void ***)(p))[n])
#define CALL0(p, n) ((HRESULT (WINAPI *)(void *))M(p, n))(p)
#define CALL1(p, n, a) ((HRESULT (WINAPI *)(void *, DWORD_PTR))M(p, n))(p, (DWORD_PTR)(a))
#define CALL2(p, n, a, b) ((HRESULT (WINAPI *)(void *, DWORD_PTR, DWORD_PTR))M(p, n))(p, (DWORD_PTR)(a), (DWORD_PTR)(b))
#define CALL3(p, n, a, b, c) ((HRESULT (WINAPI *)(void *, DWORD_PTR, DWORD_PTR, DWORD_PTR))M(p, n))(p, (DWORD_PTR)(a), (DWORD_PTR)(b), (DWORD_PTR)(c))
static const GUID CLS_O = { 0xdc1c5a9c, 0xe88a, 0x4dde, { 0xa5,0xa1,0x60,0xf8,0x2a,0x20,0xae,0xf7 } }, CLS_S = { 0xc0b4e2f3, 0xba21, 0x4773, { 0x8d,0xba,0x33,0x5e,0xc9,0x46,0xeb,0x8b } };
static const GUID IID_D = { 0x42f85136, 0xdb7e, 0x439c, { 0x85,0xf1,0xe4,0x07,0x5d,0x13,0x5f,0xc8 } }, IID_C = { 0xe6fdd21a, 0x163f, 0x4975, { 0x9c,0x8c,0xa6,0x9f,0x1b,0xa3,0x70,0x34 } };
static const GUID IID_U = { 0, 0, 0, { 0xc0,0,0,0,0,0,0,0x46 } }, IID_E = { 0x973510db, 0x7d7f, 0x452b, { 0x89,0x75,0x74,0xa8,0x58,0x28,0xd3,0x54 } }, IID_CE = { 0x36116642, 0xd713, 0x4b97, { 0x9b,0x83,0x74,0x84,0xa9,0xd0,0x04,0x33 } };
typedef struct { void *const *v, *const *vc; } EV; static EV g_ev; static void *g_dlg, *g_cu;
static void name(const char *what, void *item)             /* an IShellItem's path */
{
    LPWSTR p = NULL; char a[600]; a[0] = 0;
    if (item && CALL2(item, 5, 0x80058000UL, &p) == S_OK && p) WideCharToMultiByte(CP_ACP, 0, p, -1, a, sizeof a, NULL, NULL);
    out("  %s '%s'", what, a);
}
static void now(const char *what)
{
    void *it = NULL; LPWSTR n = NULL; UINT ty = 0; HRESULT h; char a[600]; out(" %s", what);
    h = CALL1(g_dlg, 13, &it); if (h == S_OK) { name("folder", it); CALL0(it, 2); } else out("  GetFolder %08lx", h);
    it = NULL; h = CALL1(g_dlg, 14, &it); if (h == S_OK) { name("selection", it); CALL0(it, 2); } else out("  GetCurrentSelection %08lx", h);
    h = CALL1(g_dlg, 16, &n); a[0] = 0; if (n) WideCharToMultiByte(CP_ACP, 0, n, -1, a, sizeof a, NULL, NULL); CALL1(g_dlg, 6, &ty); out("  name %08lx '%s' type %u", h, a, ty);
}
static HRESULT WINAPI e_QI(EV *t, const GUID *i, void **o)
{ if (!memcmp(i, &IID_U, 16) || !memcmp(i, &IID_E, 16)) *o = &t->v; else if (!memcmp(i, &IID_CE, 16)) *o = &t->vc; else { *o = NULL; return 0x80004002L; } return S_OK; }
static HRESULT WINAPI c_QI(void *t, const GUID *i, void **o) { return e_QI(&g_ev, i, o); }
static ULONG WINAPI e_Ref(void *t) { return 1; }
static HRESULT WINAPI e_OnFileOk(void *t, void *d)
{ LPWSTR s = NULL; DWORD n = 0; BOOL k = 0; void *it = NULL; now("OnFileOk"); if (CALL1(d, 20, &it) == S_OK) { name("result", it); CALL0(it, 2); }
  CALL2(g_cu, 15, 12, &s); out("  edit '%ls'", s ? s : L"?"); CALL2(g_cu, 17, 11, &k); CALL2(g_cu, 24, 14, &n); out("  check %d list %lu", k, n); n = 99; CALL2(g_cu, 24, 16, &n); out("  radio %lu", n); n = 99; CALL2(g_cu, 24, 20, &n); out("  open button %lu", n); return S_OK; }
static HRESULT WINAPI e_OnFolderChanging(void *t, void *d, void *f) { out("OnFolderChanging"); name("to", f); return S_OK; }
static HRESULT WINAPI e_OnFolderChange(void *t, void *d) { now("OnFolderChange"); return S_OK; }
static HRESULT WINAPI e_OnSelectionChange(void *t, void *d) { now("OnSelectionChange"); return S_OK; }
static HRESULT WINAPI e_OnShareViolation(void *t, void *d, void *f, int *r) { name("OnShareViolation", f); return S_OK; }
static HRESULT WINAPI e_OnTypeChange(void *t, void *d) { now("OnTypeChange"); return S_OK; }
static HRESULT WINAPI e_OnOverwrite(void *t, void *d, void *f, int *r) { name("OnOverwrite", f); return S_OK; }
static HRESULT WINAPI c_OnItemSelected(void *t, void *c, DWORD id, DWORD i) { out("OnItemSelected %lu %lu", id, i); if (id == 14) CALL2(g_cu, 14, 13, i == 2 ? 2 : 3); return S_OK; }
static HRESULT WINAPI c_OnButtonClicked(void *t, void *c, DWORD id) { out("OnButtonClicked %lu", id); if (id == 13) CALL1(g_dlg, 23, 0x80004005L); return S_OK; }
static HRESULT WINAPI c_OnCheckButtonToggled(void *t, void *c, DWORD id, BOOL on) { out("OnCheckButtonToggled %lu %d", id, on); CALL1(g_dlg, 5, on ? 1 : 3); return S_OK; }
static HRESULT WINAPI c_OnControlActivating(void *t, void *c, DWORD id) { out("OnControlActivating %lu", id); return S_OK; }
static void *const g_ve[] = { (void *)e_QI, (void *)e_Ref, (void *)e_Ref, (void *)e_OnFileOk, (void *)e_OnFolderChanging, (void *)e_OnFolderChange, (void *)e_OnSelectionChange, (void *)e_OnShareViolation, (void *)e_OnTypeChange, (void *)e_OnOverwrite };
static void *const g_vc[] = { (void *)c_QI, (void *)e_Ref, (void *)e_Ref, (void *)c_OnItemSelected, (void *)c_OnButtonClicked, (void *)c_OnCheckButtonToggled, (void *)c_OnControlActivating };
static void object(int kind, HWND h)
{
    typedef HRESULT (WINAPI *CI)(void *); typedef HRESULT (WINAPI *CC)(const GUID *, void *, DWORD, const GUID *, void **);
    static const struct { LPCWSTR n, s; } ty[] = { { L"Text", L"*.txt" }, { L"Web pages", L"*.html;*.htm" }, { L"All files", L"*.*" } };
    HMODULE ol = LoadLibraryA("OLE32.DLL"); CI in = ol ? (CI)GetProcAddress(ol, "CoInitialize") : NULL; CC cr = ol ? (CC)GetProcAddress(ol, "CoCreateInstance") : NULL; HRESULT x; DWORD ck = 0; void *it = NULL;
    if (!in || !cr) { out("no OLE32"); return; }
    in(NULL); x = cr(kind == 'y' ? &CLS_S : &CLS_O, NULL, 1, &IID_D, &g_dlg); out("CoCreateInstance %08lx", x); if (x != S_OK) return;
    x = CALL2(g_dlg, 0, &IID_C, &g_cu); out("IFileDialogCustomize %08lx", x);
    g_ev.v = g_ve; g_ev.vc = g_vc; x = CALL2(g_dlg, 7, &g_ev, &ck); out("Advise %08lx %lu", x, ck);
    if (kind == 'f') { CALL1(g_dlg, 9, 0x868); CALL1(g_dlg, 17, L"Choose a folder"); }
    else { out("SetFileTypes %08lx", CALL2(g_dlg, 4, 3, ty)); CALL1(g_dlg, 5, 1); CALL1(g_dlg, 22, L"txt"); if (kind == 'y') CALL1(g_dlg, 15, L"New file"); }
    if (g_cu) {
        CALL2(g_cu, 26, 10, L"The group:"); CALL3(g_cu, 8, 11, L"&Append the extension", TRUE); CALL2(g_cu, 9, 12, L"edit me"); CALL0(g_cu, 27);
        CALL2(g_cu, 5, 13, L"E&nd with 80004005"); CALL2(g_cu, 11, 21, L"&Encoding:"); CALL1(g_cu, 6, 14); CALL3(g_cu, 19, 14, 1, L"ANSI (button enabled)"); CALL3(g_cu, 19, 14, 2, L"UTF-8 (button disabled)"); CALL2(g_cu, 25, 14, 1);
        if (kind != 'f') { CALL1(g_cu, 10, 15); CALL2(g_cu, 11, 22, L"Lines:"); CALL1(g_cu, 7, 16); CALL3(g_cu, 19, 16, 1, L"&Windows"); CALL3(g_cu, 19, 16, 2, L"&Unix"); CALL2(g_cu, 25, 16, 2);
            CALL2(g_cu, 4, 17, L"&Menu"); CALL3(g_cu, 19, 17, 1, L"First"); CALL3(g_cu, 19, 17, 2, L"Second"); CALL1(g_cu, 3, 20); CALL3(g_cu, 19, 20, 1, L"Open"); CALL3(g_cu, 19, 20, 2, L"Open read-only"); }
    }
    x = CALL1(g_dlg, 3, h); out("Show %08lx", x);
    if (CALL1(g_dlg, 20, &it) == S_OK) { name("the result", it); CALL0(it, 2); } else out("no result");
    out("Unadvise %08lx", CALL1(g_dlg, 8, ck)); CALL0(g_cu, 2); out("references left %lu", CALL0(g_dlg, 2)); g_dlg = NULL;
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE pi, LPSTR cl, int sh)
{
    static char fa[1024]; static WCHAR fw[1024]; OPENFILENAMEA a; OPENFILENAMEW w; HWND h; BOOL r; HMODULE cc = *cl == '-' ? NULL : LoadLibraryA("COMCTL32.DLL"), ol; WNDCLASSA c;
    typedef BOOL (WINAPI *ICX)(void *); DWORD icx[2]; ICX ic = cc ? (ICX)GetProcAddress(cc, "InitCommonControlsEx") : NULL;
    icx[0] = 8; icx[1] = 0xFFFF; out("common controls %d", ic ? ic(icx) : -1);
    memset(&c, 0, sizeof c); c.lpfnWndProc = DefWindowProcA; c.hInstance = hi; c.lpszClassName = "FdTest"; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); c.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&c); h = CreateWindowA("FdTest", "FDTEST", WS_OVERLAPPEDWINDOW, 20, 20, 500, 380, NULL, NULL, hi, NULL); ShowWindow(h, sh); UpdateWindow(h);
    for (; *cl; cl++) {
        SetLastError(0);
        if (*cl == 'x' || *cl == 'y' || *cl == 'f') object(*cl, h);
        else if (*cl == 'a') {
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
