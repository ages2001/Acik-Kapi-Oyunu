/* RetroExtender - REX64: OLEAUT32's arrays, times and conversions for x64 programs   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
#include <oleauto.h>
static int bad, all; static void ck(const char *n, int ok, long v) { char b[200]; DWORD w; all++; if (!ok) bad++; wsprintfA(b, "%-40s %s %x\r\n", n, ok ? "right" : "WRONG", v); WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), b, lstrlenA(b), &w, 0); }
static HRESULT WINAPI f7(int a, double b, LONGLONG c, float d, int e, double g, VARIANT v) { return a == 1 && b == 2.5 && c == 0x123456789LL && d == 4.5f && e == 5 && g == 6.25 && v.vt == VT_I4 && v.lVal == 77 ? 0x4711 : E_FAIL; }
static double WINAPI f2(double a, double b) { return a * b; }
void start(void)
{
    SAFEARRAYBOUND b[2] = { { 3, 0 }, { 4, 10 } }; SAFEARRAY *a, *c; LONG ix[2], l; void *p, *q; VARIANT v, w; BSTR s; SYSTEMTIME t, u; double d; HRESULT r; int i, ok; int *k;
    a = SafeArrayCreate(VT_I4, 2, b); ck("SafeArrayCreate", a && a->cDims == 2 && a->cbElements == 4, 0); for (i = 0; i < 12; i++) { ix[0] = i % 3; ix[1] = 10 + i / 3; l = i * i; SafeArrayPutElement(a, ix, &l); }
    SafeArrayAccessData(a, (void**)&k); for (ok = 1, i = 0; i < 12; i++) ok &= k[i] == i * i; ck("elements: first index runs fastest", ok, k[5]); r = SafeArrayDestroy(a); ck("locked: not destroyed", r == DISP_E_ARRAYISLOCKED, r); SafeArrayUnaccessData(a);
    SafeArrayGetLBound(a, 2, &l); ck("SafeArrayGetLBound", l == 10, l); SafeArrayGetUBound(a, 2, &l); ck("SafeArrayGetUBound", l == 13, l); ix[0] = 3; r = SafeArrayPtrOfIndex(a, ix, &p); ck("index outside", r == DISP_E_BADINDEX, r); ck("SafeArrayDestroy", !SafeArrayDestroy(a), 0);
    a = SafeArrayCreateVector(VT_BSTR, 0, 2); s = SysAllocString(L"abc"); l = 1; SafeArrayPutElement(a, &l, s); SysFreeString(s); VariantInit(&v); VariantInit(&w); v.vt = VT_ARRAY | VT_BSTR; v.parray = a; r = VariantCopy(&w, &v); VariantClear(&v); s = 0; SafeArrayGetElement(w.parray, &l, &s); ck("array of strings, copied in a VARIANT", !r && s && !lstrcmpW(s, L"abc"), r); SysFreeString(s); ck("VariantClear", !VariantClear(&w), 0);
    t.wYear = 2026; t.wMonth = 12; t.wDay = 28; t.wHour = 13; t.wMinute = 45; t.wSecond = 30; t.wMilliseconds = 0; ck("SystemTimeToVariantTime", SystemTimeToVariantTime(&t, &d) && (int)d == 46384, (long)d); ck("VariantTimeToSystemTime", VariantTimeToSystemTime(d, &u) && u.wYear == 2026 && u.wMonth == 12 && u.wDay == 28 && u.wHour == 13 && u.wMinute == 45 && u.wSecond == 30 && u.wDayOfWeek == 1, u.wDayOfWeek);
    ck("before 1899", VariantTimeToSystemTime(-1.25, &u) && u.wYear == 1899 && u.wMonth == 12 && u.wDay == 29 && u.wHour == 6, u.wDay);
    v.vt = VT_BSTR; v.bstrVal = SysAllocString(L"-1234"); r = VariantChangeType(&w, &v, 0, VT_I4); ck("text to number", !r && w.vt == VT_I4 && w.lVal == -1234, r); r = VariantChangeType(&v, &w, 0, VT_BSTR); ck("number to text", !r && v.vt == VT_BSTR && !lstrcmpW(v.bstrVal, L"-1234"), r); VariantClear(&v);
    v.vt = VT_R8; v.dblVal = 2.75; r = VariantChangeType(&w, &v, 0, VT_I4); ck("2.75 to number", !r && w.lVal == 3, r); v.vt = VT_BSTR; v.bstrVal = SysAllocString(L"xyz"); r = VariantChangeType(&w, &v, 0, VT_I4); ck("no number: type mismatch", r == DISP_E_TYPEMISMATCH, r); VariantClear(&v);
    { VARTYPE ty[7] = { VT_I4, VT_R8, VT_I8, VT_R4, VT_I4, VT_R8, VT_VARIANT }; VARIANT x[7], *px[7], o; for (i = 0; i < 7; i++) { VariantInit(&x[i]); x[i].vt = ty[i]; px[i] = &x[i]; } x[0].lVal = 1; x[1].dblVal = 2.5; x[2].llVal = 0x123456789LL; x[3].fltVal = 4.5f; x[4].lVal = 5; x[5].dblVal = 6.25; x[6].vt = VT_I4; x[6].lVal = 77;
      r = DispCallFunc(0, (ULONG_PTR)f7, CC_STDCALL, VT_I4, 7, ty, px, &o); ck("DispCallFunc, 7 arguments", !r && o.lVal == 0x4711, o.lVal); ty[0] = VT_R8; x[0].dblVal = 3; r = DispCallFunc(0, (ULONG_PTR)f2, CC_STDCALL, VT_R8, 2, ty, px, &o); ck("DispCallFunc, a double as result", !r && o.dblVal == 7.5, r); }
    { char z[60]; DWORD n; wsprintfA(z, "%d tests, %d wrong\r\n", all, bad); WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), z, lstrlenA(z), &n, 0); } ExitProcess(bad);
}
