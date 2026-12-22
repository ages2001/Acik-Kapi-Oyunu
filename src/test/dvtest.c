/*
 * dvtest.c - RetroExtender guest probe: devices (properties, lists, drivers, human interface
 *            devices), tokens, programs as another user, private objects, services' descriptions,
 *            encrypted files, levels of trust, trace sessions (batches 230 and 231)
 * by ages2001
 *
 *     DVTEST.EXE OUT [REXSHIM.DLL]
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; P##name name = (P##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()
typedef struct { DWORD cb; GUID cls; DWORD dn; ULONG_PTR res; } DD; typedef struct { GUID fmt; ULONG pid; } PK;
static const PK K_ID = { { 0x78c34fc8, 0x104a, 0x4aca, { 0x9e, 0xa4, 0x52, 0x4d, 0x52, 0x99, 0x6e, 0x57 } }, 256 };
static const PK K_NONE = { { 0x12345678, 1, 2, { 3, 4, 5, 6, 7, 8, 9, 10 } }, 5 };
static const PK K_DESC = { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 2 };
static const GUID G_DISK = { 0x53f56307L, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } };
static int cntz(const char *p) { int n = 0; while (*p) { n++; p += lstrlenA(p) + 1; } return n; }

static void t_dev(void)
{
    F(HANDLE, SetupDiGetClassDevsA, (const GUID *, LPCSTR, HWND, DWORD)); F(BOOL, SetupDiEnumDeviceInfo, (HANDLE, DWORD, DD *)); F(BOOL, SetupDiDestroyDeviceInfoList, (HANDLE));
    F(BOOL, SetupDiGetDevicePropertyW, (HANDLE, DD *, const PK *, ULONG *, PBYTE, DWORD, PDWORD, DWORD)); F(BOOL, SetupDiGetDevicePropertyKeys, (HANDLE, DD *, PK *, DWORD, PDWORD, DWORD));
    F(BOOL, SetupDiGetDeviceInstanceIdA, (HANDLE, DD *, LPSTR, DWORD, PDWORD)); F(DWORD, CM_Get_DevNode_PropertyW, (DWORD, const PK *, ULONG *, PBYTE, PULONG, ULONG));
    F(DWORD, CM_Get_Device_ID_List_SizeA, (PULONG, LPCSTR, ULONG)); F(DWORD, CM_Get_Device_ID_ListA, (LPCSTR, PCHAR, ULONG, ULONG)); F(DWORD, CM_Get_Device_ID_List_SizeW, (PULONG, LPCWSTR, ULONG)); F(DWORD, CM_Get_Device_ID_ListW, (LPCWSTR, PWCHAR, ULONG, ULONG));
    F(DWORD, CM_Get_Device_Interface_List_SizeA, (PULONG, const GUID *, LPCSTR, ULONG)); F(DWORD, CM_Get_Device_Interface_ListA, (const GUID *, LPCSTR, PCHAR, ULONG, ULONG));
    F(DWORD, CM_Open_DevNode_Key, (DWORD, REGSAM, ULONG, ULONG, PHKEY, ULONG)); F(BOOL, SetupDiGetDeviceInstallParamsA, (HANDLE, DD *, PVOID)); F(BOOL, SetupDiSetDeviceInstallParamsA, (HANDLE, DD *, PVOID));
    F(BOOL, SetupDiSetClassInstallParamsA, (HANDLE, DD *, const DWORD *, DWORD)); F(BOOL, SetupDiGetClassInstallParamsA, (HANDLE, DD *, DWORD *, DWORD, PDWORD)); F(BOOL, SetupDiBuildDriverInfoList, (HANDLE, DD *, DWORD)); F(BOOL, SetupDiEnumDriverInfoA, (HANDLE, DD *, DWORD, DWORD, PVOID));
    F(BOOL, SetupDiCallClassInstaller, (DWORD, HANDLE, DD *)); F(BOOL, SetupDiDeleteDeviceInfo, (HANDLE, DD *)); F(BOOL, SetupDiOpenDeviceInterfaceA, (HANDLE, LPCSTR, DWORD, PVOID));
    HANDLE h; DD d; DWORD n, i, r, need; ULONG ty, len; char id[200], b[4000]; WCHAR w[1000], wb[4000]; PK keys[60]; BOOL ok; HKEY hk; int cnt = 0;
    if (!SetupDiGetClassDevsA || !SetupDiGetDevicePropertyW) return;
    h = SetupDiGetClassDevsA(NULL, NULL, NULL, 6); if (!OK2(h != INVALID_HANDLE_VALUE, "the present devices: %lu", LE())) return;
    for (i = 0; d.cb = sizeof d, SetupDiEnumDeviceInfo(h, i, &d); i++) {
        cnt++; id[0] = 0; SetupDiGetDeviceInstanceIdA(h, &d, id, sizeof id, NULL);
        w[0] = 0; ty = 0; need = 0; ok = SetupDiGetDevicePropertyW(h, &d, &K_ID, &ty, (PBYTE)w, sizeof w, &need, 0); WideCharToMultiByte(CP_ACP, 0, w, -1, b, sizeof b, NULL, NULL);
        if (!ok || ty != 0x12 || lstrcmpA(b, id) || need != (DWORD)(lstrlenA(id) + 1) * 2) { OK4(0, "device %lu: %s / %s", i, id, b); break; }
    }
    OK2(cnt > 0, "%d devices, each with its id as a property", cnt); OK2(LE() == ERROR_NO_MORE_ITEMS, "the end of the list: %lu", LE());
    d.cb = sizeof d; SetupDiEnumDeviceInfo(h, 0, &d);
    ERR(); ty = 9; ok = SetupDiGetDevicePropertyW(h, &d, &K_NONE, &ty, (PBYTE)w, sizeof w, &need, 0); OK3(!ok && LE() == 1168 && !ty, "a key it has not: %lu, type %lu", LE(), ty);
    ERR(); ok = SetupDiGetDevicePropertyW(h, &d, &K_ID, &ty, NULL, 0, &need, 0); OK3(!ok && LE() == ERROR_INSUFFICIENT_BUFFER && need > 4, "how long: %lu, %lu", LE(), need);
    ERR(); ok = SetupDiGetDevicePropertyW(h, &d, &K_ID, &ty, (PBYTE)w, sizeof w, &need, 1); OK2(!ok && LE() == 1004, "flags: %lu", LE());
    n = 0; ok = SetupDiGetDevicePropertyKeys(h, &d, NULL, 0, &n, 0); OK3(!ok && LE() == ERROR_INSUFFICIENT_BUFFER && n > 5, "its keys: %lu, %lu", n, LE());
    ok = SetupDiGetDevicePropertyKeys(h, &d, keys, 60, &n, 0); OK2(ok && !memcmp(&keys[0], &K_DESC, sizeof(PK)), "the keys themselves: %lu", LE());
    len = sizeof w; r = CM_Get_DevNode_PropertyW(d.dn, &K_DESC, &ty, (PBYTE)w, &len, 0); OK4(!r && ty == 0x12 && w[0], "by its node: %lu, type %lu, length %lu", r, ty, len);
    len = 2; r = CM_Get_DevNode_PropertyW(d.dn, &K_DESC, &ty, (PBYTE)w, &len, 0); OK3(r == 0x1A && len > 2, "too small: %lx, %lu", r, len);
    len = sizeof w; r = CM_Get_DevNode_PropertyW(d.dn, &K_NONE, &ty, (PBYTE)w, &len, 0); OK2(r == 0x25, "none: %lx", r);
    len = 0; r = CM_Get_Device_ID_List_SizeA(&len, NULL, 0); OK3(!r && len > 10, "all ids: %lx, %lu", r, len);
    r = CM_Get_Device_ID_ListA(NULL, b, len, 0); OK4(!r && cntz(b) >= cnt, "the list: %lx, %d ids for %d devices", r, cntz(b), cnt);
    r = CM_Get_Device_ID_ListA(NULL, b, len - 1, 0); OK2(r == 0x1A, "one character short: %lx", r);
    len = 0; r = CM_Get_Device_ID_List_SizeW(&len, L"NOSUCH", 1); OK3(!r && len == 2, "of an enumerator that is not there: %lx, %lu", r, len);
    r = CM_Get_Device_ID_ListW(L"PCI", wb, 4000, 1); OK3(!r && wb[0] == 'P', "PCI: %lx, %.8ls", r, wb);
    r = CM_Get_Device_Interface_List_SizeA(&len, &G_DISK, NULL, 0); OK3(!r, "disk interfaces: %lx, %lu", r, len); b[0] = 0;
    r = CM_Get_Device_Interface_ListA(&G_DISK, NULL, b, sizeof b, 0); OK4(!r && cntz(b) > 0, "their names: %lx, %d, %s", r, cntz(b), b);
    if (b[0]) { struct { DWORD cb; GUID c; DWORD f; ULONG_PTR r; } ifd; HANDLE f = CreateFileA(b, 0, 7, NULL, OPEN_EXISTING, 0, NULL); F(HANDLE, CreateFileA, (LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)); (void)f; ifd.cb = sizeof ifd; ok = SetupDiOpenDeviceInterfaceA(h, b, 0, &ifd); OK2(ok, "opened in the set: %lu", LE()); (void)CreateFileA; }
    ERR(); ok = SetupDiOpenDeviceInterfaceA(h, "\\\\?\\nosuch#thing", 0, NULL); OK2(!ok && LE() == 0xE0000225UL, "no such interface: %lx", LE());
    hk = (HKEY)1; r = CM_Open_DevNode_Key(d.dn, KEY_READ, 0, 1, &hk, 1); OK3(r == 0x2E && !hk, "its key: %lx %p", r, hk);
    memset(b, 0, sizeof b); *(DWORD *)b = 296; ok = SetupDiGetDeviceInstallParamsA(h, &d, b); OK3(ok && *(DWORD *)b == 296 && !((DWORD *)b)[1], "parameters: %lu, %lu", LE(), *(DWORD *)b);
    ((DWORD *)b)[1] = 0x1000; ok = SetupDiSetDeviceInstallParamsA(h, &d, b); ((DWORD *)b)[1] = 0; ok = ok && SetupDiGetDeviceInstallParamsA(h, &d, b); OK2(ok && ((DWORD *)b)[1] == 0x1000, "kept: %lu", LE());
    { DWORD c[5] = { 8, 0x12, 1, 1, 0 }, g[5]; ERR(); ok = SetupDiGetClassInstallParamsA(h, &d, NULL, 0, &need); OK2(!ok && LE() == 0xE0000215UL, "none set: %lx", LE()); ok = SetupDiSetClassInstallParamsA(h, &d, c, sizeof c); need = 0; ok = ok && SetupDiGetClassInstallParamsA(h, &d, g, sizeof g, &need); OK3(ok && need == 20 && !memcmp(c, g, 20), "set: %lu, %lu", LE(), need); }
    OK2(SetupDiBuildDriverInfoList(h, &d, 2), "a list of drivers: %lu", LE()); ERR(); ok = SetupDiEnumDriverInfoA(h, &d, 2, 0, b); OK2(!ok && LE() == ERROR_NO_MORE_ITEMS, "is empty: %lu", LE());
    ERR(); ok = SetupDiCallClassInstaller(0x12, h, &d); OK2(!ok && LE() == ERROR_NOT_SUPPORTED, "disabling it: %lu", LE());
    OK2(SetupDiDeleteDeviceInfo(h, &d), "taken out of the set: %lu", LE()); for (i = 0; SetupDiEnumDeviceInfo(h, i, &d); i++) ; OK3((int)i == cnt - 1, "%lu left of %d", i, cnt);
    SetupDiDestroyDeviceInfoList(h);
}
static void t_hid(void)
{
    F(BOOLEAN, HidD_GetAttributes, (HANDLE, PVOID)); F(LONG, HidP_GetCaps, (PVOID, PVOID)); F(LONG, HidP_UsageListDifference, (const USHORT *, const USHORT *, PUSHORT, PUSHORT, ULONG));
    char b[64]; HANDLE f; USHORT was[4] = { 1, 2, 3, 0 }, is[4] = { 2, 4, 0, 0 }, g[4], m[4]; LONG s;
    if (!HidD_GetAttributes) return;
    ERR(); OK2(!HidD_GetAttributes(NULL, b) && LE() == ERROR_INVALID_HANDLE, "no handle: %lu", LE());
    GetModuleFileNameA(NULL, b, sizeof b); f = CreateFileA(b, GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL); ERR(); OK2(!HidD_GetAttributes(f, b) && LE() == ERROR_INVALID_FUNCTION, "a file: %lu", LE()); CloseHandle(f);
    s = HidP_GetCaps(b, b); OK2(s == (LONG)0xC0110001L, "no preparsed data: %lx", s);
    s = HidP_UsageListDifference(was, is, g, m, 4); OK4(s == 0x110000L && g[0] == 1 && g[1] == 3 && !g[2] && m[0] == 4 && !m[1], "lists compared: %lx %d %d", s, g[0], m[0]);
}
static HANDLE mytok(DWORD acc) { HANDLE t = NULL; OpenProcessToken(GetCurrentProcess(), acc, &t); return t; }
static void t_tok(void)
{
    F(BOOL, DuplicateTokenEx, (HANDLE, DWORD, LPSECURITY_ATTRIBUTES, int, int, PHANDLE)); F(BOOL, ImpersonateLoggedOnUser, (HANDLE)); F(BOOL, GetWindowsAccountDomainSid, (PSID, PSID, LPDWORD));
    F(BOOL, CreatePrivateObjectSecurityEx, (PSECURITY_DESCRIPTOR, PSECURITY_DESCRIPTOR, PSECURITY_DESCRIPTOR *, const GUID *, BOOL, ULONG, HANDLE, PGENERIC_MAPPING));
    HANDLE t = mytok(TOKEN_ALL_ACCESS), c, th; DWORD n, ty; BOOL ok; BYTE b[256], dom[68], a1[256], a2[256], psd[64], csd[64]; PSID me; TOKEN_USER *u = (TOKEN_USER *)b; PSECURITY_DESCRIPTOR r = NULL; GENERIC_MAPPING gm = { FILE_GENERIC_READ, FILE_GENERIC_WRITE, FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS };
    if (!DuplicateTokenEx || !t) return;
    c = NULL; ok = DuplicateTokenEx(t, TOKEN_QUERY | TOKEN_DUPLICATE, NULL, 2, 1, &c); ty = 0; if (ok) GetTokenInformation(c, (TOKEN_INFORMATION_CLASS)8, &ty, 4, &n); OK3(ok && ty == 1, "a primary copy: %lu, type %lu", LE(), ty); if (c) CloseHandle(c);
    c = NULL; ok = DuplicateTokenEx(t, 0x02000000UL, NULL, 2, 2, &c); ty = 0; if (ok) GetTokenInformation(c, (TOKEN_INFORMATION_CLASS)8, &ty, 4, &n); OK3(ok && ty == 2, "one to impersonate with: %lu, type %lu", LE(), ty); if (c) CloseHandle(c);
    ERR(); ok = DuplicateTokenEx((HANDLE)0x12344, 0, NULL, 2, 1, &c); OK2(!ok && LE() == ERROR_INVALID_HANDLE, "no token: %lu", LE());
    ERR(); OK2(!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &th) && LE() == ERROR_NO_TOKEN, "the thread has none: %lu", LE());
    ok = ImpersonateLoggedOnUser(t); OK2(ok, "impersonating: %lu", LE()); th = NULL; ok = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &th); OK2(ok, "now it has: %lu", LE()); if (th) CloseHandle(th);
    OK1(RevertToSelf(), "back"); OK2(!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &th) && LE() == ERROR_NO_TOKEN, "gone again: %lu", LE());
    if (!GetTokenInformation(t, TokenUser, b, sizeof b, &n)) return;
    me = u->User.Sid;
    n = 0; ERR(); ok = GetWindowsAccountDomainSid(me, dom, &n); OK3(!ok && LE() == ERROR_INSUFFICIENT_BUFFER && n == 24, "length of the domain's id: %lu %lu", LE(), n);
    n = sizeof dom; ok = GetWindowsAccountDomainSid(me, dom, &n); OK2(ok && dom[1] == 4 && !memcmp(dom + 8, (BYTE *)me + 8, 16), "the domain's id: %lu", LE());
    { static BYTE sys[12] = { 1, 1, 0, 0, 0, 0, 0, 5, 18, 0, 0, 0 }; n = sizeof dom; ERR(); ok = GetWindowsAccountDomainSid(sys, dom, &n); OK2(!ok && LE() == 1257, "SYSTEM has none: %lu", LE()); }
    /* a parent that hands one right down, a creator with one of its own */
    InitializeSecurityDescriptor(psd, 1); InitializeSecurityDescriptor(csd, 1); InitializeAcl((PACL)a1, sizeof a1, 2); InitializeAcl((PACL)a2, sizeof a2, 2);
    AddAccessAllowedAce((PACL)a1, 2, GENERIC_READ, me); { ACE_HEADER *h; if (GetAce((PACL)a1, 0, (LPVOID *)&h)) h->AceFlags = 3; } AddAccessAllowedAce((PACL)a2, 2, GENERIC_ALL, me);
    SetSecurityDescriptorDacl(psd, TRUE, (PACL)a1, FALSE); SetSecurityDescriptorDacl(csd, TRUE, (PACL)a2, FALSE);
    ok = CreatePrivateObjectSecurityEx(psd, csd, &r, NULL, FALSE, 1, t, &gm); OK2(ok, "a private object: %lu", LE());
    if (ok) { PACL d = NULL; BOOL p = FALSE, q; ACCESS_ALLOWED_ACE *a = NULL; WORD ctl; DWORD rev; GetSecurityDescriptorDacl(r, &p, &d, &q); GetSecurityDescriptorControl(r, &ctl, &rev); OK3(d && d->AceCount == 2 && (ctl & 0x400), "its rights: %d entries, control %x", d ? d->AceCount : -1, ctl);
        if (d && d->AceCount == 2) { GetAce(d, 0, (LPVOID *)&a); OK3(!(a->Header.AceFlags & 0x10) && a->Mask == FILE_ALL_ACCESS, "the creator's: %x %lx", a->Header.AceFlags, a->Mask); GetAce(d, 1, (LPVOID *)&a); OK3((a->Header.AceFlags & 0x10) && a->Mask == FILE_GENERIC_READ, "the parent's: %x %lx", a->Header.AceFlags, a->Mask); }
        OK2(DestroyPrivateObjectSecurity(&r), "given back: %lu", LE()); }
    CloseHandle(t);
}
static void t_names(void)
{
    typedef struct { USHORT len, max; PWSTR s; } US; typedef struct { ULONG n; struct { US name; PSID sid; } *d; } RD; typedef struct { int use; PSID sid; LONG dom; ULONG fl; } TS;
    F(LONG, LsaLookupNames2, (PVOID, ULONG, ULONG, US *, RD **, TS **)); F(LONG, LsaOpenPolicy, (PVOID, PVOID, DWORD, PVOID *)); F(LONG, LsaFreeMemory, (PVOID)); F(LONG, LsaClose, (PVOID));
    WCHAR me[64]; DWORD n = 64; US u[2]; RD *d = NULL; TS *s = NULL; LONG r; ULONG oa[6] = { 24, 0, 0, 0, 0, 0 }; PVOID pol = NULL;
    HMODULE a = GetModuleHandleA("ADVAPI32.DLL"); if (!LsaOpenPolicy) { *(FARPROC *)&LsaOpenPolicy = GetProcAddress(a, "LsaOpenPolicy"); *(FARPROC *)&LsaFreeMemory = GetProcAddress(a, "LsaFreeMemory"); *(FARPROC *)&LsaClose = GetProcAddress(a, "LsaClose"); }
    if (!LsaLookupNames2 || !GetUserNameW(me, &n)) return;
    if (LsaOpenPolicy) LsaOpenPolicy(NULL, oa, 0x800, &pol);
    u[0].s = me; u[0].len = (USHORT)(lstrlenW(me) * 2); u[0].max = (USHORT)(u[0].len + 2); u[1].s = L"nobody at all"; u[1].len = 26; u[1].max = 28;
    r = LsaLookupNames2(pol, 0, 1, u, &d, &s); OK4(!r && s && s[0].use == 1 && s[0].sid && s[0].dom == 0 && d->n == 1, "this user: %lx, kind %d, domains %lu", r, s ? s[0].use : -1, d ? d->n : 0);
    if (!r && LsaFreeMemory) { OK1(!LsaFreeMemory(s) && !LsaFreeMemory(d), "given back"); }
    r = LsaLookupNames2(pol, 0, 2, u, &d, &s); OK3(r == 0x107 && s[1].use == 8 && s[1].dom == -1, "one of two: %lx, kind %d", r, s ? s[1].use : -1);
    if (pol && LsaClose) LsaClose(pol);
}
static void t_run(void)
{
    F(BOOL, CreateProcessWithTokenW, (HANDLE, DWORD, LPCWSTR, LPWSTR, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION)); F(BOOL, CreateProcessWithLogonW, (LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPCWSTR, LPWSTR, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION));
    WCHAR cmd[MAX_PATH + 8]; STARTUPINFOW si; PROCESS_INFORMATION pi; HANDLE t; BOOL ok; DWORD x = 0;
    if (!CreateProcessWithTokenW) return;
    GetModuleFileNameW(NULL, cmd, MAX_PATH); lstrcatW(cmd, L" /7");              /* this program again, it ends with 7 (NT 3.1's command processor gives no number of its own back) */
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; memset(&pi, 0, sizeof pi); t = mytok(TOKEN_ALL_ACCESS);
    OK2(t != NULL, "this user's token: %lu", LE()); { DWORD ty = 0, k; ok = GetTokenInformation(t, (TOKEN_INFORMATION_CLASS)8, &ty, 4, &k); OK3(ok && ty == 1, "a primary one: %lu, %lu", LE(), ty); }
    ERR(); ok = CreateProcessWithTokenW(t, 0, NULL, cmd, 0, NULL, NULL, &si, &pi); OK3(ok, "a program with this user's token: %lu, process %p", LE(), pi.hProcess);
    if (ok) { DWORD w; ERR(); w = WaitForSingleObject(pi.hProcess, 60000); OK3(w == 0, "it ends: %lu, %lu", w, LE()); ok = GetExitCodeProcess(pi.hProcess, &x); OK3(ok && x == 7, "its exit code: %lu, %lu", x, LE()); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    ERR(); ok = CreateProcessWithTokenW(t, 0, NULL, NULL, 0, NULL, NULL, &si, &pi); OK2(!ok && LE() == ERROR_INVALID_PARAMETER, "no program: %lu", LE()); CloseHandle(t);
    ERR(); ok = CreateProcessWithLogonW(L"nobody", L".", L"", 0, NULL, cmd, 0, NULL, NULL, &si, &pi); OK2(!ok && LE() == 1058, "another user: %lu", LE());
}
static void t_svc(void)
{
    F(BOOL, ChangeServiceConfig2A, (SC_HANDLE, DWORD, LPVOID)); F(BOOL, QueryServiceConfig2A, (SC_HANDLE, DWORD, LPBYTE, DWORD, LPDWORD)); F(BOOL, QueryServiceConfig2W, (SC_HANDLE, DWORD, LPBYTE, DWORD, LPDWORD)); F(BOOL, ControlServiceExA, (SC_HANDLE, DWORD, DWORD, PVOID));
    SC_HANDLE m = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS), s; char *text = "A description"; char b[200]; DWORD n = 0; BOOL ok;
    if (!ChangeServiceConfig2A || !m) return;
    s = CreateServiceA(m, "RXTDS", "RXT device test", SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS, SERVICE_DEMAND_START, SERVICE_ERROR_IGNORE, "C:\\NOSUCH.EXE", NULL, NULL, NULL, NULL, NULL); if (!OK2(s != NULL, "a service to try it with: %lu", LE())) { CloseServiceHandle(m); return; }
    ok = QueryServiceConfig2A(s, 1, (LPBYTE)b, sizeof b, &n); OK3(ok && !*(char **)b, "no description yet: %lu, %lu", LE(), n);
    ok = ChangeServiceConfig2A(s, 1, &text); OK2(ok, "one is set: %lu", LE()); ok = QueryServiceConfig2A(s, 1, (LPBYTE)b, sizeof b, &n); OK3(ok && *(char **)b && !lstrcmpA(*(char **)b, text), "and read: %lu, %s", LE(), ok && *(char **)b ? *(char **)b : "-");
    ERR(); ok = QueryServiceConfig2W(s, 1, (LPBYTE)b, 4, &n); OK3(!ok && LE() == ERROR_INSUFFICIENT_BUFFER && n == 4 + 28, "too small: %lu, %lu", LE(), n);
    { DWORD act[2] = { 1, 1000 }; struct { DWORD r; char *a, *c; DWORD n; void *p; } fa; memset(&fa, 0, sizeof fa); fa.n = 1; fa.p = act; ERR(); ok = ChangeServiceConfig2A(s, 2, &fa); OK2(ok, "started again after a failure: %lu", LE()); ok = QueryServiceConfig2A(s, 2, (LPBYTE)b, sizeof b, &n); OK4(ok && ((DWORD *)b)[3] == 1 && (*(DWORD **)(b + 16))[0] == 1 && (*(DWORD **)(b + 16))[1] == 1000, "and read: %lu, %lu bytes, %lu actions", LE(), n, ((DWORD *)b)[3]); }
    { DWORD rs[11]; memset(rs, 0, sizeof rs); ERR(); ok = ControlServiceExA(s, SERVICE_CONTROL_STOP, 1, rs); OK3(!ok && LE() == ERROR_SERVICE_NOT_ACTIVE, "stopping it: %lu, state %lu", LE(), rs[3]); ERR(); ok = ControlServiceExA(s, SERVICE_CONTROL_STOP, 2, rs); OK2(!ok && LE() == ERROR_INVALID_LEVEL, "another level: %lu", LE()); }
    OK2(DeleteService(s), "deleted: %lu", LE()); CloseServiceHandle(s); CloseServiceHandle(m);
}
static void t_files(void)
{
    F(BOOL, EncryptFileA, (LPCSTR)); F(BOOL, DecryptFileA, (LPCSTR, DWORD)); F(BOOL, FileEncryptionStatusA, (LPCSTR, LPDWORD)); F(LONG, SystemFunction040, (PVOID, ULONG, ULONG)); F(LONG, SystemFunction041, (PVOID, ULONG, ULONG));
    char me[MAX_PATH]; DWORD s = 99; BYTE b[24], c[24]; int i; LONG r;
    if (!EncryptFileA) return;
    GetModuleFileNameA(NULL, me, MAX_PATH);
    OK2(DecryptFileA(me, 0), "a plain file is plain: %lu", LE()); ERR(); OK2(!DecryptFileA("D:\\NOSUCH.XXX", 0) && LE() == ERROR_FILE_NOT_FOUND, "one that is not there: %lu", LE());
    ERR(); OK2(!EncryptFileA(me) && LE() == 6014, "encrypting: %lu", LE()); OK2(FileEncryptionStatusA(me, &s) && s == 6, "possible: %lu", s);
    for (i = 0; i < 24; i++) b[i] = c[i] = (BYTE)i; r = SystemFunction040(b, 24, 0); OK2(!r && memcmp(b, c, 24), "memory encrypted: %lx", r); r = SystemFunction041(b, 24, 0); OK2(!r && !memcmp(b, c, 24), "and back: %lx", r);
    r = SystemFunction040(b, 7, 0); OK2(r == (LONG)0xC000000DL, "seven bytes: %lx", r);
}
static void t_reg(void)
{
    typedef struct { char *n; DWORD len; DWORD_PTR p; DWORD t; } VE; F(LONG, RegSetKeyValueA, (HKEY, LPCSTR, LPCSTR, DWORD, LPCVOID, DWORD)); F(LONG, RegDeleteKeyValueA, (HKEY, LPCSTR, LPCSTR)); F(LONG, RegQueryMultipleValuesA, (HKEY, VE *, DWORD, LPSTR, LPDWORD));
    HKEY k; LONG r; DWORD v = 5, n; VE e[2]; char b[64];
    if (!RegSetKeyValueA || !RegQueryMultipleValuesA) return;
    r = RegSetKeyValueA(HKEY_CURRENT_USER, "Software\\RXTDS", "a", REG_SZ, "abc", 4); OK2(!r, "a value in a new key: %ld", r); r = RegSetKeyValueA(HKEY_CURRENT_USER, "Software\\RXTDS", "n", REG_DWORD, &v, 4); OK2(!r, "another: %ld", r);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\RXTDS", 0, KEY_ALL_ACCESS, &k)) return;
    memset(e, 0, sizeof e); e[0].n = "a"; e[1].n = "n"; n = 0; r = RegQueryMultipleValuesA(k, e, 2, NULL, &n); OK3(r == ERROR_MORE_DATA && n == 8, "how much: %ld, %lu", r, n);
    n = sizeof b; r = RegQueryMultipleValuesA(k, e, 2, b, &n); OK4(!r && n == 8 && !lstrcmpA((char *)e[0].p, "abc") && *(DWORD *)e[1].p == 5 && e[1].t == REG_DWORD, "both: %ld, %lu, %lu", r, n, e[1].t);
    e[1].n = "z"; n = sizeof b; r = RegQueryMultipleValuesA(k, e, 2, b, &n); OK2(r == ERROR_FILE_NOT_FOUND || r == 1012, "one is missing: %ld", r);
    RegCloseKey(k); if (RegDeleteKeyValueA) { r = RegDeleteKeyValueA(HKEY_CURRENT_USER, "Software\\RXTDS", "a"); OK2(!r, "one deleted: %ld", r); } RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\RXTDS");
}
static void t_safer(void)
{
    F(BOOL, SaferCreateLevel, (DWORD, DWORD, DWORD, HANDLE *, PVOID)); F(BOOL, SaferComputeTokenFromLevel, (HANDLE, HANDLE, PHANDLE, DWORD, LPVOID)); F(BOOL, SaferCloseLevel, (HANDLE)); F(BOOL, SaferIdentifyLevel, (DWORD, PVOID, HANDLE *, PVOID)); F(BOOL, SaferGetLevelInformation, (HANDLE, int, PVOID, DWORD, LPDWORD));
    HANDLE h = NULL, t = (HANDLE)1; DWORD v = 0, n = 0; BOOL ok;
    if (!SaferCreateLevel) return;
    OK2(SaferIdentifyLevel(0, NULL, &h, NULL), "any program: %lu", LE()); OK3(SaferGetLevelInformation(h, 1, &v, 4, &n) && v == 0x40000 && n == 4, "is trusted: %lx, %lu", v, n);
    ok = SaferComputeTokenFromLevel(h, NULL, &t, 1, NULL); OK3(ok && !t, "its token is the same: %lu %p", LE(), t); ok = SaferComputeTokenFromLevel(h, NULL, &t, 0, NULL); OK2(ok && t, "a copy: %lu", LE()); if (ok) CloseHandle(t);
    ERR(); OK2(!SaferCreateLevel(2, 0x777, 1, &h, NULL) && LE() == 1168, "no such level: %lu", LE()); OK2(SaferCreateLevel(2, 0x20000, 1, &h, NULL), "a basic user: %lu", LE()); ERR(); OK2(!SaferComputeTokenFromLevel(h, NULL, &t, 0, NULL) && LE() == ERROR_NOT_SUPPORTED, "its token: %lu", LE());
    OK1(SaferCloseLevel(h), "closed"); ERR(); OK2(!SaferCloseLevel(NULL) && LE() == ERROR_INVALID_HANDLE, "no level: %lu", LE());
}
static void t_trace(void)
{
    F(ULONG, StartTraceA, (ULONGLONG *, LPCSTR, PVOID)); F(ULONG, ControlTraceA, (ULONGLONG, LPCSTR, PVOID, ULONG)); F(ULONG, QueryAllTracesA, (PVOID *, ULONG, PULONG)); F(ULONG, SetTraceCallback, (const GUID *, PVOID)); F(ULONG, RemoveTraceCallback, (const GUID *));
    F(ULONG, RegisterTraceGuidsA, (PVOID, PVOID, const GUID *, ULONG, PVOID, LPCSTR, LPCSTR, ULONGLONG *)); F(ULONG, UnregisterTraceGuids, (ULONGLONG));
    ULONG p[60], r, n = 9; ULONGLONG h = 1; PVOID a[2];
    if (!StartTraceA) return;
    memset(p, 0, sizeof p); p[0] = 40; r = StartTraceA(&h, "RXT", p); OK2(r == ERROR_BAD_LENGTH, "a short structure: %lu", r); p[0] = sizeof p; p[11] = 0x20000; r = StartTraceA(&h, "RXT", p); OK3(r == ERROR_NOT_SUPPORTED && !(ULONG)h, "a session: %lu, %lu", r, (ULONG)h);
    r = ControlTraceA(0, "RXT", p, 1); OK2(r == 4201, "stopping one that is not there: %lu", r); a[0] = a[1] = p; r = QueryAllTracesA(a, 2, &n); OK3(!r && !n, "all sessions: %lu, %lu", r, n);
    OK1(!SetTraceCallback(&G_DISK, t_trace), "a function for a class"); OK1(!RemoveTraceCallback(&G_DISK), "taken back"); r = RemoveTraceCallback(&G_DISK); OK2(r == 4200, "twice: %lu", r);
    r = RegisterTraceGuidsA(t_trace, NULL, &G_DISK, 0, NULL, NULL, NULL, &h); OK2(!r && (ULONG)h, "a provider: %lu", r); OK1(!UnregisterTraceGuids(h), "gone");
}
int main(int argc, char **argv)
{
    if (argc == 2 && !lstrcmpA(argv[1], "/7")) return 7;
    if (t_begin(argc, argv)) return 2;
#define TK(n) { HANDLE q_ = mytok(TOKEN_ALL_ACCESS); OK3(q_ != NULL, "%d: this program's token: %lu", n, LE()); if (q_) CloseHandle(q_); }
    TK(0) t_dev(); TK(1) t_hid(); TK(2) t_tok(); TK(3) t_names(); TK(4) t_run(); TK(5) t_svc(); t_files(); t_reg(); t_safer(); t_trace();
    return t_end("DVTEST");
}
