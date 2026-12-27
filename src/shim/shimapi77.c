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

/* a DIB section with the pixels of a device-dependent bitmap; NULL when the
 * bitmap has its pixel address already or is no bitmap */
static HBITMAP dib77(HBITMAP h)
{
    typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
    P_CDS cds = (P_CDS)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection");   /* (not imported: NT 3.1 has none) */
    BITMAP bm; BITMAPINFO bi; HDC dc; void *bits = NULL; HBITMAP d;
    if (!cds || !h || GetObjectA(h, sizeof bm, &bm) != sizeof bm || bm.bmBits || bm.bmWidth <= 0 || bm.bmHeight <= 0) return NULL;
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

REXAPI HRESULT WINAPI rex_OleLoadPicturePath(LPOLESTR path, LPUNKNOWN unk, DWORD res, COLORREF clr, REFIID iid, LPVOID *out)
{
    P_OLPP f = (P_OLPP)host77("OleLoadPicturePath");
    if (out) *out = NULL;
    if (!f) return E_NOTIMPL;
    return wrap77(f(path, unk, res, clr, iid, out), iid, out);
}
REXAPI HRESULT WINAPI rex_OleLoadPicture(LPVOID stream, LONG size, BOOL runmode, REFIID iid, LPVOID *out)
{
    P_OLP f = (P_OLP)host77("OleLoadPicture");
    if (out) *out = NULL;
    if (!f) return E_NOTIMPL;
    return wrap77(f(stream, size, runmode, iid, out), iid, out);
}

/* the system's functions make device-dependent bitmaps up to Windows 2000 */
int rexsh_pic_override(const char *name)
{
    DWORD v = GetVersion();
    if (rexl_ncmp(name, "OleLoadPicturePath") && rexl_ncmp(name, "OleLoadPicture")) return 0;
    return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) == 0);
}
