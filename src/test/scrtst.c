/*
 * scrtst.c - guest probe: the script engines through COM, as Windows Installer's script actions use them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SCRTST LOG
 *
 * VBScript and JScript by their names: class, object, a script that divides by
 * zero or not (SCRIPTSTATE and the result of the call say whether it ran), on
 * the first thread and on another one.
 */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <stdio.h>
static const GUID IID_AS = { 0xBB1A2AE1, 0xA4F9, 0x11CF, { 0x8F, 0x20, 0x00, 0x80, 0x5F, 0x2C, 0xD0, 0x64 } }, IID_ASP = { 0xBB1A2AE2, 0xA4F9, 0x11CF, { 0x8F, 0x20, 0x00, 0x80, 0x5F, 0x2C, 0xD0, 0x64 } }, IID_ASS = { 0xDB01A1E3, 0xA42B, 0x11CF, { 0x8F, 0x20, 0x00, 0x80, 0x5F, 0x2C, 0xD0, 0x64 } };
static FILE *f; static int errors;
/* IActiveScriptSite */
typedef struct { void **v; } SITE;
static HRESULT WINAPI qi(SITE *t, const GUID *i, void **o) { if (!memcmp(i, &IID_IUnknown, 16) || !memcmp(i, &IID_ASS, 16)) { *o = t; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI ar(SITE *t) { return 1; }
static HRESULT WINAPI lcid(SITE *t, LCID *l) { return E_NOTIMPL; }
static HRESULT WINAPI item(SITE *t, LPCOLESTR n, DWORD m, IUnknown **u, ITypeInfo **ti) { return 0x8002802BL; }
static HRESULT WINAPI ver(SITE *t, BSTR *b) { return E_NOTIMPL; }
static HRESULT WINAPI term(SITE *t, const VARIANT *v, const EXCEPINFO *e) { return S_OK; }
static HRESULT WINAPI state(SITE *t, int s) { return S_OK; }
static HRESULT WINAPI serr(SITE *t, IUnknown *e) { errors++; return S_OK; }
static HRESULT WINAPI enter(SITE *t) { return S_OK; }
static void *vt[] = { qi, ar, ar, lcid, item, ver, term, state, serr, enter, enter }; static SITE site = { vt };
typedef HRESULT (WINAPI *M1)(void *, const void *); typedef HRESULT (WINAPI *M2)(void *, int); typedef HRESULT (WINAPI *M0)(void *); typedef HRESULT (WINAPI *MP)(void *, LPCOLESTR, LPCOLESTR, IUnknown *, LPCOLESTR, DWORD, ULONG, DWORD, VARIANT *, EXCEPINFO *); typedef HRESULT (WINAPI *MQ)(void *, const GUID *, void **);
#define M(o, n) ((*(void ***)(o))[n])
static void go(const WCHAR *name, const char *show, const WCHAR *good, const WCHAR *wrong)
{
    CLSID c; void *s = NULL, *p = NULL; HRESULT h, a, b, d; int e1;
    h = CLSIDFromProgID(name, &c); fprintf(f, "%s: class %08lX", show, h); if (h) { fprintf(f, "\n"); fflush(f); return; }
    h = CoCreateInstance(&c, NULL, CLSCTX_INPROC_SERVER, &IID_AS, &s); fprintf(f, ", object %08lX", h); fflush(f); if (h || !s) { fprintf(f, "\n"); return; }
    h = ((MQ)M(s, 0))(s, &IID_ASP, &p); a = ((M1)M(s, 3))(s, &site); b = p ? ((M0)M(p, 3))(p) : -1;
    d = p ? ((MP)M(p, 5))(p, good, NULL, NULL, NULL, 0, 0, 0, NULL, NULL) : -1; fprintf(f, ", parser %08lX site %08lX new %08lX, a right script %08lX", h, a, b, d); fflush(f);
    h = ((M2)M(s, 5))(s, 2 /* SCRIPTSTATE_CONNECTED */); fprintf(f, " run %08lX errors %d (0)", h, errors); fflush(f); e1 = errors;
    d = p ? ((MP)M(p, 5))(p, wrong, NULL, NULL, NULL, 0, 0, 0, NULL, NULL) : -1; fprintf(f, ", a wrong one %08lX errors %d (1)\n", d, errors - e1); fflush(f); errors = 0;
    ((M0)M(s, 7))(s); if (p) ((M0)M(p, 2))(p); ((M0)M(s, 2))(s);
}
static void both(const char *w)
{
    fprintf(f, "%s: CoInitialize %08lX\n", w, CoInitialize(NULL));
    go(L"VBScript", "VBScript", L"x = \"a\\\"\nIf Right(x, 1) = \"\\\" Then x = Left(x, Len(x) - 1)\nIf x <> \"a\" Then y = 1 / 0", L"y = 1 / 0");
    go(L"JScript", "JScript", L"var x = 'abc'.substr(1); if (x != 'bc') nothere();", L"nothere();");
    CoUninitialize();
}
static DWORD WINAPI th(LPVOID x) { both("second thread"); return 0; }
int main(int c, char **v) { DWORD id; HANDLE t; f = fopen(v[1], "w"); both("first thread"); t = CreateThread(NULL, 0, th, NULL, 0, &id); WaitForSingleObject(t, 60000); fprintf(f, "end\n"); fclose(f); return 0; }
