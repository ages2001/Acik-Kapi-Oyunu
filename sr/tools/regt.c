/* REGT - registry tool for test VMs (NT 3.1 has no reg.exe) - by ages2001
 *   REGT SHOW key [depth]          REGT DEL key (with its subkeys)
 *   REGT DELV key name             REGT SET key name sz|dw|ex value        key: HKLM\..., HKCU\..., HKCR\..., HKU\... */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static HKEY root(char *p, char **sub)
{
    char *q = strchr(p, '\\'); HKEY k = NULL;
    if (q) *q++ = 0;
    *sub = q ? q : "";
    if (!stricmp(p, "HKLM")) k = HKEY_LOCAL_MACHINE; else if (!stricmp(p, "HKCU")) k = HKEY_CURRENT_USER; else if (!stricmp(p, "HKCR")) k = HKEY_CLASSES_ROOT; else if (!stricmp(p, "HKU")) k = HKEY_USERS;
    return k;
}
static LONG del(HKEY r, const char *s)
{
    HKEY k; WCHAR n[300]; char a[600], full[1024]; DWORD c, cc; WCHAR cls[300]; FILETIME ft; LONG e;
    e = RegOpenKeyExA(r, s, 0, KEY_ALL_ACCESS, &k); if (e) return e;
    for (;;) {
        c = 300; cc = 300; e = RegEnumKeyExW(k, 0, n, &c, NULL, cls, &cc, &ft); if (e) break;
        WideCharToMultiByte(CP_ACP, 0, n, -1, a, 600, NULL, NULL); sprintf(full, "%s\\%s", s, a); e = del(r, full); if (e) { RegCloseKey(k); return e; }
    }
    RegCloseKey(k); return RegDeleteKeyA(r, s);
}
static void show(HKEY r, const char *s, int depth, int ind)
{
    HKEY k; static BYTE d[65536]; DWORD i, t, cb, c, cc; char n[600], full[1024]; WCHAR w[300], cls[300]; FILETIME ft; LONG e;
    e = RegOpenKeyExA(r, s, 0, KEY_READ, &k); if (e) { printf("%*s(open error %ld)\n", ind, "", e); return; }
    for (i = 0; ; i++) {
        c = 600; cb = sizeof d; e = RegEnumValueA(k, i, n, &c, NULL, &t, d, &cb); if (e == ERROR_NO_MORE_ITEMS) break; if (e) { printf("%*s(value error %ld)\n", ind, "", e); if (e != ERROR_MORE_DATA) break; continue; }
        if (t == REG_DWORD) printf("%*s%s = dword %lx\n", ind, "", n[0] ? n : "@", *(DWORD *)d);
        else if (t == REG_SZ || t == REG_EXPAND_SZ) printf("%*s%s = %.600s\n", ind, "", n[0] ? n : "@", d);
        else printf("%*s%s = type %lu, %lu bytes\n", ind, "", n[0] ? n : "@", t, cb);
    }
    for (i = 0; ; i++) {
        c = 300; cc = 300; if (RegEnumKeyExW(k, i, w, &c, NULL, cls, &cc, &ft)) break;
        WideCharToMultiByte(CP_ACP, 0, w, -1, n, 600, NULL, NULL); printf("%*s[%s]\n", ind, "", n);
        if (depth > 0) { sprintf(full, "%s%s%s", s, s[0] ? "\\" : "", n); show(r, full, depth - 1, ind + 2); }
    }
    RegCloseKey(k);
}
int main(int c, char **v)
{
    char *s; HKEY r, k; LONG e = 0; DWORD disp, dw;
    if (c < 3 || !(r = root(v[2], &s))) { printf("usage: REGT SHOW|DEL|DELV|SET key ...\n"); return 2; }
    if (!stricmp(v[1], "SHOW")) { show(r, s, c > 3 ? atoi(v[3]) : 9, 0); return 0; }
    if (!stricmp(v[1], "DEL")) e = del(r, s);
    else if (!stricmp(v[1], "DELV") && c > 3) { e = RegOpenKeyExA(r, s, 0, KEY_ALL_ACCESS, &k); if (!e) { e = RegDeleteValueA(k, v[3]); RegCloseKey(k); } }
    else if (!stricmp(v[1], "SET") && c > 5) {
        e = RegCreateKeyExA(r, s, 0, "", 0, KEY_ALL_ACCESS, NULL, &k, &disp);
        if (!e) {
            if (!stricmp(v[4], "dw")) { dw = strtoul(v[5], NULL, 0); e = RegSetValueExA(k, v[3], 0, REG_DWORD, (BYTE *)&dw, 4); }
            else e = RegSetValueExA(k, v[3], 0, !stricmp(v[4], "ex") ? REG_EXPAND_SZ : REG_SZ, (BYTE *)v[5], strlen(v[5]) + 1);
            RegCloseKey(k);
        }
    } else e = 87;
    printf("%s %s\\%s: %ld\n", v[1], v[2], s, e);
    return (int)e;
}
