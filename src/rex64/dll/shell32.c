/*
 * RetroExtender - REX64: SHELL32.DLL for x64 programs on 32-bit Windows.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * The system's image list belongs to the 32-bit common controls and is of no
 * use for the 64-bit ones.  Lists of our own take its place: an icon gets
 * into them when it is asked for the first time.
 */
#include "rex.h"
#include <shellapi.h>
typedef struct { HANDLE icon; int idx; DWORD attr; WCHAR name[260], type[80]; } FIW;
u64 WINAPI RexFileInfo(const void *path, DWORD attr, void *fi, UINT cb, UINT flags, int wide);       /* the 32-bit function, the structure converted */
static HANDLE (WINAPI *il_new)(int, int, UINT, int, int); static int (WINAPI *il_add)(HANDLE, int, HICON); static HANDLE lists[2]; static struct { u64 key[1024]; int own[1024], n; } map; static CRITICAL_SECTION cs;
static HANDLE list(int small)
{
    if (!lists[small]) { HMODULE m = LoadLibraryW(L"COMCTL32.DLL"); int z = GetSystemMetrics(small ? SM_CXSMICON : SM_CXICON); if (small && z < 1) z = 16; il_new = (void*)GetProcAddress(m, "ImageList_Create"); il_add = (void*)GetProcAddress(m, "ImageList_ReplaceIcon"); if (il_new) { HDC dc = GetDC(0); int bits = GetDeviceCaps(dc, 12) * GetDeviceCaps(dc, 14); ReleaseDC(0, dc); lists[small] = il_new(z, z, bits > 8 ? 0x21 : 0xFF, 32, 32); } }        /* ILC_MASK with COLOR32, or with the screen's own colours */
    return lists[small];
}
/* what an icon hangs on: the whole name for programs, icons, links and drives, the extension for other files */
static u64 key(const void *path, DWORD attr, UINT fl, int wide)
{
    const u16 *w = path; const u8 *a = path; u64 h = 1469598103934665603ull; u32 i, dot = 0, n; u32 e = 0;
#define C(i) (wide ? w[i] : a[i])
    if (fl & 8) return (u64)path;                                /* an item of the shell: its address */
    for (n = 0; C(n); n++) if (C(n) == '.') dot = n + 1; else if (C(n) == '\\') dot = 0;
    for (i = dot; dot && C(i); i++) e = e << 8 | (C(i) | 32);
    if (!dot || e == ('e' << 16 | 'x' << 8 | 'e') || e == ('i' << 16 | 'c' << 8 | 'o') || e == ('l' << 16 | 'n' << 8 | 'k') || (n && C(n - 1) == '\\')) dot = 0;
    if ((fl & 0x10) && (attr & 0x10)) return 0x10;               /* any folder */
    for (i = dot; C(i); i++) h = (h ^ (C(i) >= 'A' && C(i) <= 'Z' ? C(i) + 32 : C(i))) * 1099511628211ull;
    return h ^ (fl & 2);
}
static u64 info(const void *path, DWORD attr, void *fi, UINT cb, UINT fl, int wide)
{
    u64 r, tmp[128], q; FIW *f = fi, *t = (FIW*)tmp; int s = fl & 1, i, k = -1;
    if (!(fl & 0x4000)) return RexFileInfo(path, attr, fi, cb, fl, wide);      /* no SHGFI_SYSICONINDEX */
    if (fl & ~0x4000u & 0x3FE00) RexFileInfo(path, attr, fi, cb, fl & ~0x4000u, wide);
    q = key(path, attr, fl, wide); EnterCriticalSection(&cs);
    if (list(0) && list(1)) {                                    /* an index means the same icon in the small and in the large list: programs count on it */
        for (i = 0; i < map.n; i++) if (map.key[i] == q) { k = map.own[i]; break; }
        for (s = 0; k < 0 && s < 2; s++) {
            int got = -1; for (i = 0; i < (int)sizeof tmp / 8; i++) tmp[i] = 0;
            r = RexFileInfo(path, attr, t, wide ? sizeof(FIW) : 360, (fl & 0x1A) | 0x100 | s, wide); if (r && t->icon) { got = il_add(lists[s], -1, t->icon); DestroyIcon(t->icon); }
            if (got < 0) { if (s) got = il_add(lists[1], -1, LoadIconW(0, (LPCWSTR)32512)); else break; }
            if (s && got >= 0) { k = got; if (map.n < 1024) { map.key[map.n] = q; map.own[map.n++] = k; } }
        }
    }
    s = fl & 1;
    LeaveCriticalSection(&cs); if (k < 0) return 0; if (f) f->idx = k; return (u64)lists[s];
}
EXP DWORD_PTR WINAPI SHGetFileInfoW(LPCWSTR p, DWORD a, SHFILEINFOW *f, UINT n, UINT fl) { return info(p, a, f, n, fl, 1); }
EXP DWORD_PTR WINAPI SHGetFileInfoA(LPCSTR p, DWORD a, SHFILEINFOA *f, UINT n, UINT fl) { return info(p, a, f, n, fl, 0); }
HRESULT WINAPI RexKnownFolder(const GUID *g, DWORD f, HANDLE u, WCHAR *to);
EXP HRESULT WINAPI SHGetKnownFolderPath(const GUID *g, DWORD f, HANDLE u, WCHAR **o)
{
    WCHAR b[520]; HRESULT r; u32 n; void *(WINAPI *al)(SIZE_T); if (!o) return E_INVALIDARG; *o = 0; r = RexKnownFolder(g, f, u, b); if (r < 0) return r;
    al = (void*)GetProcAddress(LoadLibraryA("OLE32.DLL"), "CoTaskMemAlloc"); for (n = 0; b[n]; n++) ; if (!al || !(*o = al(2 * n + 2))) return E_OUTOFMEMORY; RtlMoveMemory(*o, b, 2 * n + 2); return r;
}
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)r; if (why == 1) InitializeCriticalSectionAndSpinCount(&cs, 0); return 1; }
