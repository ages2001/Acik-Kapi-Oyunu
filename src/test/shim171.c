/*
 * shim171.c - RetroExtender: the functions of batch 171 (src/shim/shimapi171.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SHIM171 REXSHIM.DLL
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int ok, bad;
static void is(const char *what, long got, long want)
{ if (got == want) { ok++; printf("ok   %s\n", what); } else { bad++; printf("FAIL %s: %ld (%lx), not %ld\n", what, got, got, want); } }
static void iss(const char *what, const char *got, const char *want)
{ if (!strcmp(got, want)) { ok++; printf("ok   %s\n", what); } else { bad++; printf("FAIL %s: \"%s\", not \"%s\"\n", what, got, want); } }
static HMODULE m;
#define F(ret, conv, name, args) ret (conv *name) args = (ret (conv *) args)GetProcAddress(m, #name)
static const char *a(const WCHAR *w) { static char b[4][300]; static int k; k = (k + 1) & 3; b[k][0] = 0; if (w) WideCharToMultiByte(CP_ACP, 0, w, -1, b[k], 300, NULL, NULL); return b[k]; }

typedef struct { void **v; } OBJ;
#define CALL(o, n, ret, args) ((ret (WINAPI *) args)((OBJ *)(o))->v[n])

static void icons(void)
{
    static const GUID W = { 0x000214FA, 0, 0, { 0xC0,0,0,0,0,0,0,0x46 } }, A = { 0x000214EB, 0, 0, { 0xC0,0,0,0,0,0,0,0x46 } };
    F(HRESULT, WINAPI, SHCreateFileExtractIconW, (LPCWSTR, DWORD, const GUID *, void **));
    void *o = NULL, *o2 = NULL; WCHAR f[MAX_PATH]; char fa[MAX_PATH]; int i = -1; UINT fl = 0; HICON l = NULL, s = NULL; ICONINFO ii; BITMAP bm;
    if (!SHCreateFileExtractIconW) { is("SHCreateFileExtractIconW there", 0, 1); return; }
    is("SHCreateFileExtractIconW", SHCreateFileExtractIconW(L"letter.txt", FILE_ATTRIBUTE_NORMAL, &W, &o), 0);
    if (!o) return;
    f[0] = 0; is("GetIconLocation", CALL(o, 3, HRESULT, (void *, UINT, LPWSTR, UINT, int *, UINT *))(o, 0, f, MAX_PATH, &i, &fl), 0);
    printf("     \"%s\", %d, flags %x\n", a(f), i, fl); is("a name", f[0] != 0, 1);
    is("Extract", CALL(o, 4, HRESULT, (void *, LPCWSTR, UINT, HICON *, HICON *, UINT))(o, f, (UINT)i, &l, &s, MAKELONG(32, 16)), 0);
    is("a large icon", l != NULL && GetIconInfo(l, &ii), 1);
    if (l && GetObjectA(ii.hbmMask, sizeof bm, &bm)) { is("32 wide", bm.bmWidth, 32); DeleteObject(ii.hbmMask); if (ii.hbmColor) DeleteObject(ii.hbmColor); }
    is("a small icon", s != NULL && GetIconInfo(s, &ii), 1);
    is("IExtractIconA", CALL(o, 0, HRESULT, (void *, const GUID *, void **))(o, &A, &o2), 0);
    if (o2) {
        fa[0] = 0; is("its GetIconLocation", CALL(o2, 3, HRESULT, (void *, UINT, LPSTR, UINT, int *, UINT *))(o2, 0, fa, MAX_PATH, &i, &fl), 0); iss("the same name", fa, a(f));
        CALL(o2, 2, ULONG, (void *))(o2);
    }
    is("released", CALL(o, 2, ULONG, (void *))(o), 0);
    if (l) DestroyIcon(l); if (s) DestroyIcon(s);
}

static void printer(void)
{
    F(BOOL, WINAPI, SetDefaultPrinterA, (LPCSTR)); char was[300], now[300], n[300], *p;
    if (!SetDefaultPrinterA) { is("SetDefaultPrinterA there", 0, 1); return; }
    SetLastError(0); is("no such printer", SetDefaultPrinterA("Nobody's printer"), 0); is("its error", GetLastError(), 1801);
    if (!GetProfileStringA("windows", "device", "", was, sizeof was) || !was[0]) { printf("     no printer here\n"); return; }
    strcpy(n, was); p = strchr(n, ','); if (p) *p = 0;
    is("the present one again", SetDefaultPrinterA(n), 1); GetProfileStringA("windows", "device", "", now, sizeof now); iss("unchanged", now, was);
    is("any", SetDefaultPrinterA(NULL), 1);
}

static void spn(void)
{
    F(DWORD, WINAPI, DsMakeSpnW, (LPCWSTR, LPCWSTR, LPCWSTR, USHORT, LPCWSTR, DWORD *, LPWSTR)); F(DWORD, WINAPI, DsMakeSpnA, (LPCSTR, LPCSTR, LPCSTR, USHORT, LPCSTR, DWORD *, LPSTR));
    WCHAR w[100]; char s[100]; DWORD n;
    if (!DsMakeSpnW || !DsMakeSpnA) { is("DsMakeSpn there", 0, 1); return; }
    n = 0; is("length", DsMakeSpnW(L"cls", L"host", NULL, 0, NULL, &n, NULL), ERROR_BUFFER_OVERFLOW); is("9 with the end", n, 9);
    n = 100; is("DsMakeSpnW", DsMakeSpnW(L"cls", L"host", NULL, 0, NULL, &n, w), 0); iss("class/host", a(w), "cls/host");
    n = 100; DsMakeSpnW(L"cls", L"host", NULL, 5555, NULL, &n, w); iss("with a port", a(w), "cls/host:5555"); is("its length", n, 14);
    n = 100; DsMakeSpnW(L"cls", L"service", L"host", 555, NULL, &n, w); iss("instance, port, service", a(w), "cls/host:555/service");
    n = 100; DsMakeSpnW(L"cls", L"192.168.1.1", L"host", 0, L"ref", &n, w); iss("an address and who refers to it", a(w), "cls/host/192.168.1.1/ref");
    n = 100; is("DsMakeSpnA", DsMakeSpnA("cls", "host", NULL, 80, NULL, &n, s), 0); iss("class/host:port", s, "cls/host:80"); is("its length", n, 12);
    is("no class", DsMakeSpnW(NULL, L"host", NULL, 0, NULL, &n, w), ERROR_INVALID_PARAMETER);
}

static void join(void)
{
    F(DWORD, WINAPI, NetGetJoinInformation, (LPCWSTR, LPWSTR *, int *)); F(DWORD, WINAPI, NetApiBufferFree, (void *)); LPWSTR n = NULL; int st = -1; HMODULE na = LoadLibraryA("NETAPI32.DLL"); DWORD (WINAPI *fr)(void *);
    F(DWORD, WINAPI, DsGetDcNameW, (LPCWSTR, LPCWSTR, const GUID *, LPCWSTR, ULONG, void **)); void *dc = (void *)1;
    if (!NetGetJoinInformation) { is("NetGetJoinInformation there", 0, 1); return; }
    is("NetGetJoinInformation", NetGetJoinInformation(NULL, &n, &st), 0); printf("     \"%s\", status %d\n", a(n), st); is("domain, workgroup or none", st >= 1 && st <= 3 && n, 1);
    fr = na ? (DWORD (WINAPI *)(void *))GetProcAddress(na, "NetApiBufferFree") : NULL; if (!fr) fr = NetApiBufferFree;
    if (fr && n) is("its memory freed", fr(n), 0);
    if (DsGetDcNameW) { is("DsGetDcName: no domain", DsGetDcNameW(NULL, L"NOSUCHDOMAIN", NULL, NULL, 0, &dc), 1355); is("nothing given", dc == NULL, 1); }
}

static void rest(void)
{
    F(LONG, WINAPI, TTGetEmbeddingType, (HDC, ULONG *)); F(LONG, WINAPI, TTIsEmbeddingEnabled, (HDC, BOOL *)); F(HRESULT, WINAPI, ADsBuildVarArrayStr, (LPWSTR *, DWORD, void *)); F(void *, WINAPI, AllocADsMem, (DWORD)); F(void *, WINAPI, ReallocADsMem, (void *, DWORD, DWORD)); F(BOOL, WINAPI, FreeADsMem, (void *));
    F(HRESULT, WINAPI, ADsGetObject, (LPCWSTR, const GUID *, void **)); F(BOOL, WINAPI, SfcIsFileProtected, (HANDLE, LPCWSTR)); F(BOOL, WINAPI, RasDialDlgW, (LPWSTR, LPWSTR, LPWSTR, void *)); F(DWORD, WINAPI, TraceRegisterExW, (LPCWSTR, DWORD)); F(DWORD, __cdecl, TracePrintfExA, (DWORD, DWORD, LPCSTR, ...)); F(ULONG, __cdecl, ldap_count_valuesW, (WCHAR **)); F(ULONG, __cdecl, ldap_result, (void *, ULONG, ULONG, void *, void **));
    HDC dc = GetDC(NULL); ULONG st = 0; BOOL on = TRUE; HFONT f = CreateFontA(-20, 0, 0, 0, 400, 0, 0, 0, 0, OUT_TT_ONLY_PRECIS, 0, 0, 0, "Arial"), of = (HFONT)SelectObject(dc, f); BYTE *p; DWORD dlg[10]; void *o = (void *)1, *res = (void *)1; WCHAR *names[3], *vals[3];
    if (!TTGetEmbeddingType || !TTIsEmbeddingEnabled || !ADsBuildVarArrayStr || !AllocADsMem || !ReallocADsMem || !FreeADsMem || !ADsGetObject || !SfcIsFileProtected || !RasDialDlgW || !TraceRegisterExW || !TracePrintfExA || !ldap_count_valuesW || !ldap_result) { is("all there", 0, 1); return; }
    is("TTGetEmbeddingType of Arial", TTGetEmbeddingType(dc, &st), 0); printf("     rights %lu\n", st); is("1 to 4", st >= 1 && st <= 4, 1);
    SelectObject(dc, GetStockObject(OEM_FIXED_FONT)); is("of a bitmap font", TTGetEmbeddingType(dc, &st), 0x000A); SelectObject(dc, of); DeleteObject(f);
    is("TTIsEmbeddingEnabled", TTIsEmbeddingEnabled(dc, &on), 0); is("no", on, FALSE); ReleaseDC(NULL, dc);
    p = (BYTE *)AllocADsMem(10); is("AllocADsMem", p != NULL && !p[9], 1); if (p) { p[9] = 7; p = (BYTE *)ReallocADsMem(p, 10, 1000); is("ReallocADsMem", p && p[9] == 7 && !p[999], 1); is("FreeADsMem", FreeADsMem(p), 1); }
    is("ADsGetObject: no domain", ADsGetObject(L"LDAP://x", NULL, &o), (long)0x8007054BL); is("nothing given", o == NULL, 1);
    SetLastError(0); is("SfcIsFileProtected", SfcIsFileProtected(NULL, L"C:\\X.DLL"), 0); is("its error", GetLastError(), ERROR_FILE_NOT_FOUND);
    memset(dlg, 0, sizeof dlg); dlg[0] = sizeof dlg; is("RasDialDlgW", RasDialDlgW(NULL, NULL, NULL, dlg), 0); is("why, in dwError", dlg[6], 120);
    is("TraceRegisterExW", TraceRegisterExW(L"X", 0), -1); is("TracePrintfExA", TracePrintfExA(0xFFFFFFFFUL, 0, "%d", 1), 0);
    vals[0] = vals[1] = L"v"; vals[2] = NULL; is("ldap_count_valuesW", ldap_count_valuesW(vals), 2); is("ldap_result without a connection", ldap_result(NULL, 0, 0, NULL, &res), -1);
    names[0] = L"one"; names[1] = L"two";
    { DWORD v[4]; HRESULT hr; HMODULE oa = LoadLibraryA("OLEAUT32.DLL"); memset(v, 0, sizeof v);
      if (!oa) { printf("     no OLEAUT32 here\n"); return; }
      hr = ADsBuildVarArrayStr(names, 2, v); is("ADsBuildVarArrayStr", hr, 0);
      if (!hr) { LONG i = 1; DWORD e[4]; HRESULT (WINAPI *get)(void *, LONG *, void *) = (HRESULT (WINAPI *)(void *, LONG *, void *))GetProcAddress(oa, "SafeArrayGetElement"); HRESULT (WINAPI *clr)(void *) = (HRESULT (WINAPI *)(void *))GetProcAddress(oa, "VariantClear");
        is("an array of VARIANTs", v[0] & 0xFFFF, 0x200C); memset(e, 0, sizeof e); is("its second", get((void *)v[2], &i, e), 0); is("a string", e[0] & 0xFFFF, 8); iss("\"two\"", a((WCHAR *)e[2]), "two"); clr(e); is("cleared", clr(v), 0); } }
}

int main(int c, char **v)
{
    if (c < 2) { printf("SHIM171 REXSHIM.DLL\n"); return 2; }
    m = LoadLibraryA(v[1]); if (!m) { printf("no %s, error %lu\n", v[1], GetLastError()); return 1; }
    icons(); printer(); spn(); join(); rest();
    printf("%d right, %d wrong\n", ok, bad);
    return bad != 0;
}
