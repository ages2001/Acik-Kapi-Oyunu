/*
 * regsec.c - the rights of a registry key, changed through a handle that was opened for writing only
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   REGSEC [FILE]       Chrome's updater makes a key with KEY_WRITE and gives the users at the computer rights to what will be in it
 *                       (GetSecurityInfo, SetEntriesInAcl or its own list, SetSecurityInfo).  The key HKEY_CURRENT_USER\RexSec.
 *                       Through REXLDR on systems without these functions.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef DWORD (WINAPI *GSI)(HANDLE, int, DWORD, PSID *, PSID *, PACL *, PACL *, PVOID *); typedef DWORD (WINAPI *SSI)(HANDLE, int, DWORD, PSID, PSID, PACL, PACL);
#define REGKEY 4
int main(int c, char **v)
{
    static const REGSAM sam[] = { KEY_WRITE, KEY_READ | KEY_WRITE, KEY_ALL_ACCESS }; static const char *const t[] = { "KEY_WRITE", "KEY_READ | KEY_WRITE", "KEY_ALL_ACCESS" };
    FILE *o = c > 1 ? fopen(v[1], "w") : stdout; HMODULE m = LoadLibraryA("ADVAPI32.DLL"); GSI g = (GSI)GetProcAddress(m, "GetSecurityInfo"); SSI s = (SSI)GetProcAddress(m, "SetSecurityInfo");
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY; PSID inter; int i, bad = 0; DWORD w = GetVersion();
    if (!o) return 99;
    fprintf(o, "Windows %d.%d\n", LOBYTE(LOWORD(w)), HIBYTE(LOWORD(w))); if (!g || !s) { fprintf(o, "no GetSecurityInfo here\n"); fclose(o); return 98; }
    AllocateAndInitializeSid(&nt, 1, SECURITY_INTERACTIVE_RID, 0, 0, 0, 0, 0, 0, 0, &inter);
    for (i = 0; i < 3; i++) {
        HKEY k; DWORD d, r, r2 = 0, n; PACL a = NULL, b; PVOID sd = NULL; int had = -1, now = -1; DWORD ro, rg = 0; BYTE buf[1024]; static BYTE rb[4096]; ACCESS_ALLOWED_ACE *e; int found = 0, j;
        RegDeleteKeyA(HKEY_CURRENT_USER, "RexSec"); r = (DWORD)RegCreateKeyExA(HKEY_CURRENT_USER, "RexSec", 0, NULL, 0, sam[i], NULL, &k, &d); if (r) { fprintf(o, "  no key (%lu)\n", r); return 97; }
        r = g(k, REGKEY, DACL_SECURITY_INFORMATION, NULL, NULL, &a, NULL, &sd);
        if (!r) {
            if (a) had = a->AceCount;
            b = (PACL)buf; InitializeAcl(b, sizeof buf, ACL_REVISION);
            for (j = 0; a && j < a->AceCount; j++) if (GetAce(a, j, (LPVOID *)&e)) AddAce(b, ACL_REVISION, MAXDWORD, e, e->Header.AceSize);
            AddAccessAllowedAce(b, ACL_REVISION, KEY_READ | KEY_SET_VALUE | KEY_CREATE_SUB_KEY, inter);
            if (GetAce(b, b->AceCount - 1, (LPVOID *)&e)) e->Header.AceFlags = CONTAINER_INHERIT_ACE | INHERIT_ONLY_ACE | OBJECT_INHERIT_ACE;
            r2 = s(k, REGKEY, DACL_SECURITY_INFORMATION, NULL, NULL, b, NULL);
        }
        RegCloseKey(k); ro = (DWORD)RegOpenKeyExA(HKEY_CURRENT_USER, "RexSec", 0, KEY_READ, &k); n = sizeof rb;
        if (!ro && !(rg = (DWORD)RegGetKeySecurity(k, DACL_SECURITY_INFORMATION, rb, &n))) { BOOL p, q; PACL x = NULL; GetSecurityDescriptorDacl(rb, &p, &x, &q); if (x) now = x->AceCount; for (j = 0; x && j < x->AceCount; j++) if (GetAce(x, j, (LPVOID *)&e) && EqualSid((PSID)&e->SidStart, inter)) found = 1; }
        if (!ro) RegCloseKey(k); RegDeleteKeyA(HKEY_CURRENT_USER, "RexSec"); if (r || r2 || !found) bad++;
        fprintf(o, "  handle with %-22s get %lu, set %lu, entries %d -> %d (open %lu, read %lu), the new one is %s  %s\n", t[i], r, r2, had, now, ro, rg, found ? "there" : "NOT there", r || r2 || !found ? "WRONG" : "right");
    }
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad;
}
