/*
 * rexclass.h - the classes root of Windows 2000 and later on older systems
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Since Windows 2000 HKEY_CLASSES_ROOT shows the user's own classes
 * (HKEY_CURRENT_USER\Software\Classes) over the computer's
 * (HKEY_LOCAL_MACHINE\Software\Classes).  Before, it is the computer's alone.
 * A program that makes itself the default browser, or takes a file type "for
 * this user", writes the user's part and reads the classes root back.
 * Measured on NT 3.1: Pale Moon 35.1 asked at every start whether it should be
 * the default browser; its helper had written HTTP and HTTPS where nobody
 * looked.
 *
 * Used by REXCORE (the programs' calls) and REXSHIM (its own lookups).
 */
#ifndef REXCLASS_H
#define REXCLASS_H

#include <windows.h>

static int rexl_pre2k(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5; }

/* CLSID, Interface, TypeLib, AppID: folders both have.  The computer's is
 * meant; what is made in it belongs to the computer.  (A set-up had made the
 * user's CLSID, and WINDOWSCODECS' decoders were registered in there: found by
 * their whole names, but not from the key CLSID - no PNG picture was read.) */
static int rexl_class_folder(const char *sub)
{
    static const char *const f[] = { "CLSID", "Interface", "TypeLib", "AppID" }; int i;
    for (i = 0; i < 4; i++) if (!lstrcmpiA(sub, f[i])) return i + 1;
    return 0;
}

/* r0 is what opening HKEY_CLASSES_ROOT\sub gave, its key in *out.  Where the
 * user has that key too it is taken instead: always when it is to be written
 * (Windows writes there as well), else when it has a default value - a user's
 * ".html" that only lists programs must not hide what kind of file it is. */
static LONG rexl_user_class(LONG r0, const char *sub, REGSAM sam, HKEY *out)
{
    char b[400]; HKEY h; DWORD n = 0;
    if (!sub || !out || !rexl_pre2k()) return r0;
    while (*sub == '\\') sub++;
    if (!*sub || lstrlenA(sub) > 380) return r0;
    if (rexl_class_folder(sub)) {
        if (r0 == ERROR_SUCCESS) return r0;
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, sub, 0, KEY_READ, &h) == ERROR_SUCCESS) { RegCloseKey(h); return r0; }
    }
    lstrcpyA(b, "Software\\Classes\\"); lstrcatA(b, sub);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, b, 0, sam, &h) != ERROR_SUCCESS) return r0;
    if (r0 == ERROR_SUCCESS) {
        if (!(sam & (KEY_SET_VALUE | KEY_CREATE_SUB_KEY)) && (RegQueryValueExA(h, "", NULL, NULL, NULL, &n) != ERROR_SUCCESS || n < 2)) { RegCloseKey(h); return r0; }
        RegCloseKey(*out);
    }
    *out = h;
    return ERROR_SUCCESS;
}
/* HKEY_CLASSES_ROOT\sub as Windows 2000 shows it */
static LONG rexl_class_key(const char *sub, REGSAM sam, HKEY *out)
{
    return rexl_user_class(RegOpenKeyExA(HKEY_CLASSES_ROOT, sub, 0, sam, out), sub, sam, out);
}

#endif /* REXCLASS_H */
