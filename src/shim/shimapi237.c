/*
 * shimapi237.c - RetroExtender shim, batch 237: the screen as Windows 7 describes it, the shell's stock icons, the newer print dialog
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   user32    GetDisplayConfigBufferSizes QueryDisplayConfig DisplayConfigGetDeviceInfo
 *             DisplayConfigSetDeviceInfo SetDisplayConfig
 *   shell32   SHGetStockIconInfo
 *   comdlg32  PrintDlgExA PrintDlgExW
 */
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define U237(P, n) P f = (P)rexl_proc("USER32.DLL", n)

/* ======================================================================== */
/*  The screen                                                              */
/* ======================================================================== */
/* One adapter, one screen on it, that is all the systems before Windows 98 and
 * 2000 know (and their drivers tell no more): one path from the desktop to the
 * screen and the two modes it stands between.  What nobody can tell - the
 * plug, the name in the monitor - is marked as unknown. */
typedef struct { UINT32 a, b; } R237;                                                 /* DISPLAYCONFIG_RATIONAL, _2DREGION, LUID */
typedef struct {
    R237 sad; UINT32 sid, smode, sflags;                                              /* source: the desktop */
    R237 tad; UINT32 tid, tmode, tech, rot, scale; R237 rate; UINT32 scan, avail, tflags;                                       /* target: the screen */
    UINT32 flags;
} PATH237;
typedef struct { UINT32 type, id; R237 ad; union { struct { UINT32 lo, hi; R237 h, v, act, tot; UINT32 std, scan; } t; struct { UINT32 w, h, fmt; LONG x, y; } s; } u; } MODE237;
typedef struct { UINT32 type, size; R237 ad; UINT32 id; } HEAD237;
#define TARGET237 0x100UL                                                             /* id of the screen; 0 is the desktop's */
static LONG bpp237(void) { HDC d = GetDC(NULL); int b = GetDeviceCaps(d, BITSPIXEL) * GetDeviceCaps(d, PLANES); ReleaseDC(NULL, d); return b; }
static UINT32 rate237(void) { HDC d = GetDC(NULL); int r = GetDeviceCaps(d, 116 /* VREFRESH */); ReleaseDC(NULL, d); return r > 1 && r < 1000 ? (UINT32)r : 60; }           /* (no driver of NT 3.x tells it; 60 is what Windows calls its default) */
/* both, kept for some seconds while the screen has its size: Chrome asks at every picture it draws, and each question
 * was a DC from CSRSS and back (a third of the time of its compositor on NT 3.1) */
static void mode237(int cx, int cy, LONG *b, UINT32 *r)
{
    static int kx, ky; static LONG kb; static UINT32 kr; static DWORD t; DWORD now = GetTickCount();
    if (!kb || kx != cx || ky != cy || now - t > 5000) { kb = 0; kr = rate237(); kx = cx; ky = cy; t = now; kb = bpp237(); }
    *b = kb ? kb : bpp237(); *r = kr;
}
static int flags237(UINT32 fl) { UINT32 k = fl & 7; return k == 1 || k == 2 || k == 4; }                              /* QDC_ALL_PATHS, QDC_ONLY_ACTIVE_PATHS, QDC_DATABASE_CURRENT: one of them */
REXAPI LONG WINAPI rex_GetDisplayConfigBufferSizes(UINT32 fl, UINT32 *np, UINT32 *nm)
{
    typedef LONG (WINAPI *P)(UINT32, UINT32 *, UINT32 *); U237(P, "GetDisplayConfigBufferSizes");
    if (f) return f(fl, np, nm);
    if (!np || !nm || !flags237(fl)) return ERROR_INVALID_PARAMETER;
    *np = 1; *nm = 2;
    return ERROR_SUCCESS;
}
REXAPI LONG WINAPI rex_QueryDisplayConfig(UINT32 fl, UINT32 *np, PATH237 *p, UINT32 *nm, MODE237 *m, UINT32 *topo)
{
    typedef LONG (WINAPI *P)(UINT32, UINT32 *, PATH237 *, UINT32 *, MODE237 *, UINT32 *); U237(P, "QueryDisplayConfig"); int cx = GetSystemMetrics(SM_CXSCREEN), cy = GetSystemMetrics(SM_CYSCREEN); LONG b; UINT32 r;
    if (f) return f(fl, np, p, nm, m, topo);
    if (!np || !nm || !p || !m || !*np || !*nm || !flags237(fl) || ((fl & 4) != 0) != (topo != NULL)) return ERROR_INVALID_PARAMETER;
    if (*np < 1 || *nm < 2) return ERROR_INSUFFICIENT_BUFFER;
    mode237(cx, cy, &b, &r); memset(p, 0, sizeof *p); memset(m, 0, 2 * sizeof *m);
    p->sad.a = p->tad.a = m[0].ad.a = m[1].ad.a = 1; p->smode = 1; p->sflags = 1;     /* DISPLAYCONFIG_SOURCE_IN_USE */
    p->tid = TARGET237; p->tmode = 0; p->tech = 0xFFFFFFFFUL; p->rot = 1; p->scale = 1; p->rate.a = r; p->rate.b = 1; p->scan = 1; p->avail = TRUE; p->tflags = 1;       /* technology "other", not turned, one to one, line by line */
    p->flags = 1;                                                                     /* DISPLAYCONFIG_PATH_ACTIVE */
    m[0].type = 2; m[0].id = TARGET237; m[0].u.t.v.a = r; m[0].u.t.v.b = 1; m[0].u.t.h.b = 1; m[0].u.t.act.a = m[0].u.t.tot.a = (UINT32)cx; m[0].u.t.act.b = m[0].u.t.tot.b = (UINT32)cy; m[0].u.t.std = 255; m[0].u.t.scan = 1;
    m[1].type = 1; m[1].id = 0; m[1].u.s.w = (UINT32)cx; m[1].u.s.h = (UINT32)cy; m[1].u.s.fmt = b <= 8 ? 1 : b <= 16 ? 2 : b == 24 ? 3 : 4;
    *np = 1; *nm = 2; if (topo) *topo = 1;                                            /* DISPLAYCONFIG_TOPOLOGY_INTERNAL */
    return ERROR_SUCCESS;
}
REXAPI LONG WINAPI rex_DisplayConfigGetDeviceInfo(HEAD237 *h)
{
    typedef LONG (WINAPI *P)(HEAD237 *); U237(P, "DisplayConfigGetDeviceInfo"); BYTE *b = (BYTE *)h; static const WCHAR name[] = L"\\\\.\\DISPLAY1";
    if (f) return f(h);
    if (!h || h->size < sizeof *h) return ERROR_INVALID_PARAMETER;
    if (h->ad.a != 1 || h->ad.b || (h->type == 1 ? h->id != 0 : h->type != 4 && h->id != TARGET237)) return ERROR_GEN_FAILURE;                  /* no such adapter, desktop, screen */
    switch (h->type) {
    case 1: if (h->size != 20 + 64) return ERROR_INVALID_PARAMETER; memset(b + 20, 0, 64); memcpy(b + 20, name, sizeof name); return ERROR_SUCCESS;                   /* the desktop's name for GDI */
    case 2: if (h->size != 420) return ERROR_INVALID_PARAMETER; memset(b + 20, 0, 400); *(UINT32 *)(b + 24) = 0xFFFFFFFFUL; return ERROR_SUCCESS;                      /* the screen's: none known */
    case 4: if (h->size != 20 + 256) return ERROR_INVALID_PARAMETER; memset(b + 20, 0, 256); return ERROR_SUCCESS;
    case 9: if (h->size != 32) return ERROR_INVALID_PARAMETER; memset(b + 20, 0, 12); *(UINT32 *)(b + 28) = 8; return ERROR_SUCCESS;                                  /* colours beyond sRGB: no */
    }
    return h->type && h->type < 16 ? ERROR_NOT_SUPPORTED : ERROR_INVALID_PARAMETER;
}
REXAPI LONG WINAPI rex_DisplayConfigSetDeviceInfo(HEAD237 *h) { typedef LONG (WINAPI *P)(HEAD237 *); U237(P, "DisplayConfigSetDeviceInfo"); return f ? f(h) : !h || h->size < sizeof *h ? ERROR_INVALID_PARAMETER : ERROR_NOT_SUPPORTED; }
/* another arrangement of screens than the one there is: only "check it" (SDC_VALIDATE) of that very one is right */
REXAPI LONG WINAPI rex_SetDisplayConfig(UINT32 np, PATH237 *p, UINT32 nm, MODE237 *m, UINT32 fl)
{
    typedef LONG (WINAPI *P)(UINT32, PATH237 *, UINT32, MODE237 *, UINT32); U237(P, "SetDisplayConfig");
    if (f) return f(np, p, nm, m, fl);
    if (!(fl & 0xC0) || (fl & 0xC0) == 0xC0 || (np && !p) || (nm && !m)) return ERROR_INVALID_PARAMETER;              /* SDC_VALIDATE or SDC_APPLY */
    if (fl & 0xF) return (fl & 0xF) == 1 ? ERROR_SUCCESS : ERROR_NOT_SUPPORTED;       /* "the one screen": so it is */
    if (np == 1 && nm == 2 && p->sid == 0 && p->tid == TARGET237 && m[1].type == 1 && m[1].u.s.w == (UINT32)GetSystemMetrics(SM_CXSCREEN) && m[1].u.s.h == (UINT32)GetSystemMetrics(SM_CYSCREEN)) return ERROR_SUCCESS;
    return ERROR_NOT_SUPPORTED;
}

/* ======================================================================== */
/*  Stock icons                                                             */
/* ======================================================================== */
/* The first 44 numbers are the places of the icons in SHELL32.DLL since Windows
 * 95.  Windows NT 3.x has no such icons: there they are the ones SHGetFileInfo
 * gives for a file, a folder, a drive (RetroExtender's own), and USER32's for
 * the signs. */
typedef struct { DWORD cb; HICON icon; int sys, ix; WCHAR path[MAX_PATH]; } SI237;
DWORD_PTR WINAPI rex_SHGetFileInfoW(LPCWSTR p, DWORD attr, void *fi, UINT cb, UINT fl);
REXAPI HRESULT WINAPI rex_SHGetStockIconInfo(int id, UINT fl, SI237 *s)
{
    typedef HRESULT (WINAPI *P)(int, UINT, SI237 *); P f = (P)rexl_proc("SHELL32.DLL", "SHGetStockIconInfo"); SHFILEINFOW fi; UINT want = 0x10 /* SHGFI_USEFILEATTRIBUTES */ | (fl & 1); DWORD v = GetVersion(), at = FILE_ATTRIBUTE_NORMAL; LPCWSTR what = L"x"; LPCSTR sign = NULL; WCHAR root[4]; int i, kind = -1, old = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
    if (f) return f(id, fl, s);
    if (id < 0 || id >= 181 || !s || s->cb != sizeof *s) return E_INVALIDARG;
    s->icon = NULL; s->sys = -1; s->ix = id < 44 ? id : 0; GetSystemDirectoryW(s->path, MAX_PATH - 12); lstrcatW(s->path, L"\\shell32.dll");
    switch (id) {
    case 2: what = L"x.exe"; break;                                                   /* SIID_APPLICATION */
    case 3: at = FILE_ATTRIBUTE_DIRECTORY; break;
    case 4: at = FILE_ATTRIBUTE_DIRECTORY; want |= 2 /* SHGFI_OPENICON */; break;
    case 5: case 6: case 7: kind = DRIVE_REMOVABLE; break;
    case 8: case 57: kind = DRIVE_FIXED; break;
    case 9: case 10: kind = DRIVE_REMOTE; break;
    case 11: case 40: case 58: case 59: kind = DRIVE_CDROM; break;
    case 12: kind = DRIVE_RAMDISK; break;
    case 23: sign = IDI_QUESTION; break;                                              /* SIID_HELP */
    case 78: sign = IDI_EXCLAMATION; break;                                           /* WARNING, INFO, ERROR */
    case 79: sign = IDI_ASTERISK; break;
    case 80: sign = IDI_HAND; break;
    case 77: { static HICON sh; if (!sh) sh = LoadIconA(NULL, (LPCSTR)(ULONG_PTR)32518 /* IDI_SHIELD */); sign = sh ? (LPCSTR)(ULONG_PTR)32518 : IDI_EXCLAMATION; break; }                        /* no shield before Windows Vista: the sign TaskDialog shows for it, too */
    }
    if (kind >= 0) { root[1] = ':'; root[2] = '\\'; root[3] = 0; for (i = 2; i < 26; i++) { root[0] = (WCHAR)('A' + i); if ((int)GetDriveTypeW(root) == kind) break; } if (i == 26 && kind == DRIVE_REMOVABLE) { root[0] = 'A'; i = 0; } if (i < 26) { what = root; at = 0; want &= ~0x10U; } else { at = FILE_ATTRIBUTE_DIRECTORY; } }
    if (!(fl & 0x4100)) return S_OK;                                                  /* only where it is */
    if (sign) { if (fl & 0x100) { s->icon = CopyIcon(LoadIconA(NULL, sign)); if (!s->icon) return E_FAIL; } return S_OK; }
    if ((fl & 0x100) && !old && id < 44) {
        typedef UINT (WINAPI *PX)(LPCWSTR, int, HICON *, HICON *, UINT); PX x = (PX)rexl_proc("SHELL32.DLL", "ExtractIconExW"); HICON h = NULL;
        if (x && x(s->path, id, fl & 1 ? NULL : &h, fl & 1 ? &h : NULL, 1) && h) { s->icon = h; fl &= ~0x100U; if (!(fl & 0x4000)) return S_OK; }
    }
    if (fl & 0x100) want |= 0x100;
    if (fl & 0x4000) want |= 0x4000;
    want |= fl & 0x18000;                                                             /* LINKOVERLAY, SELECTED */
    memset(&fi, 0, sizeof fi); if (!rex_SHGetFileInfoW(what, at, &fi, sizeof fi, want)) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    if (fl & 0x100) s->icon = fi.hIcon;
    if (fl & 0x4000) s->sys = fi.iIcon;
    return S_OK;
}

/* ======================================================================== */
/*  The print dialog of Windows 2000                                        */
/* ======================================================================== */
/* The same questions in the older dialog of the system; pages of the program's
 * own and its callback have no place in it. */
typedef struct { DWORD cb; HWND w; HGLOBAL dm, dn; HDC dc; DWORD fl, fl2, ex, nr, maxr; struct { DWORD a, b; } *r; DWORD lo, hi, copies; HINSTANCE inst; LPCVOID tpl; LPUNKNOWN cb1; DWORD np; HANDLE *pp; DWORD start, res; } PDX237;
static HRESULT dlg237(PDX237 *x, int wide)
{
    typedef BOOL (WINAPI *P)(PRINTDLGW *); HMODULE m; P f; PRINTDLGW d; DWORD e;      /* (both structures have the same size and places) */
    if (!x || x->cb != sizeof *x) return E_INVALIDARG;
    if (!IsWindow(x->w)) return E_HANDLE;
    if (!(x->fl & 8 /* PD_NOPAGENUMS */) && !(x->fl & 0x400) && (!x->r || !x->maxr || x->nr > x->maxr || x->lo > x->hi)) return E_INVALIDARG;
    if ((x->fl & 0x400 /* PD_RETURNDEFAULT */) && (x->dm || x->dn)) return E_INVALIDARG;
    m = LoadLibraryA("COMDLG32.DLL"); f = m ? (P)GetProcAddress(m, wide ? "PrintDlgW" : "PrintDlgA") : NULL; if (!f) return E_NOTIMPL;
    memset(&d, 0, sizeof d); d.lStructSize = sizeof d; d.hwndOwner = x->w; d.hDevMode = x->dm; d.hDevNames = x->dn;
    d.Flags = x->fl & (PD_SELECTION | PD_PAGENUMS | PD_NOSELECTION | PD_NOPAGENUMS | PD_COLLATE | PD_PRINTTOFILE | PD_RETURNDC | PD_RETURNIC | PD_RETURNDEFAULT | PD_USEDEVMODECOPIES | PD_DISABLEPRINTTOFILE | PD_HIDEPRINTTOFILE | PD_NOWARNING);
    d.nMinPage = (WORD)(x->lo > 0xFFFF ? 0xFFFF : x->lo); d.nMaxPage = (WORD)(x->hi > 0xFFFF ? 0xFFFF : x->hi); d.nCopies = (WORD)(x->copies ? x->copies : 1);
    d.nFromPage = (WORD)(x->r && x->nr ? x->r[0].a : x->lo); d.nToPage = (WORD)(x->r && x->nr ? x->r[0].b : x->hi);
    x->res = 0;                                                                       /* PD_RESULT_CANCEL */
    if (!f(&d)) { typedef DWORD (WINAPI *PE)(void); PE g = (PE)GetProcAddress(m, "CommDlgExtendedError"); e = g ? g() : 0; return e ? (HRESULT)(e == 0x1008 /* PDERR_NODEFAULTPRN */ ? 0x80070709UL : 0x80004005UL) : S_OK; }
    x->dm = d.hDevMode; x->dn = d.hDevNames; x->dc = d.hDC; x->copies = d.nCopies;
    x->fl = (x->fl & ~(PD_SELECTION | PD_PAGENUMS | PD_COLLATE | PD_PRINTTOFILE)) | (d.Flags & (PD_SELECTION | PD_PAGENUMS | PD_COLLATE | PD_PRINTTOFILE));
    if ((d.Flags & PD_PAGENUMS) && x->r && x->maxr) { x->r[0].a = d.nFromPage; x->r[0].b = d.nToPage; x->nr = 1; }
    if (!(x->fl & 0x400)) x->res = 1;                                                 /* PD_RESULT_PRINT */
    return S_OK;
}
REXAPI HRESULT WINAPI rex_PrintDlgExW(PDX237 *x) { typedef HRESULT (WINAPI *P)(PDX237 *); P f = (P)rexl_proc("COMDLG32.DLL", "PrintDlgExW"); return f ? f(x) : dlg237(x, 1); }
REXAPI HRESULT WINAPI rex_PrintDlgExA(PDX237 *x) { typedef HRESULT (WINAPI *P)(PDX237 *); P f = (P)rexl_proc("COMDLG32.DLL", "PrintDlgExA"); return f ? f(x) : dlg237(x, 0); }
