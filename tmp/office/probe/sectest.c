/* sectest: rights of a service and of a named event by name, through REXSHIM */
#include <windows.h>
#include <stdio.h>
typedef DWORD (WINAPI *GN)(LPCWSTR, int, DWORD, PSID *, PSID *, PACL *, PACL *, PVOID *);
typedef DWORD (WINAPI *SN)(LPWSTR, int, DWORD, PSID, PSID, PACL, PACL);
typedef struct { void *multi; int op, form, type; void *name; } TR; typedef struct { DWORD perms; int mode; DWORD inherit; TR t; } EA;
typedef DWORD (WINAPI *SE)(ULONG, EA *, PACL, PACL *);
int main(int ac, char **av)
{
    HMODULE m = LoadLibraryA("A:\\REXSHIM.DLL"); GN gn = (GN)GetProcAddress(m, "GetNamedSecurityInfoW"); SN sn = (SN)GetProcAddress(m, "SetNamedSecurityInfoW"); SE se = (SE)GetProcAddress(m, "SetEntriesInAclW");
    PACL d = NULL, n = NULL; PVOID sd = NULL; DWORD e; EA x; PSID sid; SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY; HANDLE ev; int i; WCHAR *names[2]; int types[2];
    printf("shim %p %p %p %p\n", m, gn, sn, se);
    AllocateAndInitializeSid(&nt, 1, SECURITY_INTERACTIVE_RID, 0, 0, 0, 0, 0, 0, 0, &sid);
    ev = CreateEventW(NULL, FALSE, FALSE, L"RexSecEvent"); (void)ev;
    names[0] = L"ClipSrv"; types[0] = 2; names[1] = L"RexSecEvent"; types[1] = 6;
    for (i = 0; i < 2; i++) {
        d = NULL; e = gn(names[i], types[i], DACL_SECURITY_INFORMATION, NULL, NULL, &d, NULL, &sd); printf("%ls: get %lu, acl %p with %d entries\n", names[i], e, d, d ? d->AceCount : -1);
        x.perms = i ? EVENT_ALL_ACCESS : 413; x.mode = 2; x.inherit = 0; x.t.multi = NULL; x.t.op = 0; x.t.form = 0; x.t.type = 0; x.t.name = sid;
        e = se(1, &x, d, &n); printf("  entries %lu, now %d\n", e, n ? n->AceCount : -1);
        e = sn(names[i], types[i], DACL_SECURITY_INFORMATION, NULL, NULL, n, NULL); printf("  set %lu\n", e);
        d = NULL; e = gn(names[i], types[i], DACL_SECURITY_INFORMATION, NULL, NULL, &d, NULL, &sd); printf("  get again %lu, %d entries\n", e, d ? d->AceCount : -1);
    }
    e = gn(L"NoSuchService", 2, DACL_SECURITY_INFORMATION, NULL, NULL, &d, NULL, &sd); printf("missing service: %lu\n", e);
    fflush(stdout); ExitProcess(0); return 0;
}
