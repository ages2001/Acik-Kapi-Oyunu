/* htmltest.c - HTMLTEST [URL or file] [PICTURE.BMP] : the web browser control in a window, step by step
 * RetroExtender - a project of the Retro Driver Consortium
 * Initial development by ages2001.  GNU GPL version 2.
 *
 * HTMLTEST -t URL: the window belongs to a second thread, and the control is
 * made while the first one waits in SendMessage (Java 8's set-up does so).
 *
 * Every step's result goes to HTMLTEST.TXT (current folder).  A host with the
 * least a container needs: client site, in-place site, in-place frame.
 * Built with mingw: tools' own headers of Open Watcom have no control. */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <exdisp.h>
#include <stdio.h>

static FILE *L; static HWND g_w; static IOleObject *g_o; static IWebBrowser2 *g_b; static IOleInPlaceActiveObject *g_act; static char g_url[600];
static void say(const char *f, ...) { va_list a; va_start(a, f); vfprintf(L, f, a); fprintf(L, "\r\n"); fflush(L); va_end(a); }

/* one object with all interfaces: four pointers to tables, never freed */
static struct { const IOleClientSiteVtbl *cs; const IOleInPlaceSiteVtbl *is; const IOleInPlaceFrameVtbl *fr; } S;
static HRESULT q(REFIID r, void **o)
{
    *o = NULL;
    if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IOleClientSite)) *o = &S.cs;
    else if (IsEqualIID(r, &IID_IOleInPlaceSite)) *o = &S.is;
    return *o ? S_OK : E_NOINTERFACE;
}
static HRESULT STDMETHODCALLTYPE cs_q(IOleClientSite *t, REFIID r, void **o) { return q(r, o); }
static ULONG STDMETHODCALLTYPE cs_a(IOleClientSite *t) { return 2; }
static HRESULT STDMETHODCALLTYPE cs_1(IOleClientSite *t) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE cs_ok(IOleClientSite *t) { return S_OK; }
static HRESULT STDMETHODCALLTYPE cs_m(IOleClientSite *t, DWORD a, DWORD w, IMoniker **m) { *m = NULL; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE cs_c(IOleClientSite *t, IOleContainer **c) { *c = NULL; return E_NOINTERFACE; }
static HRESULT STDMETHODCALLTYPE cs_w(IOleClientSite *t, BOOL b) { return S_OK; }
static const IOleClientSiteVtbl CS = { cs_q, cs_a, cs_a, cs_1, cs_m, cs_c, cs_ok, cs_w, cs_1 };
static HRESULT STDMETHODCALLTYPE is_q(IOleInPlaceSite *t, REFIID r, void **o) { return q(r, o); }
static ULONG STDMETHODCALLTYPE is_a(IOleInPlaceSite *t) { return 2; }
static HRESULT STDMETHODCALLTYPE is_w(IOleInPlaceSite *t, HWND *w) { *w = g_w; return S_OK; }
static HRESULT STDMETHODCALLTYPE is_h(IOleInPlaceSite *t, BOOL b) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE is_ok(IOleInPlaceSite *t) { return S_OK; }
static HRESULT STDMETHODCALLTYPE is_c(IOleInPlaceSite *t, IOleInPlaceFrame **f, IOleInPlaceUIWindow **d, RECT *p, RECT *c, OLEINPLACEFRAMEINFO *i)
{ *f = (IOleInPlaceFrame *)&S.fr; *d = NULL; GetClientRect(g_w, p); *c = *p; i->fMDIApp = FALSE; i->hwndFrame = g_w; i->haccel = NULL; i->cAccelEntries = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE is_s(IOleInPlaceSite *t, SIZE s) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE is_r(IOleInPlaceSite *t, const RECT *r) { return S_OK; }
static const IOleInPlaceSiteVtbl IS = { is_q, is_a, is_a, is_w, is_h, is_ok, is_ok, is_ok, is_c, is_s, is_h, is_ok, is_ok, is_ok, is_r };
static HRESULT STDMETHODCALLTYPE fr_q(IOleInPlaceFrame *t, REFIID r, void **o) { *o = NULL; if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IOleWindow) || IsEqualIID(r, &IID_IOleInPlaceUIWindow) || IsEqualIID(r, &IID_IOleInPlaceFrame)) { *o = t; return S_OK; } return E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE fr_a(IOleInPlaceFrame *t) { return 2; }
static HRESULT STDMETHODCALLTYPE fr_w(IOleInPlaceFrame *t, HWND *w) { *w = g_w; return S_OK; }
static HRESULT STDMETHODCALLTYPE fr_b(IOleInPlaceFrame *t, BOOL b) { return S_OK; }
static HRESULT STDMETHODCALLTYPE fr_r(IOleInPlaceFrame *t, RECT *r) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE fr_bw(IOleInPlaceFrame *t, LPCBORDERWIDTHS r) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE fr_o(IOleInPlaceFrame *t, IOleInPlaceActiveObject *a, LPCOLESTR n) { g_act = a; if (a) IOleInPlaceActiveObject_AddRef(a); return S_OK; }
static HRESULT STDMETHODCALLTYPE fr_i(IOleInPlaceFrame *t, HMENU m, LPOLEMENUGROUPWIDTHS w) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE fr_s(IOleInPlaceFrame *t, HMENU m, HOLEMENU h, HWND w) { return S_OK; }
static HRESULT STDMETHODCALLTYPE fr_m(IOleInPlaceFrame *t, HMENU m) { return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE fr_t(IOleInPlaceFrame *t, LPCOLESTR s) { char a[300]; if (s && WideCharToMultiByte(CP_ACP, 0, s, -1, a, sizeof a, NULL, NULL) && a[0]) say("status: %s", a); return S_OK; }
static HRESULT STDMETHODCALLTYPE fr_e(IOleInPlaceFrame *t, BOOL b) { return S_OK; }
static HRESULT STDMETHODCALLTYPE fr_k(IOleInPlaceFrame *t, MSG *m, WORD w) { return S_FALSE; }
static const IOleInPlaceFrameVtbl FR = { fr_q, fr_a, fr_a, fr_w, fr_b, fr_r, fr_bw, fr_bw, fr_o, fr_i, fr_s, fr_m, fr_t, fr_e, fr_k };

static void go(void)
{
    static const CLSID *const all[] = { &CLSID_WebBrowser }; IClassFactory *cf = NULL; IUnknown *u = NULL; HRESULT h; RECT r; VARIANT v[5]; BSTR s; WCHAR w[600]; HKEY k; char p[MAX_PATH] = ""; DWORD cb = sizeof p; int i;
    static const char *const cls[] = { "{8856F961-340A-11D0-A96B-00C04FD705A2}", "{25336920-03F9-11CF-8FD0-00AA00686F13}", "{F414C260-6AC0-11CF-B6D1-00AA00BBBB58}" };
    for (i = 0; i < 3; i++) {
        char key[120]; HMODULE m; wsprintfA(key, "CLSID\\%s\\InprocServer32", cls[i]); p[0] = 0; cb = sizeof p;
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, key, 0, KEY_READ, &k) == 0) { RegQueryValueExA(k, NULL, NULL, NULL, (BYTE *)p, &cb); RegCloseKey(k); }
        m = p[0] ? LoadLibraryA(p) : NULL; say("%s  %s  loaded at %p, error %lu", cls[i], p, (void *)m, m ? 0 : GetLastError());
    }
    h = CoGetClassObject(all[0], CLSCTX_INPROC_SERVER, NULL, &IID_IClassFactory, (void **)&cf); say("CoGetClassObject(in process) %08lx", h);
    h = CoCreateInstance(all[0], NULL, CLSCTX_ALL, &IID_IUnknown, (void **)&u); say("CoCreateInstance(all) %08lx", h); if (h < 0) return;
    h = IUnknown_QueryInterface(u, &IID_IOleObject, (void **)&g_o); say("IOleObject %08lx", h); if (h < 0) return;
    h = IUnknown_QueryInterface(u, &IID_IWebBrowser2, (void **)&g_b); say("IWebBrowser2 %08lx", h); if (h < 0) return;
    h = IOleObject_SetClientSite(g_o, (IOleClientSite *)&S.cs); say("SetClientSite %08lx", h);
    GetClientRect(g_w, &r); h = IOleObject_DoVerb(g_o, OLEIVERB_INPLACEACTIVATE, NULL, (IOleClientSite *)&S.cs, 0, g_w, &r); say("DoVerb(in-place) %08lx", h);
    h = IWebBrowser2_put_Left(g_b, 0); h |= IWebBrowser2_put_Top(g_b, 0); h |= IWebBrowser2_put_Width(g_b, r.right); h |= IWebBrowser2_put_Height(g_b, r.bottom); say("place %08lx", h);
    for (i = 0; i < 5; i++) VariantInit(&v[i]);
    MultiByteToWideChar(CP_ACP, 0, g_url, -1, w, 600); s = SysAllocString(w);
    h = IWebBrowser2_Navigate(g_b, s, &v[0], &v[1], &v[2], &v[3]); say("Navigate %s %08lx", g_url, h); SysFreeString(s);
}
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b)
{
    static LONG last = -1; READYSTATE rs; RECT r;
    if (m == WM_TIMER && g_b) { rs = 0; IWebBrowser2_get_ReadyState(g_b, &rs); if (rs != last) { say("ready state %d", (int)rs); last = rs; } }
    if (m == WM_SIZE && g_b) { GetClientRect(w, &r); IWebBrowser2_put_Width(g_b, r.right); IWebBrowser2_put_Height(g_b, r.bottom); }
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcA(w, m, a, b);
}
static LRESULT CALLBACK tp(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_USER) { say("made inside SendMessage: InSendMessage %d", (int)InSendMessage()); g_w = CreateWindowA("HTMLTEST", "HTMLTEST -t", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, 20, 20, 560, 400, NULL, NULL, NULL, NULL); go(); SetTimer(g_w, 1, 500, NULL); return 1; } return DefWindowProcA(w, m, a, b); }
static HWND g_t; static HANDLE g_ev;
static DWORD WINAPI thr(LPVOID p) { MSG m; say("second thread: CoInitialize %08lx", CoInitialize(NULL)); g_t = CreateWindowA("HTMLTEST2", "", 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL); SetEvent(g_ev); while (GetMessageA(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageA(&m); } PostThreadMessageA((DWORD)(ULONG_PTR)p, WM_QUIT, 0, 0); return 0; }
int WINAPI WinMain(HINSTANCE i, HINSTANCE j, LPSTR c, int n)
{
    WNDCLASSA k = { 0 }; MSG m; HRESULT h;
    L = fopen("HTMLTEST.TXT", "wb"); if (!L) return 1;
    lstrcpynA(g_url, c && *c ? c : "about:blank", sizeof g_url);
    S.cs = &CS; S.is = &IS; S.fr = &FR;
    k.lpfnWndProc = wp; k.hInstance = i; k.lpszClassName = "HTMLTEST"; k.hCursor = LoadCursor(NULL, IDC_ARROW); k.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&k);
    h = OleInitialize(NULL); say("OleInitialize %08lx", h);
    if (!strncmp(g_url, "-t ", 3)) {
        DWORD id; memmove(g_url, g_url + 3, strlen(g_url + 3) + 1); k.lpfnWndProc = tp; k.lpszClassName = "HTMLTEST2"; RegisterClassA(&k);
        g_ev = CreateEventA(NULL, FALSE, FALSE, NULL); CreateThread(NULL, 0, thr, (LPVOID)(ULONG_PTR)GetCurrentThreadId(), 0, &id); WaitForSingleObject(g_ev, 20000);
        say("SendMessage %ld", (long)SendMessageA(g_t, WM_USER, 0, 0));
        while (GetMessageA(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageA(&m); }
        say("end"); return 0;
    }
    g_w = CreateWindowA("HTMLTEST", "HTMLTEST", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, 20, 20, 560, 400, NULL, NULL, i, NULL);
    go(); SetTimer(g_w, 1, 500, NULL);
    while (GetMessageA(&m, NULL, 0, 0) > 0) { if (g_act && m.message >= WM_KEYFIRST && m.message <= WM_KEYLAST && IOleInPlaceActiveObject_TranslateAccelerator(g_act, &m) == S_OK) continue; TranslateMessage(&m); DispatchMessageA(&m); }
    say("end"); return 0;
}
