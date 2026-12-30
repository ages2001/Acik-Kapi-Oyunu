/*
 * shimapi19.c - REXSHIM batch 19: what the import sweep found
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * tools/simrex.py over every packaged program x every supported system
 * (static and delay-load imports) left these names without an owner.  They
 * are the kind a generated "not available" answer would be wrong for -
 * functions that compute, or that a program cannot do without:
 *
 *   kernel32  InterlockedCompareExchange (NT 3.x and Windows 95 lack it),
 *             EnumSystemLocalesA, GetStringTypeExW, GetBinaryTypeA / W
 *   advapi32  IsTextUnicode
 *   user32    RegisterClassExA, GetClassInfoExA (NT 3.1), CreateIconFrom-
 *             ResourceEx
 *   comctl32  SetWindowSubclass, GetWindowSubclass, RemoveWindowSubclass,
 *             DefSubclassProc (ordinals 410-413; comctl32 before 5.8)
 *   gdi32     EnumFontFamiliesExA, GetTextCharset
 *   ole32     CoFileTimeNow, CoGetCurrentProcess, CLSIDFromProgID,
 *             GetHGlobalFromStream (hosts without OLE32)
 *   winsock   WSACreateEvent, WSACloseEvent, WSASetEvent, WSAResetEvent,
 *             WSAStringToAddressA, WSAAddressToStringA / W (Winsock 1.1)
 *   shell32   SHCreateDirectory, SHCreateDirectoryExA / W, SHGetSettings
 *   others    ImageNtHeader, GetModuleInformation, StrCmpLogicalW,
 *             IsNetworkAlive / IsDestinationReachable (no answer: they fail),
 *             (DirectSound*, Direct3DCreate9 ...: now shimapi120.c)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexclass.h"
LRESULT WINAPI rex_CallWindowProcA(WNDPROC, HWND, UINT, WPARAM, LPARAM); LRESULT WINAPI rex_CallWindowProcW(WNDPROC, HWND, UINT, WPARAM, LPARAM);      /* shimapi80.c: a DC goes with the message on NT 3.x */

#define REXAPI
static FARPROC p19(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = rexsh_host_lib(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
/* the host's function, never REXSHIM's own */
static FARPROC host19(const char *dll, const char *fn)
{
    FARPROC f = p19(dll, fn);
    HMODULE self = GetModuleHandleA("REXSHIM.DLL");
    MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
static int wl19(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                         /* shimapi11.c */
HRESULT WINAPI rex_CLSIDFromString(LPCOLESTR s, LPCLSID g);

/* ======================================================================== */
/*  kernel32                                                                */
/* ======================================================================== */
/* a locked compare-exchange; the instruction is there on every CPU these
 * programs run on (486 and later) even where the export is not */
REXAPI LONG WINAPI rex_InterlockedCompareExchange(LONG volatile *dst, LONG xchg, LONG cmp)
{
    return (LONG)rexl_cas((long volatile *)dst, (long)xchg, (long)cmp);
}

/* EnumSystemLocalesA on NT 3.1, which cannot list its locales: every one it
 * has the data of (the C runtime looks a language up by its name that way) */
LCID rexsh_locale_at(int i);                                /* shimapi2.c */
BOOL WINAPI rex_IsValidLocale(LCID l, DWORD f);             /* shimapi166.c */
REXAPI BOOL WINAPI rex_EnumSystemLocalesA(LOCALE_ENUMPROCA fn, DWORD fl)
{
    typedef BOOL (WINAPI *P)(LOCALE_ENUMPROCA, DWORD);
    P h = (P)host19("KERNEL32.DLL", "EnumSystemLocalesA");
    static BYTE have[1024]; char b[16]; LCID l; int i;       /* 0: not asked yet, 1: there, 2: not */
    if (h) return h(fn, fl);
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (i = 0; i < 1024 && (l = rexsh_locale_at(i)) != 0; i++) {
        if (l < 0x400) continue;                             /* (languages without a country) */
        if (!have[i]) have[i] = (BYTE)(rex_IsValidLocale(l, LCID_INSTALLED) ? 1 : 2);
        if (have[i] != 1) continue;
        wsprintfA(b, "%08lx", (unsigned long)l);
        if (!fn(b)) break;
    }
    return TRUE;
}
LCID rexsh_lcid_map(LCID lc);
REXAPI BOOL WINAPI rex_GetStringTypeExW(LCID lc, DWORD type, LPCWSTR s, int n, LPWORD out)
{
    typedef BOOL (WINAPI *P)(LCID, DWORD, LPCWSTR, int, LPWORD);
    P h = (P)host19("KERNEL32.DLL", "GetStringTypeExW");
    lc = rexsh_lcid_map(lc);                 /* shimapi83.c */
    if (h) return h(lc, type, s, n, out);
    return GetStringTypeW(type, s, n, out);       /* character types do not depend on the locale */
}
/* GetBinaryType from the file's own headers */
static BOOL bintype19(HANDLE f, LPCSTR ext, LPDWORD type)
{
    BYTE h[64], n[0x40]; DWORD got = 0, off;
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    if (!ReadFile(f, h, sizeof h, &got, NULL) || got < 2 || h[0] != 'M' || h[1] != 'Z') {
        CloseHandle(f);
        if (ext && (!lstrcmpiA(ext, ".com") || !lstrcmpiA(ext, ".bat"))) { *type = 1; return TRUE; }   /* SCS_DOS_BINARY */
        if (ext && !lstrcmpiA(ext, ".pif")) { *type = 3; return TRUE; }                               /* SCS_PIF_BINARY */
        SetLastError(193 /* ERROR_BAD_EXE_FORMAT */);
        return FALSE;
    }
    off = got >= 64 ? *(DWORD *)(h + 0x3C) : 0;
    got = 0;
    if (off && SetFilePointer(f, (LONG)off, NULL, FILE_BEGIN) != 0xFFFFFFFFUL) ReadFile(f, n, sizeof n, &got, NULL);
    CloseHandle(f);
    if (got >= 24 && n[0] == 'P' && n[1] == 'E' && !n[2] && !n[3]) {
        WORD mach = *(WORD *)(n + 4), ch = *(WORD *)(n + 22);
        if (ch & 0x2000) { SetLastError(193); return FALSE; }          /* a DLL is not a program */
        *type = (mach == 0x8664 || mach == 0x0200 || mach == 0xAA64) ? 6 /* SCS_64BIT_BINARY */ : 0 /* SCS_32BIT_BINARY */;
        return TRUE;
    }
    if (got >= 0x37 && n[0] == 'N' && n[1] == 'E') { *type = n[0x36] == 1 ? 5 /* SCS_OS216_BINARY */ : 2 /* SCS_WOW_BINARY */; return TRUE; }
    *type = 1;                                                          /* plain MZ: MS-DOS */
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetBinaryTypeA(LPCSTR name, LPDWORD type)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPDWORD);
    P h = (P)host19("KERNEL32.DLL", "GetBinaryTypeA");
    const char *e;
    if (h) return h(name, type);
    if (!name || !type) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (e = name + lstrlenA(name); e > name && *e != '.' && *e != '\\' && *e != '/'; e--) ;
    return bintype19(CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL), *e == '.' ? e : NULL, type);
}
REXAPI BOOL WINAPI rex_GetBinaryTypeW(LPCWSTR name, LPDWORD type)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPDWORD);
    P h = (P)host19("KERNEL32.DLL", "GetBinaryTypeW");
    char a[MAX_PATH * 2];
    if (h && !(GetVersion() & 0x80000000UL)) return h(name, type);
    if (!name || !WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return rex_GetBinaryTypeA(a, type);
}

/* ======================================================================== */
/*  advapi32: IsTextUnicode                                                 */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_IsTextUnicode(const void *buf, int cb, LPINT res)
{
    typedef BOOL (WINAPI *P)(const void *, int, LPINT);
    P h = (P)host19("ADVAPI32.DLL", "IsTextUnicode");
    const WCHAR *w = (const WCHAR *)buf; const BYTE *b = (const BYTE *)buf;
    int n, i, asked, out = 0, hi0 = 0, lo0 = 0, ascii = 1, ctrl = 0, illegal = 0, rctrl = 0;
    if (h) return h(buf, cb, res);
    if (!buf || cb < 2) { if (res) *res = 0; return FALSE; }
    asked = res ? *res : 0xFFFF;
    n = cb / 2; if (n > 256) n = 256;                    /* like the system: the start of the buffer decides */
    if (cb & 1) out |= 0x200;                             /* IS_TEXT_UNICODE_ODD_LENGTH */
    if (w[0] == 0xFEFF) out |= 0x8;                       /* ..._SIGNATURE */
    if (w[0] == 0xFFFE) out |= 0x80;                      /* ..._REVERSE_SIGNATURE */
    for (i = 0; i < n; i++) {
        WCHAR c = w[i];
        if (c > 0x7F && c != 0xFEFF) ascii = 0;
        if (!(c >> 8)) hi0++;
        if (!(c & 0xFF)) lo0++;
        if (c == 0x0D || c == 0x0A || c == 0x09 || c == 0x20) ctrl++;
        if (c == 0x0D00 || c == 0x0A00 || c == 0x0900 || c == 0x2000) rctrl++;
        if (c == 0xFFFF || c == 0x0000 || c == 0xFFFE) { if (i || c != 0xFFFE) illegal++; }
    }
    for (i = 0; i < cb && i < 512; i++) if (!b[i]) { out |= 0x1000; break; }   /* ..._NULL_BYTES */
    if (ascii) out |= 0x1;                                /* ..._ASCII16 */
    if (hi0 * 2 > n) out |= 0x2;                          /* ..._STATISTICS: mostly Latin as UTF-16 */
    if (lo0 * 2 > n) out |= 0x20;                         /* ..._REVERSE_STATISTICS */
    if (ctrl) out |= 0x4;                                 /* ..._CONTROLS */
    if (rctrl) out |= 0x40;                               /* ..._REVERSE_CONTROLS */
    if (illegal) out |= 0x100;                            /* ..._ILLEGAL_CHARS */
    if (res) *res = out & asked;
    if (out & (0x200 | 0x80 | 0x100)) return FALSE;       /* odd length, byte-swapped or illegal */
    if (out & 0x8) return TRUE;
    return (out & (0x1 | 0x2)) != 0 && !(out & 0x20);
}

/* ======================================================================== */
/*  user32                                                                  */
/* ======================================================================== */
/* WNDCLASSEXA = { UINT cbSize; WNDCLASSA; HICON hIconSm } */
void rexsh_class_fix(WNDCLASSW *c);       /* shimapi80.c: NT 3.x class fields */
void rexsh_class_brush(ATOM a, HBRUSH b);              /* shimapi474.c */
REXAPI ATOM WINAPI rex_RegisterClassExA(const BYTE *wc)
{
    typedef ATOM (WINAPI *P)(const BYTE *);
    P n = (P)host19("USER32.DLL", "RegisterClassExA");
    BYTE cp[sizeof(UINT) + sizeof(WNDCLASSA) + sizeof(HICON)];
    if (!wc) { if (n) return n(wc); SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    memcpy(cp, wc, sizeof cp);
    rexsh_class_fix((WNDCLASSW *)(cp + sizeof(UINT)));
    if (n) return n(cp);
    {   /* no small icon before 95 / NT 3.51 */
        const WNDCLASSA *c = (const WNDCLASSA *)(cp + sizeof(UINT)); ATOM a = RegisterClassA(c);
        if (a) rexsh_class_brush(a, c->hbrBackground);
        return a;
    }
}
void rexsh_class_told(void *wc, int uni);              /* shimapi80.c */
LPCSTR rexsh_class_name_a(LPCSTR cls, char *b);      /* shimapi80.c: a class atom's name (NT 3.x) */
REXAPI BOOL WINAPI rex_GetClassInfoExA(HINSTANCE hi, LPCSTR cls0, BYTE *wc)
{
    char cb[256]; LPCSTR cls = rexsh_class_name_a(cls0, cb);
    typedef BOOL (WINAPI *P)(HINSTANCE, LPCSTR, BYTE *);
    P n = (P)host19("USER32.DLL", "GetClassInfoExA");
    if (n) { BOOL r = n(hi, cls, wc); if (r && wc) rexsh_class_told(wc + sizeof(UINT), 0); return r; }
    if (!wc) return FALSE;
    if (!GetClassInfoA(hi, cls, (WNDCLASSA *)(wc + sizeof(UINT)))) return FALSE;
    rexsh_class_told(wc + sizeof(UINT), 0);
    if (cls != cls0) ((WNDCLASSA *)(wc + sizeof(UINT)))->lpszClassName = cls0;
    *(UINT *)wc = sizeof(UINT) + sizeof(WNDCLASSA) + sizeof(HICON);
    *(HICON *)(wc + sizeof(UINT) + sizeof(WNDCLASSA)) = NULL;
    return TRUE;
}
HICON rexsh_png_icon(const BYTE *b, DWORD n, BOOL icon, int cx, int cy);   /* shimapi41.c */
int rexsh_icon_table(void);                                                /* shimapi146.c */
REXAPI HICON WINAPI rex_CreateIconFromResourceEx(PBYTE bits, DWORD cb, BOOL icon, DWORD ver, int cx, int cy, UINT fl)
{
    typedef HICON (WINAPI *P)(PBYTE, DWORD, BOOL, DWORD, int, int, UINT);
    typedef HICON (WINAPI *P0)(PBYTE, DWORD, BOOL, DWORD);
    P n = (P)host19("USER32.DLL", "CreateIconFromResourceEx");
    P0 o = (P0)host19("USER32.DLL", "CreateIconFromResource");
    (void)cx; (void)cy; (void)fl;
    if (bits && cb >= 8 && !memcmp(bits, "\x89PNG", 4)) {
        /* a PNG image (Vista): the systems before read none; REXSHIM makes the icon (shimapi86.c, shimapi41.c) */
        DWORD v = GetVersion();
        if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 6) return rexsh_png_icon(bits, cb, icon, cx, cy);
    }
    if (bits && icon && cb > sizeof(BITMAPINFOHEADER) && ((const BITMAPINFOHEADER *)bits)->biSize == sizeof(BITMAPINFOHEADER) && ((const BITMAPINFOHEADER *)bits)->biBitCount == 32) {
        /* 32 bits with an alpha channel: Windows XP's.  The systems before it look at the mask alone, which such images
         * often leave empty (Rufus 4.16 on Windows 95: black squares for its arrows, and its thin icons without the half
         * transparent points most of their lines are made of).  NULL: no alpha in it, the system's way. */
        DWORD v = GetVersion(); HICON r = NULL;
        if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && !HIBYTE(LOWORD(v)))) {
            if (fl & 0x40 /* LR_DEFAULTSIZE */) { if (!cx) cx = GetSystemMetrics(SM_CXICON); if (!cy) cy = GetSystemMetrics(SM_CYICON); }
            r = rexsh_png_icon(bits, cb, icon, cx, cy);
        }
        if (r) return r;
    }
    if (bits && icon && rexsh_icon_table()) {          /* NT 3.1: every size and depth (shimapi146.c) */
        HICON r;
        if (fl & 0x40 /* LR_DEFAULTSIZE */) { if (!cx) cx = GetSystemMetrics(SM_CXICON); if (!cy) cy = GetSystemMetrics(SM_CYICON); }
        r = rexsh_png_icon(bits, cb, icon, cx, cy);
        if (r) return r;
    }
    if (n) return n(bits, cb, icon, ver, cx, cy, fl);
    if (o) return o(bits, cb, icon, ver);             /* the image's own size: no scaling on these systems */
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/* CreateIconFromResource: the default size (NT 3.x: 32-bit and PNG images too) */
REXAPI HICON WINAPI rex_CreateIconFromResource(PBYTE bits, DWORD cb, BOOL icon, DWORD ver)
{
    typedef HICON (WINAPI *P0)(PBYTE, DWORD, BOOL, DWORD);
    P0 o = (P0)host19("USER32.DLL", "CreateIconFromResource");
    if (bits && cb >= 8 && (!memcmp(bits, "\x89PNG", 4) || (icon && rexsh_icon_table()))) {
        HICON r = rex_CreateIconFromResourceEx(bits, cb, icon, ver, 0, 0, 0x40 /* LR_DEFAULTSIZE */);
        if (r) return r;
    }
    return o ? o(bits, cb, icon, ver) : NULL;
}

/* ======================================================================== */
/*  comctl32: window subclassing with reference data                        */
/* ======================================================================== */
typedef LRESULT (CALLBACK *RX19_SUB)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
typedef struct { RX19_SUB fn; UINT_PTR id; DWORD_PTR ref; } RX19_ENT;
typedef struct {
    WNDPROC orig; int n, cur, unicode, dying;
    RX19_ENT e[32];
} RX19_WIN;
static const char g_prop19[] = "RexSubclass";
/* Before Windows XP the chains here are REXSHIM's own.  The system's COMCTL32 of Windows 98, ME and 2000 (ordinals 410 - 413) and
 * the one RetroExtender brings along (RXCOMCTL.DLL) both keep theirs in the window's property "CC32SubclassInfo", in different
 * forms: a window both had a part in ended the program (Character Map of Windows XP on 98, when it was closed: the system's
 * COMCTL32 read RXCOMCTL's record of the RichEdit field). */
static int own19(void) { static int r = -1; DWORD v = GetVersion(); if (r < 0) r = (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && !HIBYTE(LOWORD(v))); return r; }

static LRESULT call_orig19(RX19_WIN *s, HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    return s->unicode ? rex_CallWindowProcW(s->orig, w, m, wp, lp) : rex_CallWindowProcA(s->orig, w, m, wp, lp);
}
static LRESULT next19(RX19_WIN *s, HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    /* the entry below the current one, or the original window procedure */
    while (s->cur > 0) {
        RX19_ENT e = s->e[--s->cur];
        if (e.fn) return e.fn(w, m, wp, lp, e.id, e.ref);
    }
    return call_orig19(s, w, m, wp, lp);
}
static LRESULT CALLBACK master19(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    RX19_WIN *s = (RX19_WIN *)GetPropA(w, g_prop19);
    int saved; LRESULT r;
    if (!s) return DefWindowProcA(w, m, wp, lp);
    saved = s->cur;
    s->cur = s->n;                                    /* newest subclass first */
    r = next19(s, w, m, wp, lp);
    s->cur = saved;
    if (m == WM_NCDESTROY && saved == 0) {            /* the window is gone: so is the chain */
        RemovePropA(w, g_prop19);
        HeapFree(GetProcessHeap(), 0, s);
    }
    return r;
}
REXAPI BOOL WINAPI rex_SetWindowSubclass(HWND w, RX19_SUB fn, UINT_PTR id, DWORD_PTR ref)
{
    typedef BOOL (WINAPI *P)(HWND, RX19_SUB, UINT_PTR, DWORD_PTR);
    P h = own19() ? NULL : (P)host19("COMCTL32.DLL", "SetWindowSubclass");
    RX19_WIN *s; int i;
    if (!h && !own19()) h = (P)host19("COMCTL32.DLL", (LPCSTR)410);
    if (h) return h(w, fn, id, ref);
    if (!w || !fn || !IsWindow(w)) return FALSE;
    s = (RX19_WIN *)GetPropA(w, g_prop19);
    if (!s) {
        s = (RX19_WIN *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s);
        if (!s) return FALSE;
        s->unicode = IsWindowUnicode(w);
        if (!SetPropA(w, g_prop19, (HANDLE)s)) { HeapFree(GetProcessHeap(), 0, s); return FALSE; }
        s->orig = s->unicode ? (WNDPROC)SetWindowLongPtrW(w, GWLP_WNDPROC, (LONG_PTR)master19)
                             : (WNDPROC)SetWindowLongPtrA(w, GWLP_WNDPROC, (LONG_PTR)master19);
        if (!s->orig) { RemovePropA(w, g_prop19); HeapFree(GetProcessHeap(), 0, s); return FALSE; }
    }
    for (i = 0; i < s->n; i++)
        if (s->e[i].fn == fn && s->e[i].id == id) { s->e[i].ref = ref; return TRUE; }   /* same pair: new data */
    if (s->n >= 32) return FALSE;
    s->e[s->n].fn = fn; s->e[s->n].id = id; s->e[s->n].ref = ref; s->n++;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetWindowSubclass(HWND w, RX19_SUB fn, UINT_PTR id, DWORD_PTR *ref)
{
    typedef BOOL (WINAPI *P)(HWND, RX19_SUB, UINT_PTR, DWORD_PTR *);
    /* the ReactOS COMCTL32 beside the program (RXCOMCTL.DLL) comes first: the
     * program's SetWindowSubclass is that DLL's.  It and Wine's write through
     * ref without looking (rexldr.c, ros_over). */
    HMODULE rx = GetModuleHandleA("RXCOMCTL.DLL"); DWORD_PTR none = 0;
    P h = rx ? (P)GetProcAddress(rx, (LPCSTR)411) : NULL;
    RX19_WIN *s; int i;
    if (own19()) { if (h && h(w, fn, id, ref ? ref : &none)) return TRUE; h = NULL; }
    else {
        if (!h) h = (P)host19("COMCTL32.DLL", "GetWindowSubclass");
        if (!h) h = (P)host19("COMCTL32.DLL", (LPCSTR)411);
    }
    if (h) return h(w, fn, id, ref ? ref : &none);
    s = (RX19_WIN *)GetPropA(w, g_prop19);
    if (s) for (i = 0; i < s->n; i++)
        if (s->e[i].fn == fn && s->e[i].id == id) { if (ref) *ref = s->e[i].ref; return TRUE; }
    return FALSE;
}
REXAPI BOOL WINAPI rex_RemoveWindowSubclass(HWND w, RX19_SUB fn, UINT_PTR id)
{
    typedef BOOL (WINAPI *P)(HWND, RX19_SUB, UINT_PTR);
    P h = own19() ? NULL : (P)host19("COMCTL32.DLL", "RemoveWindowSubclass");
    RX19_WIN *s; int i;
    if (!h && !own19()) h = (P)host19("COMCTL32.DLL", (LPCSTR)412);
    if (h) return h(w, fn, id);
    s = (RX19_WIN *)GetPropA(w, g_prop19);
    if (s) for (i = 0; i < s->n; i++)
        if (s->e[i].fn == fn && s->e[i].id == id) {
            /* the slot is emptied, not closed up: a call chain may be walking the array */
            s->e[i].fn = NULL;
            while (s->n > 0 && !s->e[s->n - 1].fn && s->cur < s->n) s->n--;
            return TRUE;
        }
    return FALSE;
}
typedef LRESULT (WINAPI *RX19_SEND)(HWND, UINT, WPARAM, LPARAM);
int rexsh_nt3x87(void);
LRESULT rexsh_print(HWND h, HDC dc, DWORD fl, RX19_SEND send);
REXAPI LRESULT WINAPI rex_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    typedef LRESULT (WINAPI *P)(HWND, UINT, WPARAM, LPARAM);
    P h = own19() ? NULL : (P)host19("COMCTL32.DLL", "DefSubclassProc");
    RX19_WIN *s;
    if (!h && !own19()) h = (P)host19("COMCTL32.DLL", (LPCSTR)413);
    if (m == 0x0317 && rexsh_nt3x87())                  /* WM_PRINT on NT 3.x: shimapi87.c */
        return rexsh_print(w, (HDC)wp, (DWORD)lp, (RX19_SEND)rex_DefSubclassProc);
    if (h) return h(w, m, wp, lp);
    s = (RX19_WIN *)GetPropA(w, g_prop19);
    if (!s) return IsWindowUnicode(w) ? DefWindowProcW(w, m, wp, lp) : DefWindowProcA(w, m, wp, lp);
    return next19(s, w, m, wp, lp);
}
HANDLE WINAPI rex_GetPropA(HWND h, LPCSTR n);             /* shimapi188.c: the name as RXCOMCTL's SetPropW gave it */
/* What programs get as DefSubclassProc.  One that has its other subclass functions from RXCOMCTL.DLL (by number) and this one by
 * name, as the "isolation aware" headers of Visual C++ ask for it, was sent down REXSHIM's chain of the same window instead, up
 * again through RXCOMCTL's and so on until the stack was full (Explorer++ on NT 3.1). */
REXAPI LRESULT WINAPI rexp_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    typedef LRESULT (WINAPI *P)(HWND, UINT, WPARAM, LPARAM); HMODULE rx = GetModuleHandleA("RXCOMCTL.DLL"); P h;
    if (rx && rex_GetPropA(w, "CC32SubclassInfo") && (h = (P)GetProcAddress(rx, (LPCSTR)413)) != NULL)
        return m == 0x0317 && rexsh_nt3x87() ? rexsh_print(w, (HDC)wp, (DWORD)lp, (RX19_SEND)rexp_DefSubclassProc) : h(w, m, wp, lp);
    return rex_DefSubclassProc(w, m, wp, lp);
}

/* ======================================================================== */
/*  gdi32                                                                   */
/* ======================================================================== */
typedef int (CALLBACK *RX19_FEA)(const LOGFONTA *, const TEXTMETRICA *, DWORD, LPARAM);
typedef struct { RX19_FEA fn; LPARAM lp; BYTE charset; } RX19_FE;
int rexsh_font_script(const LOGFONTW *lf, int tt, int *k, BYTE *cs, const char **name, DWORD *sig);     /* shimapi336.c */
static int CALLBACK fe19(const LOGFONTA *lf, const TEXTMETRICA *tm, DWORD type, LPARAM p)
{
    RX19_FE *c = (RX19_FE *)p;
    BYTE elf[sizeof(LOGFONTA) + 64 + 32 + 32];                  /* ENUMLOGFONTEXA */
    BYTE ntm[sizeof(TEXTMETRICA) + 16 + 24 + 8];                /* NEWTEXTMETRICEXA */
    int k = 0, i, r = 1; BYTE cs; const char *name; DWORD sig[6]; LOGFONTW w;
    memset(&w, 0, sizeof w);
    memcpy(&w, lf, sizeof(LOGFONTA) - LF_FACESIZE);             /* (the same up to the name) */
    MultiByteToWideChar(CP_ACP, 0, lf->lfFaceName, -1, w.lfFaceName, LF_FACESIZE);
    while (r && rexsh_font_script(&w, (type & TRUETYPE_FONTTYPE) != 0, &k, &cs, &name, sig)) {
        if (c->charset != DEFAULT_CHARSET && cs != c->charset) continue;
        memset(elf, 0, sizeof elf); memset(ntm, 0, sizeof ntm);
        memcpy(elf, lf, sizeof(LOGFONTA) + 64 + 32);            /* the ENUMLOGFONTA part */
        memcpy(ntm, tm, sizeof(TEXTMETRICA) + 16);              /* the NEWTEXTMETRICA part */
        ((LOGFONTA *)elf)->lfCharSet = cs; ((TEXTMETRICA *)ntm)->tmCharSet = cs;
        for (i = 0; name[i] && i < 31; i++) elf[sizeof(LOGFONTA) + 64 + 32 + i] = (BYTE)name[i];
        memcpy(ntm + sizeof(TEXTMETRICA) + 16, sig, sizeof sig);
        r = c->fn((const LOGFONTA *)elf, (const TEXTMETRICA *)ntm, type, c->lp);
    }
    return r;
}
REXAPI int WINAPI rex_EnumFontFamiliesExA(HDC dc, LOGFONTA *lf, RX19_FEA fn, LPARAM lp, DWORD fl)
{
    typedef int (WINAPI *P)(HDC, LOGFONTA *, RX19_FEA, LPARAM, DWORD);
    P h = (P)host19("GDI32.DLL", "EnumFontFamiliesExA");
    RX19_FE c;
    if (h) return h(dc, lf, fn, lp, fl);
    if (!fn) return 0;
    c.fn = fn; c.lp = lp; c.charset = lf ? lf->lfCharSet : DEFAULT_CHARSET;
    return EnumFontFamiliesA(dc, (lf && lf->lfFaceName[0]) ? lf->lfFaceName : NULL, (FONTENUMPROCA)fe19, (LPARAM)&c);
}
REXAPI int WINAPI rex_GetTextCharset(HDC dc)
{
    typedef int (WINAPI *P)(HDC);
    P h = (P)host19("GDI32.DLL", "GetTextCharset");
    TEXTMETRICA tm;
    if (h) return h(dc);
    return GetTextMetricsA(dc, &tm) ? tm.tmCharSet : DEFAULT_CHARSET;
}

/* ======================================================================== */
/*  ole32 (hosts without it)                                                */
/* ======================================================================== */
REXAPI HRESULT WINAPI rex_CoFileTimeNow(FILETIME *ft)
{
    typedef HRESULT (WINAPI *P)(FILETIME *);
    P h = (P)host19("OLE32.DLL", "CoFileTimeNow");
    SYSTEMTIME st;
    if (h) return h(ft);
    if (!ft) return (HRESULT)0x80070057L;
    GetSystemTime(&st);
    return SystemTimeToFileTime(&st, ft) ? S_OK : (HRESULT)0x80004005L;
}
REXAPI DWORD WINAPI rex_CoGetCurrentProcess(void)
{
    typedef DWORD (WINAPI *P)(void);
    P h = (P)host19("OLE32.DLL", "CoGetCurrentProcess");
    return h ? h() : GetCurrentProcessId();
}
REXAPI HRESULT WINAPI rex_CLSIDFromProgID(LPCOLESTR progid, LPCLSID clsid)
{
    typedef HRESULT (WINAPI *P)(LPCOLESTR, LPCLSID);
    P h = (P)host19("OLE32.DLL", "CLSIDFromProgID");
    char key[160], val[64]; WCHAR w[64]; LONG cb = sizeof val; int i, n;
    if (h) { HRESULT hr = h(progid, clsid); if (hr != (HRESULT)0x800401F3L || !rexl_pre2k()) return hr; }       /* (a name of this user's classes: OLE32 before 2000 does not look there) */
    if (!progid || !clsid) return (HRESULT)0x80070057L;
    memset(clsid, 0, sizeof *clsid);
    n = wl19(progid);
    if (n <= 0 || n > 120) return (HRESULT)0x800401F3L;          /* CO_E_CLASSSTRING */
    for (i = 0; i < n; i++) key[i] = progid[i] < 0x80 ? (char)progid[i] : '?';
    lstrcpyA(key + n, "\\CLSID");
    { HKEY k; LONG r; if (rexl_class_key(key, KEY_READ, &k) != ERROR_SUCCESS) return (HRESULT)0x800401F3L; r = RegQueryValueA(k, NULL, val, &cb); RegCloseKey(k); if (r != ERROR_SUCCESS) return (HRESULT)0x800401F3L; }
    for (i = 0; i < 63 && val[i]; i++) w[i] = (WCHAR)(unsigned char)val[i];
    w[i] = 0;
    return rex_CLSIDFromString(w, clsid);
}
/* GetHGlobalFromStream: shimapi36.c (with REXSHIM's own memory streams) */

/* ======================================================================== */
/*  Winsock 2 names on Winsock 1.1 (ws2_32 served by WSOCK32)               */
/* ======================================================================== */
static FARPROC sk19(const char *fn)
{
    FARPROC f = host19("WS2_32.DLL", fn);
    return f ? f : host19("WSOCK32.DLL", fn);
}
static int wsaerr19(int e)
{
    typedef void (WINAPI *P)(int);
    P f = (P)sk19("WSASetLastError");
    if (f) f(e); else SetLastError((DWORD)e);
    return -1;
}
REXAPI HANDLE WINAPI rex_WSACreateEvent(void)
{
    typedef HANDLE (WINAPI *P)(void);
    P h = (P)host19("WS2_32.DLL", "WSACreateEvent");
    HANDLE e;
    if (h) return h();
    e = CreateEventA(NULL, TRUE, FALSE, NULL);           /* a WSAEVENT is a manual-reset event */
    if (!e) wsaerr19(10055 /* WSAENOBUFS */);
    return e;                                            /* NULL = WSA_INVALID_EVENT */
}
REXAPI BOOL WINAPI rex_WSACloseEvent(HANDLE e)
{ typedef BOOL (WINAPI *P)(HANDLE); P h = (P)host19("WS2_32.DLL", "WSACloseEvent"); return h ? h(e) : CloseHandle(e); }
REXAPI BOOL WINAPI rex_WSASetEvent(HANDLE e)
{ typedef BOOL (WINAPI *P)(HANDLE); P h = (P)host19("WS2_32.DLL", "WSASetEvent"); return h ? h(e) : SetEvent(e); }
REXAPI BOOL WINAPI rex_WSAResetEvent(HANDLE e)
{ typedef BOOL (WINAPI *P)(HANDLE); P h = (P)host19("WS2_32.DLL", "WSAResetEvent"); return h ? h(e) : ResetEvent(e); }
/* Winsock 1.1 signals through window messages (WSAAsyncSelect), not events */
int WINAPI rex_WSAStringToAddressW(LPWSTR str, int fam, PVOID info, BYTE *sa, LPINT len);    /* shimapi13.c */
REXAPI int WINAPI rex_WSAStringToAddressA(LPSTR str, int fam, PVOID info, BYTE *sa, LPINT len)
{
    typedef int (WINAPI *P)(LPSTR, int, PVOID, BYTE *, LPINT);
    P h = (P)host19("WS2_32.DLL", "WSAStringToAddressA");
    WCHAR w[64]; int i;
    if (h) return h(str, fam, info, sa, len);
    if (!str) return wsaerr19(10014);
    for (i = 0; i < 63 && str[i]; i++) w[i] = (WCHAR)(unsigned char)str[i];
    w[i] = 0;
    return rex_WSAStringToAddressW(w, fam, info, sa, len);
}
/* a sockaddr_in as "a.b.c.d" or "a.b.c.d:port", a sockaddr_in6 as "a:b::c%scope" or "[a:b::c%scope]:port" */
LONG WINAPI rex_RtlIpv6AddressToStringExA(const BYTE *a, ULONG scope, WORD port, LPSTR s, PULONG len);      /* shimapi181.c */
static int addr2str19(const BYTE *sa, DWORD salen, char *out)
{
    unsigned port;
    if (sa && salen >= 24 && *(const USHORT *)sa == 23 /* AF_INET6 */) {
        ULONG n = 80, sc = 0; WORD p6;
        memcpy(&p6, sa + 2, 2); if (salen >= 28) memcpy(&sc, sa + 24, 4);
        return rex_RtlIpv6AddressToStringExA(sa + 8, sc, p6, out, &n) ? 0 : (int)n;
    }
    if (!sa || salen < 16 || *(const USHORT *)sa != 2 /* AF_INET */) return 0;
    port = ((unsigned)sa[2] << 8) | sa[3];
    if (port) wsprintfA(out, "%u.%u.%u.%u:%u", sa[4], sa[5], sa[6], sa[7], port);
    else wsprintfA(out, "%u.%u.%u.%u", sa[4], sa[5], sa[6], sa[7]);
    return lstrlenA(out) + 1;
}
REXAPI int WINAPI rex_WSAAddressToStringA(const BYTE *sa, DWORD salen, PVOID info, LPSTR out, LPDWORD len)
{
    typedef int (WINAPI *P)(const BYTE *, DWORD, PVOID, LPSTR, LPDWORD);
    P h = (P)host19("WS2_32.DLL", "WSAAddressToStringA");
    char b[80]; int n;
    if (h) return h(sa, salen, info, out, len);
    if (!len) return wsaerr19(10014);
    n = addr2str19(sa, salen, b);
    if (!n) return wsaerr19(10022 /* WSAEINVAL: not an address */);
    if (!out || *len < (DWORD)n) { *len = (DWORD)n; return wsaerr19(10014); }
    lstrcpyA(out, b); *len = (DWORD)n;
    return 0;
}
REXAPI int WINAPI rex_WSAAddressToStringW(const BYTE *sa, DWORD salen, PVOID info, LPWSTR out, LPDWORD len)
{
    typedef int (WINAPI *P)(const BYTE *, DWORD, PVOID, LPWSTR, LPDWORD);
    P h = (P)host19("WS2_32.DLL", "WSAAddressToStringW");
    char b[80]; int n, i;
    if (h) return h(sa, salen, info, out, len);
    if (!len) return wsaerr19(10014);
    n = addr2str19(sa, salen, b);
    if (!n) return wsaerr19(10022);
    if (!out || *len < (DWORD)n) { *len = (DWORD)n; return wsaerr19(10014); }
    for (i = 0; i < n; i++) out[i] = (WCHAR)(unsigned char)b[i];
    *len = (DWORD)n;
    return 0;
}

/* ======================================================================== */
/*  shell32                                                                 */
/* ======================================================================== */
/* create a directory and every missing parent; a Win32 error code back */
static int mkdirs19(LPCSTR path)
{
    char p[MAX_PATH]; int i, n = lstrlenA(path); DWORD a;
    if (n <= 0 || n >= MAX_PATH) return ERROR_BAD_PATHNAME;
    a = GetFileAttributesA(path);
    if (a != 0xFFFFFFFFUL) return (a & FILE_ATTRIBUTE_DIRECTORY) ? ERROR_ALREADY_EXISTS : ERROR_FILE_EXISTS;
    lstrcpyA(p, path);
    for (i = 3; i <= n; i++) {
        if (p[i] != '\\' && p[i] != '/' && p[i] != 0) continue;
        if (i > 0 && (p[i - 1] == '\\' || p[i - 1] == '/')) continue;
        { char c = p[i]; p[i] = 0;
          if (GetFileAttributesA(p) == 0xFFFFFFFFUL && !CreateDirectoryA(p, NULL)) {
              DWORD e = GetLastError();
              if (e != ERROR_ALREADY_EXISTS) return (int)e;
          }
          p[i] = c; }
    }
    return ERROR_SUCCESS;
}
REXAPI int WINAPI rex_SHCreateDirectoryExA(HWND w, LPCSTR path, const SECURITY_ATTRIBUTES *sa)
{
    typedef int (WINAPI *P)(HWND, LPCSTR, const SECURITY_ATTRIBUTES *);
    P h = (P)host19("SHELL32.DLL", "SHCreateDirectoryExA");
    (void)sa;
    if (h) return h(w, path, sa);
    return path ? mkdirs19(path) : ERROR_BAD_PATHNAME;
}
REXAPI int WINAPI rex_SHCreateDirectoryExW(HWND w, LPCWSTR path, const SECURITY_ATTRIBUTES *sa)
{
    typedef int (WINAPI *P)(HWND, LPCWSTR, const SECURITY_ATTRIBUTES *);
    P h = (P)host19("SHELL32.DLL", "SHCreateDirectoryExW");
    char a[MAX_PATH];
    if (h && !(GetVersion() & 0x80000000UL)) return h(w, path, sa);
    if (!path || !WideCharToMultiByte(CP_ACP, 0, path, -1, a, sizeof a, NULL, NULL)) return ERROR_BAD_PATHNAME;
    return mkdirs19(a);
}
REXAPI int WINAPI rex_SHCreateDirectory(HWND w, LPCWSTR path)          /* shell32 ordinal 165 */
{
    typedef int (WINAPI *P)(HWND, LPCWSTR);
    P h = (P)host19("SHELL32.DLL", (LPCSTR)165);
    DWORD v = GetVersion();
    /* the ordinal means this function from Windows 2000 on only */
    if (h && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5) return h(w, path);
    return rex_SHCreateDirectoryExW(w, path, NULL);
}
/* SHGetSettings: the Explorer view options.  Systems without them have none
 * switched on. */
REXAPI void WINAPI rex_SHGetSettings(void *state, DWORD mask)
{
    typedef void (WINAPI *P)(void *, DWORD);
    P h = (P)host19("SHELL32.DLL", "SHGetSettings");
    if (h) { h(state, mask); return; }
    /* SHELLFLAGSTATE is one DWORD of bit fields: 4 bytes, no more (measured:
     * Everything keeps it in the slot below its return address - 8 bytes
     * cleared that address and it returned to 0 on NT 3.1) */
    if (state) memset(state, 0, 4);
}

/* ======================================================================== */
/*  dbghelp / psapi / shlwapi / sensapi                                     */
/* ======================================================================== */
REXAPI PVOID WINAPI rex_ImageNtHeader(PVOID base)
{
    typedef PVOID (WINAPI *P)(PVOID);
    P h = (P)host19("DBGHELP.DLL", "ImageNtHeader");
    BYTE *b = (BYTE *)base; LONG off;
    if (!h) h = (P)host19("IMAGEHLP.DLL", "ImageNtHeader");
    if (h) return h(base);
    if (!b || IsBadReadPtr(b, 0x40) || b[0] != 'M' || b[1] != 'Z') { SetLastError(ERROR_BAD_EXE_FORMAT); return NULL; }
    off = *(LONG *)(b + 0x3C);
    if (off <= 0 || off > 0x10000000L || IsBadReadPtr(b + off, 0x18) || *(DWORD *)(b + off) != 0x00004550UL) {
        SetLastError(ERROR_BAD_EXE_FORMAT); return NULL;
    }
    return b + off;
}
typedef struct { LPVOID base; DWORD size; LPVOID entry; } RX19_MODINFO;
BOOL rexps_module_info(HANDLE p, HMODULE m, void *mi, DWORD cb);
REXAPI BOOL WINAPI rex_GetModuleInformation(HANDLE proc, HMODULE mod, RX19_MODINFO *mi, DWORD cb)
{
    typedef BOOL (WINAPI *P)(HANDLE, HMODULE, RX19_MODINFO *, DWORD);
    P h = (P)host19("PSAPI.DLL", "GetModuleInformation");
    IMAGE_NT_HEADERS *nt;
    if (h) return h(proc, mod, mi, cb);
    if (!mi || cb < sizeof *mi) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    /* without PSAPI: another process's module from its module list (shimapi29.c) */
    if (proc != GetCurrentProcess()) return rexps_module_info(proc, mod, mi, cb);
    if (!mod) mod = GetModuleHandleA(NULL);
    nt = (IMAGE_NT_HEADERS *)rex_ImageNtHeader((PVOID)mod);
    if (!nt) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    mi->base = (LPVOID)mod; mi->size = nt->OptionalHeader.SizeOfImage;
    mi->entry = nt->OptionalHeader.AddressOfEntryPoint ? (BYTE *)mod + nt->OptionalHeader.AddressOfEntryPoint : NULL;
    return TRUE;
}
/* StrCmpLogicalW: digit runs compare as numbers, the rest without case */
static WCHAR up19(WCHAR c)
{
    if (c >= 'a' && c <= 'z') return (WCHAR)(c - 32);
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return (WCHAR)(c - 32);
    if (c >= 0x430 && c <= 0x44F) return (WCHAR)(c - 32);
    return c;
}
REXAPI int WINAPI rex_StrCmpLogicalW(LPCWSTR a, LPCWSTR b)
{
    typedef int (WINAPI *P)(LPCWSTR, LPCWSTR);
    P h = (P)host19("SHLWAPI.DLL", "StrCmpLogicalW");
    if (h) return h(a, b);
    if (!a || !b) return a ? 1 : (b ? -1 : 0);
    while (*a && *b) {
        if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {
            LPCWSTR sa, sb; int la, lb, i;
            while (*a == '0') a++;
            while (*b == '0') b++;
            sa = a; sb = b;
            while (*a >= '0' && *a <= '9') a++;
            while (*b >= '0' && *b <= '9') b++;
            la = (int)(a - sa); lb = (int)(b - sb);
            if (la != lb) return la < lb ? -1 : 1;
            for (i = 0; i < la; i++) if (sa[i] != sb[i]) return sa[i] < sb[i] ? -1 : 1;
        } else {
            WCHAR ca = up19(*a), cb = up19(*b);
            if (ca != cb) return ca < cb ? -1 : 1;
            a++; b++;
        }
    }
    return *a ? 1 : (*b ? -1 : 0);
}
/* System Event Notification (sensapi.dll, Windows 98 / 2000): where it does
 * not exist nobody can say whether the network is alive - the calls fail */
REXAPI BOOL WINAPI rex_IsNetworkAlive(LPDWORD flags)
{
    typedef BOOL (WINAPI *P)(LPDWORD);
    P h = (P)host19("SENSAPI.DLL", "IsNetworkAlive");
    if (h) return h(flags);
    if (flags) *flags = 0;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
REXAPI BOOL WINAPI rex_IsDestinationReachableA(LPCSTR dest, PVOID qoc)
{
    typedef BOOL (WINAPI *P)(LPCSTR, PVOID);
    P h = (P)host19("SENSAPI.DLL", "IsDestinationReachableA");
    if (h) return h(dest, qoc);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
REXAPI BOOL WINAPI rex_IsDestinationReachableW(LPCWSTR dest, PVOID qoc)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, PVOID);
    P h = (P)host19("SENSAPI.DLL", "IsDestinationReachableW");
    if (h) return h(dest, qoc);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/* ---- GetSystemMetrics / GetSysColor ------------------------------------------
 * What the host's USER32 does with an index newer than itself, read from each
 * system's own code and (NT 3.1) from a run of METRICS.EXE:
 *
 *                 GetSystemMetrics                     GetSysColor
 *   NT 3.1        no range check; 44 metrics, then     0 .. 20, else 0
 *                 the colour table (index 44 reads
 *                 0xC0C0C0, 78 reads 6160396)
 *   NT 3.5        no range check; 71 slots, then       0 .. 20, else 0
 *                 the colour table
 *   NT 3.51       0 .. 74, else 0                      0 .. 24, else 0
 *   Windows 95    0 .. 74, else 0                      0 .. 24, else 0
 *   NT 4.0        0 .. 75, else 0                      0 .. 24, else 0
 *
 * Programs take the answers at face value.  Firefox's window-occlusion
 * tracker starts from the virtual screen's rectangle (SM_*VIRTUALSCREEN,
 * Windows 98 / 2000): garbage or 0x0 there, and every window counts as
 * covered, the refresh driver is throttled and nothing is painted.  A drag
 * threshold of 0 turns each click into a drag; a colour the host does not
 * know is black (tooltips: black on black).
 *
 * Here an index the host cannot answer gets the value a single-monitor
 * system with the classic look reports; one it can answer is passed through. */
static int nt3minor19(void)                 /* NT 3.x: 10, 50 or 51; anything else: 0 */
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    return HIBYTE(LOWORD(v)) < 50 ? 10 : HIBYTE(LOWORD(v));
}

int rexsh_view_metric(int i, const void *ra);                    /* shimapi401.c: the size of the full-screen mode REXDX plays */
REXAPI int WINAPI rex_GetSystemMetrics(int i)
{
    const void *ra = ((void *const *)&i)[-1];
    typedef int (WINAPI *P)(int);
    typedef LONG (WINAPI *PD)(void);
    static P r; static int limit; int v;
    if (!r) {
        int m = nt3minor19();
        limit = m == 10 ? 44 : (m == 50 ? 71 : 0x7FFFFFFF);  /* past it the host reads another table */
        r = (P)host19("USER32.DLL", "GetSystemMetrics");
    }
    if (!r) return 0;
    if (i >= 0 && i <= SM_CYFULLSCREEN && (v = rexsh_view_metric(i, ra)) != 0) return v;
    v = (i >= 0 && i < limit) ? r(i) : 0;
    if (v) return v;
    switch (i) {
    case 45: case 46: return 2;                              /* SM_CXEDGE, SM_CYEDGE */
    case 47: v = r(38); return v ? v : 160;                  /* SM_CXMINSPACING <- SM_CXICONSPACING */
    case 48: v = r(39); return v ? v : 24;                   /* SM_CYMINSPACING */
    case 49: case 50: return 16;                             /* SM_CXSMICON, SM_CYSMICON */
    case 51: return 16;                                      /* SM_CYSMCAPTION */
    case 52: return 13;                                      /* SM_CXSMSIZE */
    case 53: return 15;                                      /* SM_CYSMSIZE */
    case 54: case 55: return 18;                             /* SM_CXMENUSIZE, SM_CYMENUSIZE */
    case 57: return 160;                                     /* SM_CXMINIMIZED: as later systems have it, the size of a taskbar's button as well */
    case 58: return 24;                                      /* SM_CYMINIMIZED */
    case 59: case 61: return r(0) + 2 * r(32);               /* SM_CXMAXTRACK, SM_CXMAXIMIZED: screen + frames */
    case 60: case 62: return r(1) + 2 * r(33);               /* SM_CYMAXTRACK, SM_CYMAXIMIZED */
    case 68: case 69: return 4;                              /* SM_CXDRAG, SM_CYDRAG */
    case 71: case 72: {                                      /* SM_CXMENUCHECK, SM_CYMENUCHECK */
        PD d = (PD)host19("USER32.DLL", "GetMenuCheckMarkDimensions");
        LONG m = d ? d() : 0;
        v = i == 71 ? (int)LOWORD(m) : (int)HIWORD(m);
        return v ? v : 13;
    }
    case 78: return r(0);                                    /* SM_CXVIRTUALSCREEN = SM_CXSCREEN */
    case 79: return r(1);                                    /* SM_CYVIRTUALSCREEN = SM_CYSCREEN */
    case 80: return 1;                                       /* SM_CMONITORS */
    case 81: return 1;                                       /* SM_SAMEDISPLAYFORMAT */
    case 83: case 84: return 1;                              /* SM_CXFOCUSBORDER, SM_CYFOCUSBORDER */
    }
    return 0;
}

/* how many system colours the host knows (21 on NT 3.1 / 3.5; later systems
 * are asked: GetSysColorBrush is NULL past the last one) */
static int syscolors19(void)
{
    typedef HBRUSH (WINAPI *PB)(int);
    static int n; PB b; int i;
    if (n) return n;
    b = (PB)host19("USER32.DLL", "GetSysColorBrush");
    if (!b) { n = 21; return n; }
    for (i = 21; i < 40 && b(i); i++) ;
    n = i;
    return n;
}

int rexsh_syscolors(void) { return syscolors19(); }

int rexsh_stylecolor(int i, COLORREF *c);                             /* shimapi5.c */
REXAPI DWORD WINAPI rex_GetSysColor(int i)
{
    COLORREF sc;
    typedef DWORD (WINAPI *P)(int);
    static P r;
    if (!r) r = (P)host19("USER32.DLL", "GetSysColor");
    if (!r) return 0;
    if (rexsh_stylecolor(i, &sc)) return sc;
    if (i >= 0 && i < syscolors19()) return r(i);
    switch (i) {
    case 21: return RGB(0, 0, 0);                            /* COLOR_3DDKSHADOW */
    case 22: return r(15);                                   /* COLOR_3DLIGHT: the button face */
    case 23: return RGB(0, 0, 0);                            /* COLOR_INFOTEXT */
    case 24: return RGB(255, 255, 225);                      /* COLOR_INFOBK */
    case 26: return RGB(0, 0, 128);                          /* COLOR_HOTLIGHT */
    case 27: return r(2);                                    /* COLOR_GRADIENTACTIVECAPTION = the caption */
    case 28: return r(3);                                    /* COLOR_GRADIENTINACTIVECAPTION */
    case 29: return r(13);                                   /* COLOR_MENUHILIGHT = the highlight */
    case 30: return r(4);                                    /* COLOR_MENUBAR = the menu */
    }
    return 0;
}

/* does this host need them?  (asked by REXCORE for run-time lookups;
 * REXSETUP / REXLDR ask the same questions in rexh_metrics()) */
int rexsh_metrics_override(const char *name)
{
    typedef int (WINAPI *P)(int);
    static int need = -1, needc = -1;
    if (!rexl_ncmp(name, "GetSystemMetrics")) {
        if (need < 0) { P r = (P)host19("USER32.DLL", "GetSystemMetrics"); need = nt3minor19() == 10 || nt3minor19() == 50 || (r && r(78) == 0); }
        return need;
    }
    if (!rexl_ncmp(name, "GetSysColor")) {
        if (needc < 0) needc = syscolors19() < 31;
        return needc;
    }
    return 0;
}

/* the D3DPERF_* debug markers: there is no profiler attached */
REXAPI int WINAPI rex_D3DPERF_BeginEvent(DWORD col, LPCWSTR name) { (void)col; (void)name; return -1; }
REXAPI int WINAPI rex_D3DPERF_EndEvent(void) { return -1; }
REXAPI DWORD WINAPI rex_D3DPERF_GetStatus(void) { return 0; }
REXAPI void WINAPI rex_D3DPERF_SetMarker(DWORD col, LPCWSTR name) { (void)col; (void)name; }
