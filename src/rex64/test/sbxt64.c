/* SBXT: a small broker as the sandboxes of browsers have it: restricted token, job, suspended child, data and code written into it */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winternl.h>
#include <sddl.h>
#include <aclapi.h>
#include <stdio.h>
volatile DWORD g_mark = 0x53414E44; volatile HANDLE g_sec; volatile ULONGLONG g_val; void *volatile g_orig;
static int bad; static void t(const char *n, int ok) { DWORD e = GetLastError(); printf("%s: %s", n, ok ? "right" : "WRONG"); if (!ok) { printf(" (error %lu)", e); bad++; } printf("\n"); fflush(stdout); }
typedef LONG (NTAPI *NTCF)(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK, PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG); volatile LONG hits;
LONG NTAPI my_NtCreateFile(PHANDLE h, ACCESS_MASK a, POBJECT_ATTRIBUTES o, PIO_STATUS_BLOCK i, PLARGE_INTEGER s, ULONG x, ULONG y, ULONG z, ULONG w, PVOID e, ULONG n) { hits++; return ((NTCF)g_orig)(h, a, o, i, s, x, y, z, w, e, n); }
static int child(void)
{
    volatile DWORD *m; HANDLE h, tk; int r = 0; NTCF f = (NTCF)GetProcAddress(GetModuleHandleA("ntdll"), "NtCreateFile"); OBJECT_ATTRIBUTES oa; IO_STATUS_BLOCK io; UNICODE_STRING u; WCHAR p[] = L"\\??\\C:\\boot.ini"; STARTUPINFOA s; PROCESS_INFORMATION pi; char cmd[] = "cmd /c ver";
    if (!g_sec || g_val != 0x1122334455667788ull) return 100; m = MapViewOfFile(g_sec, FILE_MAP_WRITE, 0, 0, 0); if (!m) return 101; m[0] = 0x600D;
    tk = 0; if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, 0, &tk)) m[1] = IsTokenRestricted(tk) ? 1 : 2; else m[1] = 1000 + GetLastError(); RevertToSelf();
    u.Buffer = p; u.Length = 2 * wcslen(p); u.MaximumLength = u.Length + 2; InitializeObjectAttributes(&oa, &u, OBJ_CASE_INSENSITIVE, 0, 0); m[2] = f(&h, GENERIC_READ | SYNCHRONIZE, &oa, &io, 0, 0, 1, 1, 0x20, 0, 0); m[3] = hits;
    OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tk); m[4] = IsTokenRestricted(tk);
    { HANDLE w = 0; HKEY key; m[8] = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE", 0, KEY_SET_VALUE, &key); (void)w; } h = CreateFileA("C:\\J\\SBXNO.TXT", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); m[5] = h == INVALID_HANDLE_VALUE ? GetLastError() : 0;
    memset(&s, 0, sizeof s); s.cb = sizeof s; m[6] = CreateProcessA(0, cmd, 0, 0, 0, 0, 0, 0, &s, &pi) ? 0 : GetLastError(); m[7] = 0xE4D; Sleep(60000); return 5;
}
int main(int c, char **v)
{
    HANDLE me = GetCurrentProcess(), tk, lock, init, imp, job, sec, thr, dup; WCHAR exe[MAX_PATH], cmd[MAX_PATH + 20]; SID_AND_ATTRIBUTES rs[3], dn[2]; SIZE_T z = 0, k; STARTUPINFOEXW si; PROCESS_INFORMATION pi; volatile DWORD *m; JOBOBJECT_EXTENDED_LIMIT_INFORMATION j, j2; JOBOBJECT_BASIC_UI_RESTRICTIONS ui = { 0xFF }; DWORD one = 1, o, i, n;
    PROCESS_BASIC_INFORMATION pb; BYTE peb[64], code[24], *nt; LONG (NTAPI *q)(HANDLE, int, void*, ULONG, ULONG*) = (void*)GetProcAddress(GetModuleHandleA("ntdll"), "NtQueryInformationProcess"); void *base = 0, *th; SECURITY_DESCRIPTOR sd; SECURITY_ATTRIBUTES sa = { sizeof sa, &sd, 0 }; PSECURITY_DESCRIPTOR got; ACL *acl; HWINSTA ws; HDESK dk;
    if (c > 1) return child();
    t("OpenProcessToken", OpenProcessToken(me, TOKEN_ALL_ACCESS, &tk));
    ConvertStringSidToSidA("S-1-5-32-545", &rs[0].Sid); ConvertStringSidToSidA("S-1-1-0", &rs[1].Sid); ConvertStringSidToSidA("S-1-5-12", &rs[2].Sid); rs[0].Attributes = rs[1].Attributes = rs[2].Attributes = 0; ConvertStringSidToSidA("S-1-5-32-544", &dn[0].Sid); dn[0].Attributes = 0;
    t("CreateRestrictedToken", CreateRestrictedToken(tk, DISABLE_MAX_PRIVILEGE, 1, dn, 0, 0, 3, rs, &lock)); { BYTE db[2000]; TOKEN_DEFAULT_DACL *dd = (void*)db; EXPLICIT_ACCESSW ea[2]; ACL *na = 0; memset(ea, 0, sizeof ea); n = 0; t("its standard access", GetTokenInformation(lock, TokenDefaultDacl, db, sizeof db, &n)); for (i = 0; i < 2; i++) { ea[i].grfAccessPermissions = GENERIC_ALL; ea[i].grfAccessMode = GRANT_ACCESS; ea[i].Trustee.TrusteeForm = TRUSTEE_IS_SID; ea[i].Trustee.ptstrName = (void*)rs[i ? 1 : 2].Sid; }
      t("SetEntriesInAcl", !SetEntriesInAclW(2, ea, dd->DefaultDacl, &na)); dd->DefaultDacl = na; t("a new one", SetTokenInformation(lock, TokenDefaultDacl, dd, sizeof *dd)); }
    t("the token is restricted", IsTokenRestricted(lock) && !IsTokenRestricted(tk));
    { BYTE gb[4000]; TOKEN_GROUPS *g = (void*)gb; BYTE ub[200]; TOKEN_USER *us = (void*)ub; SID_AND_ATTRIBUTES all[64]; DWORD i2; HANDLE same; GetTokenInformation(tk, TokenGroups, gb, sizeof gb, &n); GetTokenInformation(tk, TokenUser, ub, sizeof ub, &n); all[0].Sid = us->User.Sid; all[0].Attributes = 0; for (i2 = 0; i2 < g->GroupCount && i2 < 60; i2++) { all[i2 + 1].Sid = g->Groups[i2].Sid; all[i2 + 1].Attributes = 0; }
      t("a second one for the start", CreateRestrictedToken(tk, 0, 0, 0, 0, 0, g->GroupCount + 1, all, &same) && DuplicateToken(same, SecurityImpersonation, &imp)); } t("integrity is refused, not promised", !({ TOKEN_MANDATORY_LABEL l; l.Label.Sid = rs[0].Sid; l.Label.Attributes = 0x20; SetTokenInformation(lock, TokenIntegrityLevel, &l, sizeof l); }));
    t("CreateJobObject", (job = CreateJobObjectW(0, 0)) != 0); memset(&j, 0, sizeof j); j.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS; j.BasicLimitInformation.ActiveProcessLimit = 1;
    t("job limits", SetInformationJobObject(job, JobObjectExtendedLimitInformation, &j, sizeof j)); t("job: user interface", SetInformationJobObject(job, JobObjectBasicUIRestrictions, &ui, sizeof ui));
    memset(&j2, 0, sizeof j2); t("job limits asked", QueryInformationJobObject(job, JobObjectExtendedLimitInformation, &j2, sizeof j2, 0) && j2.BasicLimitInformation.LimitFlags == j.BasicLimitInformation.LimitFlags && j2.BasicLimitInformation.ActiveProcessLimit == 1);
    /* absolute security descriptors, a window station and a desktop with one */
    memset(&sd, 0, sizeof sd); t("InitializeSecurityDescriptor", InitializeSecurityDescriptor(&sd, 1) && IsValidSecurityDescriptor(&sd)); t("from text", ConvertStringSecurityDescriptorToSecurityDescriptorA("D:(A;;GA;;;WD)(A;;GA;;;RC)", 1, &got, 0)); { BOOL p, d; t("its list", GetSecurityDescriptorDacl(got, &p, &acl, &d) && p && acl->AceCount == 2); }
    t("set in ours", SetSecurityDescriptorDacl(&sd, 1, acl, 0)); { BYTE b[400]; n = sizeof b; t("in one piece", MakeSelfRelativeSD(&sd, b, &n) && IsValidSecurityDescriptor(b) && GetSecurityDescriptorLength(b) == n); }
    t("CreateEvent with it", (th = CreateEventA(&sa, 1, 0, "sbxt_event")) != 0); CloseHandle(th); ws = CreateWindowStationW(0, 0, GENERIC_READ | WINSTA_CREATEDESKTOP, &sa); t("CreateWindowStation", ws != 0); { HWINSTA was = GetProcessWindowStation(); SetProcessWindowStation(ws); dk = CreateDesktopW(L"sbxt", 0, 0, 0, GENERIC_ALL, &sa); t("CreateDesktop", dk != 0); SetProcessWindowStation(was); }
    /* the child */
    InitializeProcThreadAttributeList(0, 3, 0, &z); memset(&si, 0, sizeof si); si.lpAttributeList = malloc(z); InitializeProcThreadAttributeList(si.lpAttributeList, 3, 0, &z);
    t("attribute: job", UpdateProcThreadAttribute(si.lpAttributeList, 0, 0x2000D, &job, 8, 0, 0)); t("attribute: no children", UpdateProcThreadAttribute(si.lpAttributeList, 0, 0x2000E, &one, 4, 0, 0)); si.StartupInfo.cb = sizeof si;
    GetModuleFileNameW(0, exe, MAX_PATH); wsprintfW(cmd, L"\"%s\" child", exe);
    t("CreateProcessAsUser, suspended", CreateProcessAsUserW(lock, exe, cmd, 0, 0, 0, DETACHED_PROCESS | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, 0, 0, &si.StartupInfo, &pi)); if (bad) { printf("%d wrong\n", bad); return bad; }
    thr = pi.hThread; t("SetThreadToken", SetThreadToken(&thr, imp));
    t("its process block", !q(pi.hProcess, 0, &pb, sizeof pb, 0) && pb.PebBaseAddress && ReadProcessMemory(pi.hProcess, pb.PebBaseAddress, peb, 64, &k)); base = *(void**)(peb + 16); t("its image where ours is", base == (void*)GetModuleHandleA(0));
    i = 0; t("a value of it", ReadProcessMemory(pi.hProcess, (void*)&g_mark, &i, 4, &k) && i == g_mark);
    sec = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 4096, 0); m = MapViewOfFile(sec, FILE_MAP_WRITE, 0, 0, 0); DuplicateHandle(me, sec, pi.hProcess, &dup, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0); { ULONGLONG x = 0x1122334455667788ull; t("written into it", WriteProcessMemory(pi.hProcess, (void*)&g_sec, &dup, 8, &k) && WriteProcessMemory(pi.hProcess, (void*)&g_val, &x, 8, &k)); }
    nt = (BYTE*)GetProcAddress(GetModuleHandleA("ntdll"), "NtCreateFile"); t("a function of NTDLL as in Windows 10", ReadProcessMemory(pi.hProcess, nt, code, 24, &k) && *(DWORD*)code == 0xB8D18B4C && code[8] == 0xF6 && *(WORD*)(code + 18) == 0x050F && code[23] == 0xC3);
    th = VirtualAllocEx(pi.hProcess, 0, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE); t("VirtualAllocEx", th != 0); WriteProcessMemory(pi.hProcess, th, code, 24, &k); WriteProcessMemory(pi.hProcess, (void*)&g_orig, &th, 8, &k);
    { BYTE jmp[12] = { 0x48, 0xB8 }; jmp[10] = 0xFF; jmp[11] = 0xE0; *(void**)(jmp + 2) = my_NtCreateFile; t("VirtualProtectEx", VirtualProtectEx(pi.hProcess, nt, 12, PAGE_WRITECOPY, &o)); t("a function put in front", WriteProcessMemory(pi.hProcess, nt, jmp, 12, &k)); VirtualProtectEx(pi.hProcess, nt, 12, o, &o); }
    t("ours is as it was", *(DWORD*)nt == 0xB8D18B4C && !g_sec); t("ResumeThread", ResumeThread(pi.hThread) == 1);
    for (i = 0; i < 600 && m[7] != 0xE4D && WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT; i++) Sleep(100); GetExitCodeProcess(pi.hProcess, &o); printf("child: %lx, thread restricted %lu, NtCreateFile %lx, hits %lu, restricted %lu, writing: error %lu, a child: error %lu; state %lx\n", m[0], m[1], m[2], m[3], m[4], m[5], m[6], o);
    t("the child has run", m[0] == 0x600D && m[7] == 0xE4D); t("it opened a file through the function in front", m[2] == 0 && m[3] > 0); t("it is restricted", m[4]); t("it may not change HKLM\\SOFTWARE", m[8] == 5); printf("writing into a folder that everybody may write (or FAT): %s\n", m[5] ? "refused" : "possible"); t("it may start no other", m[6] != 0);
    t("the job closed", CloseHandle(job)); t("the child has gone with it", WaitForSingleObject(pi.hProcess, 5000) == 0); printf("%d wrong\n", bad); return bad;
}
