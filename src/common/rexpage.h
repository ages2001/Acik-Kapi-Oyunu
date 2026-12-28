/*
 * rexpage.h - REXCORE, REXLDR: more memory than the computer has set aside
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * What programs may allocate together is the memory plus the paging file, and
 * NT 3.x, NT 4.0 and often 2000 / XP were set up with a paging file of a few
 * megabytes.  Today's programs count on gigabytes: Chrome's installer unpacks
 * with one block of 512 MB (its archive is made with a dictionary of that size)
 * and gives up with "failed to uncompress archive" (NT 3.1 with 512 MB of
 * memory and paging files of 72 MB).
 *
 * Windows NT can take a further paging file while it runs.  Where a block is
 * refused because that limit is reached - not for want of addresses - one is
 * added, on the fixed disk with the most room: \REXPAGE1.SYS (up to 3).  It is
 * in use until Windows is shut down and removed at the next start.  That needs
 * the right "create a pagefile".  Services have it; on NT 3.1 Administrators do
 * not (measured), but they may start a service: "REXLDR /PAGE megabytes" is one
 * for that moment (REXPAGE, removed again at once).  For other accounts the
 * call fails as before.  REX_PAGEFILE=0 in the environment: never.
 *
 * PG_LOG(what, name, a, b) has to be there; the caller's part with PG_CORE.
 */
#define PG_FILES 3
#define PG_MB    1048576UL
typedef struct { USHORT n, max; WCHAR *s; } PG_US;
typedef LONG (NTAPI *PG_MAKE)(PG_US *, LARGE_INTEGER *, LARGE_INTEGER *, ULONG);
typedef LONG (NTAPI *PG_PRIV)(ULONG, BOOLEAN, BOOLEAN, BOOLEAN *);
static DWORD pg_free_mb(const char *root)
{
    DWORD spc, bps, nf, nt;
    if (!GetDiskFreeSpaceA(root, &spc, &bps, &nf, &nt)) return 0;
    return (DWORD)(((unsigned __int64)nf * spc * bps) / PG_MB);
}
/* a paging file of mb megabytes; 1: it is there, 0: no, -1: this account may not */
static int pg_add(DWORD mb)
{
    static const char hex[] = "REXPAGE1.SYS";
    char root[4], best[4], path[32]; WCHAR w[48]; DWORD room = 0, drives = GetLogicalDrives(), k; int i, d, ok = 0; LONG st = -1;
    HMODULE nt = GetModuleHandleA("NTDLL.DLL"); PG_US us; LARGE_INTEGER lo; BOOLEAN was = 0;
    PG_MAKE mk = nt ? (PG_MAKE)GetProcAddress(nt, "NtCreatePagingFile") : NULL; PG_PRIV pv = nt ? (PG_PRIV)GetProcAddress(nt, "RtlAdjustPrivilege") : NULL;
    if (!mk || !pv) return 0;
    lstrcpyA(root, "A:\\"); best[0] = 0;
    for (d = 2; d < 26; d++) {
        if (!(drives >> d & 1)) continue;
        root[0] = (char)('A' + d);
        if (GetDriveTypeA(root) == DRIVE_FIXED && (k = pg_free_mb(root)) > room) { room = k; lstrcpyA(best, root); }
    }
    if (!best[0] || room < mb + 100) { PG_LOG("no room for a paging file (megabytes, free)", best, mb, room); return 0; }     /* (what the program is about to write needs room, too) */
    st = pv(15 /* SeCreatePagefilePrivilege */, 1, 0, &was);
    if (st < 0) { PG_LOG("no right to add a paging file (megabytes, status)", best, mb, (DWORD)st); return -1; }
    for (i = 0; i < PG_FILES && !ok; i++) {
        lstrcpyA(path, best); lstrcatA(path, hex); path[10] = (char)('1' + i);
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        if (!DeleteFileA(path) && GetLastError() != ERROR_FILE_NOT_FOUND) continue;       /* in use already */
        lstrcpyW(w, L"\\DosDevices\\"); for (k = 0; path[k]; k++) w[12 + k] = (WCHAR)path[k];
        w[12 + k] = 0; us.s = w; us.n = (USHORT)((12 + k) * sizeof(WCHAR)); us.max = (USHORT)(us.n + sizeof(WCHAR));
        lo.HighPart = (LONG)(mb >> 12); lo.LowPart = mb << 20;
        st = mk(&us, &lo, &lo, 0); ok = st >= 0;
        if (ok) MoveFileExA(path, NULL, 4 /* MOVEFILE_DELAY_UNTIL_REBOOT */);
        else DeleteFileA(path);
        PG_LOG(ok ? "paging file added (megabytes)" : "paging file refused (megabytes, status)", path, mb, (DWORD)st);
        if (!ok) break;
    }
    pv(15, was, 0, &was);
    return ok;
}
#ifndef PG_CORE
/* REXLDR's part: the service */
static SERVICE_STATUS_HANDLE (WINAPI *pg_reg)(LPCSTR, LPHANDLER_FUNCTION); static BOOL (WINAPI *pg_set)(SERVICE_STATUS_HANDLE, LPSERVICE_STATUS);
static SERVICE_STATUS_HANDLE pg_h; static SERVICE_STATUS pg_st; static DWORD pg_mb;
static void WINAPI pg_ctl(DWORD c) { (void)c; pg_set(pg_h, &pg_st); }
static void WINAPI pg_main(DWORD c, LPSTR *v)
{
    (void)c; (void)v; pg_h = pg_reg("REXPAGE", pg_ctl); if (!pg_h) return;
    pg_st.dwServiceType = SERVICE_WIN32_OWN_PROCESS; pg_st.dwCurrentState = SERVICE_START_PENDING; pg_st.dwWaitHint = 60000; pg_st.dwCheckPoint = 1; pg_set(pg_h, &pg_st);
    pg_st.dwWin32ExitCode = pg_add(pg_mb) > 0 ? 0 : ERROR_NOT_ENOUGH_MEMORY;
    pg_st.dwCurrentState = SERVICE_STOPPED; pg_st.dwWaitHint = pg_st.dwCheckPoint = 0; pg_set(pg_h, &pg_st);
}
static int pg_service(DWORD mb)
{
    HMODULE a = LoadLibraryA("ADVAPI32.DLL"); BOOL (WINAPI *run)(LPSERVICE_TABLE_ENTRYA); SERVICE_TABLE_ENTRYA t[2];
    run = (BOOL (WINAPI *)(LPSERVICE_TABLE_ENTRYA))GetProcAddress(a, "StartServiceCtrlDispatcherA"); pg_mb = mb;
    pg_reg = (SERVICE_STATUS_HANDLE (WINAPI *)(LPCSTR, LPHANDLER_FUNCTION))GetProcAddress(a, "RegisterServiceCtrlHandlerA");
    pg_set = (BOOL (WINAPI *)(SERVICE_STATUS_HANDLE, LPSERVICE_STATUS))GetProcAddress(a, "SetServiceStatus");
    if (!run || !pg_reg || !pg_set) return 1;
    t[0].lpServiceName = "REXPAGE"; t[0].lpServiceProc = (LPSERVICE_MAIN_FUNCTIONA)pg_main; t[1].lpServiceName = NULL; t[1].lpServiceProc = NULL;
    return !run(t);
}
#else
/* an administrator's way: the service for one start */
static int pg_by_service(DWORD mb)
{
    char ldr[MAX_PATH], line[MAX_PATH + 40]; int i, r = 0; SC_HANDLE m, s; SERVICE_STATUS st; HMODULE a = LoadLibraryA("ADVAPI32.DLL");
    SC_HANDLE (WINAPI *om)(LPCSTR, LPCSTR, DWORD) = (SC_HANDLE (WINAPI *)(LPCSTR, LPCSTR, DWORD))GetProcAddress(a, "OpenSCManagerA");
    SC_HANDLE (WINAPI *cs)(SC_HANDLE, LPCSTR, LPCSTR, DWORD, DWORD, DWORD, DWORD, LPCSTR, LPCSTR, LPDWORD, LPCSTR, LPCSTR, LPCSTR) =
        (SC_HANDLE (WINAPI *)(SC_HANDLE, LPCSTR, LPCSTR, DWORD, DWORD, DWORD, DWORD, LPCSTR, LPCSTR, LPDWORD, LPCSTR, LPCSTR, LPCSTR))GetProcAddress(a, "CreateServiceA");
    BOOL (WINAPI *go)(SC_HANDLE, DWORD, LPCSTR *) = (BOOL (WINAPI *)(SC_HANDLE, DWORD, LPCSTR *))GetProcAddress(a, "StartServiceA");
    BOOL (WINAPI *qs)(SC_HANDLE, LPSERVICE_STATUS) = (BOOL (WINAPI *)(SC_HANDLE, LPSERVICE_STATUS))GetProcAddress(a, "QueryServiceStatus");
    BOOL (WINAPI *del)(SC_HANDLE) = (BOOL (WINAPI *)(SC_HANDLE))GetProcAddress(a, "DeleteService"), (WINAPI *cl)(SC_HANDLE) = (BOOL (WINAPI *)(SC_HANDLE))GetProcAddress(a, "CloseServiceHandle");
    if (!om || !cs || !go || !qs || !del || !cl) return 0;
    i = (int)GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH); if (i <= 4 || i >= MAX_PATH) return 0;
    if (!lstrcmpiA(ldr + i - 4, ".COM")) lstrcpyA(ldr + i - 4, ".EXE");
    m = om(NULL, NULL, SC_MANAGER_CONNECT | SC_MANAGER_CREATE_SERVICE); if (!m) return 0;
    for (i = 0; ldr[i] && ldr[i] != ' '; i++) ;
    wsprintfA(line, ldr[i] ? "\"%s\" /PAGE %lu" : "%s /PAGE %lu", ldr, mb);
    s = cs(m, "REXPAGE", "RetroExtender: paging file", SERVICE_START | SERVICE_QUERY_STATUS | DELETE, SERVICE_WIN32_OWN_PROCESS, SERVICE_DEMAND_START, SERVICE_ERROR_IGNORE, line, NULL, NULL, NULL, NULL, NULL);
    if (s) {
        if (go(s, 0, NULL)) for (i = 0; i < 600 && qs(s, &st); i++) { if (st.dwCurrentState == SERVICE_STOPPED) { r = !st.dwWin32ExitCode; break; } Sleep(100); }
        if (!r) PG_LOG("paging file by a service: not made (megabytes)", line, mb, GetLastError());
        del(s); cl(s);
    } else PG_LOG("paging file by a service: refused (megabytes)", line, mb, GetLastError());
    cl(m); return r;
}
static int pg_get(DWORD mb) { int r = pg_add(mb); return r < 0 ? pg_by_service(mb) : r; }
/* a block of n bytes was refused; 1: ask once more */
static int pg_more(REX_VA real, LPVOID a, SIZE_T n, DWORD type)
{
    static int off = -1; char b[8]; DWORD v = GetVersion(), e = GetLastError(), mb; int r;
    if (e != ERROR_NOT_ENOUGH_MEMORY && e != ERROR_COMMITMENT_LIMIT && e != ERROR_OUTOFMEMORY) return 0;
    if (off < 0) off = GetEnvironmentVariableA("REX_PAGEFILE", b, sizeof b) == 1 && b[0] == '0';
    if (off || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) > 5 || !(type & MEM_COMMIT) || n < 0x10000) return 0;
    if (type & MEM_RESERVE || !a) {                                  /* are there addresses for it? */
        LPVOID t = real(a, n, MEM_RESERVE, PAGE_READWRITE);
        if (!t) { SetLastError(e); return 0; }
        VirtualFree(t, 0, MEM_RELEASE);
    }
    mb = (DWORD)(n / PG_MB) + 1; r = pg_get(mb + mb / 4 + 128);
    if (!r) r = pg_get(mb + 16);
    SetLastError(e);
    return r;
}
#endif
