/*
 * shimapi388.c - RetroExtender shim, batch 388: the web browser control for
 *                programs of today where the system's is Internet Explorer 4 or 5
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Set-up programs, help windows and sign-in pages are often HTML in a control
 * of the program's window.  Windows 98, NT 4.0 and 2000 have the one of
 * Internet Explorer 4 or 5, whose scripts end at the first regular expression
 * of today (measured on 2000 with Java 8u513's set-up: "An error has occurred
 * in the script on this page, Expected ')'", and no page).  RetroExtender has
 * a control of its own (Wine's IEFRAME, MSHTML, JSCRIPT, VBSCRIPT in COM\, the
 * engine in GECKO\).
 *
 * It is not registered over the system's: other programs, and the system's
 * windows, keep theirs.  A program that has its network functions from
 * REXNET.DLL (shimapi385.c: made for a newer Windows, or Network=rex) is
 * given ours when it asks for a class whose server is one of the system's
 * DLLs for it - and with it all of URLMON, which the control works with.
 * Classes ours does not have stay the system's; so does all of it on a
 * processor without SSE2, which the engine needs.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
int rexsh_net_own(void);                                                /* shimapi385.c */
int rexsh_class_server(const GUID *c, char *path, DWORD cap);           /* shimapi49.c: InprocServer32 */
HRESULT rexsh_class_from(const char *path, const GUID *c, const GUID *iid, void **out);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

BOOL WINAPI rex_IsProcessorFeaturePresent(DWORD f);                    /* shimapi8.c */
static char g_com[MAX_PATH];                                            /* "...\REX\COM\" */
/* the main number of a file's version; 0: none */
static int version388(const char *f)
{
    typedef DWORD (WINAPI *S)(LPCSTR, LPDWORD); typedef BOOL (WINAPI *G)(LPCSTR, DWORD, DWORD, LPVOID); typedef BOOL (WINAPI *Q)(LPCVOID, LPCSTR, LPVOID *, PUINT);
    HMODULE v = LoadLibraryA("VERSION.DLL"); S s; G g; Q q; DWORD h = 0, n; void *b; DWORD *i = NULL; UINT l = 0; int r = 0;
    if (!v) return 0;
    s = (S)GetProcAddress(v, "GetFileVersionInfoSizeA"); g = (G)GetProcAddress(v, "GetFileVersionInfoA"); q = (Q)GetProcAddress(v, "VerQueryValueA");
    if (s && g && q && (n = s(f, &h)) != 0 && (b = HeapAlloc(GetProcessHeap(), 0, n)) != NULL) {
        if (g(f, 0, n, b) && q(b, "\\", (LPVOID *)&i, &l) && i && l >= 12 && i[0] == 0xFEEF04BDUL) r = (int)(i[2] >> 16);
        HeapFree(GetProcessHeap(), 0, b);
    }
    return r;
}
int rexsh_html_own(void)
{
    static int own = -1; char p[MAX_PATH]; UINT n; DWORD e; int v, k;
    if (own >= 0) return own;
    if (LOBYTE(LOWORD(GetVersion())) >= 6) return own = 0;
    if (!rexsh_net_own()) return own = 0;
    /* Gecko is built for SSE2, and the system has to save its registers (measured on 2000 with a Pentium III: C000001E) */
    if (!rex_IsProcessorFeaturePresent(10)) { rexsh_trace("web browser control: the system's, no SSE2 here", NULL, 0, 0); return own = 0; }
    e = GetLastError(); own = 0;
    n = GetSystemDirectoryA(p, MAX_PATH - 16);
    if (n && n < MAX_PATH - 16) {
        lstrcpyA(p + n, "\\MSHTML.DLL"); v = version388(p);
        k = (int)GetEnvironmentVariableA("REX_LDR", g_com, MAX_PATH - 24);
        if (v > 0 && v < 6 && k > 0 && k < MAX_PATH - 24) {
            while (k > 0 && g_com[k - 1] != '\\') k--;
            lstrcpyA(g_com + k, "GECKO\\XUL.DLL"); own = GetFileAttributesA(g_com) != 0xFFFFFFFFUL;
            lstrcpyA(g_com + k, "COM\\IEFRAME.DLL"); if (GetFileAttributesA(g_com) == 0xFFFFFFFFUL) own = 0;
            g_com[k + 4] = 0;
            rexsh_trace(own ? "web browser control: RetroExtender's" : "web browser control: the system's, RetroExtender's is not installed", p, (DWORD)v, 0);
        }
    }
    SetLastError(e);
    return own;
}
/* 1: the class is one of the control's, and *hr says what came of it */
int rexsh_html_class(const GUID *c, const GUID *iid, void **out, HRESULT *hr)
{
    static const char *const D[][2] = { { "SHDOCVW.DLL", "IEFRAME.DLL" }, { "IEFRAME.DLL", "IEFRAME.DLL" }, { "MSHTML.DLL", "MSHTML.DLL" }, { "JSCRIPT.DLL", "JSCRIPT.DLL" }, { "VBSCRIPT.DLL", "VBSCRIPT.DLL" } };
    char s[MAX_PATH], f[MAX_PATH]; const char *b, *q; int i;
    if (!c || !iid || !out || !rexsh_html_own() || !rexsh_class_server(c, s, sizeof s)) return 0;
    for (b = q = s; *q; q++) if (*q == '\\' || *q == '/') b = q + 1;
    for (i = 0; i < (int)(sizeof D / sizeof D[0]) && lstrcmpiA(b, D[i][0]); i++) ;
    if (i == (int)(sizeof D / sizeof D[0])) return 0;
    lstrcpyA(f, g_com); lstrcatA(f, D[i][1]); *out = NULL;
    *hr = rexsh_class_from(f, c, iid, out);
    if (FAILED(*hr)) { rexsh_trace("web browser control: a class stays the system's", b, c->Data1, (DWORD)*hr); *out = NULL; return 0; }
    return 1;
}

/* ---- the control's type libraries: the registered ones are Internet Explorer 5's ---- */
typedef HRESULT (WINAPI *LRTL)(const GUID *, WORD, WORD, LCID, void **); typedef HRESULT (WINAPI *LTLE)(LPCWSTR, int, void **);
typedef HRESULT (WINAPI *LTLO)(LPCWSTR, void **); int rexsh_user_typelib(const GUID *id, WORD maj, WORD mnr, LCID lc, WCHAR *path, int cap);
REXAPI HRESULT WINAPI rexd_LoadRegTypeLib(const GUID *id, WORD maj, WORD mnr, LCID lc, void **out)
{
    static const GUID html = { 0x3050F1C5, 0x98B5, 0x11CF, { 0xBB, 0x82, 0x00, 0xAA, 0x00, 0xBD, 0xCE, 0x0B } };
    HMODULE m = GetModuleHandleA("OLEAUT32.DLL"); LRTL f = m ? (LRTL)GetProcAddress(m, "LoadRegTypeLib") : NULL; LTLE x = m ? (LTLE)GetProcAddress(m, "LoadTypeLibEx") : NULL;
    if (!m) { m = GetModuleHandleA("RXOLEAUT.DLL"); f = m ? (LRTL)GetProcAddress(m, "LoadRegTypeLib") : NULL; x = m ? (LTLE)GetProcAddress(m, "LoadTypeLibEx") : NULL; }
    if (id && x && !memcmp(id, &html, sizeof html) && rexsh_html_own()) {
        char a[MAX_PATH]; WCHAR w[MAX_PATH]; int k; HRESULT hr; HMODULE rx = GetModuleHandleA("RXOLEAUT.DLL"); LTLE y = rx ? (LTLE)GetProcAddress(rx, "LoadTypeLibEx") : NULL;
        if (y) x = y;                                                   /* the one the control works with, where the system's is too old */
        lstrcpyA(a, g_com); k = lstrlenA(a) - 4; lstrcpyA(a + k, "ROSRT\\MSHTML.TLB");
        if (GetFileAttributesA(a) != 0xFFFFFFFFUL && MultiByteToWideChar(CP_ACP, 0, a, -1, w, MAX_PATH)) { hr = x(w, 2 /* REGKIND_NONE */, out); if (SUCCEEDED(hr)) return hr; }
    }
    if (f) {
        HRESULT hr = f(id, maj, mnr, lc, out); WCHAR w[MAX_PATH]; LTLO y = (LTLO)GetProcAddress(m, "LoadTypeLib");
        if (hr == (HRESULT)0x8002801DL /* TYPE_E_LIBNOTREGISTERED */ && y && rexsh_user_typelib(id, maj, mnr, lc, w, MAX_PATH)) hr = y(w, out);        /* registered for this user (shimapi494.c) */
        return hr;
    }
    if (out) *out = NULL;
    return (HRESULT)0x80004001L;                                        /* no OLE Automation in this system */
}
