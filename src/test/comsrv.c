/*
 * comsrv.c - COM between two programs: an object of one, used by the other
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   COMSRV [FILE]     starts itself as a second program that offers a class (CoRegisterClassObject), asks for it (CoGetClassObject,
 *                     CLSCTX_LOCAL_SERVER) and calls its object: IClassFactory, IPersist, ISequentialStream (OLE32's proxies), IDispatch (OLEAUT32's).
 *                     It names CoGetCallContext, which Windows NT 3.5x does not have: there it gets RetroExtender's OLE32, as Chrome does.
 *
 *   i686-w64-mingw32-gcc -Os -s -mno-sse -o COMSRV.EXE comsrv.c -lole32 -loleaut32 -luuid
 */
#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <stdio.h>
#include <string.h>
static const CLSID cls = { 0x52455853, 0x1351, 0x4353, { 0x8A, 1, 2, 3, 4, 5, 6, 7 } };
static LONG refs; static DWORD th;
/* ---- the object: four interfaces, one counter ---- */
typedef struct { const void *v[4]; } OBJ; static OBJ obj;
static HRESULT STDMETHODCALLTYPE qi(void *t, REFIID i, void **o)
{
    int n = IsEqualIID(i, &IID_IUnknown) || IsEqualIID(i, &IID_IPersist) ? 0 : IsEqualIID(i, &IID_IClassFactory) ? 1 : IsEqualIID(i, &IID_ISequentialStream) ? 2 : IsEqualIID(i, &IID_IDispatch) ? 3 : -1;
    (void)t; *o = NULL; if (n < 0) return E_NOINTERFACE; *o = &obj.v[n]; InterlockedIncrement(&refs); return S_OK;
}
static ULONG STDMETHODCALLTYPE ar(void *t) { (void)t; return InterlockedIncrement(&refs); }
static ULONG STDMETHODCALLTYPE rl(void *t) { (void)t; return InterlockedDecrement(&refs); }
static HRESULT STDMETHODCALLTYPE classid(void *t, CLSID *c) { (void)t; *c = cls; return S_OK; }
static HRESULT STDMETHODCALLTYPE create(void *t, IUnknown *u, REFIID i, void **o) { return u ? CLASS_E_NOAGGREGATION : qi(t, i, o); }
static HRESULT STDMETHODCALLTYPE lockit(void *t, BOOL l) { (void)t; if (!l) PostThreadMessageA(th, WM_QUIT, 0, 0); return S_OK; }
static HRESULT STDMETHODCALLTYPE rd(void *t, void *b, ULONG n, ULONG *g) { ULONG i; (void)t; for (i = 0; i < n; i++) ((BYTE *)b)[i] = (BYTE)(i * 7); if (g) *g = n; return S_OK; }
static HRESULT STDMETHODCALLTYPE wr(void *t, const void *b, ULONG n, ULONG *g) { ULONG i, s = 0; (void)t; for (i = 0; i < n; i++) s += ((const BYTE *)b)[i]; if (g) *g = s; return S_OK; }
static HRESULT STDMETHODCALLTYPE cnt(void *t, UINT *n) { (void)t; *n = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE info(void *t, UINT a, LCID b, ITypeInfo **c) { (void)t; (void)a; (void)b; *c = NULL; return DISP_E_BADINDEX; }
static HRESULT STDMETHODCALLTYPE names(void *t, REFIID a, LPOLESTR *b, UINT n, LCID c, DISPID *d) { UINT i; (void)t; (void)a; (void)b; (void)c; for (i = 0; i < n; i++) d[i] = 41 + i; return S_OK; }
static HRESULT STDMETHODCALLTYPE inv(void *t, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *u) { (void)t; (void)r; (void)l; (void)f; (void)e; (void)u; if (v) { V_VT(v) = VT_I4; V_I4(v) = d + (p->cArgs ? V_I4(&p->rgvarg[0]) : 0); } return S_OK; }
static const void *const v0[] = { qi, ar, rl, classid }, *const v1[] = { qi, ar, rl, create, lockit }, *const v2[] = { qi, ar, rl, rd, wr }, *const v3[] = { qi, ar, rl, cnt, info, names, inv };
static int server(void)
{
    DWORD c; HRESULT hr; MSG m; HANDLE e; PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE); th = GetCurrentThreadId();
    if (FAILED(hr = CoInitializeEx(NULL, COINIT_MULTITHREADED))) return 1;
    obj.v[0] = v0; obj.v[1] = v1; obj.v[2] = v2; obj.v[3] = v3;
    hr = CoRegisterClassObject(&cls, (IUnknown *)&obj.v[1], CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &c); if (FAILED(hr)) return 2;
    e = OpenEventA(EVENT_MODIFY_STATE, FALSE, "RexComSrv"); if (e) SetEvent(e);
    SetTimer(NULL, 0, 120000, NULL); while (GetMessageA(&m, NULL, 0, 0) > 0 && m.message != WM_TIMER) ;
    CoRevokeClassObject(c); CoUninitialize(); return 0;
}
static FILE *o; static int bad;
static void say(const char *w, HRESULT hr, int ok) { if (FAILED(hr) || !ok) bad++; fprintf(o, "  %-46s %08lX  %s\n", w, (unsigned long)hr, FAILED(hr) || !ok ? "WRONG" : "right"); fflush(o); }
static void client(const char *how, DWORD co)
{
    IClassFactory *f = NULL; IUnknown *u = NULL; IPersist *p = NULL; ISequentialStream *s = NULL; IDispatch *d = NULL; HRESULT hr; CLSID c; BYTE b[5000]; ULONG g = 0, i, k = 0; DISPID id = 0; LPOLESTR n = L"Name"; DISPPARAMS a = { 0 }; VARIANT x, r; DWORD t = GetTickCount();
    hr = CoInitializeEx(NULL, co); fprintf(o, "%s\n", how); say("CoInitializeEx", hr, 1);
    hr = CoGetClassObject(&cls, CLSCTX_LOCAL_SERVER, NULL, &IID_IClassFactory, (void **)&f); say("CoGetClassObject, IClassFactory", hr, f != NULL); if (!f) goto end;
    hr = IClassFactory_CreateInstance(f, NULL, &IID_IUnknown, (void **)&u); say("CreateInstance", hr, u != NULL); if (!u) goto end;
    hr = IUnknown_QueryInterface(u, &IID_IPersist, (void **)&p); if (p) hr = IPersist_GetClassID(p, &c); say("IPersist::GetClassID", hr, p && IsEqualCLSID(&c, &cls));
    hr = IUnknown_QueryInterface(u, &IID_ISequentialStream, (void **)&s); if (s) { hr = ISequentialStream_Read(s, b, sizeof b, &g); for (i = 0; i < sizeof b; i++) k += b[i] != (BYTE)(i * 7); } say("ISequentialStream::Read, 5000 bytes", hr, s && g == sizeof b && !k);
    hr = IUnknown_QueryInterface(u, &IID_IDispatch, (void **)&d); if (d) hr = IDispatch_GetIDsOfNames(d, &IID_NULL, &n, 1, 0, &id); say("IDispatch::GetIDsOfNames", hr, d && id == 41);
    if (d) { VariantInit(&r); V_VT(&x) = VT_I4; V_I4(&x) = 1000; a.rgvarg = &x; a.cArgs = 1; hr = IDispatch_Invoke(d, 41, &IID_NULL, 0, DISPATCH_METHOD, &a, &r, NULL, NULL); say("IDispatch::Invoke, a number there and back", hr, V_VT(&r) == VT_I4 && V_I4(&r) == 1041); }
end:
    if (d) IDispatch_Release(d); if (s) ISequentialStream_Release(s); if (p) IPersist_Release(p); if (u) IUnknown_Release(u); if (f) IClassFactory_Release(f);
    CoUninitialize(); fprintf(o, "  %lu ms\n", GetTickCount() - t);
}
int main(int argc, char **argv)
{
    char me[MAX_PATH], cl[MAX_PATH + 8]; STARTUPINFOA si; PROCESS_INFORMATION pi; HANDLE e, w[2]; DWORD v = GetVersion(), r, x = 0; HRESULT (WINAPI *volatile keep)(REFIID, void **) = CoGetCallContext; (void)keep;
    if (argc > 1 && !strcmp(argv[1], "/S")) return server();
    o = argc > 1 ? fopen(argv[1], "w") : stdout; if (!o) return 99;
    fprintf(o, "Windows %d.%d\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)));
    e = CreateEventA(NULL, TRUE, FALSE, "RexComSrv"); GetModuleFileNameA(NULL, me, MAX_PATH); wsprintfA(cl, "\"%s\" /S", me); memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(NULL, cl, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { fprintf(o, "the second program does not start (%lu)\n", GetLastError()); return 98; }
    w[0] = e; w[1] = pi.hProcess; r = WaitForMultipleObjects(2, w, FALSE, 300000);
    if (r != WAIT_OBJECT_0) { GetExitCodeProcess(pi.hProcess, &x); fprintf(o, "the second program offers no class: wait %lu, its code %lu\n", r, x); bad++; }
    else { client("from an apartment of many threads", COINIT_MULTITHREADED); client("from an apartment of one thread", COINIT_APARTMENTTHREADED); }
    fprintf(o, "%d wrong\n", bad); fclose(o); TerminateProcess(pi.hProcess, 0); return bad;
}
