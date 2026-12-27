/* icntest.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * The icon of a file type step by step: ICNTEST EXT [FILE INDEX] - run it through REXLDR */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef UINT (WINAPI *PX)(LPCSTR, int, int, int, HICON *, UINT *, UINT, UINT);
int main(int c, char **v)
{
    static char f[600], id[200], k[300]; LONG n = sizeof id; SHFILEINFOA s; DWORD_PTR r; char *q; int ix = 0; HICON h[2]; UINT i[2], g; HMODULE m; PX px; HANDLE o;
    if (c < 2) return 1;
    if (c > 3) { strcpy(f, v[2]); ix = atoi(v[3]); }
    else if (!RegQueryValueA(HKEY_CLASSES_ROOT, v[1], id, &n)) {
        n = sizeof f; sprintf(k, "%s\\DefaultIcon", id); RegQueryValueA(HKEY_CLASSES_ROOT, k, f, &n);
        q = strrchr(f, ','); if (q) { *q = 0; ix = atoi(q + 1); }
    }
    printf("%s -> %s -> %s , %d\n", v[1], id, f, ix);
    SetLastError(0); printf("attributes %08lx (%lu)\n", GetFileAttributesA(f), GetLastError());
    o = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); printf("open %d (%lu)\n", o != INVALID_HANDLE_VALUE, GetLastError()); if (o != INVALID_HANDLE_VALUE) CloseHandle(o);
    SetLastError(0); m = LoadLibraryExA(f, 0, LOAD_LIBRARY_AS_DATAFILE); printf("load as data %p (%lu)\n", (void *)m, GetLastError()); if (m) FreeLibrary(m);
    SetLastError(0); h[0] = ExtractIconA(GetModuleHandleA(0), f, ix); printf("ExtractIcon %p (%lu), count %u\n", (void *)h[0], GetLastError(), (UINT)(ULONG_PTR)ExtractIconA(GetModuleHandleA(0), f, (UINT)-1));
    px = (PX)GetProcAddress(GetModuleHandleA("USER32"), "PrivateExtractIconsA"); h[0] = 0;
    if (px) { g = px(f, ix, 16, 16, h, i, 1, 0); printf("PrivateExtractIcons 16: %u %p (%lu)\n", g, (void *)h[0], GetLastError()); g = px(f, ix, 32, 32, h, i, 1, 0); printf("PrivateExtractIcons 32: %u %p\n", g, (void *)h[0]); }
    memset(&s, 0, sizeof s); r = SHGetFileInfoA(v[1], FILE_ATTRIBUTE_NORMAL, &s, sizeof s, SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_TYPENAME | SHGFI_ICON | SHGFI_USEFILEATTRIBUTES);
    printf("SHGetFileInfo %lx index %d icon %p type %s\n", (DWORD)r, s.iIcon, (void *)s.hIcon, s.szTypeName);
    memset(&s, 0, sizeof s); r = SHGetFileInfoA("x.zzz", FILE_ATTRIBUTE_NORMAL, &s, sizeof s, SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES); printf("unknown type: index %d\n", s.iIcon);
    return 0;
}
