/*
 * shimapi188.c - RetroExtender shim: window properties named by a global atom
 *                on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SetProp / GetProp / RemoveProp take a string or an atom.  Windows NT 3.1
 * keeps the atom's number only: a string is looked up in the program's own
 * (local) atom table (USER32!GetPropW calls KERNEL32!FindAtomW), an atom is
 * taken as it is.  Local atoms and global ones both begin at C000h, so a
 * property set under a string can be found under a global atom that happens to
 * have the same number.  Measured on NT 3.1: the common controls keep their
 * list for SetWindowSubclass under GlobalAddAtom("CC32SubclassInfo"); on
 * Firefox 115's main window they got Firefox's own pointer instead, walked it
 * as that list and faulted.  Later Windows make both from the global table.
 *
 * On NT 3.x a global atom is therefore given to the system as its name, so
 * every name comes from the one local table and a property set under a string is
 * found under the string's global atom, as on later Windows.  (COMCTL32 5.81
 * itself does that: SetProp "CC32SubclassInfo", GetProp with the atom.  It did
 * not find what it had set, and every window it subclassed was given to
 * DefWindowProc: wizards had no Back and Next - seen with VMware 1.0 on NT
 * 3.51.)  A number without a name becomes a string made of the number.
 * Numbers below C000h cannot be mistaken and stay.
 *
 * Another process has a local table of its own and found no property by its name
 * (src/test/proptst.c).  Chrome 159 sets "Chrome.WindowTranslucent" in the
 * browser and asks for it in its GPU process: it was not there, the see-through
 * edge of every bubble was drawn as if it were solid - black.  So each property
 * with a name has a second entry with the same value under a number below C000h
 * made from the global atom (C000h to FFFFh -> 8000h to BFFFh), which such a
 * number is to every process alike; GetProp looks there for the window of
 * another process.  EnumProps does not show it, and shows atoms as atoms.
 *
 * (REX_PROP_IMPL: the system's functions are meant here.  shimhost.h turns the
 * A names into REXSHIM's own table, shimapi91.c, which keeps the pointer to a
 * name - here a buffer on the stack: every property an ANSI program named by an
 * atom was lost again, and PeaZip ended with an access violation in its window
 * procedure.)
 */
#define REX_PROP_IMPL
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

static int nt3_188(void) { static int is = -1; if (is < 0) { DWORD v = GetVersion(); is = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; } return is; }
static int atom188(const void *n) { return ((ULONG_PTR)n >> 16) == 0 && ((ULONG_PTR)n & 0xFFFF) >= 0xC000 && nt3_188(); }
static LPCWSTR keyw188(LPCWSTR n, WCHAR *b)
{
    static const WCHAR P[] = L"#RexAtom"; int i, k;
    if (!atom188(n)) return n;
    if (GlobalGetAtomNameW((ATOM)(ULONG_PTR)n, b, 256) && b[0]) return b;
    for (i = 0; P[i]; i++) b[i] = P[i];
    for (k = 12; k >= 0; k -= 4) b[i++] = (WCHAR)L"0123456789ABCDEF"[((ULONG_PTR)n >> k) & 15];
    b[i] = 0;
    return b;
}
static LPCSTR keya188(LPCSTR n, char *b)
{
    WCHAR w[260];
    if (!atom188(n)) return n;
    b[0] = 0; WideCharToMultiByte(CP_ACP, 0, keyw188((LPCWSTR)n, w), -1, b, 2 * 256, NULL, NULL); b[2 * 256 - 1] = 0;
    return b;
}
/* the second entry's number for a name or an atom: 0 = none.  make: the name gets into the global table */
static ATOM twin188(const void *n, int wide, int make)
{
    ATOM a; DWORD e = GetLastError();
    if (!nt3_188() || !n) return 0;
    if (((ULONG_PTR)n >> 16) == 0) a = (ATOM)(ULONG_PTR)n;
    else if (make) a = wide ? GlobalAddAtomW((LPCWSTR)n) : GlobalAddAtomA((LPCSTR)n);
    else a = wide ? GlobalFindAtomW((LPCWSTR)n) : GlobalFindAtomA((LPCSTR)n);
    SetLastError(e);
    return a >= 0xC000 ? (ATOM)(a - 0x4000) : 0;
}
#define NUM188(t) ((LPCWSTR)(ULONG_PTR)(t))
static void set188(HWND h, const void *n, int wide, HANDLE v)
{
    ATOM t = twin188(n, wide, 1);
    if (!t) return;
    if (((ULONG_PTR)n >> 16) && GetPropW(h, NUM188(t))) GlobalDeleteAtom((ATOM)(t + 0x4000));      /* it is there: counted once */
    SetPropW(h, NUM188(t), v);
}
static void drop188(HWND h, const void *n, int wide)
{
    ATOM t = twin188(n, wide, 0);
    if (t && RemovePropW(h, NUM188(t)) && ((ULONG_PTR)n >> 16)) GlobalDeleteAtom((ATOM)(t + 0x4000));
}
static HANDLE other188(HWND h, const void *n, int wide, HANDLE got)
{
    DWORD pid = 0; ATOM t;
    if (got || !nt3_188() || (((ULONG_PTR)n >> 16) == 0 && (ULONG_PTR)n < 0xC000)) return got;
    if (!GetWindowThreadProcessId(h, &pid) || pid == GetCurrentProcessId()) return got;
    t = twin188(n, wide, 0);
    return t ? GetPropW(h, NUM188(t)) : NULL;
}
REXAPI BOOL   WINAPI rex_SetPropW(HWND h, LPCWSTR n, HANDLE v) { WCHAR b[260]; BOOL r = SetPropW(h, keyw188(n, b), v); if (r) set188(h, n, 1, v); return r; }
REXAPI BOOL   WINAPI rex_SetPropA(HWND h, LPCSTR n, HANDLE v)  { char b[2 * 256];  BOOL r = SetPropA(h, keya188(n, b), v); if (r) set188(h, n, 0, v); return r; }
REXAPI HANDLE WINAPI rex_GetPropW(HWND h, LPCWSTR n)    { WCHAR b[260]; return other188(h, n, 1, GetPropW(h, keyw188(n, b))); }
REXAPI HANDLE WINAPI rex_GetPropA(HWND h, LPCSTR n)     { char b[2 * 256];  return other188(h, n, 0, GetPropA(h, keya188(n, b))); }
REXAPI HANDLE WINAPI rex_RemovePropW(HWND h, LPCWSTR n) { WCHAR b[260]; HANDLE r = RemovePropW(h, keyw188(n, b)); drop188(h, n, 1); return r; }
REXAPI HANDLE WINAPI rex_RemovePropA(HWND h, LPCSTR n)  { char b[2 * 256];  HANDLE r = RemovePropA(h, keya188(n, b)); drop188(h, n, 0); return r; }

/* EnumProps: without the second entries, atoms with their number */
typedef struct { void *fn; LPARAM lp; int ex, wide; } EN188;
static BOOL CALLBACK each188(HWND h, LPWSTR n, HANDLE v, ULONG_PTR p)
{
    EN188 *e = (EN188 *)p; const void *k = n; int i; DWORD a = 0; char b[260];
    if (((ULONG_PTR)n >> 16) == 0) { if ((ULONG_PTR)n >= 0x8000 && (ULONG_PTR)n < 0xC000 && nt3_188()) return TRUE; }
    else {
        for (i = 0; i < 8 && n[i] == L"#RexAtom"[i]; i++) ;
        if (i == 8 && nt3_188()) { for (; i < 12 && n[i]; i++) a = a << 4 | (DWORD)(n[i] <= '9' ? n[i] - '0' : n[i] - 'A' + 10); k = (const void *)(ULONG_PTR)a; }
        else if (!e->wide) { b[0] = 0; WideCharToMultiByte(CP_ACP, 0, n, -1, b, sizeof b, NULL, NULL); b[sizeof b - 1] = 0; k = b; }
    }
    if (e->ex) return ((BOOL (CALLBACK *)(HWND, const void *, HANDLE, LPARAM))e->fn)(h, k, v, e->lp);
    return ((BOOL (CALLBACK *)(HWND, const void *, HANDLE))e->fn)(h, k, v);
}
static int enum188(HWND h, void *fn, LPARAM lp, int ex, int wide)
{
    EN188 e; if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
    e.fn = fn; e.lp = lp; e.ex = ex; e.wide = wide;
    return EnumPropsExW(h, (PROPENUMPROCEXW)each188, (LPARAM)&e);
}
REXAPI int WINAPI rex_EnumPropsW(HWND h, PROPENUMPROCW f) { return enum188(h, (void *)f, 0, 0, 1); }
REXAPI int WINAPI rex_EnumPropsA(HWND h, PROPENUMPROCA f) { return enum188(h, (void *)f, 0, 0, 0); }
REXAPI int WINAPI rex_EnumPropsExW(HWND h, PROPENUMPROCEXW f, LPARAM lp) { return enum188(h, (void *)f, lp, 1, 1); }
REXAPI int WINAPI rex_EnumPropsExA(HWND h, PROPENUMPROCEXA f, LPARAM lp) { return enum188(h, (void *)f, lp, 1, 0); }

/* rexhost.h's twin */
int rexsh_prop_override(const char *n)
{
    if (!nt3_188() || (n[0] != 'S' && n[0] != 'G' && n[0] != 'R')) return 0;
    return !rexl_ncmp(n, "GetPropW") || !rexl_ncmp(n, "GetPropA") || !rexl_ncmp(n, "SetPropW") || !rexl_ncmp(n, "SetPropA") ||
           !rexl_ncmp(n, "RemovePropW") || !rexl_ncmp(n, "RemovePropA");
}
