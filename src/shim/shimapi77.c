/*
 * shimapi77.c - RetroExtender shim, batch 77: pictures (IPicture) whose
 *               bitmap is a DIB section, as programs written for Windows XP
 *               and later expect
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * OleLoadPicture and OleLoadPicturePath of OLE Automation load a bitmap as a
 * DIB section from Windows XP on: GetObject then gives the address of its
 * pixels (BITMAP.bmBits), and programs use that address.  The OLE of Windows
 * NT 3.51 (and of the systems up to 2000) makes a device-dependent bitmap,
 * which has no such address - bmBits is NULL.  Mozilla's installer scales
 * its wizard images this way (OleLoadPicturePath, IPicture::get_Handle,
 * GetObject, StretchDIBits with bmBits): on NT 3.51 StretchDIBits copied from
 * address 0 and the installer vanished (measured with the debugger:
 * ntdll!memmove called from GDI32!StretchDIBits).
 *
 * REXSHIM calls the system's function and, when the picture is a bitmap
 * without pixel address, gives the program a picture object that holds a DIB
 * section copy of it: get_Handle returns the copy, every other method goes to
 * the system's object.  A picture that is fine already is returned as it is.
 * Where the system has no OLE Automation (Windows NT 3.1) the functions fail
 * as before (E_NOTIMPL).
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "../common/rexlegacy.h"
#include "../common/rexdibh.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

typedef HRESULT (WINAPI *P_OLPP)(LPCOLESTR, LPUNKNOWN, DWORD, COLORREF, REFIID, LPVOID *);
typedef HRESULT (WINAPI *P_OLP)(LPVOID, LONG, BOOL, REFIID, LPVOID *);
typedef HRESULT (WINAPI *P_ANY)(void *, ...);

static const GUID IID_IPicture77 = { 0x7BF80980, 0xBF32, 0x101A, { 0x8B, 0xBB, 0x00, 0xAA, 0x00, 0x30, 0x0C, 0xAB } };
static const GUID IID_IUnknown77 = { 0x00000000, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

typedef struct PIC77 {
    void **vtbl;
    LONG ref;
    void **inner;               /* the system's IPicture */
    HBITMAP dib;                /* the DIB section copy */
} PIC77;

#define INNER(p, i) ((P_ANY)((*(void ***)(p)->inner)[i]))

static HRESULT WINAPI qi77(PIC77 *p, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (!memcmp(iid, &IID_IPicture77, sizeof(GUID)) || !memcmp(iid, &IID_IUnknown77, sizeof(GUID))) {
        *out = p; rexl_add((long volatile *)&p->ref, 1); return S_OK;
    }
    return ((HRESULT (WINAPI *)(void *, REFIID, void **))(*(void ***)p->inner)[0])(p->inner, iid, out);
}
static ULONG WINAPI addref77(PIC77 *p) { return (ULONG)rexl_add((long volatile *)&p->ref, 1); }
static ULONG WINAPI release77(PIC77 *p)
{
    LONG r = rexl_add((long volatile *)&p->ref, -1);   /* (not InterlockedDecrement: NT 3.x and 95 return only its sign) */
    if (r > 0) return (ULONG)r;
    ((ULONG (WINAPI *)(void *))(*(void ***)p->inner)[2])(p->inner);
    if (p->dib) DeleteObject(p->dib);
    HeapFree(GetProcessHeap(), 0, p);
    return 0;
}
static HRESULT WINAPI handle77(PIC77 *p, DWORD *h) { if (!h) return E_POINTER; *h = (DWORD)(ULONG_PTR)p->dib; return S_OK; }
/* the methods the copy does not change: to the system's object, same arguments */
static HRESULT WINAPI m4(PIC77 *p, void *a)  { return ((HRESULT (WINAPI *)(void *, void *))(*(void ***)p->inner)[4])(p->inner, a); }
static HRESULT WINAPI m5(PIC77 *p, void *a)  { return ((HRESULT (WINAPI *)(void *, void *))(*(void ***)p->inner)[5])(p->inner, a); }
static HRESULT WINAPI m6(PIC77 *p, void *a)  { return ((HRESULT (WINAPI *)(void *, void *))(*(void ***)p->inner)[6])(p->inner, a); }
static HRESULT WINAPI m7(PIC77 *p, void *a)  { return ((HRESULT (WINAPI *)(void *, void *))(*(void ***)p->inner)[7])(p->inner, a); }
static HRESULT WINAPI m8(PIC77 *p, HDC dc, LONG x, LONG y, LONG cx, LONG cy, LONG xs, LONG ys, LONG cxs, LONG cys, const RECT *b)
{ return ((HRESULT (WINAPI *)(void *, HDC, LONG, LONG, LONG, LONG, LONG, LONG, LONG, LONG, const RECT *))(*(void ***)p->inner)[8])(p->inner, dc, x, y, cx, cy, xs, ys, cxs, cys, b); }
static HRESULT WINAPI m9(PIC77 *p, void *a)  { return ((HRESULT (WINAPI *)(void *, void *))(*(void ***)p->inner)[9])(p->inner, a); }
static HRESULT WINAPI m10(PIC77 *p, void *a) { return ((HRESULT (WINAPI *)(void *, void *))(*(void ***)p->inner)[10])(p->inner, a); }
static HRESULT WINAPI m11(PIC77 *p, void *a, void *b, void *c) { return ((HRESULT (WINAPI *)(void *, void *, void *, void *))(*(void ***)p->inner)[11])(p->inner, a, b, c); }
static HRESULT WINAPI m12(PIC77 *p, void *a) { return ((HRESULT (WINAPI *)(void *, void *))(*(void ***)p->inner)[12])(p->inner, a); }
static HRESULT WINAPI m13(PIC77 *p, void *a) { return ((HRESULT (WINAPI *)(void *, void *))(*(void ***)p->inner)[13])(p->inner, a); }
static HRESULT WINAPI m14(PIC77 *p)          { return ((HRESULT (WINAPI *)(void *))(*(void ***)p->inner)[14])(p->inner); }
static HRESULT WINAPI m15(PIC77 *p, void *a, void *b, void *c) { return ((HRESULT (WINAPI *)(void *, void *, void *, void *))(*(void ***)p->inner)[15])(p->inner, a, b, c); }
static HRESULT WINAPI m16(PIC77 *p, void *a) { return ((HRESULT (WINAPI *)(void *, void *))(*(void ***)p->inner)[16])(p->inner, a); }

static void *g_vtbl77[17] = {
    (void *)qi77, (void *)addref77, (void *)release77, (void *)handle77, (void *)m4, (void *)m5, (void *)m6,
    (void *)m7, (void *)m8, (void *)m9, (void *)m10, (void *)m11, (void *)m12, (void *)m13, (void *)m14,
    (void *)m15, (void *)m16
};

/* Is the memory of this section stored from the top?  The OLEAUT32 of RetroExtender's runtime (Windows 95 RTM, NT 3.x)
 * makes its pictures so; Windows' own are stored from the bottom, and a program that draws the memory with the header of
 * GetObject / GetDIBits takes that for granted: Mozilla's wizard pictures stood on their heads on 95.  Looked at, not taken
 * from the header: the first byte is changed for a moment, and the pixel at the top left shows it or not. */
static int fromtop77(HBITMAP h, const BITMAP *bm)
{
    HDC dc; HGDIOBJ old; COLORREF a, b; BYTE *p = (BYTE *)bm->bmBits; int r = 0;
    if (bm->bmHeight < 2 || IsBadWritePtr(p, 1) || (dc = CreateCompatibleDC(NULL)) == NULL) return 0;
    if ((old = SelectObject(dc, h)) != NULL) {
        a = GetPixel(dc, 0, 0); *p ^= 0xFF; GdiFlush(); b = GetPixel(dc, 0, 0); *p ^= 0xFF; GdiFlush();
        r = a != b; SelectObject(dc, old);
    }
    DeleteDC(dc);
    return r;
}
/* a DIB section with the pixels of a device-dependent bitmap, or of a section stored from the top; NULL when the
 * bitmap has its pixel address already or is no bitmap */
static HBITMAP dib77(HBITMAP h)
{
    typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
    P_CDS cds = (P_CDS)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection");   /* (not imported: NT 3.1 has none) */
    BITMAP bm; BITMAPINFO bi; HDC dc; void *bits = NULL; HBITMAP d;
    if (!cds || !h || GetObjectA(h, sizeof bm, &bm) != sizeof bm || bm.bmWidth <= 0 || bm.bmHeight <= 0 || (bm.bmBits && !fromtop77(h, &bm))) return NULL;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = bm.bmWidth; bi.bmiHeader.biHeight = bm.bmHeight;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    dc = GetDC(NULL);
    d = cds(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (d && bits && !GetDIBits(dc, h, 0, (UINT)bm.bmHeight, bits, &bi, DIB_RGB_COLORS)) { DeleteObject(d); d = NULL; }
    ReleaseDC(NULL, dc);
    return d;
}
/* the picture the program gets: the system's, or the wrapper around it */
static HRESULT wrap77(HRESULT hr, REFIID iid, void **out)
{
    void **pic; DWORD h = 0, ty = 0; HBITMAP d; PIC77 *w;
    if (hr < 0 || !out || !*out) return hr;
    if (memcmp(iid, &IID_IPicture77, sizeof(GUID)) && memcmp(iid, &IID_IUnknown77, sizeof(GUID))) return hr;
    pic = (void **)*out;
    /* IUnknown asked for: the IPicture of the same object */
    if (memcmp(iid, &IID_IPicture77, sizeof(GUID))) {
        void **ip = NULL;
        if (((HRESULT (WINAPI *)(void *, REFIID, void **))(*(void ***)pic)[0])(pic, &IID_IPicture77, (void **)&ip) < 0 || !ip) return hr;
        ((ULONG (WINAPI *)(void *))(*(void ***)ip)[2])(ip);     /* (the reference *out holds keeps it) */
        pic = ip;
    }
    if (((HRESULT (WINAPI *)(void *, DWORD *))(*(void ***)pic)[5])(pic, &ty) < 0 || ty != 1 /* PICTYPE_BITMAP */) return hr;
    if (((HRESULT (WINAPI *)(void *, DWORD *))(*(void ***)pic)[3])(pic, &h) < 0) return hr;
    d = dib77((HBITMAP)(ULONG_PTR)h);
    if (!d) return hr;
    w = (PIC77 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *w);
    if (!w) { DeleteObject(d); return hr; }
    if (pic != (void **)*out) {      /* hold the IPicture, let go of the IUnknown */
        ((ULONG (WINAPI *)(void *))(*(void ***)pic)[1])(pic);
        ((ULONG (WINAPI *)(void *))(*(void ***)*out)[2])(*out);
    }
    w->vtbl = g_vtbl77; w->ref = 1; w->inner = pic; w->dib = d;
    *out = w;
    return hr;
}

static FARPROC host77(const char *fn)
{
    HMODULE m = GetModuleHandleA("OLEAUT32.DLL");
    if (!m) m = LoadLibraryA("OLEAUT32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}

/* Bitmap files with the longer headers of Windows 95 and 98 (108 and 124
 * bytes, what picture editors write today): an OLE Automation whose GDI knows
 * the first header only refuses them.  Measured on NT 3.51 with OLEAUT32
 * 2.40: the picture of Liberica Java's set-up (493 x 313, 32 bits, 124 bytes
 * with masks) - the first page came white.  The same file with the header of
 * 40 bytes goes to the system instead. */
typedef HRESULT (WINAPI *P_READ77)(void *, void *, ULONG, ULONG *); typedef HRESULT (WINAPI *P_SEEK77)(void *, LARGE_INTEGER, DWORD, ULARGE_INTEGER *); typedef ULONG (WINAPI *P_REL77)(void *);
#define VT77(o, i) ((*(void ***)(o))[i])
#define READ77(o) ((P_READ77)VT77(o, 3))
#define SEEK77(o) ((P_SEEK77)VT77(o, 5))
static BYTE *short77(const BYTE *d, DWORD n, DWORD *nout)       /* the whole file -> the same with a short header, or NULL */
{
    DWORD hs, off, comp, mask[3], pal, bits, used, m = 0; WORD bc; BYTE *o; int plain;
    if (n < 14 + 108 || d[0] != 'B' || d[1] != 'M') return NULL;
    memcpy(&off, d + 10, 4); memcpy(&hs, d + 14, 4);
    if (hs <= 40 || hs > 4096 || 14 + hs > n || off < 14 + hs || off >= n) return NULL;
    memcpy(&bc, d + 28, 2); memcpy(&comp, d + 30, 4); memcpy(&used, d + 46, 4);
    memcpy(mask, d + 54, 12);                                      /* (inside these headers, behind the first 40 bytes) */
    plain = comp == 3 && ((bc == 32 && mask[0] == 0xFF0000UL && mask[1] == 0xFF00 && mask[2] == 0xFF) || (bc == 16 && mask[0] == 0x7C00 && mask[1] == 0x3E0 && mask[2] == 0x1F));
    if (comp == 3 && !plain) m = 12;
    pal = bc <= 8 ? (used && used <= 256 ? used : 1UL << bc) * 4 : 0;
    if (14 + hs + pal > n || 14 + hs + pal > off) return NULL;
    bits = n - off; *nout = 54 + m + pal + bits;
    o = (BYTE *)GlobalAlloc(GMEM_MOVEABLE, *nout); if (!o) return NULL;
    { BYTE *p = (BYTE *)GlobalLock((HGLOBAL)o); DWORD v;
      memcpy(p, d, 54); memcpy(p + 2, nout, 4); v = 54 + m + pal; memcpy(p + 10, &v, 4); v = 40; memcpy(p + 14, &v, 4);
      if (plain) { v = 0; memcpy(p + 30, &v, 4); }
      if (m) memcpy(p + 54, mask, 12);
      if (pal) memcpy(p + 54 + m, d + 14 + hs, pal);
      memcpy(p + 54 + m + pal, d + off, bits); GlobalUnlock((HGLOBAL)o); }
    return o;
}
static HRESULT mem77(BYTE *g, DWORD n, BOOL run, REFIID iid, LPVOID *out)     /* g: movable memory, taken over */
{
    typedef HRESULT (WINAPI *CS)(HGLOBAL, BOOL, void **); HMODULE m = LoadLibraryA("OLE32.DLL"); CS cs = m ? (CS)GetProcAddress(m, "CreateStreamOnHGlobal") : NULL; void *st = NULL; HRESULT hr; P_OLP f = (P_OLP)host77("OleLoadPicture");
    if (!cs || !f || cs((HGLOBAL)g, TRUE, &st) < 0 || !st) { GlobalFree((HGLOBAL)g); return E_FAIL; }
    hr = f(st, (LONG)n, run, iid, out);
    ((P_REL77)VT77(st, 2))(st);
    return hr;
}
static int again77(void *st, LONG size, BOOL run, REFIID iid, LPVOID *out, HRESULT *hr)       /* a stream: 1 = it was such a file, *hr the answer; else it stands where it stood */
{
    BYTE h[18], *d, *g; DWORD got = 0, hs, n, cap, k; LARGE_INTEGER mv; ULARGE_INTEGER at;
    if (!st || !rexl_short_headers()) return 0;
    mv.QuadPart = 0;
    if (SEEK77(st)(st, mv, 1 /* STREAM_SEEK_CUR */, &at) < 0) return 0;
    if (READ77(st)(st, h, (ULONG)sizeof h, &got) < 0) got = 0;
    memcpy(&hs, h + 14, 4);
    if (got == sizeof h && h[0] == 'B' && h[1] == 'M' && hs > 40) {
        cap = size > (LONG)sizeof h ? (DWORD)size : 65536; n = sizeof h;
        d = (BYTE *)HeapAlloc(GetProcessHeap(), 0, cap);
        if (d) {
            memcpy(d, h, sizeof h);
            for (;;) {
                if (n == cap) { BYTE *x; if (size > 0 || cap > 0x8000000UL || (x = (BYTE *)HeapReAlloc(GetProcessHeap(), 0, d, cap * 2)) == NULL) break; d = x; cap *= 2; }
                k = 0; if (READ77(st)(st, d + n, cap - n, &k) < 0 || !k) break;
                n += k;
            }
            g = short77(d, n, &k); HeapFree(GetProcessHeap(), 0, d);
            if (g) { *hr = mem77(g, k, run, iid, out); if (*hr >= 0) { rexsh_trace("OleLoadPicture: a bitmap with a long header", NULL, hs, k); return 1; } }
        }
    }
    mv.QuadPart = (LONGLONG)at.QuadPart;
    SEEK77(st)(st, mv, 0 /* STREAM_SEEK_SET */, NULL);
    return 0;
}
static int file77(LPCOLESTR path, REFIID iid, LPVOID *out, HRESULT *hr)       /* ... and a file */
{
    WCHAR f[MAX_PATH], *x; HANDLE h; DWORD n, k, hs; BYTE *d, *g = NULL; HANDLE WINAPI rex_CreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    if (!path || !rexl_short_headers()) return 0;
    if (!SearchPathW(NULL, path, NULL, MAX_PATH, f, &x)) return 0;
    h = rex_CreateFileW(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(h, NULL); d = n > 54 && n < 0x8000000UL ? (BYTE *)HeapAlloc(GetProcessHeap(), 0, n) : NULL;
    if (d && ReadFile(h, d, n, &k, NULL) && k == n) { memcpy(&hs, d + 14, 4); if (d[0] == 'B' && d[1] == 'M' && hs > 40) g = short77(d, n, &k); }
    CloseHandle(h); if (d) HeapFree(GetProcessHeap(), 0, d);
    if (!g) return 0;
    *hr = mem77(g, k, FALSE, iid, out);
    return *hr >= 0;
}

/* A file of this computer, whatever kind of picture it holds, read here and given to OleLoadPicture.  OLE
 * Automation of NT 4.0 answers E_ABORT for one (it asks URLMON, which is Internet Explorer's), that of
 * Windows 95 has no OleLoadPicturePath. */
static int plain77(LPCOLESTR path, REFIID iid, LPVOID *out, HRESULT *hr)
{
    WCHAR u[MAX_PATH], f[MAX_PATH], *x; HANDLE h; HGLOBAL g; DWORD n, k; BYTE *d; int i; HANDLE WINAPI rex_CreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    static const char pre[] = "file:///";
    if (!path) return 0;
    for (i = 0; pre[i] && (path[i] | (i < 4 ? 32 : 0)) == pre[i]; i++) ;
    if (!pre[i]) {
        for (path += i, i = 0; path[i] && i < MAX_PATH - 1; i++) { if (path[i] == '%') return 0; u[i] = (WCHAR)(path[i] == '/' ? '\\' : path[i]); }
        if (path[i]) return 0;
        u[i] = 0; path = u;
    }
    if (!SearchPathW(NULL, path, NULL, MAX_PATH, f, &x)) return 0;
    h = rex_CreateFileW(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(h, NULL); g = n && n < 0x8000000UL ? GlobalAlloc(GMEM_MOVEABLE, n) : NULL; d = g ? (BYTE *)GlobalLock(g) : NULL; i = 0;
    if (d) { i = ReadFile(h, d, n, &k, NULL) && k == n; GlobalUnlock(g); }
    CloseHandle(h);
    if (i) { *hr = mem77((BYTE *)g, n, FALSE, iid, out); i = *hr >= 0; }        /* it takes the memory over */
    else if (g) GlobalFree(g);
    if (i) rexsh_trace("OleLoadPicturePath: the file read here", NULL, n, 0);
    return i;
}

REXAPI HRESULT WINAPI rex_OleLoadPicturePath(LPOLESTR path, LPUNKNOWN unk, DWORD res, COLORREF clr, REFIID iid, LPVOID *out)
{
    P_OLPP f = (P_OLPP)host77("OleLoadPicturePath"); HRESULT hr, r2;
    if (out) *out = NULL;
    if (file77(path, iid, out, &hr)) return wrap77(hr, iid, out);
    if (out) *out = NULL;
    hr = f ? f(path, unk, res, clr, iid, out) : E_NOTIMPL;
    if (hr < 0 && out && hr != E_OUTOFMEMORY && hr != E_NOINTERFACE) {
        *out = NULL;
        if (plain77(path, iid, out, &r2)) hr = r2; else *out = NULL;
    }
    return wrap77(hr, iid, out);
}
REXAPI HRESULT WINAPI rex_OleLoadPicture(LPVOID stream, LONG size, BOOL runmode, REFIID iid, LPVOID *out)
{
    P_OLP f = (P_OLP)host77("OleLoadPicture");
    if (out) *out = NULL;
    if (!f) return E_NOTIMPL;
    { HRESULT hr; if (again77(stream, size, runmode, iid, out, &hr)) return wrap77(hr, iid, out); if (out) *out = NULL; }
    return wrap77(f(stream, size, runmode, iid, out), iid, out);
}

/* the system's functions make device-dependent bitmaps up to Windows 2000 */
int rexsh_pic_override(const char *name)
{
    DWORD v = GetVersion();
    if (rexl_ncmp(name, "OleLoadPicturePath") && rexl_ncmp(name, "OleLoadPicture")) return 0;
    return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) == 0);
}
