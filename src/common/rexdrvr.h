/*
 * rexdrvr.h - which programs may use a device driver of their own on Windows
 *             NT 3.1: the user's answers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1 gives its administrators no "Load and unload device drivers"
 * right (SeLoadDriverPrivilege; from NT 3.5 on they have it).  REXSHIM asks the
 * user once per program (shimapi490.c) and keeps the answer here:
 *
 *   HKEY_LOCAL_MACHINE\Software\RetroExtender\DriverRight
 *       <full path of the program> = "Yes" | "No"
 *
 * Not in the program's profile: a profile can come with a program, and an
 * answer nobody gave is no answer.  Administrators may write the key, everybody
 * may read it.  REXCFG shows the answer and changes it.  A program is found by
 * its path, or by its file when the path is written another way (8.3).
 */
#ifndef REXDRVR_H
#define REXDRVR_H
#include <windows.h>
#define REX_DRVR_KEY "Software\\RetroExtender\\DriverRight"

/* Windows NT 3.1, and no other system */
static int drvr_host(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50; }

static int drvr_id(const char *f, BY_HANDLE_FILE_INFORMATION *b)
{
    HANDLE h = CreateFileA(f, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); int ok;
    if (h == INVALID_HANDLE_VALUE) return 0;
    ok = GetFileInformationByHandle(h, b); CloseHandle(h);
    return ok;
}
/* the answer for a program: 1 yes, 0 no, -1 not asked yet; name (MAX_PATH, or NULL): as it is stored */
static int drvr_get(const char *exe, char *name)
{
    HKEY k; char n[MAX_PATH], v[8]; DWORD i, cn, cv, ty; int r = -1, exact, have; BY_HANDLE_FILE_INFORMATION a, b;
    if (name) name[0] = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, REX_DRVR_KEY, 0, KEY_READ, &k) != ERROR_SUCCESS) return -1;
    have = drvr_id(exe, &a);
    for (i = 0; ; i++) {
        cn = sizeof n; cv = sizeof v; ty = 0; v[0] = 0;
        { LONG e = RegEnumValueA(k, i, n, &cn, NULL, &ty, (BYTE *)v, &cv); if (e == ERROR_MORE_DATA) continue; if (e != ERROR_SUCCESS) break; }
        if (ty != REG_SZ || (lstrcmpiA(v, "Yes") && lstrcmpiA(v, "No"))) continue;
        exact = !lstrcmpiA(n, exe);
        if (!exact && !(have && drvr_id(n, &b) && a.dwVolumeSerialNumber == b.dwVolumeSerialNumber && a.nFileIndexHigh == b.nFileIndexHigh &&
                        a.nFileIndexLow == b.nFileIndexLow && a.nFileSizeLow == b.nFileSizeLow)) continue;
        r = !lstrcmpiA(v, "Yes"); if (name) lstrcpyA(name, n);
        if (exact) break;
    }
    RegCloseKey(k);
    return r;
}
/* stores an answer (-1: ask again next time); 0 when it could not be written (no administrator) */
static int drvr_set(const char *exe, int yes)
{
    /* D: administrators and the system everything, everybody else reading */
    static const DWORD sd[] = {
        0x80040001UL, 20, 20, 0, 36,  0x00000201UL, 0x05000000UL, 32, 544,        /* self-relative; owner and group S-1-5-32-544 */
        0x00480002UL, 3,
        0x00180200UL, KEY_ALL_ACCESS, 0x00000201UL, 0x05000000UL, 32, 544,       /* S-1-5-32-544, for the keys below too */
        0x00140200UL, KEY_ALL_ACCESS, 0x00000101UL, 0x05000000UL, 18,            /* S-1-5-18 */
        0x00140200UL, KEY_READ, 0x00000101UL, 0x01000000UL, 0 };                 /* S-1-1-0 */
    SECURITY_ATTRIBUTES sa; HKEY k; DWORD disp; char old[MAX_PATH]; LONG e; HKEY up;
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = (void *)sd; sa.bInheritHandle = FALSE;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender", 0, NULL, 0, KEY_READ, NULL, &up, &disp) != ERROR_SUCCESS) return 0;
    RegCloseKey(up);
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, REX_DRVR_KEY, 0, NULL, 0, KEY_READ | KEY_WRITE, &sa, &k, &disp) != ERROR_SUCCESS) return 0;
    if (drvr_get(exe, old) >= 0 && lstrcmpiA(old, exe)) RegDeleteValueA(k, old);
    if (yes < 0) { e = RegDeleteValueA(k, exe); if (e == ERROR_FILE_NOT_FOUND) e = ERROR_SUCCESS; }
    else e = RegSetValueExA(k, exe, 0, REG_SZ, (const BYTE *)(yes ? "Yes" : "No"), yes ? 4 : 3);
    RegCloseKey(k);
    return e == ERROR_SUCCESS;
}
#endif /* REXDRVR_H */
