/* lnktst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * The properties of a shell link (IPropertyStore, Windows 7): setup programs
 * give the link the program's AppUserModelID there.  Sets four, saves the
 * link, loads the file into a second link and reads them back.  The file stays
 * (LNKTST.LNK beside the program) for a reader that is not REX's.
 * Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { GUID f; DWORD pid; } KEY;
typedef struct { USHORT vt, r1, r2, r3; union { WCHAR *s; DWORD d; SHORT b; GUID *g; ULONGLONG q; } u; } PV;
static const GUID C_LINK = { 0x00021401UL, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, I_UNK = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID I_LINKW = { 0x000214F9UL, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, I_FILE = { 0x0000010BUL, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID I_STORE = { 0x886D8EEBUL, 0x8CF2, 0x4446, { 0x8D, 0x02, 0xCD, 0xBA, 0x1D, 0xBD, 0xCF, 0x99 } };
static const GUID I_NONE = { 0x12345678UL, 1, 2, { 1, 2, 3, 4, 5, 6, 7, 8 } };
static const KEY K_ID = { { 0x9F4C2855UL, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 5 };
static const KEY K_NOPIN = { { 0x9F4C2855UL, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 9 };
static const KEY K_TOAST = { { 0x9F4C2855UL, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 26 };
static const KEY K_OTHER = { { 0xF29F85E0UL, 0x4FF9, 0x1068, { 0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9 } }, 100 };
static HRESULT (WINAPI *create)(const GUID *, void *, DWORD, const GUID *, void **);
static int bad;
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-46s %08lx  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
#define M(o, n) ((*(void ***)(o))[n])
static HRESULT qi(void *o, const GUID *i, void **p) { return ((HRESULT (WINAPI *)(void *, const GUID *, void **))M(o, 0))(o, i, p); }
static ULONG rel(void *o) { return ((ULONG (WINAPI *)(void *))M(o, 2))(o); }
static HRESULT get(void *s, const KEY *k, PV *v) { memset(v, 0, sizeof *v); return ((HRESULT (WINAPI *)(void *, const KEY *, PV *))M(s, 5))(s, k, v); }
static HRESULT set(void *s, const KEY *k, const PV *v) { return ((HRESULT (WINAPI *)(void *, const KEY *, const PV *))M(s, 6))(s, k, v); }
static void both(void *s, const char *when)
{
    PV v; HRESULT hr; DWORD n = 0; printf(" %s\n", when);
    hr = ((HRESULT (WINAPI *)(void *, DWORD *))M(s, 3))(s, &n); is("GetCount: four", hr == S_OK && n == 4, n);
    hr = get(s, &K_ID, &v); is("AppUserModel.ID", hr == S_OK && v.vt == 31 && v.u.s && !wcscmp(v.u.s, L"Microsoft.VisualStudioCode"), v.vt); if (v.vt == 31 && v.u.s) printf("    \"%ls\"\n", v.u.s);
    hr = get(s, &K_NOPIN, &v); is("PreventPinning (VT_BOOL)", hr == S_OK && v.vt == 11 && v.u.b == -1, v.vt);
    hr = get(s, &K_TOAST, &v); is("ToastActivatorCLSID", hr == S_OK && v.vt == 72 && v.u.g && !memcmp(v.u.g, &I_NONE, 16), v.vt);
    hr = get(s, &K_OTHER, &v); is("a number of another format", hr == S_OK && v.vt == 19 && v.u.d == 0x55AA1234UL, v.vt == 19 ? v.u.d : v.vt);
}
int main(int argc, char **argv)
{
    HMODULE o = LoadLibraryA("OLE32.DLL"); void *l, *f, *s, *u1, *u2, *x; PV v; HRESULT hr; WCHAR p[MAX_PATH], t[MAX_PATH]; GUID g = I_NONE; int i;
    (void)argc; (void)argv;
    create = (HRESULT (WINAPI *)(const GUID *, void *, DWORD, const GUID *, void **))GetProcAddress(o, "CoCreateInstance"); ((HRESULT (WINAPI *)(void *))GetProcAddress(o, "CoInitialize"))(NULL);
    hr = create(&C_LINK, NULL, 1, &I_LINKW, &l); is("a shell link", hr == S_OK, hr); if (hr != S_OK) return 1;
    hr = qi(l, &I_STORE, &s); is("asked for IPropertyStore", hr == S_OK, hr); if (hr != S_OK) return 2;
    qi(l, &I_UNK, &u1); qi(s, &I_UNK, &u2); is("both are the same object", u1 == u2, (DWORD)u1); rel(u1); rel(u2);
    hr = qi(s, &I_NONE, &x); is("an interface nobody has is refused", hr == (HRESULT)0x80004002L && !x, hr);
    hr = get(s, &K_ID, &v); is("a value never set is empty", hr == S_OK && v.vt == 0, hr);
    GetModuleFileNameW(NULL, p, MAX_PATH); for (i = wcslen(p); i && p[i - 1] != '\\'; i--) ; wcscpy(p + i, L"LNKTST.LNK"); GetModuleFileNameW(NULL, t, MAX_PATH);
    ((HRESULT (WINAPI *)(void *, LPCWSTR))M(l, 20))(l, t);
    memset(&v, 0, sizeof v); v.vt = 31; v.u.s = L"Microsoft.VisualStudioCode"; hr = set(s, &K_ID, &v); is("SetValue: text", hr == S_OK, hr);
    memset(&v, 0, sizeof v); v.vt = 11; v.u.b = -1; hr = set(s, &K_NOPIN, &v); is("SetValue: yes", hr == S_OK, hr);
    memset(&v, 0, sizeof v); v.vt = 72; v.u.g = &g; hr = set(s, &K_TOAST, &v); is("SetValue: a class", hr == S_OK, hr);
    memset(&v, 0, sizeof v); v.vt = 19; v.u.d = 0x55AA1234UL; hr = set(s, &K_OTHER, &v); is("SetValue: a number", hr == S_OK, hr);
    hr = ((HRESULT (WINAPI *)(void *))M(s, 7))(s); is("Commit", hr == S_OK, hr); both(s, "in the first link:");
    hr = qi(s, &I_FILE, &f); is("IPersistFile", hr == S_OK, hr); hr = ((HRESULT (WINAPI *)(void *, LPCWSTR, BOOL))M(f, 6))(f, p, TRUE); is("Save", hr == S_OK, hr);
    hr = ((HRESULT (WINAPI *)(void *))M(f, 4))(f); is("nothing left to save", hr == S_FALSE, hr); rel(f); rel(s); is("the last reference", rel(l) == 0, 0);
    hr = create(&C_LINK, NULL, 1, &I_FILE, &f); is("a second link", hr == S_OK, hr); if (hr != S_OK) return 3;
    hr = ((HRESULT (WINAPI *)(void *, LPCWSTR, DWORD))M(f, 5))(f, p, 0); is("Load", hr == S_OK, hr); hr = ((HRESULT (WINAPI *)(void *))M(f, 4))(f); is("unchanged after loading", hr == S_FALSE, hr);
    hr = qi(f, &I_STORE, &s); is("its IPropertyStore", hr == S_OK, hr); if (hr != S_OK) return 4;
    both(s, "in the second link:"); rel(s); is("the last reference", rel(f) == 0, 0);
    printf("%d wrong\n", bad); return bad;
}
