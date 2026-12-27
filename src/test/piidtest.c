/* piidtest.c - the numbers of generic interfaces (REXSHIM batch 421) against those Windows' headers have
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test):  PIIDTEST [DLL] */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { void **v; } OB; typedef HRESULT (STDMETHODCALLTYPE *PI)(OB *, GUID, UINT); typedef HRESULT (STDMETHODCALLTYPE *EN)(OB *, LPCWSTR, LPCWSTR); typedef HRESULT (STDMETHODCALLTYPE *RC)(OB *, LPCWSTR, LPCWSTR, const GUID *); typedef HRESULT (STDMETHODCALLTYPE *ST)(OB *, LPCWSTR, UINT, const LPCWSTR *);
static const GUID VEC = { 0x913337E9, 0x11A1, 0x4345, { 0xA3, 0xA2, 0x4E, 0x7F, 0x95, 0x6E, 0x22, 0x2D } }, MAP = { 0x3C2925FE, 0x8519, 0x45C1, { 0xAA, 0x79, 0x19, 0x7B, 0x67, 0x18, 0xC1, 0xC1 } }, OP = { 0x9FC2B0BB, 0xE446, 0x44E2, { 0xAA, 0x61, 0x9C, 0xAB, 0x8F, 0x63, 0x6A, 0xF2 } }, SF = { 0xFA3F6186, 0x4214, 0x428C, { 0xA6, 0x4C, 0x14, 0xC9, 0xAC, 0x73, 0x15, 0xEA } }, REF = { 0x61C17706, 0x2D65, 0x11E0, { 0x9A, 0xE8, 0xD4, 0x85, 0x64, 0x01, 0x54, 0x72 } };
static HRESULT STDMETHODCALLTYPE locate(OB *t, LPCWSTR n, OB *b)
{
    static LPCWSTR f[] = { L"Single", L"Single" }; (void)t;
    if (!lstrcmpW(n, L"IVector`1")) return ((PI)b->v[8])(b, VEC, 1); if (!lstrcmpW(n, L"IMap`2")) return ((PI)b->v[8])(b, MAP, 2); if (!lstrcmpW(n, L"IAsyncOperation`1")) return ((PI)b->v[8])(b, OP, 1); if (!lstrcmpW(n, L"IReference`1")) return ((PI)b->v[8])(b, REF, 1);
    if (!lstrcmpW(n, L"Windows.Storage.StorageFile")) return ((RC)b->v[4])(b, n, L"Windows.Storage.IStorageFile", &SF); if (!lstrcmpW(n, L"Windows.Foundation.Point")) return ((ST)b->v[6])(b, n, 2, f); if (!lstrcmpW(n, L"Windows.Foundation.AsyncStatus")) return ((EN)b->v[7])(b, n, L"Int32");
    return E_FAIL;
}
int main(int c, char **a)
{
    static void *lv[] = { (void *)locate }; OB loc = { lv }; HMODULE m = LoadLibraryA(c > 1 ? a[1] : "REXSHIM.DLL"); typedef HRESULT (WINAPI *P)(UINT, const LPCWSTR *, void *, GUID *, char **); P f = (P)GetProcAddress(m, "RoGetParameterizedTypeInstanceIID"); int i, bad = 0;
    static const struct { UINT n; LPCWSTR e[3]; const char *w; } T[] = { { 2, { L"IVector`1", L"String" }, "98B9ACC1-4B56-532E-AC73-03D5291CCA90" }, { 3, { L"IMap`2", L"String", L"Object" }, "1B0D3570-0877-5EC2-8A2C-3B9539506ACA" }, { 2, { L"IAsyncOperation`1", L"Windows.Storage.StorageFile" }, "5E52F8CE-ACED-5A42-95B4-F674DD84885E" }, { 2, { L"IReference`1", L"Windows.Foundation.Point" }, "84F14C22-A00A-5272-8D3D-82112E66DF00" }, { 2, { L"IAsyncOperation`1", L"Boolean" }, "CDB5EFB3-5788-509D-9BE1-71CCB8A3362A" }, { 2, { L"IVector`1", L"No.Such" }, NULL }, { 3, { L"IVector`1", L"String", L"String" }, NULL } };
    if (!f) { printf("not there\n"); return 1; }
    for (i = 0; i < 7; i++) { GUID g; char *x = NULL, b[60]; HRESULT h = f(T[i].n, T[i].e, &loc, &g, &x); sprintf(b, "%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X", g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]); if (T[i].w ? h || strcmp(b, T[i].w) : !FAILED(h)) bad++; printf("%08lX %s %s\n", h, h ? "-" : b, x ? x : ""); }
    printf("%d wrong\n", bad); return bad;
}
