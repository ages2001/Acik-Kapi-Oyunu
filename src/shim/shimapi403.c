/*
 * shimapi403.c - RetroExtender shim, batch 403: keyboard layouts by their
 *                handles on systems without GetKeyboardLayout
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1 has LoadKeyboardLayout and ActivateKeyboardLayout, but no
 * way to ask which layouts there are.  REXSHIM's GetKeyboardLayout and
 * GetKeyboardLayoutList answer with a handle as later systems make them
 * (04090409h).  NT 3.1's own handles are addresses in its window server, and
 * ActivateKeyboardLayout uses what it is given without a look at it.  GTK 3
 * asks for the list, activates each layout to read its name and goes back:
 * the pointer to the keyboard's tables was garbage then, and the next key
 * ended the thread that hands out all input (winsrv.dll+8567Ch, read at
 * F000D459h): no key and no mouse for any program until a restart (QEMU 7.2).
 *
 * So a program only sees handles of the later kind, and only a layout it has
 * loaded itself is given to the system, by the system's own handle.  The one
 * that is active already is simply active.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"

#ifndef KL_NAMELENGTH
#define KL_NAMELENGTH 9
#endif
#define NBAD 1457                               /* ERROR_INVALID_KEYBOARD_HANDLE */
static struct { DWORD as; HKL real; } g_kl[16]; static int g_nkl;

static int own403(void) { static int o = -1; if (o < 0) o = rexl_proc("USER32.DLL", "GetKeyboardLayout") == NULL; return o; }
/* "0000041F" -> 041F041Fh, "0001041F" (a variant) -> F001041Fh */
static DWORD as403(const char *s)
{
    DWORD v = 0; int i, c;
    for (i = 0; i < 8; i++) {
        c = (BYTE)s[i];
        if (c >= '0' && c <= '9') c -= '0'; else if ((c | 32) >= 'a' && (c | 32) <= 'f') c = (c | 32) - 'a' + 10; else return 0;
        v = v << 4 | (DWORD)c;
    }
    return s[8] ? 0 : (HIWORD(v) ? 0xF000 | HIWORD(v) : LOWORD(v)) << 16 | LOWORD(v);
}
/* the active layout; 0 if the system does not say (shimapi12.c takes the user's language then) */
DWORD rexsh_kbd_active(void)
{
    char n[KL_NAMELENGTH + 4]; n[0] = 0;
    return GetKeyboardLayoutNameA(n) ? as403(n) : 0;
}
static DWORD active403(void) { DWORD v = rexsh_kbd_active(), l = GetUserDefaultLangID(); return v ? v : l << 16 | l; }
static int find403(DWORD k) { int i; for (i = 0; i < g_nkl; i++) if (g_kl[i].as == k) return i; return -1; }

HKL WINAPI rex_ActivateKeyboardLayout(HKL k, UINT fl)
{
    DWORD was; int i;
    if (!own403()) return ActivateKeyboardLayout(k, fl);
    was = active403();
    if ((DWORD)(ULONG_PTR)k == was) return k;
    if ((ULONG_PTR)k <= 1) return ActivateKeyboardLayout(k, 0) ? (HKL)(ULONG_PTR)was : NULL;              /* HKL_PREV, HKL_NEXT */
    i = find403((DWORD)(ULONG_PTR)k);
    if (i < 0) { SetLastError(NBAD); return NULL; }
    return ActivateKeyboardLayout(g_kl[i].real, 0) ? (HKL)(ULONG_PTR)was : NULL;
}
HKL WINAPI rex_LoadKeyboardLayoutA(LPCSTR name, UINT fl)
{
    HKL r; DWORD a; int i;
    if (!own403()) return LoadKeyboardLayoutA(name, fl);
    a = name ? as403(name) : 0; i = a ? find403(a) : -1;
    if (a && i < 0 && g_nkl == (int)(sizeof g_kl / sizeof g_kl[0])) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    if (!a) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    r = LoadKeyboardLayoutA(name, fl & 5);      /* KLF_ACTIVATE, KLF_UNLOADPREVIOUS: the others came later */
    if (!r) return NULL;
    if (i < 0) i = g_nkl++;
    g_kl[i].as = a; g_kl[i].real = r;
    return (HKL)(ULONG_PTR)a;
}
HKL WINAPI rex_LoadKeyboardLayoutW(LPCWSTR name, UINT fl)
{
    char n[KL_NAMELENGTH + 1]; int i;
    if (!own403()) return LoadKeyboardLayoutW(name, fl);
    for (i = 0; name && i < KL_NAMELENGTH && name[i]; i++) n[i] = name[i] < 128 ? (char)name[i] : '?';
    n[i] = 0;
    return rex_LoadKeyboardLayoutA(name ? n : NULL, fl);
}
BOOL WINAPI rex_UnloadKeyboardLayout(HKL k)
{
    int i;
    if (!own403()) return UnloadKeyboardLayout(k);
    i = find403((DWORD)(ULONG_PTR)k);
    if (i < 0) { SetLastError(NBAD); return FALSE; }
    if (!UnloadKeyboardLayout(g_kl[i].real)) return FALSE;
    g_kl[i] = g_kl[--g_nkl];
    return TRUE;
}
