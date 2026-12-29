/*
 * comsrv.c - COM between two programs: an object of one, used by the other
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   COMSRV [FILE]     starts itself as a second program that offers a class (CoRegisterClassObject), asks for it (CoGetClassObject,
 *                     CLSCTX_LOCAL_SERVER) and calls its object: IClassFactory, IPersist, ISequentialStream (OLE32's proxies), IDispatch (OLEAUT32's).
 *                     and an interface that only a type library describes (OLEAUT32's marshaler {00020424}; the library, comsrv.idl, is a
 *                     resource and registered for the test only): numbers, text, objects in both directions, a call that fails.
 *                     It names CoGetCallContext, which Windows NT 3.5x does not have: there it gets RetroExtender's OLE32, as Chrome does.
 *
 *   COMSRV FILE /L [ROUNDS [THREADS [LOAD]]]   four threads at the same time, each hands over an object ROUNDS times (300) and is called back by it, and is given one
 *                     back, while LOAD (2) more threads take the processor.  Does any call stay away for a minute; is every object let go again?
 *                     (Google's updater: its window waited for the last call of the service for ever.)
 *
 *   i686-w64-mingw32-widl -t -L DIRECTORY-OF-STDOLE2.TLB -o comsrv.tlb comsrv.idl; echo '1 TYPELIB "comsrv.tlb"' | i686-w64-mingw32-windres -o comsrv.o
 *   i686-w64-mingw32-gcc -Os -s -mno-sse -o COMSRV.EXE comsrv.c comsrv.o -lole32 -loleaut32 -luuid
 */
#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static const CLSID cls = { 0x52455853, 0x1351, 0x4353, { 0x8A, 1, 2, 3, 4, 5, 6, 7 } };
static LONG refs; static DWORD th; static const char *list;
static const IID iid_t = { 0x52455853, 0x1351, 0x4354, { 0x8A, 1, 2, 3, 4, 5, 6, 7 } };
typedef struct IT { const struct ITV *v; } IT;
typedef struct ITV { HRESULT (STDMETHODCALLTYPE *qi)(IT *, REFIID, void **); ULONG (STDMETHODCALLTYPE *ar)(IT *); ULONG (STDMETHODCALLTYPE *rl)(IT *); HRESULT (STDMETHODCALLTYPE *add)(IT *, LONG, LONG *); HRESULT (STDMETHODCALLTYPE *text)(IT *, BSTR, BSTR *); HRESULT (STDMETHODCALLTYPE *back)(IT *, IUnknown *, LONG *); HRESULT (STDMETHODCALLTYPE *self)(IT *, IUnknown **); HRESULT (STDMETHODCALLTYPE *fail)(IT *); } ITV;
/* ---- the object: four interfaces, one counter ---- */
typedef struct { const void *v[5]; } OBJ; static OBJ obj;
static HRESULT STDMETHODCALLTYPE qi(void *t, REFIID i, void **o)
{
    int n = IsEqualIID(i, &IID_IUnknown) || IsEqualIID(i, &IID_IPersist) ? 0 : IsEqualIID(i, &IID_IClassFactory) ? 1 : IsEqualIID(i, &IID_ISequentialStream) ? 2 : IsEqualIID(i, &IID_IDispatch) ? 3 : IsEqualIID(i, &iid_t) ? 4 : -1;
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
static void mods(FILE *, const char *);
static HRESULT STDMETHODCALLTYPE t_add(IT *t, LONG a, LONG *b) { (void)t; if (a == -1 && list) { FILE *f = fopen(list, "a"); if (f) { mods(f, "offering program"); fclose(f); } } *b = a == -2 ? refs : a + 41; return S_OK; }
static HRESULT STDMETHODCALLTYPE t_text(IT *t, BSTR a, BSTR *b) { UINT n = SysStringLen(a), i; (void)t; *b = SysAllocStringLen(a, n); if (!*b) return E_OUTOFMEMORY; for (i = 0; i < n; i++) (*b)[i] = a[n - 1 - i]; return S_OK; }
static HRESULT STDMETHODCALLTYPE t_back(IT *t, IUnknown *u, LONG *b) { IT *c; HRESULT hr = u ? IUnknown_QueryInterface(u, &iid_t, (void **)&c) : E_POINTER; (void)t; if (FAILED(hr)) return hr; hr = c->v->add(c, 100, b); c->v->rl(c); return hr; }
static HRESULT STDMETHODCALLTYPE t_self(IT *t, IUnknown **u) { return t->v->qi(t, &IID_IUnknown, (void **)u); }
static HRESULT STDMETHODCALLTYPE t_fail(IT *t) { (void)t; return E_ABORT; }
static const ITV v4 = { (void *)qi, (void *)ar, (void *)rl, t_add, t_text, t_back, t_self, t_fail };
static void fill(void) { obj.v[0] = v0; obj.v[1] = v1; obj.v[2] = v2; obj.v[3] = v3; obj.v[4] = &v4; }
static int server(void)
{
    DWORD c; HRESULT hr; MSG m; HANDLE e; PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE); th = GetCurrentThreadId();
    if (FAILED(hr = CoInitializeEx(NULL, COINIT_MULTITHREADED))) return 1;
    fill(); hr = CoRegisterClassObject(&cls, (IUnknown *)&obj.v[1], CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &c); if (FAILED(hr)) return 2;
    e = OpenEventA(EVENT_MODIFY_STATE, FALSE, "RexComSrv"); if (e) SetEvent(e);
    SetTimer(NULL, 0, 120000, NULL); while (GetMessageA(&m, NULL, 0, 0) > 0 && m.message != WM_TIMER) ;
    CoRevokeClassObject(c); CoUninitialize(); return 0;
}
static FILE *o; static int bad;
static void say(const char *w, HRESULT hr, int ok) { if (FAILED(hr) || !ok) bad++; fprintf(o, "  %-46s %08lX  %s\n", w, (unsigned long)hr, FAILED(hr) || !ok ? "WRONG" : "right"); fflush(o); }
/* ---- the interface that only a type library describes ---- */
static void regs(const char *k, const char *v) { HKEY h; if (!RegCreateKeyA(HKEY_CLASSES_ROOT, k, &h)) { RegSetValueExA(h, NULL, 0, REG_SZ, (const BYTE *)v, strlen(v) + 1); if (strstr(k, "TypeLib")) RegSetValueExA(h, "Version", 0, REG_SZ, (const BYTE *)"1.0", 4); RegCloseKey(h); } }
#define IKEY "Interface\\{52455853-1351-4354-8A01-020304050607}"
#define LKEY "TypeLib\\{52455853-1351-4355-8A01-020304050607}"
static void unlib(void) { static const char *const k[] = { IKEY "\\ProxyStubClsid32", IKEY "\\ProxyStubClsid", IKEY "\\TypeLib", IKEY, LKEY "\\1.0\\0\\win32", LKEY "\\1.0\\0", LKEY "\\1.0\\FLAGS", LKEY "\\1.0\\HELPDIR", LKEY "\\1.0", LKEY }; int i; for (i = 0; i < 10; i++) RegDeleteKeyA(HKEY_CLASSES_ROOT, k[i]); }
static void lib(const char *me)
{
    regs(LKEY "\\1.0", "RexT"); regs(LKEY "\\1.0\\0\\win32", me); regs(LKEY "\\1.0\\FLAGS", "0"); regs(IKEY, "IRexT"); regs(IKEY "\\TypeLib", "{52455853-1351-4355-8A01-020304050607}"); regs(IKEY "\\ProxyStubClsid32", "{00020424-0000-0000-C000-000000000046}");
}
/* which files with OLE or RPC in their name a program holds: two of one kind have two memories */
static void mods(FILE *f, const char *w)
{
    MEMORY_BASIC_INFORMATION m; BYTE *a = (BYTE *)0x10000, *l = NULL; char n[MAX_PATH], u[MAX_PATH]; fprintf(f, "  DLLs of the %s:\n", w);
    while (VirtualQuery(a, &m, sizeof m) == sizeof m && (ULONG_PTR)m.BaseAddress < 0x7FFE0000) { if (m.State == MEM_COMMIT && m.AllocationBase != l) { l = m.AllocationBase; if (GetModuleFileNameA((HMODULE)l, n, MAX_PATH)) { strcpy(u, n); CharUpperA(u); if (strstr(u, "OLE") || strstr(u, "RPC")) fprintf(f, "    %p %s\n", (void *)l, n); } } a = (BYTE *)m.BaseAddress + m.RegionSize; }
    fflush(f);
}
static void typed(IUnknown *u)
{
    IT *t = NULL; HRESULT hr; LONG n = 0; BSTR a, b = NULL; IUnknown *s = NULL; ULONG l;
    hr = IUnknown_QueryInterface(u, &iid_t, (void **)&t); say("type library: QueryInterface", hr, t != NULL); if (!t) return;
    hr = t->v->add(t, 1000, &n); say("type library: a number there and back", hr, n == 1041);
    a = SysAllocString(L"Retro"); hr = t->v->text(t, a, &b); say("type library: text there and back", hr, b && !lstrcmpW(b, L"orteR")); SysFreeString(a); SysFreeString(b);
    mods(o, "asking program"); n = 0; t->v->add(t, -1, &n); hr = t->v->self(t, &s); say("type library: an object given back", hr, s != NULL); if (s) { l = IUnknown_Release(s); fprintf(o, "  (%lu left)\n", l); fflush(o); }
    n = 0; hr = t->v->back(t, (IUnknown *)&obj.v[1], &n); say("type library: an object given, called back", hr, n == 141);
    hr = t->v->fail(t); say("type library: a call that fails, E_ABORT", hr == E_ABORT ? S_OK : hr, hr == E_ABORT);
    n = 0; hr = t->v->add(t, 1, &n); say("type library: a number after that", hr, n == 42); l = t->v->rl(t); fprintf(o, "  type library: released (%lu left)\n", l); fflush(o);
}
/* ---- many at the same time ---- */
static IStream *way[4]; static volatile LONG at[4], over, halt, err, first; static int rounds, crew = 4, load = 2;
static DWORD WINAPI hog(LPVOID x) { volatile DWORD n = 0; (void)x; while (!halt) n++; return 0; }
static DWORD WINAPI many(LPVOID x)
{
    int k = (int)(INT_PTR)x; IT *t = NULL; LONG n; HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED); IUnknown *s;
    hr = CoGetInterfaceAndReleaseStream(way[k], &iid_t, (void **)&t); if (FAILED(hr)) { InterlockedIncrement(&err); InterlockedIncrement(&over); return 1; }
    for (; at[k] < rounds; at[k]++) {
        n = 0; hr = t->v->back(t, (IUnknown *)&obj.v[1], &n); if (FAILED(hr) || n != 141) { InterlockedIncrement(&err); if (!first) first = hr ? hr : 1; }
        s = NULL; hr = t->v->self(t, &s); if (FAILED(hr) || !s) InterlockedIncrement(&err); if (s) IUnknown_Release(s);
    }
    t->v->rl(t); CoUninitialize(); InterlockedIncrement(&over); return 0;
}
static void crowd(void)
{
    IClassFactory *f = NULL; IT *t = NULL; HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED); DWORD id, t0 = GetTickCount(), quiet = t0; LONG a = 0, b = 0, mine = refs, sum, was = -1; int k;
    hr = CoGetClassObject(&cls, CLSCTX_LOCAL_SERVER, NULL, &IID_IClassFactory, (void **)&f); if (SUCCEEDED(hr)) hr = IClassFactory_CreateInstance(f, NULL, &iid_t, (void **)&t); say("many at the same time: the object", hr, t != NULL); if (!t) return;
    t->v->add(t, -2, &a); for (k = 0; k < crew; k++) if (FAILED(hr = CoMarshalInterThreadInterfaceInStream(&iid_t, (IUnknown *)t, &way[k]))) { say("for another thread", hr, 0); return; }
    for (k = 0; k < load; k++) CloseHandle(CreateThread(NULL, 0, hog, NULL, 0, &id)); for (k = 0; k < crew; k++) CloseHandle(CreateThread(NULL, 0, many, (LPVOID)(INT_PTR)k, 0, &id));
    while (over < crew) { Sleep(500); for (sum = k = 0; k < crew; k++) sum += at[k]; if (sum != was) { was = sum; quiet = GetTickCount(); } else if (GetTickCount() - quiet > 60000) break; }
    fprintf(o, "  rounds %ld %ld %ld %ld of %d, threads ready %ld, faults %ld (the first %08lx), %lu ms\n", at[0], at[1], at[2], at[3], rounds, over, err, first, GetTickCount() - t0); say("many at the same time: every call came back", S_OK, over == crew && !err);
    halt = 1; if (over < crew) { fflush(o); return; }
    Sleep(3000); t->v->add(t, -2, &b); fprintf(o, "  objects in use there %ld before, %ld after; here %ld before, %ld after\n", a, b, mine, refs); say("many at the same time: every object let go", S_OK, b <= a + 8 && refs <= mine);
    t->v->rl(t); IClassFactory_Release(f); CoUninitialize();
}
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
    typed(u);
end:
    if (d) IDispatch_Release(d); if (s) ISequentialStream_Release(s); if (p) IPersist_Release(p); if (u) IUnknown_Release(u); if (f) IClassFactory_Release(f);
    CoUninitialize(); fprintf(o, "  %lu ms\n", GetTickCount() - t);
}
#ifdef FORCE            /* a function of Windows 8 that REXSHIM does not have: RetroExtender's OLE32 on every system that has CoGetCallContext itself */
#define CoGetCallContext CoCreateInstanceFromApp
#endif
int main(int argc, char **argv)
{
    char me[MAX_PATH], cl[2 * MAX_PATH + 8]; STARTUPINFOA si; PROCESS_INFORMATION pi; HANDLE e, w[2]; DWORD v = GetVersion(), r, x = 0; void *volatile keep = (void *)CoGetCallContext; (void)keep;
    if (argc > 1 && !strcmp(argv[1], "/S")) { list = argc > 2 ? argv[2] : NULL; return server(); }
    o = argc > 1 ? (fclose(fopen(argv[1], "w")), fopen(argv[1], "a")) : stdout; if (!o) return 99;
    fprintf(o, "Windows %d.%d\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)));
    e = CreateEventA(NULL, TRUE, FALSE, "RexComSrv"); GetModuleFileNameA(NULL, me, MAX_PATH); wsprintfA(cl, strchr(me, 32) ? "\"%s\" /S %s" : "%s /S %s", me, argc > 1 ? argv[1] : ""); memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(NULL, cl, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { fprintf(o, "the second program does not start (%lu)\n", GetLastError()); return 98; }
    w[0] = e; w[1] = pi.hProcess; r = WaitForMultipleObjects(2, w, FALSE, 300000);
    if (r != WAIT_OBJECT_0) { GetExitCodeProcess(pi.hProcess, &x); fprintf(o, "the second program offers no class: wait %lu, its code %lu\n", r, x); bad++; }
    else if (argc > 2 && !strcmp(argv[2], "/L")) { rounds = argc > 3 ? atoi(argv[3]) : 300; if (argc > 4 && atoi(argv[4]) > 0 && atoi(argv[4]) < 5) crew = atoi(argv[4]); if (argc > 5) load = atoi(argv[5]); fill(); lib(me); crowd(); unlib(); }
    else { fill(); lib(me); client("from an apartment of many threads", COINIT_MULTITHREADED); client("from an apartment of one thread", COINIT_APARTMENTTHREADED); unlib(); }
    fprintf(o, "%d wrong\n", bad); fclose(o); PostThreadMessageA(pi.dwThreadId, WM_QUIT, 0, 0);          /* (it takes its class back; killed, its entry stays for a while) */
    if (WaitForSingleObject(pi.hProcess, 20000)) TerminateProcess(pi.hProcess, 0);
    return bad;
}
