/*
 * engtest.c - RetroExtender: script engines (IActiveScript), used directly
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ENGTEST ENGINE.DLL [OUT]
 *
 * ENGINE.DLL is JSCRIPT.DLL, VBSCRIPT.DLL or JSCRIPT9.DLL.  The engine is
 * created through the DLL's own class factory, without the registry, gets a
 * site, evaluates expressions and says how long a loop takes.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ole2.h>

#define V(o, i) ((*(void ***)(o))[i])
typedef HRESULT (WINAPI *QI)(void *, const GUID *, void **);
typedef ULONG (WINAPI *REL)(void *);
static const GUID I_ENG = { 0xBB1A2AE1, 0xA4F9, 0x11cf, { 0x8F, 0x20, 0x00, 0x80, 0x5F, 0x2C, 0xD0, 0x64 } };
static const GUID I_PARSE = { 0xBB1A2AE2, 0xA4F9, 0x11cf, { 0x8F, 0x20, 0x00, 0x80, 0x5F, 0x2C, 0xD0, 0x64 } };
static const GUID I_SITE = { 0xDB01A1E3, 0xA42B, 0x11cf, { 0x8F, 0x20, 0x00, 0x80, 0x5F, 0x2C, 0xD0, 0x64 } };
static const GUID I_PROP = { 0x4954E0D0, 0xFBC7, 0x11D1, { 0x84, 0x10, 0x00, 0x60, 0x08, 0xC3, 0xFB, 0xFC } };
static const GUID I_UNK = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, I_CF = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID C_JS = { 0xF414C260, 0x6AC0, 0x11CF, { 0xB6, 0xD1, 0x00, 0xAA, 0x00, 0xBB, 0xBB, 0x58 } };
static const GUID C_VBS = { 0xB54F3741, 0x5B07, 0x11CF, { 0xA4, 0xB0, 0x00, 0xAA, 0x00, 0x4A, 0x55, 0xE8 } };
static const GUID C_JS9 = { 0x16D51579, 0xA30B, 0x4C8B, { 0xA2, 0x76, 0x0F, 0xF4, 0xDC, 0x41, 0xE7, 0x55 } };
static FILE *out; static int bad, good;
static char last[300];

/* the site: only errors are of interest */
static HRESULT WINAPI s_qi(void *t, const GUID *i, void **o)
{ if (!memcmp(i, &I_UNK, 16) || !memcmp(i, &I_SITE, 16)) { *o = t; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI s_ref(void *t) { (void)t; return 1; }
static HRESULT WINAPI s_lcid(void *t, LCID *l) { (void)t; *l = 0x0409; return S_OK; }
static HRESULT WINAPI s_item(void *t, LPCWSTR n, DWORD m, void **u, void **ti) { (void)t; (void)n; (void)m; if (u) *u = NULL; if (ti) *ti = NULL; return 0x8002802BL; }
static HRESULT WINAPI s_ver(void *t, BSTR *b) { (void)t; *b = NULL; return E_NOTIMPL; }
static HRESULT WINAPI s_term(void *t, void *a, void *b) { (void)t; (void)a; (void)b; return S_OK; }
static HRESULT WINAPI s_state(void *t, int s) { (void)t; (void)s; return S_OK; }
static HRESULT WINAPI s_error(void *t, void *e)
{
    EXCEPINFO x; DWORD c = 0; ULONG l = 0; LONG p = 0; (void)t;
    memset(&x, 0, sizeof x);
    ((HRESULT (WINAPI *)(void *, EXCEPINFO *))V(e, 3))(e, &x); ((HRESULT (WINAPI *)(void *, DWORD *, ULONG *, LONG *))V(e, 4))(e, &c, &l, &p);
    sprintf(last, "error %08lx line %lu col %ld: %.200ls", (unsigned long)x.scode, l, p, x.bstrDescription ? x.bstrDescription : L"");
    return S_OK;
}
static HRESULT WINAPI s_enter(void *t) { (void)t; return S_OK; }
static void *svt[] = { (void *)s_qi, (void *)s_ref, (void *)s_ref, (void *)s_lcid, (void *)s_item, (void *)s_ver, (void *)s_term, (void *)s_state, (void *)s_error, (void *)s_enter, (void *)s_enter };
static void **site = svt;

static HRESULT (WINAPI *vct)(VARIANT *, VARIANT *, USHORT, VARTYPE); static HRESULT (WINAPI *vcl)(VARIANT *);
typedef HRESULT (WINAPI *PST)(void *, LPCWSTR, LPCWSTR, void *, LPCWSTR, DWORD_PTR, ULONG, DWORD, VARIANT *, EXCEPINFO *);
static void ev(void *parse, const char *src, const char *want)
{
    WCHAR w[600]; VARIANT v, s; EXCEPINFO x; HRESULT hr; char got[300]; DWORD t = GetTickCount();
    MultiByteToWideChar(CP_ACP, 0, src, -1, w, 600); memset(&v, 0, sizeof v); memset(&s, 0, sizeof s); memset(&x, 0, sizeof x); last[0] = got[0] = 0;
    hr = ((PST)V(parse, 5))(parse, w, NULL, NULL, NULL, 0, 0, 0x20 /* an expression */, &v, &x);
    t = GetTickCount() - t;
    if (hr == S_OK) {
        if (vct(&s, &v, 0, VT_BSTR) == S_OK && s.n1.n2.n3.bstrVal) WideCharToMultiByte(CP_ACP, 0, s.n1.n2.n3.bstrVal, -1, got, sizeof got, NULL, NULL);
        else sprintf(got, "(vt %d)", v.n1.n2.vt);
    } else sprintf(got, "hr=%08lx %s", (unsigned long)hr, last);
    if (!want || !strcmp(got, want)) { good++; fprintf(out, "ok   %s = %s", src, got); } else { bad++; fprintf(out, "FAIL %s = %s, not %s", src, got, want); }
    if (t > 100) fprintf(out, "   (%lu ms)", t);
    fprintf(out, "\n"); fflush(out);
    vcl(&v); vcl(&s);
}

int main(int c, char **a)
{
    HMODULE m, ole, oa; HRESULT hr; void *f = NULL, *e = NULL, *p = NULL, *pr = NULL; const GUID *cls = &C_JS; char n[64], *b; int i, js = 1, js9 = 0; DWORD t;
    HRESULT (WINAPI *gco)(const GUID *, const GUID *, void **); HRESULT (WINAPI *ci)(void *);
    if (c < 2) { printf("ENGTEST ENGINE.DLL [OUT]\n"); return 2; }
    out = c > 2 ? fopen(a[2], "w") : stdout; if (!out) out = stdout;
    for (b = a[1], i = 0; a[1][i]; i++) if (a[1][i] == '\\' || a[1][i] == '/') b = a[1] + i + 1;
    lstrcpynA(n, b, 60); CharUpperA(n);
    if (n[0] == 'V') { cls = &C_VBS; js = 0; } else if (strchr(n, '9')) { cls = &C_JS9; js9 = 1; }
    ole = LoadLibraryA("OLE32.DLL"); oa = LoadLibraryA("OLEAUT32.DLL");
    ci = (void *)(ole ? GetProcAddress(ole, "CoInitialize") : NULL); vct = (void *)(oa ? GetProcAddress(oa, "VariantChangeType") : NULL); vcl = (void *)(oa ? GetProcAddress(oa, "VariantClear") : NULL);
    fprintf(out, "OLE32 %p OLEAUT32 %p\n", (void *)ole, (void *)oa); fflush(out);
    if (!ci || !vct || !vcl) return 1;
    ci(NULL); t = GetTickCount();
    m = LoadLibraryA(a[1]); fprintf(out, "%s: %p, error %lu, %lu ms\n", n, (void *)m, m ? 0 : GetLastError(), GetTickCount() - t); fflush(out);
    if (!m) return 1;
    gco = (void *)GetProcAddress(m, "DllGetClassObject");
    hr = gco ? gco(cls, &I_CF, &f) : E_FAIL; fprintf(out, "class factory %08lx\n", (unsigned long)hr); fflush(out);
    if (hr != S_OK) return 1;
    hr = ((HRESULT (WINAPI *)(void *, void *, const GUID *, void **))V(f, 3))(f, NULL, &I_ENG, &e); fprintf(out, "engine %08lx\n", (unsigned long)hr); fflush(out);
    if (hr != S_OK) return 1;
    hr = ((QI)V(e, 0))(e, &I_PARSE, &p); fprintf(out, "IActiveScriptParse %08lx\n", (unsigned long)hr);
    if (js && ((QI)V(e, 0))(e, &I_PROP, &pr) == S_OK) {      /* the newest language the engine has */
        VARIANT v; int lv; memset(&v, 0, sizeof v); v.n1.n2.vt = VT_I4;
        for (lv = js9 ? 3 : 2; lv > 0; lv--) { v.n1.n2.n3.lVal = lv; hr = ((HRESULT (WINAPI *)(void *, DWORD, VARIANT *, VARIANT *))V(pr, 4))(pr, 0x4000, NULL, &v); if (hr == S_OK) break; }
        fprintf(out, "language version %d: %08lx\n", lv, (unsigned long)hr); ((REL)V(pr, 2))(pr);
    }
    hr = ((HRESULT (WINAPI *)(void *))V(p, 3))(p); fprintf(out, "InitNew %08lx\n", (unsigned long)hr);
    hr = ((HRESULT (WINAPI *)(void *, void *))V(e, 3))(e, &site); fprintf(out, "SetScriptSite %08lx\n", (unsigned long)hr); fflush(out);
    hr = ((HRESULT (WINAPI *)(void *, int))V(e, 5))(e, 1 /* started */); fprintf(out, "SetScriptState %08lx\n", (unsigned long)hr); fflush(out);
    if (js) {
        ev(p, "6*7", "42"); ev(p, "[3,1,2].sort().join('-')", "1-2-3"); ev(p, "'abc'.replace(/b/,'X')", "aXc"); ev(p, "(1/3).toFixed(4)", "0.3333"); ev(p, "Math.sin(1).toFixed(6)", "0.841471");
        ev(p, "(function(){var s='';for(var i=0;i<5;i++)s+=i;return s})()", "01234"); ev(p, "new Date(86400000).getTime()", "86400000"); ev(p, "new Date(2007,0,30).getDay()", "2");
        ev(p, "(function(){try{null.x}catch(e){return e instanceof TypeError}})()", NULL); ev(p, "escape('a b')+unescape('%41')", "a%20bA"); ev(p, "parseInt('ff',16)", "255"); ev(p, "'\\u0130stanbul'.length", "8");
        ev(p, "ScriptEngine()+' '+ScriptEngineMajorVersion()+'.'+ScriptEngineMinorVersion()+'.'+ScriptEngineBuildVersion()", NULL);
        ev(p, "typeof JSON=='object'?JSON.stringify({a:[1,2],b:'x'}):'no JSON'", NULL);
        if (js9) { ev(p, "[1,2,3].map(function(x){return x*x}).join()", "1,4,9"); ev(p, "Object.keys({a:1,b:2}).length", "2"); }
        ev(p, "(function f(n){return n<2?n:f(n-1)+f(n-2)})(22)", "17711");
        ev(p, "(function(){var s=0;for(var i=0;i<2000000;i++)s=(s+i*3)|0;return s})()", NULL);
        ev(p, "(function(){var a=[];for(var i=0;i<100000;i++)a.push({k:i,t:'x'+i});return a.length+a[99999].t})()", "100000x99999");
        ev(p, "this is no script", NULL);
    } else {
        ev(p, "6*7", "42"); ev(p, "UCase(\"abc\") & Len(\"hello\")", "ABC5"); ev(p, "Hex(255)", "FF"); ev(p, "FormatNumber(1234.5,2)", NULL); ev(p, "Year(DateSerial(2007,1,30))", "2007"); ev(p, "Split(\"a;b;c\",\";\")(1)", "b");
        ev(p, "Replace(\"abc\",\"b\",\"X\")", "aXc"); ev(p, "Round(2.567,2)", "2.57"); ev(p, "ScriptEngine & \" \" & ScriptEngineMajorVersion & \".\" & ScriptEngineMinorVersion & \".\" & ScriptEngineBuildVersion", NULL); ev(p, "1/0", NULL);
    }
    hr = ((HRESULT (WINAPI *)(void *))V(e, 7))(e); fprintf(out, "Close %08lx\n", (unsigned long)hr);
    ((REL)V(p, 2))(p); ((REL)V(e, 2))(e); ((REL)V(f, 2))(f);
    fprintf(out, "%d right, %d wrong\n", good, bad); fflush(out);
    return bad != 0;
}
