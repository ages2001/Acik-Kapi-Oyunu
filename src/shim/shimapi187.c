/*
 * shimapi187.c - RetroExtender shim: window texts with characters the bitmap
 *                fonts of Windows NT 3.x do not have
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Buttons, static texts and title bars are drawn by the system itself, with
 * MS Sans Serif or System.  Those fonts hold 20h - 7Eh and A0h - FFh on NT 3.x
 * and nothing else; for every other character a bar is drawn (measured on
 * NT 3.1: "Browse..." with the one-character ellipsis in Mozilla's installer).
 * Text a program draws gets such characters from another font (shimapi148.c);
 * the system's own drawing cannot, so the text is given to it with the
 * nearest characters it can show: "..." for the ellipsis, - for the dashes, ' and
 * " for the quotes, the middle dot for the bullet, letters without their
 * marks for the Latin letters beyond FFh.  Only where the font the window
 * uses lacks the character, and only for buttons, static texts and captions -
 * never for a text the user edits or a list.  What has no near character
 * stays.
 *
 * NT 4.0 has the same fonts (measured on SP1: bars for the bullets in Winamp's
 * setup).
 *
 * SetWindowText and SetDlgItemText (bound on NT 3.x and 4.0, rexh_ctltext in
 * rexhost.h), WM_SETTEXT through SendMessage (shimapi22.c), windows a program
 * creates (RexCtlFix, shimapi143.c) and the controls of a dialog template
 * (shimapi25.c).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
int rexsh_font_has(HDC dc, WCHAR c);                             /* shimapi18.c */
#define TYPO187(c) ((c) >= 0x2010 && (c) <= 0x2026)
#define SUSPECT187(c) ((c) >= 0x100 || ((c) >= 0x80 && (c) < 0xA0))

static int nt3_187(void) { static int is = -1; if (is < 0) { DWORD v = GetVersion(); is = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5; } return is; }

/* the nearest text for c; NULL: none */
static const char *near187(WCHAR c)
{
    static const char LATIN[] =                                  /* U+0100 - U+017F */
        "AaAaAaCcCcCcCcDd" "DdEeEeEeEeEeGgGg" "GgGgHhHhIiIiIiIi" "IiIiJjKkkLlLlLlL"
        "lLlNnNnNnnNnOoOo" "OoOoRrRrRrSsSsSs" "SsTtTtTtUuUuUuUu" "UuUuWwYyYZzZzZzs";
    static char one[8][2]; static int k; char *o;
    if (c >= 0x100 && c < 0x180) { o = one[k = (k + 1) & 7]; o[0] = LATIN[c - 0x100]; o[1] = 0; return o; }
    if ((c >= 0x2000 && c <= 0x200A) || c == 0x202F || c == 0x205F || c == 0x3000) return " ";
    if ((c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x2064) || c == 0xFEFF || (c >= 0xFE00 && c <= 0xFE0F)) return "";
    if ((c >= 0x2010 && c <= 0x2015) || c == 0x2212) return "-";
    switch (c) {
    case 0x2026: return "...";
    case 0x2018: case 0x2019: case 0x201A: case 0x201B: case 0x2032: return "'";
    case 0x201C: case 0x201D: case 0x201E: case 0x201F: case 0x2033: return "\"";
    case 0x2022: case 0x2023: case 0x2219: case 0x25CF: return "\xB7";
    case 0x2039: return "<";
    case 0x203A: return ">";
    case 0x2122: return "(TM)";
    case 0x20AC: return "EUR";
    case 0x2190: return "<-";
    case 0x2192: return "->";
    case 0x2191: case 0x25B2: return "^";
    case 0x2193: case 0x25BC: return "v";
    case 0x25B6: case 0x25BA: return ">";
    case 0x25C0: case 0x25C4: return "<";
    case 0x2713: case 0x2714: return "v";
    case 0x2715: case 0x2716: case 0x2717: case 0x2718: return "x";
    case 0x0192: return "f";
    case 0x02C6: return "^";
    case 0x02DC: return "~";
    }
    return NULL;
}
/* the text IN as the font of DC can show it, for a dialog template (shimapi25.c): its length, 0 nothing to change */
int rexsh_near_text(HDC dc, const WCHAR *in, WCHAR *out, int cap)
{
    int i, o = 0, changed = 0; const char *s;
    for (i = 0; in[i] && o < cap - 6; i++) {
        if (SUSPECT187(in[i]) && (s = near187(in[i])) != NULL && !rexsh_font_has(dc, in[i])) { while (*s) out[o++] = (WCHAR)(BYTE)*s++; changed = 1; }
        else out[o++] = in[i];
    }
    out[o] = 0;
    return changed ? o : 0;
}
/* does the system draw this window's text?  1: with the window's font, 2: as a caption */
static int kind187(HWND h)
{
    char c[16]; DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE), t;
    if (!GetClassNameA(h, c, sizeof c)) c[0] = 0;
    if (!lstrcmpiA(c, "Button")) return (st & 0x0F) == BS_OWNERDRAW ? 0 : 1;
    if (!lstrcmpiA(c, "Static")) { t = st & 0x1F; return t <= 2 || t == 0x0B || t == 0x0C ? 1 : 0; }      /* text kinds */
    return (st & WS_CAPTION) == WS_CAPTION ? 2 : 0;
}
/* the text the system can show, from HeapAlloc; NULL: as given */
static WCHAR *fixn187(HWND h, const WCHAR *in, int young)       /* young: the window has just been made */
{
    int i, k, n, o = 0, grow = 0, changed = 0; WCHAR *out; HDC dc; HGDIOBJ f = NULL, old;
    if (!nt3_187() || !h || !in || !((ULONG_PTR)in >> 16)) return NULL;
    for (n = 0; in[n]; n++) if (SUSPECT187(in[n])) grow += 4;
    if (!grow || (k = kind187(h)) == 0) return NULL;
    out = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(n + grow + 1) * sizeof(WCHAR));
    if (!out) return NULL;
    dc = GetDC(h);
    if (k == 1) f = (HGDIOBJ)SendMessageA(h, WM_GETFONT, 0, 0);
    /* on NT 4.0 most programs hand a font over after this, often one with every letter: only the dots, dashes
     * and quotation marks then, which read the same in any font */
    young = young && !f && LOBYTE(LOWORD(GetVersion())) == 4;
    if (!f) f = GetStockObject(SYSTEM_FONT);
    old = SelectObject(dc, f);
    for (i = 0; i < n; i++) {
        const char *s;
        if (SUSPECT187(in[i]) && (!young || TYPO187(in[i])) && (s = near187(in[i])) != NULL && !rexsh_font_has(dc, in[i])) { while (*s) out[o++] = (WCHAR)(BYTE)*s++; changed = 1; }
        else out[o++] = in[i];
    }
    out[o] = 0;
    if (old) SelectObject(dc, old);
    ReleaseDC(h, dc);
    if (!changed) { HeapFree(GetProcessHeap(), 0, out); return NULL; }
    return out;
}
static WCHAR *fix187(HWND h, const WCHAR *in) { return fixn187(h, in, 0); }
/* the text of a menu item with the dots, dashes and quotation marks its font has; IN: as given.  (A menu on NT 3.x and
 * 4.0 is drawn with MS Sans Serif, which has none: "Save as|") */
const WCHAR *rexsh_menutext(const WCHAR *in, WCHAR *out, int cap)
{
    static signed char have[0x20]; int i, o = 0, hit = 0, k;
    if (!nt3_187() || !in || !((ULONG_PTR)in >> 16)) return in;
    for (i = 0; in[i]; i++) if (TYPO187(in[i])) hit = 1;
    if (!hit || i + 1 >= cap) return in;
    for (hit = i = 0; in[i]; i++) {
        const char *s = NULL;
        if (TYPO187(in[i]) && (s = near187(in[i])) != NULL) {
            if (!have[k = in[i] - 0x2010]) {
                NONCLIENTMETRICSA m; HFONT f = NULL; HDC dc = GetDC(NULL); HGDIOBJ old;
                m.cbSize = sizeof m; if (SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof m, &m, 0)) f = CreateFontIndirectA(&m.lfMenuFont);
                old = SelectObject(dc, f ? (HGDIOBJ)f : GetStockObject(SYSTEM_FONT));
                have[k] = (signed char)(rexsh_font_has(dc, in[i]) ? 1 : -1);
                if (old) SelectObject(dc, old);
                if (f) DeleteObject(f);
                ReleaseDC(NULL, dc);
            }
            if (have[k] > 0) s = NULL;
        }
        if (o + 4 >= cap) return in;
        if (s) { while (*s) out[o++] = (WCHAR)(BYTE)*s++; hit = 1; } else out[o++] = in[i];
    }
    out[o] = 0;
    return hit ? out : in;
}
static WCHAR *fixa187(HWND h, const char *in)
{
    int i, n; WCHAR *w, *r;
    if (!nt3_187() || !h || !in || !((ULONG_PTR)in >> 16)) return NULL;
    for (i = 0; in[i] && !(in[i] & 0x80); i++) ;
    if (!in[i]) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, in, -1, NULL, 0);
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(n + 1) * sizeof(WCHAR));
    if (!w) return NULL;
    MultiByteToWideChar(CP_ACP, 0, in, -1, w, n + 1); w[n] = 0;
    r = fix187(h, w);
    HeapFree(GetProcessHeap(), 0, w);
    return r;
}
/* WM_SETTEXT a program sends (shimapi22.c): 1, done with the result in *r */
int rexsh_settext(HWND h, LPARAM l, int wide, LRESULT *r)
{
    WCHAR *t = wide ? fix187(h, (LPCWSTR)l) : fixa187(h, (LPCSTR)l);
    if (!t) return 0;
    *r = SendMessageW(h, WM_SETTEXT, 0, (LPARAM)t);
    HeapFree(GetProcessHeap(), 0, t);
    return 1;
}
/* a window that has its text already */
void rexsh_textfix(HWND h)
{
    WCHAR b[600], *t; int n;
    if (!nt3_187() || !h || !kind187(h)) return;
    n = GetWindowTextW(h, b, 600);
    if (n <= 0 || n >= 599) return;
    t = fixn187(h, b, 1);
    if (!t) return;
    SetWindowTextW(h, t);
    HeapFree(GetProcessHeap(), 0, t);
}
/* A wizard whose pages have no title of their own keeps the one the program
 * gave its window in PSN_SETACTIVE: ReactOS's COMCTL32 puts the page's empty
 * one there afterwards (set-up of the .NET Framework 4: no title at all). */
REXAPI HANDLE WINAPI rex_GetPropA(HWND h, LPCSTR n);     /* (shimapi188.c: the name as RXCOMCTL's SetPropW gave it; GetPropA here is REXSHIM's own table) */
static int notitle187(HWND h, const void *caller)
{
    static HMODULE cc; MEMORY_BASIC_INFORMATION m;
    if (!h || !rex_GetPropA(h, "PropertySheetInfo")) return 0;
    if (!cc && (cc = GetModuleHandleA("RXCOMCTL.DLL")) == NULL) return 0;
    return VirtualQuery(caller, &m, sizeof m) == sizeof m && m.AllocationBase == (PVOID)cc && GetWindowTextLengthA(h) > 0;
}
REXAPI BOOL WINAPI rex_SetWindowTextW(HWND h, LPCWSTR s)
{
    WCHAR *t; BOOL r;
#ifndef _WIN64
    if ((!s || !*s) && notitle187(h, ((void **)&h)[-1])) return TRUE;             /* (the word before the first argument: who called) */
#endif
    t = fix187(h, s); r = SetWindowTextW(h, t ? t : s);
    if (t) HeapFree(GetProcessHeap(), 0, t);
    return r;
}
REXAPI BOOL WINAPI rex_SetWindowTextA(HWND h, LPCSTR s)
{
    WCHAR *t = fixa187(h, s); BOOL r = t ? SetWindowTextW(h, t) : SetWindowTextA(h, s);
    if (t) HeapFree(GetProcessHeap(), 0, t);
    return r;
}
REXAPI BOOL WINAPI rex_SetDlgItemTextW(HWND d, int id, LPCWSTR s)
{
    WCHAR *t = fix187(GetDlgItem(d, id), s); BOOL r = SetDlgItemTextW(d, id, t ? t : s);
    if (t) HeapFree(GetProcessHeap(), 0, t);
    return r;
}
REXAPI BOOL WINAPI rex_SetDlgItemTextA(HWND d, int id, LPCSTR s)
{
    WCHAR *t = fixa187(GetDlgItem(d, id), s); BOOL r = t ? SetDlgItemTextW(d, id, t) : SetDlgItemTextA(d, id, s);
    if (t) HeapFree(GetProcessHeap(), 0, t);
    return r;
}
/* rexhost.h's twin */
int rexsh_ctltext_override(const char *n)
{
    if (!nt3_187() || n[0] != 'S' || n[1] != 'e' || n[2] != 't') return 0;
    return !rexl_ncmp(n, "SetWindowTextW") || !rexl_ncmp(n, "SetWindowTextA") || !rexl_ncmp(n, "SetDlgItemTextW") || !rexl_ncmp(n, "SetDlgItemTextA");
}
