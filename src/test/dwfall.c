/*
 * dwfall.c - which font DirectWrite's own fallback gives for a character
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The arrow in Chrome's address bar (U+21E5) was an empty box: the table of
 * Wine's dwrite names the Noto fonts alone.  Run it through REXLDR.
 */
#define INITGUID
#include <windows.h>
#include <stdio.h>
typedef HRESULT (WINAPI *PCREATE)(int, const GUID *, void **);
static const GUID F2 = { 0x0439FC60L, 0xCA44, 0x4994, { 0x8D, 0xEE, 0x3A, 0x9A, 0xF7, 0xB7, 0x32, 0xEC } };
static WCHAR g_t[4]; static const WCHAR *g_loc = L"en-us"; static int bad;
static HRESULT WINAPI qi(void *t, const GUID *i, void **o) { (void)i; *o = t; return S_OK; }
static ULONG WINAPI ar(void *t) { (void)t; return 1; }
static HRESULT WINAPI at(void *t, UINT p, const WCHAR **s, UINT *n) { UINT l = lstrlenW(g_t); (void)t; if (p >= l) { *s = NULL; *n = 0; } else { *s = g_t + p; *n = l - p; } return S_OK; }
static HRESULT WINAPI before(void *t, UINT p, const WCHAR **s, UINT *n) { (void)t; *s = p ? g_t : NULL; *n = p; return S_OK; }
static int WINAPI dir(void *t) { (void)t; return 0; }
static HRESULT WINAPI loc(void *t, UINT p, UINT *n, const WCHAR **s) { (void)t; *n = lstrlenW(g_t) - p; *s = g_loc; return S_OK; }
static HRESULT WINAPI num(void *t, UINT p, UINT *n, void **s) { (void)t; *n = lstrlenW(g_t) - p; *s = NULL; return S_OK; }
static void *const vt[] = { (void *)qi, (void *)ar, (void *)ar, (void *)at, (void *)before, (void *)dir, (void *)loc, (void *)num };
static const void *g_src = vt;
#define V(o, i, T) ((T)(*(void ***)(o))[i])
static void one(void *fb, unsigned long ch, const WCHAR *l, const char *what)
{
    UINT n = 0; void *f = NULL, *fam, *names; float sc = 0; HRESULT hr; WCHAR w[64]; char a[64] = "-"; BOOL has = FALSE;
    memset(g_t, 0, sizeof g_t); g_loc = l;
    if (ch > 0xFFFF) { g_t[0] = (WCHAR)(0xD7C0 + (ch >> 10)); g_t[1] = (WCHAR)(0xDC00 | (ch & 0x3FF)); } else g_t[0] = (WCHAR)ch;
    hr = V(fb, 3, HRESULT (WINAPI *)(void *, void *, UINT, UINT, void *, const WCHAR *, int, int, int, UINT *, void **, float *))(fb, (void *)&g_src, 0, lstrlenW(g_t), NULL, L"Arial", 400, 0, 5, &n, &f, &sc);
    if (f) {
        V(f, 12, HRESULT (WINAPI *)(void *, UINT, BOOL *))(f, ch, &has);
        if (!V(f, 3, HRESULT (WINAPI *)(void *, void **))(f, &fam)) {
            if (!V(fam, 6, HRESULT (WINAPI *)(void *, void **))(fam, &names)) { w[0] = 0; V(names, 8, HRESULT (WINAPI *)(void *, UINT, WCHAR *, UINT))(names, 0, w, 64); WideCharToMultiByte(CP_ACP, 0, w, -1, a, 64, NULL, NULL); V(names, 2, ULONG (WINAPI *)(void *))(names); }
            V(fam, 2, ULONG (WINAPI *)(void *))(fam);
        }
        V(f, 2, ULONG (WINAPI *)(void *))(f);
    }
    if (hr || !f || !has || n != (UINT)lstrlenW(g_t)) bad++;
    printf("  U+%04lX %-24s %08lx  %u of %d  %-26s %s\n", ch, what, hr, n, lstrlenW(g_t), a, hr || !f || !has ? "NO FONT" : "right");
}
int main(void)
{
    HMODULE m = LoadLibraryA("dwrite.dll"); PCREATE c = m ? (PCREATE)GetProcAddress(m, "DWriteCreateFactory") : NULL; void *f = NULL, *fb = NULL; HRESULT hr = c ? c(0, &F2, &f) : E_FAIL;
    if (!hr) hr = V(f, 26, HRESULT (WINAPI *)(void *, void **))(f, &fb);
    if (hr || !fb) { printf("no font fallback: %08lx\n", hr); return 1; }
    one(fb, 'A', L"en-us", "letter"); one(fb, 0x21E5, L"en-us", "arrow to a bar (Tab)"); one(fb, 0x2190, L"en-us", "arrow"); one(fb, 0x2318, L"en-us", "technical"); one(fb, 0x2713, L"en-us", "check mark"); one(fb, 0x25B6, L"en-us", "triangle");
    one(fb, 0x2211, L"en-us", "sum"); one(fb, 0x05D0, L"he", "Hebrew"); one(fb, 0x0639, L"ar", "Arabic"); one(fb, 0x0416, L"ru", "Cyrillic"); one(fb, 0x4E2D, L"zh-Hans", "Chinese"); one(fb, 0x3042, L"ja", "Japanese"); one(fb, 0xAC00, L"ko", "Korean"); one(fb, 0x1D11E, L"en-us", "music (surrogates)");
    printf("%d wrong\n", bad); return bad;
}
