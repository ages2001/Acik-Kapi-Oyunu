/* acltst.c - SetNamedSecurityInfoW with an empty list and UNPROTECTED_DACL: the object has
 * its parent's inheritable entries afterwards (shimapi24.c).  ACLTST OUT.TXT, exit code = faults
 * by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef DWORD (WINAPI *SN)(LPWSTR, int, DWORD, PSID, PSID, PACL, PACL);
static FILE *o; static int bad;
static void ok(const char *t, int c, unsigned long v) { fprintf(o, "%s %s (%lx)\n", c ? "ok  " : "FAIL", t, v); if (!c) bad++; }
static int list(const char *t, HKEY k, DWORD *mask)
{
    BYTE b[1024]; DWORD n = sizeof b; BOOL p = 0, d; PACL a = NULL; int i; LONG r;
    r = RegGetKeySecurity(k, 4, b, &n); if (r) { ok(t, 0, r); return -1; }
    GetSecurityDescriptorDacl(b, &p, &a, &d);
    if (!p || !a) { fprintf(o, "%s: no list\n", t); return -1; }
    for (i = 0; i < a->AceCount; i++) { ACCESS_ALLOWED_ACE *e; GetAce(a, i, (void **)&e); if (!i) *mask = e->Mask;
        fprintf(o, "  %s: type %d flags %02x mask %08lx sid ..%lu\n", t, e->Header.AceType, e->Header.AceFlags, e->Mask, *GetSidSubAuthority(&e->SidStart, *GetSidSubAuthorityCount(&e->SidStart) - 1)); }
    return a->AceCount;
}
int main(int ac, char **av)
{
    HKEY p, c; DWORD disp, m = 0, r; BYTE ab[256], wb[64]; PACL a = (PACL)ab; ACL z; SECURITY_DESCRIPTOR sd; PSID w; SID_IDENTIFIER_AUTHORITY wa = { { 0, 0, 0, 0, 0, 1 } };
    ACCESS_ALLOWED_ACE *e; SN sn = (SN)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "SetNamedSecurityInfoW"); WCHAR me[MAX_PATH], tp[MAX_PATH]; HANDLE f; int n;
    o = fopen(ac > 1 ? av[1] : "C:\\ACL.TXT", "w"); if (!o) return 99;
    ok("SetNamedSecurityInfoW", sn != NULL, 0); if (!sn) { fclose(o); return bad; }
    AllocateAndInitializeSid(&wa, 1, 0, 0, 0, 0, 0, 0, 0, 0, &w); (void)wb;
    RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\REXACL", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &p, &disp);
    InitializeAcl(a, sizeof ab, 2); AddAccessAllowedAce(a, 2, KEY_ALL_ACCESS, w); GetAce(a, 0, (void **)&e); e->Header.AceFlags = 2;
    InitializeSecurityDescriptor(&sd, 1); SetSecurityDescriptorDacl(&sd, TRUE, a, FALSE);
    r = RegSetKeySecurity(p, 4, &sd); ok("parent's list set", !r, r);
    RegCreateKeyExA(p, "Child", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &c, &disp);
    InitializeAcl(a, sizeof ab, 2); AddAccessAllowedAce(a, 2, KEY_READ | WRITE_DAC, w); SetSecurityDescriptorDacl(&sd, TRUE, a, FALSE);
    r = RegSetKeySecurity(c, 4, &sd); n = list("before", c, &m); ok("own list of the child", n == 1 && m == (KEY_READ | WRITE_DAC), m);
    memset(&z, 0, sizeof z);
    r = sn(L"CURRENT_USER\\Software\\REXACL\\Child", 4, 0x20000004UL, NULL, NULL, &z, NULL); ok("list of zeros, unprotected", !r, r);
    n = list("after", c, &m); ok("the parent's entry handed down", n >= 1 && m == KEY_ALL_ACCESS, m);
    RegCloseKey(c); RegDeleteKeyA(p, "Child"); RegCloseKey(p); RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\REXACL");
    GetTempPathW(MAX_PATH, tp); GetTempFileNameW(tp, L"acl", 0, me);
    InitializeAcl(&z, sizeof z, 2);
    r = sn(me, 1, 0x20000004UL, NULL, NULL, &z, NULL); ok("a file, empty list, unprotected", !r, r);
    f = CreateFileW(me, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); ok("the file can still be opened", f != INVALID_HANDLE_VALUE, GetLastError());
    CloseHandle(f); DeleteFileW(me);
    fprintf(o, "%d failed\n", bad); fclose(o); return bad;
}
