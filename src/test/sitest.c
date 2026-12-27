/*
 * sitest.c - RetroExtender guest probe: the shell's items, property stores, the screen as Windows 7
 *            describes it, stock icons, drawing into a buffer, sessions (batches 237, 238 and 239)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     SITEST.EXE OUT [REXSHIM.DLL]
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; P##name name = (P##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()
typedef struct { DWORD a; WORD b, c; BYTE d[8]; } G; typedef struct { G f; DWORD pid; } KEY; typedef struct { USHORT vt, r[3]; union { DWORD d; LONGLONG q; void *p; } u; } PV;
#define SHG(n) { n, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }
static const G I_UNK = SHG(0), I_SF = SHG(0x000214E6UL), I_STM = SHG(0x0000000CUL), I_XIA = SHG(0x000214EBUL), I_XIW = SHG(0x000214FAUL),
    I_ITEM = { 0x43826D1EUL, 0xE718, 0x42EE, { 0xBC, 0x55, 0xA1, 0xE2, 0x61, 0xC3, 0x7B, 0xFE } }, I_ITEM2 = { 0x7E9FB0D3UL, 0x919F, 0x4307, { 0xAB, 0x2E, 0x9B, 0x18, 0x60, 0x31, 0x0C, 0x93 } },
    I_ARR = { 0xB63EA76DUL, 0x1F85, 0x456F, { 0xA1, 0x9C, 0x48, 0x15, 0x9E, 0xFA, 0x85, 0x8B } }, I_ENUM = { 0x70629033UL, 0xE363, 0x4A28, { 0xA5, 0x67, 0x0D, 0xB7, 0x80, 0x06, 0xE6, 0xD7 } },
    I_IMG = { 0xBCC18B79UL, 0xBA16, 0x442F, { 0x80, 0xC4, 0x8A, 0x59, 0xC3, 0x0C, 0x46, 0x3B } }, I_STORE = { 0x886D8EEBUL, 0x8CF2, 0x4446, { 0x8D, 0x02, 0xCD, 0xBA, 0x1D, 0xBD, 0xCF, 0x99 } },
    B_FOLDER = { 0x3981E224UL, 0xF559, 0x11D3, { 0x8E, 0x3A, 0x00, 0xC0, 0x4F, 0x68, 0x37, 0xD5 } }, B_UI = { 0x3981E225UL, 0xF559, 0x11D3, { 0x8E, 0x3A, 0x00, 0xC0, 0x4F, 0x68, 0x37, 0xD5 } },
    B_STREAM = { 0x1CEBB3ABUL, 0x7C10, 0x499A, { 0xA4, 0x17, 0x92, 0xCA, 0x16, 0xC4, 0xCB, 0x83 } }, B_ENUM = { 0x94F60519UL, 0x2850, 0x4924, { 0xAA, 0x5A, 0xD1, 0x5E, 0x84, 0x86, 0x80, 0x39 } },
    K_WIN = { 0xF38BF404UL, 0x1D43, 0x42F2, { 0x93, 0x05, 0x67, 0xDE, 0x0B, 0x28, 0xFC, 0x23 } };       /* FOLDERID_Windows */
static const KEY P_NAME = { { 0xB725F130UL, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 10 }, P_SIZE = { { 0xB725F130UL, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 12 },
    P_TIME = { { 0xB725F130UL, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 14 }, P_APPID = { { 0x9F4C2855UL, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 5 };
#define V(p, i, t) ((t)(*(void ***)(p))[i])
#define REL(p) V(p, 2, ULONG (WINAPI *)(void *))(p)
#define QI(p, i, o) V(p, 0, HRESULT (WINAPI *)(void *, const void *, void **))(p, i, (void **)(o))
static char g_me[MAX_PATH], g_dir[MAX_PATH], g_leaf[64]; static WCHAR g_mew[MAX_PATH], g_dirw[MAX_PATH], g_leafw[64];
static const char *nar(const WCHAR *w) { static char b[4][300]; static int k; char *d = b[k = (k + 1) & 3]; d[0] = 0; if (w) WideCharToMultiByte(CP_ACP, 0, w, -1, d, 300, NULL, NULL); return d; }
static HRESULT nm(void *it, DWORD kind, WCHAR *o) { WCHAR *p = NULL; HRESULT hr = V(it, 5, HRESULT (WINAPI *)(void *, DWORD, WCHAR **))(it, kind, &p); o[0] = 0; if (hr >= 0 && p) lstrcpyW(o, p); return hr; }

static void t_items(void)
{
    F(HRESULT, SHCreateItemFromParsingName, (LPCWSTR, void *, const void *, void **)); F(HRESULT, SHGetIDListFromObject, (void *, void **)); F(HRESULT, SHCreateItemFromIDList, (const void *, const void *, void **)); F(HRESULT, SHGetNameFromIDList, (const void *, DWORD, WCHAR **));
    F(HRESULT, SHCreateItemFromRelativeName, (void *, LPCWSTR, void *, const void *, void **)); F(HRESULT, SHGetKnownFolderItem, (const void *, DWORD, HANDLE, const void *, void **)); F(HRESULT, SHCreateShellItemArrayFromIDLists, (UINT, const void *const *, void **)); F(HRESULT, SHCreateShellItemArrayFromShellItem, (void *, const void *, void **));
    void *it = NULL, *par = NULL, *q, *il = NULL, *it2 = NULL, *sf; WCHAR w[MAX_PATH], *p; HRESULT hr; DWORD a; int o;
    if (!SHCreateItemFromParsingName) return;
    hr = SHCreateItemFromParsingName(L"D:\\NOSUCH\\FILE.XYZ", NULL, &I_ITEM, &it); OK2(hr == (HRESULT)0x80070002L || hr == (HRESULT)0x80070003L, "no such file: %lx", hr);
    hr = SHCreateItemFromParsingName(g_mew, NULL, &I_ITEM, &it); OK3(hr == S_OK && it, "this program: %lx, %s", hr, g_me); if (hr || !it) return;
    hr = nm(it, 0x80058000UL, w); OK3(!hr && !lstrcmpiW(w, g_mew), "its path: %lx %s", hr, nar(w)); hr = nm(it, 0x80028000UL, w); OK3(!hr && !lstrcmpiW(w, g_mew), "its name to parse: %lx %s", hr, nar(w));
    hr = nm(it, 0x80018001UL, w); OK3(!hr && !lstrcmpiW(w, g_leafw), "its name in the folder: %lx %s", hr, nar(w)); hr = nm(it, 0, w); OK3(!hr && w[0], "its name to show: %lx %s", hr, nar(w));
    hr = nm(it, 0x80068000UL, w); OK3(!hr && w[0] == 'f' && w[4] == ':' && w[7] == '/', "as an address: %lx %s", hr, nar(w));
    a = 0; hr = V(it, 6, HRESULT (WINAPI *)(void *, DWORD, DWORD *))(it, 0x40000000UL, &a); OK3(hr == S_OK && a == 0x40000000UL, "a file: %lx %lx", hr, a); hr = V(it, 6, HRESULT (WINAPI *)(void *, DWORD, DWORD *))(it, 0x60000000UL, &a); OK3(hr == S_FALSE && a == 0x40000000UL, "and no folder: %lx %lx", hr, a);
    hr = V(it, 4, HRESULT (WINAPI *)(void *, void **))(it, &par); OK2(hr == S_OK && par, "its parent: %lx", hr);
    if (par) { hr = nm(par, 0x80058000UL, w); OK3(!hr && !lstrcmpiW(w, g_dirw), "the folder: %lx %s", hr, nar(w)); a = 0; hr = V(par, 6, HRESULT (WINAPI *)(void *, DWORD, DWORD *))(par, 0x20000000UL, &a); OK3(hr == S_OK && a, "is one: %lx %lx", hr, a); }
    if (SHGetIDListFromObject) { hr = SHGetIDListFromObject(it, &il); OK2(hr == S_OK && il, "its list: %lx", hr); }
    if (il && SHCreateItemFromIDList) {
        hr = SHCreateItemFromIDList(il, &I_ITEM, &it2); OK2(hr == S_OK && it2, "one of the list: %lx", hr);
        if (it2) { o = 5; hr = V(it, 7, HRESULT (WINAPI *)(void *, void *, DWORD, int *))(it, it2, 0, &o); OK3(hr == S_OK && !o, "the same: %lx %d", hr, o); if (par) { hr = V(it, 7, HRESULT (WINAPI *)(void *, void *, DWORD, int *))(it, par, 0, &o); OK3(hr == S_FALSE && o, "not the folder: %lx %d", hr, o); } REL(it2); }
        if (SHGetNameFromIDList) { p = NULL; hr = SHGetNameFromIDList(il, 0x80058000UL, &p); OK3(hr == S_OK && p && !lstrcmpiW(p, g_mew), "the list's path: %lx %s", hr, nar(p)); }
    }
    if (par && SHCreateItemFromRelativeName) { hr = SHCreateItemFromRelativeName(par, g_leafw, NULL, &I_ITEM, &it2); OK2(hr == S_OK && it2, "by its name in the folder: %lx", hr); if (!hr && it2) { nm(it2, 0x80058000UL, w); OK2(!lstrcmpiW(w, g_mew), "is it: %s", nar(w)); REL(it2); } }
    /* what stands behind it */
    hr = V(it, 3, HRESULT (WINAPI *)(void *, void *, const void *, const void *, void **))(it, NULL, &B_STREAM, &I_STM, &q); OK2(hr == S_OK && q, "a stream: %lx", hr);
    if (!hr && q) { BYTE b[2]; ULONG n = 0; b[0] = 0; hr = V(q, 3, HRESULT (WINAPI *)(void *, void *, ULONG, ULONG *))(q, b, 2, &n); OK4(!hr && n == 2 && b[0] == 'M' && b[1] == 'Z', "read: %lx, %lu, %x", hr, n, b[0]); REL(q); }
    hr = V(it, 3, HRESULT (WINAPI *)(void *, void *, const void *, const void *, void **))(it, NULL, &B_UI, &I_XIW, &q); if (hr < 0) hr = V(it, 3, HRESULT (WINAPI *)(void *, void *, const void *, const void *, void **))(it, NULL, &B_UI, &I_XIA, &q); OK2(hr == S_OK && q, "its icon's object: %lx", hr); if (!hr && q) REL(q);
    if (par) {
        hr = V(par, 3, HRESULT (WINAPI *)(void *, void *, const void *, const void *, void **))(par, NULL, &B_FOLDER, &I_SF, &sf); OK2(hr == S_OK && sf, "the folder's object: %lx", hr); if (!hr && sf) REL(sf);
        hr = V(par, 3, HRESULT (WINAPI *)(void *, void *, const void *, const void *, void **))(par, NULL, &B_ENUM, &I_ENUM, &q); OK2(hr == S_OK && q, "what is in it: %lx", hr);
        if (!hr && q) { void *k; ULONG n; int cnt = 0, me = 0; while (V(q, 3, HRESULT (WINAPI *)(void *, ULONG, void **, ULONG *))(q, 1, &k, &n) == S_OK) { cnt++; nm(k, 0x80058000UL, w); if (!lstrcmpiW(w, g_mew)) me++; REL(k); } OK3(cnt && me == 1, "%d items, this one %d times", cnt, me); REL(q); }
    }
    /* a picture of its icon */
    hr = QI(it, &I_IMG, &q); OK2(hr == S_OK && q, "it draws itself: %lx", hr);
    if (!hr && q) { SIZE z; HBITMAP b = NULL; BITMAP m; z.cx = z.cy = 32; hr = V(q, 3, HRESULT (WINAPI *)(void *, SIZE, DWORD, HBITMAP *))(q, z, 4, &b); memset(&m, 0, sizeof m); if (b) GetObjectA(b, sizeof m, &m); OK4(!hr && m.bmWidth == 32 && m.bmHeight == 32, "32 by 32: %lx, %ld %ld", hr, m.bmWidth, m.bmHeight); if (b) DeleteObject(b); REL(q); }
    /* what is known of it */
    hr = QI(it, &I_ITEM2, &q); OK2(hr == S_OK && q, "IShellItem2: %lx", hr);
    if (!hr && q) {
        ULONGLONG n = 0; FILETIME t; HANDLE f = CreateFileA(g_me, GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL); DWORD z = GetFileSize(f, NULL); FILETIME t2; GetFileTime(f, NULL, NULL, &t2); CloseHandle(f);
        hr = V(q, 19, HRESULT (WINAPI *)(void *, const KEY *, ULONGLONG *))(q, &P_SIZE, &n); OK4(!hr && n == z, "its size: %lx, %lu of %lu", hr, (DWORD)n, z); hr = V(q, 15, HRESULT (WINAPI *)(void *, const KEY *, FILETIME *))(q, &P_TIME, &t); OK3(!hr && !CompareFileTime(&t, &t2), "its date: %lx, %lx", hr, t.dwHighDateTime);
        p = NULL; hr = V(q, 17, HRESULT (WINAPI *)(void *, const KEY *, WCHAR **))(q, &P_NAME, &p); OK3(!hr && p && !lstrcmpiW(p, g_leafw), "its name: %lx %s", hr, nar(p)); p = NULL; hr = V(q, 17, HRESULT (WINAPI *)(void *, const KEY *, WCHAR **))(q, &P_APPID, &p); OK2(hr == (HRESULT)0x80070490L, "no program's identity: %lx", hr);
        REL(q);
    }
    /* several */
    if (SHCreateShellItemArrayFromIDLists && il && par) {
        const void *l[2]; void *il2 = NULL, *ar = NULL; DWORD n = 9; l[0] = il; SHGetIDListFromObject(par, &il2); l[1] = il2; hr = SHCreateShellItemArrayFromIDLists(2, l, &ar); OK2(hr == S_OK && ar, "an array: %lx", hr);
        if (ar) { hr = V(ar, 7, HRESULT (WINAPI *)(void *, DWORD *))(ar, &n); OK3(!hr && n == 2, "of two: %lx %lu", hr, n); hr = V(ar, 8, HRESULT (WINAPI *)(void *, DWORD, void **))(ar, 1, &q); OK2(!hr, "the second: %lx", hr); if (!hr) { nm(q, 0x80058000UL, w); OK2(!lstrcmpiW(w, g_dirw), "is the folder: %s", nar(w)); REL(q); }
            hr = V(ar, 8, HRESULT (WINAPI *)(void *, DWORD, void **))(ar, 2, &q); OK2(hr < 0, "no third: %lx", hr); a = 0; hr = V(ar, 6, HRESULT (WINAPI *)(void *, DWORD, DWORD, DWORD *))(ar, 1, 0x60000000UL, &a); OK3(hr == S_FALSE && a == 0x40000000UL, "what both are: %lx %lx", hr, a); hr = V(ar, 6, HRESULT (WINAPI *)(void *, DWORD, DWORD, DWORD *))(ar, 2, 0x60000000UL, &a); OK3(hr == S_OK && a == 0x60000000UL, "what one of them is: %lx %lx", hr, a);
            hr = V(ar, 9, HRESULT (WINAPI *)(void *, void **))(ar, &q); OK2(!hr, "one after the other: %lx", hr); if (!hr) { void *k[3]; ULONG g = 0; hr = V(q, 3, HRESULT (WINAPI *)(void *, ULONG, void **, ULONG *))(q, 3, k, &g); OK3(hr == S_FALSE && g == 2, "all: %lx %lu", hr, g); while (g) REL(k[--g]); REL(q); } REL(ar); }
    }
    if (SHCreateShellItemArrayFromShellItem) { void *ar = NULL; DWORD n = 0; hr = SHCreateShellItemArrayFromShellItem(it, &I_ARR, &ar); if (!hr && ar) { V(ar, 7, HRESULT (WINAPI *)(void *, DWORD *))(ar, &n); REL(ar); } OK3(!hr && n == 1, "an array of one: %lx %lu", hr, n); }
    if (SHGetKnownFolderItem) { char win[MAX_PATH]; hr = SHGetKnownFolderItem(&K_WIN, 0, NULL, &I_ITEM, &q); OK2(!hr, "the Windows folder: %lx", hr); if (!hr) { nm(q, 0x80058000UL, w); GetWindowsDirectoryA(win, MAX_PATH); OK3(!lstrcmpiA(nar(w), win), "is it: %s, %s", nar(w), win); REL(q); } }
    if (par) REL(par); OK2(REL(it) == 0, "gone: %d", 0);
}
static void t_store(void)
{
    F(HRESULT, PSCreateMemoryPropertyStore, (const void *, void **)); F(HRESULT, SHGetPropertyStoreForWindow, (HWND, const void *, void **)); F(HRESULT, SHGetPropertyStoreFromParsingName, (LPCWSTR, void *, DWORD, const void *, void **));
    void *s = NULL, *t = NULL; HRESULT hr; PV v, r; DWORD n = 9; KEY k; HWND w;
    memset(&v, 0, sizeof v); v.vt = 31; v.u.p = L"Some.Program";
    if (PSCreateMemoryPropertyStore) {
        hr = PSCreateMemoryPropertyStore(&I_STORE, &s); OK2(hr == S_OK && s, "a store in memory: %lx", hr); if (hr || !s) return;
        hr = V(s, 3, HRESULT (WINAPI *)(void *, DWORD *))(s, &n); OK3(!hr && !n, "empty: %lx %lu", hr, n); r.vt = 77; hr = V(s, 5, HRESULT (WINAPI *)(void *, const KEY *, PV *))(s, &P_APPID, &r); OK3(hr == S_OK && r.vt == 0, "a value that is not there: %lx %d", hr, r.vt);
        hr = V(s, 6, HRESULT (WINAPI *)(void *, const KEY *, const PV *))(s, &P_APPID, &v); OK2(!hr, "one set: %lx", hr); hr = V(s, 5, HRESULT (WINAPI *)(void *, const KEY *, PV *))(s, &P_APPID, &r); OK3(!hr && r.vt == 31 && !lstrcmpW((WCHAR *)r.u.p, L"Some.Program") && r.u.p != v.u.p, "and read: %lx %d", hr, r.vt);
        V(s, 3, HRESULT (WINAPI *)(void *, DWORD *))(s, &n); OK2(n == 1, "one: %lu", n); hr = V(s, 4, HRESULT (WINAPI *)(void *, DWORD, KEY *))(s, 0, &k); OK2(!hr && !memcmp(&k, &P_APPID, sizeof k), "its key: %lx", hr); hr = V(s, 4, HRESULT (WINAPI *)(void *, DWORD, KEY *))(s, 1, &k); OK2(hr == (HRESULT)0x80070057L, "no second: %lx", hr); REL(s);
    }
    if (SHGetPropertyStoreForWindow) {
        w = CreateWindowExA(0, "STATIC", "x", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, NULL, NULL); hr = SHGetPropertyStoreForWindow(w, &I_STORE, &s); OK2(!hr && s, "a window's: %lx", hr);
        if (!hr) { hr = V(s, 6, HRESULT (WINAPI *)(void *, const KEY *, const PV *))(s, &P_APPID, &v); OK2(!hr, "set: %lx", hr); hr = V(s, 7, HRESULT (WINAPI *)(void *))(s); OK2(!hr, "kept: %lx", hr); REL(s); hr = SHGetPropertyStoreForWindow(w, &I_STORE, &t); memset(&r, 0, sizeof r); if (!hr) { V(t, 5, HRESULT (WINAPI *)(void *, const KEY *, PV *))(t, &P_APPID, &r); REL(t); } OK3(!hr && r.vt == 31 && !lstrcmpW((WCHAR *)r.u.p, L"Some.Program"), "and there the next time: %lx %d", hr, r.vt); }
        DestroyWindow(w); hr = SHGetPropertyStoreForWindow(w, &I_STORE, &t); OK2(hr < 0, "no window: %lx", hr);
    }
    if (SHGetPropertyStoreFromParsingName) {
        hr = SHGetPropertyStoreFromParsingName(g_mew, NULL, 0, &I_STORE, &s); OK2(!hr && s, "this file's: %lx", hr);
        if (!hr) { memset(&r, 0, sizeof r); hr = V(s, 5, HRESULT (WINAPI *)(void *, const KEY *, PV *))(s, &P_SIZE, &r); OK3(!hr && r.vt == 21 && r.u.d > 1000, "its size: %lx %lu", hr, r.u.d); hr = V(s, 6, HRESULT (WINAPI *)(void *, const KEY *, const PV *))(s, &P_APPID, &v); OK2(hr == (HRESULT)0x80030005L, "to read only: %lx", hr); REL(s); }
    }
}
static void t_screen(void)
{
    F(LONG, GetDisplayConfigBufferSizes, (UINT, UINT *, UINT *)); F(LONG, QueryDisplayConfig, (UINT, UINT *, void *, UINT *, void *, UINT *)); F(LONG, DisplayConfigGetDeviceInfo, (void *)); F(HRESULT, SHGetStockIconInfo, (UINT, UINT, void *));
    UINT np = 0, nm2 = 0; LONG r; static BYTE p[8 * 72], m[16 * 64];
    if (GetDisplayConfigBufferSizes) {
        r = GetDisplayConfigBufferSizes(2, &np, &nm2); OK4(!r && np && nm2 >= 2, "ways to the screens: %ld, %u %u", r, np, nm2); r = GetDisplayConfigBufferSizes(0, &np, &nm2); OK2(r == ERROR_INVALID_PARAMETER, "of what kind: %ld", r); np = 8; nm2 = 16; r = QueryDisplayConfig(2, &np, p, &nm2, m, NULL); OK2(!r, "asked: %ld", r);
        if (!r) { UINT i; int ok = 0; for (i = 0; i < nm2; i++) { UINT *q = (UINT *)(m + i * 64); if (q[0] == 1 && q[4] == (UINT)GetSystemMetrics(SM_CXSCREEN) && q[5] == (UINT)GetSystemMetrics(SM_CYSCREEN)) ok = 1; } OK3(ok, "%u ways, %u modes, one is the desktop's", np, nm2);
            { struct { UINT type, size, lo; LONG hi; UINT id; WCHAR name[32]; } s; memset(&s, 0, sizeof s); s.type = 1; s.size = sizeof s; s.lo = ((UINT *)p)[0]; s.hi = ((LONG *)p)[1]; s.id = ((UINT *)p)[2]; r = DisplayConfigGetDeviceInfo(&s); OK3(!r && s.name[0] == '\\', "the desktop's name: %ld %s", r, nar(s.name)); } }
    }
    if (SHGetStockIconInfo) { struct { DWORD cb; HICON h; int sys, idx; WCHAR path[MAX_PATH]; } s; HRESULT hr; UINT i, bad = 0; for (i = 0; i < 94; i++) { memset(&s, 0, sizeof s); s.cb = sizeof s; hr = SHGetStockIconInfo(i, 0x100, &s); if (hr || !s.h) bad++; else DestroyIcon(s.h); } OK2(!bad, "%u stock icons are missing", bad); s.cb = 1; hr = SHGetStockIconInfo(0, 0x100, &s); OK2(hr < 0, "a wrong size: %lx", hr); }
}
static void t_buf(void)
{
    F(HANDLE, BeginBufferedPaint, (HDC, const RECT *, int, void *, HDC *)); F(HRESULT, EndBufferedPaint, (HANDLE, BOOL)); F(HRESULT, GetBufferedPaintBits, (HANDLE, RGBQUAD **, int *)); F(HRESULT, BufferedPaintClear, (HANDLE, const RECT *)); F(HRESULT, BufferedPaintSetAlpha, (HANDLE, const RECT *, BYTE)); F(HDC, GetBufferedPaintDC, (HANDLE)); F(HRESULT, BufferedPaintInit, (void)); F(HRESULT, SetWindowThemeAttribute, (HWND, int, const void *, DWORD));
    HDC s = GetDC(NULL), t = CreateCompatibleDC(s), d; HBITMAP b = CreateCompatibleBitmap(s, 64, 64); HGDIOBJ o = SelectObject(t, b); RECT r, q; HANDLE h; int f, row; RGBQUAD *bits; HRESULT hr; HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    typedef int (WINAPI *PFR)(HDC, const RECT *, HBRUSH); PFR fill = t_dll ? (PFR)t_fn("FillRect") : FillRect;                       /* (drawing goes through REXSHIM in a program, for the DIB sections of a system without) */
    typedef COLORREF (WINAPI *PSP)(HDC, int, int, COLORREF); PSP dot = t_dll ? (PSP)t_fn("SetPixel") : SetPixel;
    if (!BeginBufferedPaint || !fill || !dot) return;
    if (BufferedPaintInit) BufferedPaintInit();
    PatBlt(t, 0, 0, 64, 64, WHITENESS); SetRect(&r, 10, 20, 40, 50);
    d = (HDC)1; h = BeginBufferedPaint(NULL, &r, 0, NULL, &d); OK2(!h && !d, "nothing to draw on: %p", h); SetRect(&q, 5, 5, 5, 9); h = BeginBufferedPaint(t, &q, 0, NULL, &d); OK2(!h, "an empty place: %p", h);
    for (f = 0; f < 3; f++) {
        COLORREF in, out; PatBlt(t, 0, 0, 64, 64, WHITENESS); h = BeginBufferedPaint(t, &r, f, NULL, &d); if (!OK3(h && d, "a buffer of kind %d: %lu", f, LE())) continue;
        OK2(GetBufferedPaintDC(h) == d, "its DC: %p", d); hr = GetBufferedPaintBits(h, &bits, &row); OK3(f ? !hr && row >= 30 : hr == (HRESULT)0x80004005L, "its pixels: %lx, %d", hr, row);
        SetRect(&q, 0, 0, 64, 64); fill(d, &q, red); dot(d, 12, 22, RGB(0, 0, 255)); hr = EndBufferedPaint(h, TRUE); OK2(!hr, "shown: %lx", hr);
        in = GetPixel(t, 30, 40); out = GetPixel(t, 5, 5); OK4(in == RGB(255, 0, 0) && out == RGB(255, 255, 255), "kind %d, inside %lx, outside %lx", f, in, out); in = GetPixel(t, 12, 22); OK3(in == RGB(0, 0, 255), "kind %d, a point of it %lx", f, in);
    }
    h = BeginBufferedPaint(t, &r, 2, NULL, &d);
    if (h) {
        SetRect(&q, 0, 0, 64, 64); fill(d, &q, red); hr = BufferedPaintSetAlpha(h, NULL, 255); OK2(!hr, "opaque: %lx", hr); GetBufferedPaintBits(h, &bits, &row); OK3(bits[0].rgbReserved == 255 && bits[0].rgbRed == 255, "a pixel: %d %d", bits[0].rgbReserved, bits[0].rgbRed);
        SetRect(&q, 10, 20, 12, 22); hr = BufferedPaintClear(h, &q); OK2(!hr, "a corner cleared: %lx", hr); GetBufferedPaintBits(h, &bits, &row); OK4(!*(DWORD *)&bits[0] && *(DWORD *)&bits[2] && !*(DWORD *)&bits[row] && *(DWORD *)&bits[2 * row], "only that: %lx %lx %lx", *(DWORD *)&bits[0], *(DWORD *)&bits[2], *(DWORD *)&bits[2 * row]);
        bits[5].rgbGreen = 255; bits[5].rgbRed = 0; hr = EndBufferedPaint(h, TRUE); OK3(GetPixel(t, 15, 20) == RGB(0, 255, 0), "a pixel written by hand: %lx, %lx", hr, GetPixel(t, 15, 20)); OK2(GetPixel(t, 10, 20) == 0, "the corner: %lx", GetPixel(t, 10, 20));
    }
    PatBlt(t, 0, 0, 64, 64, WHITENESS); h = BeginBufferedPaint(t, &r, 0, NULL, &d); if (h) { PatBlt(d, 0, 0, 64, 64, BLACKNESS); EndBufferedPaint(h, FALSE); OK2(GetPixel(t, 30, 40) == RGB(255, 255, 255), "thrown away: %lx", GetPixel(t, 30, 40)); }
    hr = EndBufferedPaint(NULL, TRUE); OK2(hr == (HRESULT)0x80070057L, "no buffer: %lx", hr);
    if (SetWindowThemeAttribute) { HWND w = CreateWindowExA(0, "STATIC", "x", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, NULL, NULL); DWORD a[2] = { 3, 3 }; hr = SetWindowThemeAttribute(w, 1, a, 8); OK2(!hr, "a frame without its caption: %lx", hr); hr = SetWindowThemeAttribute(w, 7, a, 8); OK2(hr < 0, "another attribute: %lx", hr); DestroyWindow(w); }
    SelectObject(t, o); DeleteObject(b); DeleteObject(red); DeleteDC(t); ReleaseDC(NULL, s);
}
static void t_rest(void)
{
    F(BOOL, WTSEnumerateSessionsA, (HANDLE, DWORD, DWORD, void **, DWORD *)); F(void, WTSFreeMemory, (void *)); F(BOOL, LoadUserProfileA, (HANDLE, void *)); F(BOOL, UnloadUserProfile, (HANDLE, HANDLE)); F(HRESULT, SHCreateStdEnumFmtEtc, (UINT, const void *, void **)); F(HRESULT, SHQueryRecycleBinA, (LPCSTR, void *)); F(HRESULT, SHDefExtractIconA, (LPCSTR, int, UINT, HICON *, HICON *, UINT));
    F(void *, SHCreateMemStream, (const BYTE *, UINT)); F(HRESULT, IStream_Read, (void *, void *, ULONG)); F(HRESULT, IStream_Reset, (void *)); F(HRESULT, IStream_Size, (void *, ULONGLONG *));
    BOOL ok; DWORD n = 0; HRESULT hr; HANDLE t = NULL;
    if (WTSEnumerateSessionsA) { struct { DWORD id; char *name; int st; } *s = NULL; ok = WTSEnumerateSessionsA(NULL, 0, 1, (void **)&s, &n); OK3(ok && n >= 1 && s, "sessions: %lu, %lu", LE(), n); if (ok && s) { OK2(s[0].name && s[0].name[0], "the first: %lu", s[0].id); WTSFreeMemory(s); } ERR(); ok = WTSEnumerateSessionsA(NULL, 0, 7, (void **)&s, &n); OK2(!ok, "another version: %lu", LE()); }
    if (LoadUserProfileA && OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &t)) { struct { DWORD cb, fl; char *u, *a, *b, *c, *d; HANDLE h; } p; HKEY k; memset(&p, 0, sizeof p); p.cb = sizeof p; p.u = "me"; ok = LoadUserProfileA(t, &p); OK2(ok && p.h, "this user's hive: %lu", LE()); if (ok) { LONG r = RegOpenKeyExA((HKEY)p.h, "Control Panel", 0, KEY_READ, &k); OK2(!r, "Control Panel in it: %ld", r); if (!r) RegCloseKey(k); OK2(UnloadUserProfile(t, p.h), "given back: %lu", LE()); } p.cb = 4; ERR(); ok = LoadUserProfileA(t, &p); OK2(!ok && LE() == ERROR_INVALID_PARAMETER, "a wrong size: %lu", LE()); CloseHandle(t); }
    if (SHCreateStdEnumFmtEtc) { struct { WORD cf; void *td; DWORD as; LONG li; DWORD ty; } f[2], g[3]; void *e = NULL; ULONG k = 0; memset(f, 0, sizeof f); f[0].cf = CF_TEXT; f[1].cf = CF_BITMAP; hr = SHCreateStdEnumFmtEtc(2, f, &e); OK2(!hr && e, "a list of formats: %lx", hr); if (!hr) { hr = V(e, 3, HRESULT (WINAPI *)(void *, ULONG, void *, ULONG *))(e, 3, g, &k); OK4(hr == S_FALSE && k == 2 && g[1].cf == CF_BITMAP, "two: %lx %lu %d", hr, k, g[1].cf); REL(e); } }
    if (SHQueryRecycleBinA) { DWORD q[5]; memset(q, 0xFF, sizeof q); q[0] = 20; hr = SHQueryRecycleBinA(NULL, q); OK2(!hr || hr == (HRESULT)0x80004001L, "the bin: %lx", hr); }
    if (SHDefExtractIconA) { HICON a = NULL, b = NULL; ICONINFO i; BITMAP m; char f[MAX_PATH]; GetSystemDirectoryA(f, MAX_PATH); lstrcatA(f, "\\SHELL32.DLL"); hr = SHDefExtractIconA(f, 0, 0, &a, &b, MAKELONG(48, 24)); OK3(!hr && a && b, "icons of 48 and 24: %lx %p", hr, a); memset(&m, 0, sizeof m); if (a && GetIconInfo(a, &i)) { GetObjectA(i.hbmMask, sizeof m, &m); DeleteObject(i.hbmMask); if (i.hbmColor) DeleteObject(i.hbmColor); } OK2(m.bmWidth == 48 || (LOWORD(GetVersion()) == 0x0A03 && m.bmWidth == 32), "the first is %ld wide", m.bmWidth);           /* (NT 3.1 keeps icons in one size) */ if (a) DestroyIcon(a); if (b) DestroyIcon(b); }
    if (SHCreateMemStream && IStream_Read) { char b[8]; ULONGLONG z = 0; void *s = SHCreateMemStream((const BYTE *)"abcdef", 6); hr = IStream_Size(s, &z); OK3(!hr && z == 6, "a stream's size: %lx %lu", hr, (DWORD)z); hr = IStream_Read(s, b, 6); OK2(!hr && !memcmp(b, "abcdef", 6), "read: %lx", hr); hr = IStream_Read(s, b, 1); OK2(hr < 0, "beyond its end: %lx", hr); hr = IStream_Reset(s); OK2(!hr, "back: %lx", hr); hr = IStream_Read(s, b, 2); OK2(!hr && b[0] == 'a', "again: %lx", hr); REL(s); }
}
int main(int argc, char **argv)
{
    char *p, *q; HMODULE o; HRESULT (WINAPI *ci)(void *);
    GetModuleFileNameA(NULL, g_me, MAX_PATH); lstrcpyA(g_dir, g_me); for (p = q = g_dir; *p; p++) if (*p == '\\') q = p; lstrcpyA(g_leaf, q + 1); if (q - g_dir == 2) q++; *q = 0;
    MultiByteToWideChar(CP_ACP, 0, g_me, -1, g_mew, MAX_PATH); MultiByteToWideChar(CP_ACP, 0, g_dir, -1, g_dirw, MAX_PATH); MultiByteToWideChar(CP_ACP, 0, g_leaf, -1, g_leafw, 64);
    if (t_begin(argc, argv)) return 2;
    o = LoadLibraryA("OLE32.DLL"); ci = o ? (HRESULT (WINAPI *)(void *))GetProcAddress(o, "CoInitialize") : NULL; if (ci) ci(NULL);
    t_screen(); t_buf(); t_store(); t_items(); t_rest();
    return t_end("SITEST");
}
