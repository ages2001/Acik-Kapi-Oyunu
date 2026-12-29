/* urlsave.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * An Internet shortcut written the way set-up programs made with WiX do it:
 * the icon goes into the shortcut's property set, and the set is still open
 * when the shortcut is saved.  With an empty icon name, with an icon, and
 * without any; each file is read again.  URLSAVE1..3.URL beside the program.
 * Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { ULONG kind; ULONG id; } SPEC;
typedef struct { USHORT vt, r1, r2, r3; union { WCHAR *s; LONG l; ULONGLONG q; } u; } PV;
static const GUID C_URL = { 0xFBF23B40UL, 0xE3F0, 0x101B, { 0x84, 0x88, 0x00, 0xAA, 0x00, 0x3E, 0x56, 0xF8 } }, I_URLW = { 0xCABB0DA0UL, 0xDA57, 0x11CF, { 0x99, 0x74, 0x00, 0x20, 0xAF, 0xD7, 0x97, 0x62 } };
static const GUID I_FILE = { 0x0000010BUL, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, I_SETS = { 0x0000013AUL, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, F_ISC = { 0x000214A0UL, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static HRESULT (WINAPI *create)(const GUID *, void *, DWORD, const GUID *, void **);
static int bad;
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-46s %08lx  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
#define M(o, n) ((*(void ***)(o))[n])
static HRESULT qi(void *o, const GUID *i, void **p) { return ((HRESULT (WINAPI *)(void *, const GUID *, void **))M(o, 0))(o, i, p); }
static ULONG rel(void *o) { return ((ULONG (WINAPI *)(void *))M(o, 2))(o); }
static void one(int n, const WCHAR *icon, int index, const char *want)
{
    WCHAR p[MAX_PATH]; char a[MAX_PATH], b[400]; void *u, *f, *s = NULL, *g = NULL; HRESULT hr; int i; HANDLE h; DWORD got = 0; PV v[2]; SPEC k[2];
    printf(" %d: icon %s\n", n, !icon ? "none" : *icon ? "given" : "empty"); GetModuleFileNameA(NULL, a, MAX_PATH); for (i = lstrlenA(a); i && a[i - 1] != '\\'; i--) ; wsprintfA(a + i, "URLSAVE%d.URL", n); DeleteFileA(a); MultiByteToWideChar(CP_ACP, 0, a, -1, p, MAX_PATH);
    hr = create(&C_URL, NULL, 23, &I_URLW, &u); is("the object", hr == S_OK, hr); if (hr != S_OK) return;
    hr = ((HRESULT (WINAPI *)(void *, LPCWSTR, DWORD))M(u, 3))(u, L"https://nodejs.org/", 0); is("SetURL", hr == S_OK, hr);
    k[0].kind = k[1].kind = 1; k[0].id = 8; k[1].id = 9; memset(v, 0, sizeof v);
    if (icon) {
        hr = qi(u, &I_SETS, &s); is("IPropertySetStorage", hr == S_OK, hr); hr = ((HRESULT (WINAPI *)(void *, const GUID *, DWORD, void **))M(s, 4))(s, &F_ISC, STGM_WRITE, &g); is("its set opened for writing", hr == S_OK, hr); if (hr != S_OK) return;
        v[0].vt = 3; v[0].u.l = index; v[1].vt = 31; v[1].u.s = (WCHAR *)icon; hr = ((HRESULT (WINAPI *)(void *, ULONG, const SPEC *, const PV *, ULONG))M(g, 4))(g, 2, k, v, 0); is("WriteMultiple", hr == S_OK, hr);
        hr = ((HRESULT (WINAPI *)(void *, DWORD))M(g, 9))(g, 0); is("Commit", hr == S_OK, hr);
    }
    hr = qi(u, &I_FILE, &f); is("IPersistFile", hr == S_OK, hr); hr = ((HRESULT (WINAPI *)(void *, LPCWSTR, BOOL))M(f, 6))(f, p, TRUE); is("Save, the set still open", hr == S_OK, hr);
    rel(f); i = (int)rel(u); if (g) rel(g); if (s) i = (int)rel(s); is("the last reference", i == 0, i);
    h = CreateFileA(a, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) { ReadFile(h, b, sizeof b - 1, &got, NULL); CloseHandle(h); } b[got] = 0; is("the file's text", !strcmp(b, want), got); if (strcmp(b, want)) printf("[%s]\n", b);
    hr = create(&C_URL, NULL, 23, &I_FILE, &f); if (hr != S_OK) return;
    hr = ((HRESULT (WINAPI *)(void *, LPCWSTR, DWORD))M(f, 5))(f, p, 0); is("Load", hr == S_OK, hr); hr = qi(f, &I_SETS, &s); hr = ((HRESULT (WINAPI *)(void *, const GUID *, DWORD, void **))M(s, 4))(s, &F_ISC, STGM_READ, &g);
    memset(v, 0, sizeof v); if (hr == S_OK) { hr = ((HRESULT (WINAPI *)(void *, ULONG, const SPEC *, PV *))M(g, 3))(g, 2, k, v); rel(g); }
    is("the icon it read", icon && *icon ? hr == S_OK && v[1].vt == 31 && !wcscmp(v[1].u.s, icon) && v[0].vt == 3 && v[0].u.l == index : hr == S_FALSE, hr); rel(s); rel(f);
}
int main(void)
{
    HMODULE o = LoadLibraryA("OLE32.DLL");
    create = (HRESULT (WINAPI *)(const GUID *, void *, DWORD, const GUID *, void **))GetProcAddress(o, "CoCreateInstance"); ((HRESULT (WINAPI *)(void *))GetProcAddress(o, "CoInitialize"))(NULL);
    one(1, L"", 0, "[InternetShortcut]\r\nURL=https://nodejs.org/\r\n");
    one(2, L"C:\\WINNT351\\MORICONS.DLL", 5, "[InternetShortcut]\r\nURL=https://nodejs.org/\r\nICONFILE=C:\\WINNT351\\MORICONS.DLL\r\nICONINDEX=5\r\n");
    one(3, NULL, 0, "[InternetShortcut]\r\nURL=https://nodejs.org/\r\n");
    printf("%d wrong\n", bad); return bad;
}
