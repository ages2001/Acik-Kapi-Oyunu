/*
 * rexuni7.c - REXUNI batch 7: the *W calls of current 7-Zip, WinRAR, CPU-Z
 * and of the ReactOS runtime DLLs (comctl32 6, gdiplus, usp10) that Windows
 * 95 / 98 / ME only stub out
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * kernel32  Global{Add,Find,GetName}AtomW GetProfileIntW OpenSemaphoreW
 *           EnumResourceNamesW EnumResourceLanguagesW FoldStringW
 *           IsBadStringPtrW, Begin/End/UpdateResourceW (no resource
 *           editing on 9x: documented failure)
 * user32    CharLower/UpperBuffW CharToOemBuffW OemToCharBuffW IsCharAlphaW
 *           IsCharLowerW IsDialogMessageW Create/CopyAcceleratorTableW
 *           DefFrameProcW DefMDIChildProcW GetKeyNameTextW GrayStringW
 *           TabbedTextOutW SetWindowsHookExW LoadKeyboardLayoutW WinHelpW
 *           DrawStateW GetClassInfoExW GetMonitorInfoW
 * gdi32     CreateFontW CreateDCW GetObjectW GetTextFaceW GetTextMetricsW
 *           GetTextExtentPointW GetTextExtentExPointW GetCharWidthW
 *           GetCharABCWidthsW GetGlyphOutlineW EnumFontFamiliesW
 *           GetOutlineTextMetricsW (header fields) and the metafile *W calls
 * advapi32  RegQueryValueW      shell32  DragQueryFileW FindExecutableW
 */
#include <windows.h>
#include <stddef.h>
#include <string.h>
#include "rexggo.h"
#include "rex.h"
#include "uniface.h"

#define U

static FARPROC up7(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
#include "unidev.h"
static char *wa7(LPCWSTR w, char *buf, int cb)
{
    if (!w) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, buf, cb, NULL, NULL)) buf[0] = 0;
    undev(buf);
    return buf;
}
static int aw7(const char *a, LPWSTR w, int cch)
{
    int n;
    if (!w || cch <= 0) return 0;
    n = MultiByteToWideChar(CP_ACP, 0, a ? a : "", -1, w, cch);
    if (!n) { w[cch - 1] = 0; n = cch; }
    return n;
}
static LPCSTR rname7(LPCWSTR w, char *buf, int cb)
{
    if (((ULONG_PTR)w >> 16) == 0) return (LPCSTR)w;
    return wa7(w, buf, cb);
}
static int wl7(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }
/* one wide character to its ANSI byte (0 if it has none) */
static BYTE wc2a7(WCHAR c)
{
    char b[4]; BOOL used = FALSE;
    if (c < 0x80) return (BYTE)c;
    if (WideCharToMultiByte(CP_ACP, 0, &c, 1, b, sizeof b, NULL, &used) != 1 || used) return 0;
    return (BYTE)b[0];
}
static WCHAR a2wc7(BYTE c)
{
    WCHAR w = 0; char b = (char)c;
    MultiByteToWideChar(CP_ACP, 0, &b, 1, &w, 1);
    return w;
}

/* ---- kernel32 ---------------------------------------------------------- */
U ATOM WINAPI rexu_GlobalAddAtomW(LPCWSTR s) { char b[256]; return GlobalAddAtomA(rname7(s, b, sizeof b)); }
U ATOM WINAPI rexu_GlobalFindAtomW(LPCWSTR s) { char b[256]; return GlobalFindAtomA(rname7(s, b, sizeof b)); }
U UINT WINAPI rexu_GlobalGetAtomNameW(ATOM a, LPWSTR out, int n)
{
    char b[256]; UINT r = GlobalGetAtomNameA(a, b, sizeof b);
    if (!r || !out || n <= 0) return 0;
    aw7(b, out, n);
    return (UINT)wl7(out);
}
U UINT WINAPI rexu_GetProfileIntW(LPCWSTR sec, LPCWSTR key, INT def)
{ char s[256], k[256]; return GetProfileIntA(wa7(sec, s, sizeof s), wa7(key, k, sizeof k), def); }
U HANDLE WINAPI rexu_OpenSemaphoreW(DWORD acc, BOOL inh, LPCWSTR name)
{ char n[MAX_PATH]; return OpenSemaphoreA(acc, inh, wa7(name, n, sizeof n)); }
U BOOL WINAPI rexu_IsBadStringPtrW(LPCWSTR s, UINT_PTR max)
{
    UINT_PTR i;
    if (!s) return TRUE;
    for (i = 0; i < max; i++) {
        if (IsBadReadPtr(s + i, sizeof(WCHAR))) return TRUE;
        if (!s[i]) break;
    }
    return FALSE;
}
U int WINAPI rexu_FoldStringW(DWORD map, LPCWSTR src, int ns, LPWSTR dst, int nd)
{
    int n = ns < 0 ? wl7(src) + 1 : ns, i;
    if (!src) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (!nd) return n;
    if (nd < n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    for (i = 0; i < n; i++) {
        WCHAR c = src[i];
        if ((map & 0x80 /* MAP_FOLDDIGITS */) && c >= 0xFF10 && c <= 0xFF19) c = (WCHAR)('0' + c - 0xFF10);
        if ((map & 0x40 /* MAP_FOLDCZONE */) && c >= 0xFF01 && c <= 0xFF5E) c = (WCHAR)(c - 0xFEE0);
        dst[i] = c;
    }
    return n;
}
typedef BOOL (CALLBACK *RX7_RESN)(HMODULE, LPCWSTR, LPWSTR, LONG_PTR);
typedef struct { RX7_RESN fn; LONG_PTR lp; LPCWSTR type; } RX7_RN;
static BOOL CALLBACK rn7(HMODULE m, LPCSTR t, LPSTR n, LONG_PTR p)
{
    RX7_RN *c = (RX7_RN *)p; WCHAR w[256];
    (void)t;
    if (((ULONG_PTR)n >> 16) == 0) return c->fn(m, c->type, (LPWSTR)n, c->lp);
    aw7(n, w, 256);
    return c->fn(m, c->type, w, c->lp);
}
U BOOL WINAPI rexu_EnumResourceNamesW(HMODULE m, LPCWSTR type, RX7_RESN fn, LONG_PTR lp)
{
    char t[256]; RX7_RN c;
    c.fn = fn; c.lp = lp; c.type = type;
    return EnumResourceNamesA(m, rname7(type, t, sizeof t), (ENUMRESNAMEPROCA)rn7, (LONG_PTR)&c);
}
typedef BOOL (CALLBACK *RX7_RESL)(HMODULE, LPCWSTR, LPCWSTR, WORD, LONG_PTR);
typedef struct { RX7_RESL fn; LONG_PTR lp; LPCWSTR type, name; } RX7_RL;
static BOOL CALLBACK rl7(HMODULE m, LPCSTR t, LPCSTR n, WORD lang, LONG_PTR p)
{
    RX7_RL *c = (RX7_RL *)p;
    (void)t; (void)n;
    return c->fn(m, c->type, c->name, lang, c->lp);
}
U BOOL WINAPI rexu_EnumResourceLanguagesW(HMODULE m, LPCWSTR type, LPCWSTR name, RX7_RESL fn, LONG_PTR lp)
{
    char t[256], n[256]; RX7_RL c;
    c.fn = fn; c.lp = lp; c.type = type; c.name = name;
    return EnumResourceLanguagesA(m, rname7(type, t, sizeof t), rname7(name, n, sizeof n), (ENUMRESLANGPROCA)rl7, (LONG_PTR)&c);
}
typedef BOOL (CALLBACK *RX7_REST)(HMODULE, LPWSTR, LONG_PTR);
typedef struct { RX7_REST fn; LONG_PTR lp; } RX7_RT;
static BOOL CALLBACK rt7(HMODULE m, LPSTR t, LONG_PTR p)
{
    RX7_RT *c = (RX7_RT *)p; WCHAR w[256];
    if (((ULONG_PTR)t >> 16) == 0) return c->fn(m, (LPWSTR)t, c->lp);
    aw7(t, w, 256);
    return c->fn(m, w, c->lp);
}
U BOOL WINAPI rexu_EnumResourceTypesW(HMODULE m, RX7_REST fn, LONG_PTR lp)
{
    RX7_RT c;
    c.fn = fn; c.lp = lp;
    return EnumResourceTypesA(m, (ENUMRESTYPEPROCA)rt7, (LONG_PTR)&c);
}
U UINT WINAPI rexu_GetPrivateProfileIntW(LPCWSTR sec, LPCWSTR key, INT def, LPCWSTR file)
{
    char s[256], k[256], f[MAX_PATH];
    extern FARPROC rexu_ini_shim(const WCHAR *file, const char *name);      /* rexuni6.c */
    typedef UINT (WINAPI *P)(LPCWSTR, LPCWSTR, INT, LPCWSTR);
    P sh = (P)rexu_ini_shim(file, "GetPrivateProfileIntW");
    if (sh) return sh(sec, key, def, file);
    return GetPrivateProfileIntA(wa7(sec, s, sizeof s), wa7(key, k, sizeof k), def, wa7(file, f, sizeof f));
}
U HANDLE WINAPI rexu_BeginUpdateResourceW(LPCWSTR f, BOOL del)
{ (void)f; (void)del; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
U BOOL WINAPI rexu_UpdateResourceW(HANDLE h, LPCWSTR t, LPCWSTR n, WORD l, LPVOID d, DWORD c)
{ (void)h; (void)t; (void)n; (void)l; (void)d; (void)c; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
U BOOL WINAPI rexu_EndUpdateResourceW(HANDLE h, BOOL discard)
{ (void)h; (void)discard; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }

/* ---- user32 -------------------------------------------------------------- */
U BOOL WINAPI rexu_CharToOemBuffW(LPCWSTR s, LPSTR d, DWORD n)
{
    if (!s || !d) return FALSE;
    WideCharToMultiByte(CP_OEMCP, 0, s, (int)n, d, (int)n, NULL, NULL);
    return TRUE;
}
U BOOL WINAPI rexu_OemToCharBuffW(LPCSTR s, LPWSTR d, DWORD n)
{
    if (!s || !d) return FALSE;
    MultiByteToWideChar(CP_OEMCP, 0, s, (int)n, d, (int)n);
    return TRUE;
}
U HACCEL WINAPI rexu_CreateAcceleratorTableW(LPACCEL a, int n)
{
    /* ACCEL is the same for A and W; a character key's code is a WCHAR */
    ACCEL t[256]; int i;
    if (n > 256) n = 256;
    for (i = 0; i < n; i++) {
        t[i] = a[i];
        if (!(t[i].fVirt & FVIRTKEY) && t[i].key >= 0x80) t[i].key = wc2a7((WCHAR)t[i].key);
    }
    return CreateAcceleratorTableA(t, n);
}
U int WINAPI rexu_CopyAcceleratorTableW(HACCEL h, LPACCEL a, int n)
{
    int r = CopyAcceleratorTableA(h, a, n), i;
    for (i = 0; a && i < r && i < n; i++)
        if (!(a[i].fVirt & FVIRTKEY) && a[i].key >= 0x80) a[i].key = a2wc7((BYTE)a[i].key);
    return r;
}
U int WINAPI rexu_GetKeyNameTextW(LONG lp, LPWSTR out, int n)
{
    char b[128]; int r = GetKeyNameTextA(lp, b, sizeof b);
    if (!r || !out || n <= 0) return 0;
    aw7(b, out, n);
    return wl7(out);
}
U BOOL WINAPI rexu_GrayStringW(HDC dc, HBRUSH br, GRAYSTRINGPROC fn, LPARAM l, int n, int x, int y, int cx, int cy)
{
    char b[512];
    if (!fn && l) {                                /* the text itself */
        int len = n ? n : wl7((LPCWSTR)l), k;
        k = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)l, len, b, sizeof b - 1, NULL, NULL);
        b[k] = 0;
        return GrayStringA(dc, br, NULL, (LPARAM)b, k, x, y, cx, cy);
    }
    return GrayStringA(dc, br, fn, l, n, x, y, cx, cy);
}
U LONG WINAPI rexu_TabbedTextOutW(HDC dc, int x, int y, LPCWSTR s, int n, int nt, const INT *tabs, int org)
{
    char b[1024]; int k;
    if (n < 0) n = wl7(s);
    k = WideCharToMultiByte(CP_ACP, 0, s, n, b, sizeof b, NULL, NULL);
    return TabbedTextOutA(dc, x, y, b, k, nt, tabs, org);
}
U HKL WINAPI rexu_LoadKeyboardLayoutW(LPCWSTR id, UINT fl)
{ char b[16]; return LoadKeyboardLayoutA(wa7(id, b, sizeof b), fl); }
U BOOL WINAPI rexu_WinHelpW(HWND h, LPCWSTR file, UINT cmd, ULONG_PTR data)
{
    char f[MAX_PATH], k[256];
    if ((cmd == HELP_KEY || cmd == HELP_PARTIALKEY || cmd == HELP_COMMAND) && data)
        data = (ULONG_PTR)wa7((LPCWSTR)data, k, sizeof k);
    return WinHelpA(h, wa7(file, f, sizeof f), cmd, data);
}
typedef BOOL (CALLBACK *RX7_DSP)(HDC, LPARAM, WPARAM, int, int);
U BOOL WINAPI rexu_DrawStateW(HDC dc, HBRUSH br, RX7_DSP fn, LPARAM l, WPARAM w, int x, int y, int cx, int cy, UINT fl)
{
    typedef BOOL (WINAPI *P)(HDC, HBRUSH, RX7_DSP, LPARAM, WPARAM, int, int, int, int, UINT);
    P a = (P)up7("USER32.DLL", "DrawStateA");
    char b[512];
    if (!a) return FALSE;
    if (((fl & 0xF) == 1 || (fl & 0xF) == 2) && l) {        /* DST_TEXT / DST_PREFIXTEXT */
        int len = w ? (int)w : wl7((LPCWSTR)l), k;
        k = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)l, len, b, sizeof b - 1, NULL, NULL);
        b[k] = 0;
        return a(dc, br, fn, (LPARAM)b, (WPARAM)k, x, y, cx, cy, fl);
    }
    return a(dc, br, fn, l, w, x, y, cx, cy, fl);
}
typedef struct { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; WCHAR szDevice[32]; } RX7_MIW;
typedef struct { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; CHAR szDevice[32]; } RX7_MIA;
U BOOL WINAPI rexu_GetMonitorInfoW(HANDLE mon, RX7_MIW *mi)
{
    typedef BOOL (WINAPI *P)(HANDLE, RX7_MIA *);
    P a = (P)up7("USER32.DLL", "GetMonitorInfoA");
    RX7_MIA m;
    if (!mi || mi->cbSize < 40) return FALSE;
    m.cbSize = mi->cbSize >= sizeof(RX7_MIW) ? sizeof(RX7_MIA) : 40;
    if (a && a(mon, &m)) {
        mi->rcMonitor = m.rcMonitor; mi->rcWork = m.rcWork; mi->dwFlags = m.dwFlags;
        if (mi->cbSize >= sizeof(RX7_MIW)) aw7(m.cbSize == sizeof(RX7_MIA) ? m.szDevice : "\\\\.\\DISPLAY1", mi->szDevice, 32);
        return TRUE;
    }
    /* 95: one screen */
    mi->rcMonitor.left = mi->rcMonitor.top = 0;
    mi->rcMonitor.right = GetSystemMetrics(SM_CXSCREEN);
    mi->rcMonitor.bottom = GetSystemMetrics(SM_CYSCREEN);
    if (!SystemParametersInfoA(SPI_GETWORKAREA, 0, &mi->rcWork, 0)) mi->rcWork = mi->rcMonitor;
    mi->dwFlags = 1;
    if (mi->cbSize >= sizeof(RX7_MIW)) aw7("\\\\.\\DISPLAY1", mi->szDevice, 32);
    return TRUE;
}

/* ---- gdi32 --------------------------------------------------------------- */
static void lfa2w(const LOGFONTA *a, LOGFONTW *w)
{
    memcpy(w, a, offsetof(LOGFONTA, lfFaceName));
    aw7(a->lfFaceName, w->lfFaceName, LF_FACESIZE);
}
static void lfw2a(const LOGFONTW *w, LOGFONTA *a)
{
    memcpy(a, w, offsetof(LOGFONTW, lfFaceName));
    wa7(w->lfFaceName, a->lfFaceName, LF_FACESIZE);
}
U HFONT WINAPI rexu_CreateFontW(int h, int w, int e, int o, int wt, DWORD it, DWORD ul, DWORD so, DWORD cs,
                                DWORD op, DWORD cp, DWORD q, DWORD pf, LPCWSTR face)
{
    char f[LF_FACESIZE]; const char *a = wa7(face, f, sizeof f), *n = a ? rexface_for(a, h, e != 0 || w != 0, (BYTE)pf, (BYTE)cs) : NULL;      /* (uniface.h) */
    return CreateFontA(h, w, e, o, rexface_weight(wt), it, ul, so, cs, op, cp, q, pf, n ? n : a);
}
U int WINAPI rexu_GetObjectW(HANDLE h, int cb, LPVOID out)
{
    if (GetObjectType(h) == OBJ_FONT) {
        LOGFONTA a; int r = GetObjectA(h, sizeof a, &a);
        if (!out) return sizeof(LOGFONTW);
        if (!r) return 0;
        if (cb >= (int)sizeof(LOGFONTW)) { lfa2w(&a, (LOGFONTW *)out); return sizeof(LOGFONTW); }
        memcpy(out, &a, cb < (int)offsetof(LOGFONTA, lfFaceName) ? cb : (int)offsetof(LOGFONTA, lfFaceName));
        return cb;
    }
    return GetObjectA(h, cb, out);
}
U int WINAPI rexu_GetTextFaceW(HDC dc, int n, LPWSTR out)
{
    char b[LF_FACESIZE]; int r = GetTextFaceA(dc, sizeof b, b);
    if (!r) return 0;
    if (!out) return (int)strlen(b) + 1;
    aw7(b, out, n);
    return wl7(out) + 1;
}
static void tma2w(const TEXTMETRICA *a, TEXTMETRICW *w)
{
    memcpy(w, a, offsetof(TEXTMETRICA, tmFirstChar));
    w->tmFirstChar = a2wc7(a->tmFirstChar);
    w->tmLastChar = a->tmLastChar >= 0x80 ? 0xFFFF : a2wc7(a->tmLastChar);
    w->tmDefaultChar = a2wc7(a->tmDefaultChar);
    w->tmBreakChar = a2wc7(a->tmBreakChar);
    w->tmItalic = a->tmItalic; w->tmUnderlined = a->tmUnderlined; w->tmStruckOut = a->tmStruckOut;
    w->tmPitchAndFamily = a->tmPitchAndFamily; w->tmCharSet = a->tmCharSet;
}
U BOOL WINAPI rexu_GetTextMetricsW(HDC dc, TEXTMETRICW *tm)
{
    TEXTMETRICA a;
    if (!tm || !GetTextMetricsA(dc, &a)) return FALSE;
    tma2w(&a, tm);
    return TRUE;
}
U BOOL WINAPI rexu_GetTextExtentPointW(HDC dc, LPCWSTR s, int n, LPSIZE sz)
{ return GetTextExtentPoint32W(dc, s, n, sz); }     /* implemented by 9x itself */
U BOOL WINAPI rexu_GetTextExtentExPointW(HDC dc, LPCWSTR s, int n, int mx, LPINT fit, LPINT dx, LPSIZE sz)
{
    char b[1024]; int k;
    if (n < 0) n = wl7(s);
    k = WideCharToMultiByte(CP_ACP, 0, s, n, b, sizeof b, NULL, NULL);
    return GetTextExtentExPointA(dc, b, k, mx, fit, dx, sz);
}
U BOOL WINAPI rexu_GetCharWidthW(HDC dc, UINT first, UINT last, LPINT w)
{
    typedef BOOL (WINAPI *P)(HDC, UINT, UINT, LPINT);
    P p32 = (P)up7("GDI32.DLL", "GetCharWidth32W");
    P sys = (P)uni_real("GDI32.DLL", "GetCharWidthW");      /* real on Windows 95 */
    UINT c;
    if (sys && sys(dc, first, last, w)) return TRUE;
    if (p32 && p32(dc, first, last, w)) return TRUE;
    for (c = first; c <= last; c++) {
        BYTE a = wc2a7((WCHAR)c);
        if (!a || !GetCharWidthA(dc, a, a, &w[c - first])) w[c - first] = 0;
    }
    return TRUE;
}
U BOOL WINAPI rexu_GetCharABCWidthsW(HDC dc, UINT first, UINT last, LPABC abc)
{
    UINT c;
    for (c = first; c <= last; c++) {
        BYTE a = wc2a7((WCHAR)c);
        if (!a || !GetCharABCWidthsA(dc, a, a, &abc[c - first])) {
            int w = 0;
            if (a) GetCharWidthA(dc, a, a, &w);
            abc[c - first].abcA = 0; abc[c - first].abcB = (UINT)w; abc[c - first].abcC = 0;
        }
    }
    return TRUE;
}
/* No GGO_UNHINTED (0x100) and no cubic curves (GGO_BEZIER, 3) before Windows 2000; pictures with grey levels where the system gives none: rexggo.h */
typedef struct { HDC dc; UINT ch, more; const MAT2 *m; } GGO7;
static DWORD get7(void *ctx, UINT fmt, LPGLYPHMETRICS gm, DWORD cb, void *buf) { GGO7 *g = (GGO7 *)ctx; return GetGlyphOutlineA(g->dc, g->ch, fmt | g->more, gm, cb, buf, g->m); }
U DWORD WINAPI rexu_GetGlyphOutlineW(HDC dc, UINT ch, UINT fmt, LPGLYPHMETRICS gm, DWORD cb, LPVOID buf, const MAT2 *m)
{
    UINT k = fmt & 0x7F; GGO7 g; DWORD r; MAT2 mc;
    /* Windows 98 answers 87 for a matrix in read-only memory, where compilers put constant data: Cairo's, so that every
     * letter of a text on a transparent ground was empty (Pale Moon's About box; src/test/rodata.c) */
    if (m) { mc = *m; m = &mc; }
    fmt &= ~0x100U;
    if (!(fmt & 0x80 /* GGO_GLYPH_INDEX */)) ch = wc2a7((WCHAR)ch);
    g.dc = dc; g.ch = ch; g.more = fmt & 0x80; g.m = m;
    if (k == 3) return rexggo_bezier(get7, &g, gm, cb, buf);
    r = GetGlyphOutlineA(dc, ch, fmt, gm, cb, buf, m);
    if (r == GDI_ERROR && k >= 4 && k <= 6 && !(buf && cb)) r = rexggo_gray(get7, &g, k, gm, cb, buf);
    return r;
}
U UINT WINAPI rexu_GetOutlineTextMetricsW(HDC dc, UINT cb, LPVOID otm)
{
    /* the header fields agree up to the string offsets; the four names lie behind it */
    UINT need = GetOutlineTextMetricsA(dc, 0, NULL), all = sizeof(OUTLINETEXTMETRICW), i, n; BYTE *a; const char *t[4]; UINT at[4];
    if (!need) return 0;
    a = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, need + 1);
    if (!a) return 0;
    if (!GetOutlineTextMetricsA(dc, need, (LPOUTLINETEXTMETRICA)a)) { HeapFree(GetProcessHeap(), 0, a); return 0; }
    {
        OUTLINETEXTMETRICA *oa = (OUTLINETEXTMETRICA *)a; const PSTR *names = &oa->otmpFamilyName;
        OUTLINETEXTMETRICW *ow = (OUTLINETEXTMETRICW *)otm;
        for (i = 0; i < 4; i++) {
            UINT o = (UINT)(UINT_PTR)names[i]; t[i] = o && o < need ? (const char *)a + o : ""; at[i] = all;
            all += MultiByteToWideChar(CP_ACP, 0, t[i], -1, NULL, 0) * sizeof(WCHAR);
        }
        if (!otm) { HeapFree(GetProcessHeap(), 0, a); return all; }
        if (cb < sizeof(OUTLINETEXTMETRICW)) { HeapFree(GetProcessHeap(), 0, a); return 0; }
        memset(ow, 0, sizeof *ow);
        ow->otmSize = all;
        tma2w(&oa->otmTextMetrics, &ow->otmTextMetrics);
        memcpy(&ow->otmFiller, &oa->otmFiller,
               offsetof(OUTLINETEXTMETRICA, otmpFamilyName) - offsetof(OUTLINETEXTMETRICA, otmFiller));
        if (cb >= all) for (i = 0; i < 4; i++) {
            n = (i < 3 ? at[i + 1] : all) - at[i]; (&ow->otmpFamilyName)[i] = (PWSTR)(UINT_PTR)at[i];
            MultiByteToWideChar(CP_ACP, 0, t[i], -1, (WCHAR *)((BYTE *)otm + at[i]), (int)(n / sizeof(WCHAR)));
        } else all = sizeof(OUTLINETEXTMETRICW);              /* room for the structure only: the names have no place */
    }
    HeapFree(GetProcessHeap(), 0, a);
    return all;
}
typedef int (CALLBACK *RX7_FEW)(const LOGFONTW *, const TEXTMETRICW *, DWORD, LPARAM);
typedef struct { RX7_FEW fn; LPARAM lp; } RX7_FE;
/* Bitmap and vector fonts: Windows 95 / 98 leave the full name, the style and the ntm flags to chance.  Measured on
 * Windows 2000: the full name is the face, no style, NTM_REGULAR or NTM_BOLD (and NTM_ITALIC).  Firefox makes its
 * fonts by the full name: the user interface's MS Sans Serif came out in Times New Roman. */
static void plain7(const LOGFONTW *lf, WCHAR *full, WCHAR *style, DWORD *flags)
{
    memset(full, 0, LF_FULLFACESIZE * sizeof(WCHAR)); memcpy(full, lf->lfFaceName, sizeof lf->lfFaceName); full[LF_FACESIZE - 1] = 0;
    memset(style, 0, LF_FACESIZE * sizeof(WCHAR));
    *flags = (lf->lfWeight > FW_MEDIUM ? 0x20UL : 0x40UL) | (lf->lfItalic ? 1UL : 0UL);
}
static int CALLBACK fe7(const LOGFONTA *lf, const TEXTMETRICA *tm, DWORD type, LPARAM p)
{
    RX7_FE *c = (RX7_FE *)p;
    ENUMLOGFONTW e; NEWTEXTMETRICW n;
    const ENUMLOGFONTA *ea = (const ENUMLOGFONTA *)lf;
    const NEWTEXTMETRICA *na = (const NEWTEXTMETRICA *)tm;
    memset(&e, 0, sizeof e); memset(&n, 0, sizeof n);
    lfa2w(lf, &e.elfLogFont);
    aw7((const char *)ea->elfFullName, e.elfFullName, LF_FULLFACESIZE);
    aw7((const char *)ea->elfStyle, e.elfStyle, LF_FACESIZE);
    tma2w(tm, (TEXTMETRICW *)&n);
    if (type & TRUETYPE_FONTTYPE) { n.ntmFlags = na->ntmFlags; n.ntmSizeEM = na->ntmSizeEM; n.ntmCellHeight = na->ntmCellHeight; n.ntmAvgWidth = na->ntmAvgWidth; }
    else plain7(&e.elfLogFont, e.elfFullName, e.elfStyle, &n.ntmFlags);
    return c->fn(&e.elfLogFont, (const TEXTMETRICW *)&n, type, c->lp);
}
U int WINAPI rexu_EnumFontFamiliesW(HDC dc, LPCWSTR fam, RX7_FEW fn, LPARAM lp)
{
    char f[LF_FACESIZE]; RX7_FE c;
    c.fn = fn; c.lp = lp;
    return EnumFontFamiliesA(dc, fam ? wa7(fam, f, sizeof f) : NULL, (FONTENUMPROCA)fe7, (LPARAM)&c);
}
/* EnumFonts hands over a LOGFONT and a TEXTMETRIC, no more */
static int CALLBACK ef7(const LOGFONTA *lf, const TEXTMETRICA *tm, DWORD type, LPARAM p)
{
    RX7_FE *c = (RX7_FE *)p; LOGFONTW l; TEXTMETRICW t;
    lfa2w(lf, &l); tma2w(tm, &t);
    return c->fn(&l, &t, type, c->lp);
}
U int WINAPI rexu_EnumFontsW(HDC dc, LPCWSTR face, RX7_FEW fn, LPARAM lp)
{
    char f[LF_FACESIZE]; RX7_FE c;
    c.fn = fn; c.lp = lp;
    return EnumFontsA(dc, face ? wa7(face, f, sizeof f) : NULL, (FONTENUMPROCA)ef7, (LPARAM)&c);
}
/* DEVMODEW -> DEVMODEA: names narrowed, the fields between them copied */
static DEVMODEA *dm7(const DEVMODEW *w, DEVMODEA *a)
{
    if (!w) return NULL;
    memset(a, 0, sizeof *a);
    wa7(w->dmDeviceName, (char *)a->dmDeviceName, CCHDEVICENAME);
    memcpy(&a->dmSpecVersion, &w->dmSpecVersion, offsetof(DEVMODEA, dmFormName) - offsetof(DEVMODEA, dmSpecVersion));
    wa7(w->dmFormName, (char *)a->dmFormName, CCHFORMNAME);
    a->dmSize = sizeof *a;
    a->dmDriverExtra = 0;
    return a;
}
U HDC WINAPI rexu_CreateDCW(LPCWSTR drv, LPCWSTR dev, LPCWSTR port, const DEVMODEW *dm)
{
    char a[MAX_PATH], b[MAX_PATH], c[MAX_PATH]; DEVMODEA d;
    wa7(drv, a, sizeof a); wa7(dev, b, sizeof b);
    /* the device name GetMonitorInfo gives ("DISPLAY1" behind the device prefix) on Windows 95, which has no multiple monitors */
    if (((drv && !_strnicmp(a, "\\\\.\\DISPLAY", 11)) || (dev && !_strnicmp(b, "\\\\.\\DISPLAY", 11))) &&
        !GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetMonitorInfoA"))
        return CreateDCA("DISPLAY", NULL, NULL, NULL);
    return CreateDCA(drv ? a : NULL, dev ? b : NULL, wa7(port, c, sizeof c), dm7(dm, &d));
}
U HDC WINAPI rexu_ResetDCW(HDC dc, const DEVMODEW *dm) { DEVMODEA d; return ResetDCA(dc, dm7(dm, &d)); }
/* "program\0picture\0\0": the count is that of the characters, NULs included */
U UINT WINAPI rexu_GetEnhMetaFileDescriptionW(HENHMETAFILE h, UINT n, LPWSTR out)
{
    UINT k = GetEnhMetaFileDescriptionA(h, 0, NULL), w; char *a;
    if (!k || k == (UINT)GDI_ERROR) return k;
    a = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, k + 2);
    if (!a) return (UINT)GDI_ERROR;
    k = GetEnhMetaFileDescriptionA(h, k, a);
    w = (UINT)MultiByteToWideChar(CP_ACP, 0, a, (int)k, NULL, 0);
    if (out && n) { if (n < w) w = n; MultiByteToWideChar(CP_ACP, 0, a, (int)k, out, (int)w); }
    HeapFree(GetProcessHeap(), 0, a);
    return w;
}
U DWORD WINAPI rexu_GetTabbedTextExtentW(HDC dc, LPCWSTR s, int n, int nt, const INT *tabs)
{
    char b[1024]; int k;
    if (n < 0) n = wl7(s);
    k = WideCharToMultiByte(CP_ACP, 0, s, n, b, sizeof b, NULL, NULL);
    return GetTabbedTextExtentA(dc, b, k, nt, (LPINT)tabs);
}
U HCURSOR WINAPI rexu_LoadCursorFromFileW(LPCWSTR f)
{   /* (a small number names one of the system's cursors in the registry) */
    char b[MAX_PATH];
    return LoadCursorFromFileA(((ULONG_PTR)f >> 16) ? wa7(f, b, sizeof b) : (LPCSTR)f);
}
U BOOL WINAPI rexu_SetVolumeLabelW(LPCWSTR root, LPCWSTR name) { char r[MAX_PATH], b[64]; return SetVolumeLabelA(wa7(root, r, sizeof r), wa7(name, b, sizeof b)); }
U void WINAPI rexu_FatalAppExitW(UINT act, LPCWSTR text) { char b[1024]; FatalAppExitA(act, wa7(text, b, sizeof b)); }
U LONG WINAPI rexu_RegReplaceKeyW(HKEY k, LPCWSTR sub, LPCWSTR neu, LPCWSTR old)
{ char a[MAX_PATH], b[MAX_PATH], c[MAX_PATH]; return RegReplaceKeyA(k, wa7(sub, a, sizeof a), wa7(neu, b, sizeof b), wa7(old, c, sizeof c)); }
U LONG WINAPI rexu_RegRestoreKeyW(HKEY k, LPCWSTR f, DWORD fl) { char b[MAX_PATH]; return RegRestoreKeyA(k, wa7(f, b, sizeof b), fl); }
U HMETAFILE WINAPI rexu_GetMetaFileW(LPCWSTR f) { char b[MAX_PATH]; return GetMetaFileA(wa7(f, b, sizeof b)); }
U HMETAFILE WINAPI rexu_CopyMetaFileW(HMETAFILE h, LPCWSTR f) { char b[MAX_PATH]; return CopyMetaFileA(h, wa7(f, b, sizeof b)); }
U HENHMETAFILE WINAPI rexu_GetEnhMetaFileW(LPCWSTR f) { char b[MAX_PATH]; return GetEnhMetaFileA(wa7(f, b, sizeof b)); }
U HENHMETAFILE WINAPI rexu_CopyEnhMetaFileW(HENHMETAFILE h, LPCWSTR f) { char b[MAX_PATH]; return CopyEnhMetaFileA(h, wa7(f, b, sizeof b)); }
U HDC WINAPI rexu_CreateEnhMetaFileW(HDC ref, LPCWSTR f, const RECT *r, LPCWSTR desc)
{
    char b[MAX_PATH], d[512]; int k = 0;
    if (desc) {             /* "app\0title\0\0" */
        int i = 0;
        while (desc[i] || desc[i + 1]) i++;
        k = WideCharToMultiByte(CP_ACP, 0, desc, i + 2, d, sizeof d, NULL, NULL);
    }
    return CreateEnhMetaFileA(ref, wa7(f, b, sizeof b), r, (desc && k) ? d : NULL);
}

/* ---- advapi32 / shell32 ------------------------------------------------ */
U LONG WINAPI rexu_RegQueryValueW(HKEY k, LPCWSTR sub, LPWSTR out, PLONG cb)
{
    char s[MAX_PATH], b[2048]; LONG n = sizeof b, r;
    r = RegQueryValueA(k, wa7(sub, s, sizeof s), b, &n);
    if (r != ERROR_SUCCESS) return r;
    if (!out) { if (cb) *cb = n * 2; return ERROR_SUCCESS; }
    if (!cb || *cb < n * 2) { if (cb) *cb = n * 2; return ERROR_MORE_DATA; }
    aw7(b, out, (int)(*cb / 2));
    *cb = (wl7(out) + 1) * 2;
    return ERROR_SUCCESS;
}
U UINT WINAPI rexu_DragQueryFileW(HANDLE drop, UINT i, LPWSTR out, UINT n)
{
    typedef UINT (WINAPI *P)(HANDLE, UINT, LPSTR, UINT);
    P a = (P)up7("SHELL32.DLL", "DragQueryFileA");
    char b[MAX_PATH]; UINT r;
    if (!a) return 0;
    if (i == 0xFFFFFFFF) return a(drop, i, NULL, 0);
    r = a(drop, i, b, sizeof b);
    if (!r) return 0;
    if (!out) return r;
    aw7(b, out, (int)n);
    return (UINT)wl7(out);
}
U HINSTANCE WINAPI rexu_FindExecutableW(LPCWSTR file, LPCWSTR dir, LPWSTR out)
{
    typedef HINSTANCE (WINAPI *P)(LPCSTR, LPCSTR, LPSTR);
    P a = (P)up7("SHELL32.DLL", "FindExecutableA");
    char f[MAX_PATH], d[MAX_PATH], o[MAX_PATH]; HINSTANCE r;
    if (!a) return (HINSTANCE)31;                  /* SE_ERR_NOASSOC */
    o[0] = 0;
    r = a(wa7(file, f, sizeof f), wa7(dir, d, sizeof d), o);
    if (out) aw7(o, out, MAX_PATH);
    return r;
}

/* ---- CPython 3.15 on 9x ------------------------------------------------ */
U BOOL WINAPI rexu_GetNamedPipeHandleStateW(HANDLE h, LPDWORD st, LPDWORD inst, LPDWORD cnt, LPDWORD tmo, LPWSTR user, DWORD n)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPSTR, DWORD);
    HMODULE sh = GetModuleHandleA("REXSHIM.DLL");    /* a pipe of REXSHIM's (shimapi30.c) is known only there */
    P a = sh ? (P)GetProcAddress(sh, "GetNamedPipeHandleStateA") : NULL;
    char u[256];
    if (!a) a = (P)up7("KERNEL32.DLL", "GetNamedPipeHandleStateA");
    if (!a) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (!a(h, st, inst, cnt, tmo, user ? u : NULL, user ? sizeof u : 0)) return FALSE;
    if (user) aw7(u, user, (int)n);
    return TRUE;
}
U LONG WINAPI rexu_RegConnectRegistryW(LPCWSTR m, HKEY k, PHKEY out)
{ char b[MAX_PATH]; return RegConnectRegistryA(m ? wa7(m, b, sizeof b) : NULL, k, out); }
U LONG WINAPI rexu_RegLoadKeyW(HKEY k, LPCWSTR sub, LPCWSTR file)
{ char s[MAX_PATH], f[MAX_PATH]; return RegLoadKeyA(k, wa7(sub, s, sizeof s), wa7(file, f, sizeof f)); }
U LONG WINAPI rexu_RegSaveKeyW(HKEY k, LPCWSTR file, LPSECURITY_ATTRIBUTES sa)
{ char f[MAX_PATH]; return RegSaveKeyA(k, wa7(file, f, sizeof f), sa); }

/* ---- added for Qt 5 (MultiMC) -------------------------------------------- */
U BOOL WINAPI rexu_GetCharABCWidthsFloatW(HDC dc, UINT first, UINT last, LPABCFLOAT abc)
{
    UINT c;
    for (c = first; c <= last; c++) {
        BYTE a = wc2a7((WCHAR)c);
        ABC i;
        if (a && GetCharABCWidthsA(dc, a, a, &i)) {
            abc[c - first].abcfA = (FLOAT)i.abcA; abc[c - first].abcfB = (FLOAT)i.abcB; abc[c - first].abcfC = (FLOAT)i.abcC;
        } else {
            int w = 0;
            if (a) GetCharWidthA(dc, a, a, &w);
            abc[c - first].abcfA = 0; abc[c - first].abcfB = (FLOAT)w; abc[c - first].abcfC = 0;
        }
    }
    return TRUE;
}
U int WINAPI rexu_GetClipboardFormatNameW(UINT fmt, LPWSTR out, int cch)
{
    char a[256]; int n;
    if (!out || cch <= 0) return 0;
    n = GetClipboardFormatNameA(fmt, a, sizeof a);
    if (n <= 0) { out[0] = 0; return 0; }
    n = MultiByteToWideChar(CP_ACP, 0, a, n, out, cch - 1);
    out[n] = 0;
    return n;
}
/* the format argument (CURRENCYFMTW) carries strings: only the default
 * format (NULL) is converted, which is what callers on these systems use */
U int WINAPI rexu_GetCurrencyFormatW(LCID lc, DWORD fl, LPCWSTR val, const void *fmt, LPWSTR out, int cch)
{
    char av[128], ao[256]; int n;
    if (!val || (cch && !out)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (!WideCharToMultiByte(CP_ACP, 0, val, -1, av, sizeof av, NULL, NULL)) return 0;
    (void)fmt;
    n = GetCurrencyFormatA(lc, fl, av, NULL, ao, sizeof ao);
    if (n <= 0) return 0;
    if (!cch) return MultiByteToWideChar(CP_ACP, 0, ao, -1, NULL, 0);
    return MultiByteToWideChar(CP_ACP, 0, ao, -1, out, cch);
}

/* ---- found by the import sweep (tools/simrex.py, every package x 9x) ------ */
U BOOL WINAPI rexu_BuildCommDCBW(LPCWSTR def, LPDCB dcb)
{ char a[256]; return BuildCommDCBA(wa7(def, a, sizeof a), dcb); }
U DWORD WINAPI rexu_GetProfileStringW(LPCWSTR app, LPCWSTR key, LPCWSTR def, LPWSTR out, DWORD cch)
{
    char a[256], k[256], d[512], *o; DWORD n, w;
    if (!out || !cch) return 0;
    o = (char *)HeapAlloc(GetProcessHeap(), 0, cch * 2 + 2);
    if (!o) return 0;
    n = GetProfileStringA(app ? wa7(app, a, sizeof a) : NULL, key ? wa7(key, k, sizeof k) : NULL,
                          def ? wa7(def, d, sizeof d) : "", o, cch * 2);
    /* a NULL section or key returns a list of NUL-separated names: convert all n bytes */
    w = (DWORD)MultiByteToWideChar(CP_ACP, 0, o, (int)n, out, (int)cch - 1);
    out[w] = 0;
    if ((!app || !key) && w + 1 < cch) out[w + 1] = 0;
    HeapFree(GetProcessHeap(), 0, o);
    return w;
}
U BOOL WINAPI rexu_PeekConsoleInputW(HANDLE h, PINPUT_RECORD r, DWORD n, LPDWORD got)
{
    DWORD i;
    if (!PeekConsoleInputA(h, r, n, got)) return FALSE;
    for (i = 0; got && i < *got; i++)
        if (r[i].EventType == KEY_EVENT)
            r[i].Event.KeyEvent.uChar.UnicodeChar = a2wc7((BYTE)r[i].Event.KeyEvent.uChar.AsciiChar);
    return TRUE;
}
U LONG WINAPI rexu_RegSetValueW(HKEY k, LPCWSTR sub, DWORD type, LPCWSTR data, DWORD cb)
{
    char s[MAX_PATH], d[1024];
    (void)cb;
    if (!data) return ERROR_INVALID_PARAMETER;
    wa7(data, d, sizeof d);
    return RegSetValueA(k, sub ? wa7(sub, s, sizeof s) : NULL, type, d, (DWORD)lstrlenA(d));
}
/* no account database on Windows 9x: no SID has a name */
U BOOL WINAPI rexu_LookupAccountSidW(LPCWSTR sys, PSID sid, LPWSTR name, LPDWORD cn, LPWSTR dom, LPDWORD cd, PSID_NAME_USE use)
{
    (void)sys; (void)sid; (void)name; (void)cn; (void)dom; (void)cd; (void)use;
    SetLastError(1332 /* ERROR_NONE_MAPPED */);
    return FALSE;
}
U UINT WINAPI rexu_DdeInitializeW(LPDWORD inst, PFNCALLBACK cb, DWORD cmd, DWORD res)
{ return DdeInitializeA(inst, cb, cmd, res); }       /* the instance then speaks CP_WINANSI */
U HSZ WINAPI rexu_DdeCreateStringHandleW(DWORD inst, LPCWSTR s, int cp)
{ char a[256]; (void)cp; return DdeCreateStringHandleA(inst, wa7(s ? s : L"", a, sizeof a), CP_WINANSI); }
U DWORD WINAPI rexu_DdeQueryStringW(DWORD inst, HSZ hsz, LPWSTR out, DWORD cch, int cp)
{
    char a[256]; DWORD n;
    (void)cp;
    n = DdeQueryStringA(inst, hsz, a, sizeof a, CP_WINANSI);
    if (!out || !cch) return n;
    n = (DWORD)MultiByteToWideChar(CP_ACP, 0, a, (int)n, out, (int)cch - 1);
    out[n] = 0;
    return n;
}
U SHORT WINAPI rexu_VkKeyScanW(WCHAR c)
{ BYTE a = wc2a7(c); return a ? VkKeyScanA((CHAR)a) : (SHORT)-1; }
U int WINAPI rexu_StartDocW(HDC dc, const DOCINFOW *di)
{
    DOCINFOA a; char n[256], o[MAX_PATH], t[64];
    if (!di) return SP_ERROR;
    memset(&a, 0, sizeof a);
    a.cbSize = sizeof a;
    a.lpszDocName = di->lpszDocName ? wa7(di->lpszDocName, n, sizeof n) : NULL;
    a.lpszOutput = di->lpszOutput ? wa7(di->lpszOutput, o, sizeof o) : NULL;
    if (di->cbSize >= (int)sizeof(DOCINFOW)) {
        a.lpszDatatype = di->lpszDatatype ? wa7(di->lpszDatatype, t, sizeof t) : NULL;
        a.fwType = di->fwType;
    }
    return StartDocA(dc, &a);
}

/* ---- what Firefox 115 still met as a stub on Windows 95 (tools/stub9x.py) ---- */
typedef struct { LOGFONTW elfLogFont; WCHAR elfFullName[LF_FULLFACESIZE], elfStyle[LF_FACESIZE], elfScript[LF_FACESIZE]; } RX7_ELFEXW;
typedef struct { LOGFONTA elfLogFont; BYTE elfFullName[LF_FULLFACESIZE], elfStyle[LF_FACESIZE], elfScript[LF_FACESIZE]; } RX7_ELFEXA;
typedef struct { NEWTEXTMETRICW ntmTm; FONTSIGNATURE ntmFontSig; } RX7_NTMEXW;
typedef struct { NEWTEXTMETRICA ntmTm; FONTSIGNATURE ntmFontSig; } RX7_NTMEXA;
static int CALLBACK feex7(const LOGFONTA *lf, const TEXTMETRICA *tm, DWORD type, LPARAM p)
{
    RX7_FE *c = (RX7_FE *)p;
    RX7_ELFEXW e; RX7_NTMEXW n;
    const RX7_ELFEXA *ea = (const RX7_ELFEXA *)lf;
    memset(&e, 0, sizeof e); memset(&n, 0, sizeof n);
    lfa2w(lf, &e.elfLogFont);
    aw7((const char *)ea->elfFullName, e.elfFullName, LF_FULLFACESIZE);
    aw7((const char *)ea->elfStyle, e.elfStyle, LF_FACESIZE);
    aw7((const char *)ea->elfScript, e.elfScript, LF_FACESIZE);
    tma2w(tm, (TEXTMETRICW *)&n.ntmTm);
    if (type & TRUETYPE_FONTTYPE) {                 /* only TrueType fonts carry the longer metrics */
        const RX7_NTMEXA *na = (const RX7_NTMEXA *)tm;
        n.ntmTm.ntmFlags = na->ntmTm.ntmFlags; n.ntmTm.ntmSizeEM = na->ntmTm.ntmSizeEM;
        n.ntmTm.ntmCellHeight = na->ntmTm.ntmCellHeight; n.ntmTm.ntmAvgWidth = na->ntmTm.ntmAvgWidth;
        n.ntmFontSig = na->ntmFontSig;
    } else plain7(&e.elfLogFont, e.elfFullName, e.elfStyle, &n.ntmTm.ntmFlags);
    return c->fn(&e.elfLogFont, (const TEXTMETRICW *)&n, type, c->lp);
}
U int WINAPI rexu_EnumFontFamiliesExW(HDC dc, LPLOGFONTW lf, RX7_FEW fn, LPARAM lp, DWORD fl)
{
    typedef int (WINAPI *P)(HDC, LPLOGFONTA, FONTENUMPROCA, LPARAM, DWORD);
    P ex = (P)up7("GDI32.DLL", "EnumFontFamiliesExA");
    LOGFONTA a; RX7_FE c;
    c.fn = fn; c.lp = lp;
    memset(&a, 0, sizeof a); a.lfCharSet = DEFAULT_CHARSET;
    if (lf) lfw2a(lf, &a);
    if (ex) return ex(dc, &a, (FONTENUMPROCA)feex7, (LPARAM)&c, fl);
    return EnumFontFamiliesA(dc, a.lfFaceName[0] ? a.lfFaceName : NULL, (FONTENUMPROCA)feex7, (LPARAM)&c);
}
U HDC WINAPI rexu_CreateICW(LPCWSTR drv, LPCWSTR dev, LPCWSTR port, const DEVMODEW *dm)
{
    char a[MAX_PATH], b[MAX_PATH], c[MAX_PATH]; DEVMODEA d;
    wa7(drv, a, sizeof a); wa7(dev, b, sizeof b);
    if (((drv && !_strnicmp(a, "\\\\.\\DISPLAY", 11)) || (dev && !_strnicmp(b, "\\\\.\\DISPLAY", 11))) &&
        !GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetMonitorInfoA"))
        return CreateICA("DISPLAY", NULL, NULL, NULL);
    return CreateICA(drv ? a : NULL, dev ? b : NULL, wa7(port, c, sizeof c), dm7(dm, &d));
}
U BOOL WINAPI rexu_EnumDisplaySettingsW(LPCWSTR dev, DWORD mode, DEVMODEW *w)
{
    typedef BOOL (WINAPI *P)(LPCSTR, DWORD, DEVMODEA *);
    P f = (P)up7("USER32.DLL", "EnumDisplaySettingsA");
    char d[64]; DEVMODEA a;
    if (!f || !w) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    memset(&a, 0, sizeof a); a.dmSize = sizeof a;
    if (!f(wa7(dev, d, sizeof d), mode, &a)) return FALSE;
    aw7((const char *)a.dmDeviceName, w->dmDeviceName, CCHDEVICENAME);
    memcpy(&w->dmSpecVersion, &a.dmSpecVersion, offsetof(DEVMODEA, dmFormName) - offsetof(DEVMODEA, dmSpecVersion));
    aw7((const char *)a.dmFormName, w->dmFormName, CCHFORMNAME);
    memcpy(&w->dmLogPixels, &a.dmLogPixels, offsetof(DEVMODEA, dmDisplayFrequency) + sizeof a.dmDisplayFrequency - offsetof(DEVMODEA, dmLogPixels));
    w->dmSize = (WORD)(offsetof(DEVMODEW, dmDisplayFrequency) + sizeof w->dmDisplayFrequency); w->dmDriverExtra = 0;
    return TRUE;
}
U BOOL WINAPI rexu_GetKeyboardLayoutNameW(LPWSTR out)
{
    char a[KL_NAMELENGTH];
    if (!out || !GetKeyboardLayoutNameA(a)) return FALSE;
    aw7(a, out, KL_NAMELENGTH);
    return TRUE;
}
U UINT WINAPI rexu_MapVirtualKeyExW(UINT code, UINT type, HKL kl)
{
    typedef UINT (WINAPI *P)(UINT, UINT, HKL);
    P f = (P)up7("USER32.DLL", "MapVirtualKeyExA");
    return f ? f(code, type, kl) : MapVirtualKeyA(code, type);
}

/* ---- version resources, read from the file (VERSION.DLL of 9x has the *W functions as stubs) ----
 * The version resource of a 32-bit program is Unicode already: GetFileVersionInfoW hands out
 * the resource as it is and VerQueryValueW walks it. */
static const BYTE *vres7(const BYTE *b, DWORD size, DWORD *len)
{
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)b; const IMAGE_NT_HEADERS32 *nt; const IMAGE_SECTION_HEADER *sec;
    DWORD rva, i, n, off = 0, level; const BYTE *res;
    if (size < sizeof *dos || dos->e_magic != IMAGE_DOS_SIGNATURE || (DWORD)dos->e_lfanew + sizeof *nt > size) return NULL;
    nt = (const IMAGE_NT_HEADERS32 *)(b + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_I386 && nt->OptionalHeader.Magic != 0x10b) return NULL;
    rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress;
    sec = (const IMAGE_SECTION_HEADER *)((const BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader);
    n = nt->FileHeader.NumberOfSections;
#define RVA7(r, o) { DWORD q; (o) = 0; for (q = 0; q < n; q++) if ((r) >= sec[q].VirtualAddress && (r) < sec[q].VirtualAddress + sec[q].SizeOfRawData) \
                         (o) = (r) - sec[q].VirtualAddress + sec[q].PointerToRawData; }
    if (!rva) return NULL;
    RVA7(rva, off);
    if (!off || off >= size) return NULL;
    res = b + off; off = 0;
    for (level = 0; level < 3; level++) {           /* type 16, then the first name, then the first language */
        const IMAGE_RESOURCE_DIRECTORY *d = (const IMAGE_RESOURCE_DIRECTORY *)(res + off);
        const IMAGE_RESOURCE_DIRECTORY_ENTRY *e = (const IMAGE_RESOURCE_DIRECTORY_ENTRY *)(d + 1);
        DWORD cnt = (DWORD)d->NumberOfNamedEntries + d->NumberOfIdEntries, hit = cnt;
        if ((const BYTE *)(e + cnt) > b + size) return NULL;
        if (level == 0) { for (i = 0; i < cnt; i++) if (!(e[i].Name & 0x80000000UL) && e[i].Name == 16) hit = i; }
        else if (cnt) hit = 0;
        if (hit == cnt) return NULL;
        off = e[hit].OffsetToData;
        if (level < 2) { if (!(off & 0x80000000UL)) return NULL; off &= 0x7FFFFFFFUL; }
    }
    {
        const IMAGE_RESOURCE_DATA_ENTRY *de = (const IMAGE_RESOURCE_DATA_ENTRY *)(res + off); DWORD fo;
        if ((const BYTE *)(de + 1) > b + size) return NULL;
        RVA7(de->OffsetToData, fo);
        if (!fo || fo + de->Size > size) return NULL;
        *len = de->Size;
        return b + fo;
    }
#undef RVA7
}
/* the version resource of a file: its length; copied to out when given */
static DWORD vfile7(LPCWSTR file, void *out, DWORD cap)
{
    char a[MAX_PATH], full[MAX_PATH], *part; HANDLE f, m; const BYTE *b; DWORD size, len = 0; const BYTE *v;
    if (!file || !wa7(file, a, sizeof a)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (!SearchPathA(NULL, a, NULL, sizeof full, full, &part)) lstrcpyA(full, a);
    f = CreateFileA(full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    size = GetFileSize(f, NULL);
    m = CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL);
    b = m ? (const BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL;
    v = b ? vres7(b, size, &len) : NULL;
    if (v && out) memcpy(out, v, len < cap ? len : cap);
    if (!v) len = 0;
    if (b) UnmapViewOfFile(b);
    if (m) CloseHandle(m);
    CloseHandle(f);
    if (!len) SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
    return len;
}
U DWORD WINAPI rexu_GetFileVersionInfoSizeW(LPCWSTR file, LPDWORD handle)
{
    if (handle) *handle = 0;
    return vfile7(file, NULL, 0);
}
U BOOL WINAPI rexu_GetFileVersionInfoW(LPCWSTR file, DWORD handle, DWORD len, LPVOID data)
{
    DWORD n;
    (void)handle;
    if (!data || !len) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(data, 0, len);
    n = vfile7(file, data, len);
    if (!n) return FALSE;
    if (n > len) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    return TRUE;
}
static int keq7(const WCHAR *a, const WCHAR *b, int n)      /* a block's key against n characters of the path */
{
    int i;
    for (i = 0; i < n; i++) {
        WCHAR x = a[i], y = b[i];
        if (x >= L'a' && x <= L'z') x -= 32;
        if (y >= L'a' && y <= L'z') y -= 32;
        if (x != y || !x) return 0;
    }
    return a[n] == 0;
}
U BOOL WINAPI rexu_VerQueryValueW(LPCVOID block, LPCWSTR sub, LPVOID *out, PUINT len)
{
    const BYTE *node = (const BYTE *)block; const WCHAR *p = sub;
    if (out) *out = NULL;
    if (len) *len = 0;
    if (!block || !sub) return FALSE;
    for (;;) {
        const WORD *h = (const WORD *)node; const WCHAR *key = (const WCHAR *)(h + 3);
        const BYTE *val, *kid, *end = node + h[0]; int kl = wl7(key), n;
        if (h[0] < 6) return FALSE;
        val = node + (((const BYTE *)(key + kl + 1) - node + 3) & ~3);
        while (*p == L'\\') p++;
        if (!*p) {                                   /* this is the block asked for */
            if (out) *out = h[1] ? (LPVOID)val : (LPVOID)(key + kl);     /* no value: an empty string */
            if (len) *len = h[1];
            return TRUE;
        }
        for (n = 0; p[n] && p[n] != L'\\'; n++) ;
        kid = val + (h[2] ? (DWORD)h[1] * 2 : h[1]);
        kid = node + ((kid - node + 3) & ~3);
        node = NULL;
        while (kid + 6 <= end) {
            const WORD *kh = (const WORD *)kid;
            if (kh[0] < 6) break;
            if (keq7((const WCHAR *)(kh + 3), p, n)) { node = kid; break; }
            kid += (kh[0] + 3) & ~3;
        }
        if (!node) { SetLastError(ERROR_RESOURCE_TYPE_NOT_FOUND); return FALSE; }
        p += n;
    }
}
