/*
 * shimapi188.c - RetroExtender shim: window properties named by a global atom
 *                on Windows NT 3.x
 * by ages2001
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
 * On NT 3.x an atom from C000h on is therefore given to the system as a string
 * made of its number, so every name comes from the one local table.  (As
 * before, a property set by one program cannot be read under its name by
 * another one there.)  Smaller numbers cannot be mistaken and stay.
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
    for (i = 0; P[i]; i++) b[i] = P[i];
    for (k = 12; k >= 0; k -= 4) b[i++] = (WCHAR)L"0123456789ABCDEF"[((ULONG_PTR)n >> k) & 15];
    b[i] = 0;
    return b;
}
static LPCSTR keya188(LPCSTR n, char *b)
{
    WCHAR w[16]; int i;
    if (!atom188(n)) return n;
    keyw188((LPCWSTR)n, w);
    for (i = 0; (b[i] = (char)w[i]) != 0; i++) ;
    return b;
}
REXAPI BOOL   WINAPI rex_SetPropW(HWND h, LPCWSTR n, HANDLE v) { WCHAR b[16]; return SetPropW(h, keyw188(n, b), v); }
REXAPI BOOL   WINAPI rex_SetPropA(HWND h, LPCSTR n, HANDLE v)  { char b[16];  return SetPropA(h, keya188(n, b), v); }
REXAPI HANDLE WINAPI rex_GetPropW(HWND h, LPCWSTR n)    { WCHAR b[16]; return GetPropW(h, keyw188(n, b)); }
REXAPI HANDLE WINAPI rex_GetPropA(HWND h, LPCSTR n)     { char b[16];  return GetPropA(h, keya188(n, b)); }
REXAPI HANDLE WINAPI rex_RemovePropW(HWND h, LPCWSTR n) { WCHAR b[16]; return RemovePropW(h, keyw188(n, b)); }
REXAPI HANDLE WINAPI rex_RemovePropA(HWND h, LPCSTR n)  { char b[16];  return RemovePropA(h, keya188(n, b)); }

/* rexhost.h's twin */
int rexsh_prop_override(const char *n)
{
    if (!nt3_188() || (n[0] != 'S' && n[0] != 'G' && n[0] != 'R')) return 0;
    return !rexl_ncmp(n, "GetPropW") || !rexl_ncmp(n, "GetPropA") || !rexl_ncmp(n, "SetPropW") || !rexl_ncmp(n, "SetPropA") ||
           !rexl_ncmp(n, "RemovePropW") || !rexl_ncmp(n, "RemovePropA");
}
