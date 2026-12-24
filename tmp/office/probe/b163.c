/* b163: REXSHIM batches 162 and 163 on this system (A:\REXSHIM.DLL) */
#include <windows.h>
#include <stdio.h>
static HMODULE S; static FARPROC f(const char *n) { FARPROC p = GetProcAddress(S, n); if (!p) printf("NO %s\n", n); return p; }
static BOOL CALLBACK pa(LPSTR s) { printf(" [%s]", s); return TRUE; }
int main(void)
{
    LARGE_INTEGER d; HANDLE t, h; DWORD t0, r; int i; char b[400]; WCHAR w[100]; SIZE_T a1 = 0, a2 = 0; void *seg[8]; OVERLAPPED o; ULONG n;
    S = LoadLibraryA("A:\\REXSHIM.DLL"); printf("shim %p\n", S);
    {
        HANDLE (WINAPI *cw)(void *, BOOL, LPCSTR) = (void *)f("CreateWaitableTimerA"); BOOL (WINAPI *sw)(HANDLE, const LARGE_INTEGER *, LONG, void *, void *, BOOL) = (void *)f("SetWaitableTimer"); BOOL (WINAPI *ca)(HANDLE) = (void *)f("CancelWaitableTimer");
        t = cw(NULL, FALSE, NULL); d.QuadPart = -3000000; t0 = GetTickCount(); r = sw(t, &d, 100, NULL, NULL, FALSE); printf("set %lu:", r);
        for (i = 0; i < 5; i++) { r = WaitForSingleObject(t, 3000); printf(" %lu@%lu", r, GetTickCount() - t0); } r = ca(t); printf(" cancel %lu, then %lx\n", r, WaitForSingleObject(t, 400));
    }
    { int (WINAPI *g)(LCID, DWORD, LPCSTR, void *, LPSTR, int) = (void *)f("GetCurrencyFormatA"), (WINAPI *g2)(LCID, DWORD, LPCSTR, void *, LPSTR, int) = (void *)f("GetNumberFormatA"); LCID l[3] = { 0x409, 0x407, 0x41F }; for (i = 0; i < 3; i++) { b[0] = 0; r = g(l[i], 0, "-1234567.895", NULL, b, 100); printf("currency %04lx: %s", l[i], b); b[0] = 0; r = g2(l[i], 0, "1234567.895", NULL, b, 100); printf("   number: %s\n", b); } }
    { BOOL (WINAPI *e)(void *, LCID, DWORD) = (void *)f("EnumDateFormatsA"), (WINAPI *e2)(void *, LCID, DWORD) = (void *)f("EnumTimeFormatsA"); printf("short:"); e(pa, 0x409, 1); printf("\nlong:"); e(pa, 0x409, 2); printf("\ntime:"); e2(pa, 0x409, 0); printf("\n"); }
    { BOOL (WINAPI *e)(void *, LCID, DWORD, DWORD) = (void *)f("EnumCalendarInfoA"); printf("days:"); for (i = 7; i < 14; i++) e(pa, 0x409, 1, i); printf("\n"); }
    { BOOL (WINAPI *g)(HANDLE, SIZE_T *, SIZE_T *) = (void *)f("GetProcessWorkingSetSize"), (WINAPI *s)(HANDLE, SIZE_T, SIZE_T) = (void *)f("SetProcessWorkingSetSize"); r = g(GetCurrentProcess(), &a1, &a2); printf("working set %lu: %lu..%lu err %lu\n", r, a1, a2, GetLastError()); r = s(GetCurrentProcess(), 300000, 2000000); printf("  set %lu err %lu", r, GetLastError()); r = g(GetCurrentProcess(), &a1, &a2); printf(", now %lu..%lu\n", a1, a2); r = s(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); printf("  trim %lu err %lu\n", r, GetLastError()); }
    { BOOL (WINAPI *wg)(HANDLE, void *, DWORD, LPDWORD, LPOVERLAPPED) = (void *)f("WriteFileGather"), (WINAPI *rs)(HANDLE, void *, DWORD, LPDWORD, LPOVERLAPPED) = (void *)f("ReadFileScatter"); BYTE *p = VirtualAlloc(NULL, 16384, MEM_COMMIT, PAGE_READWRITE); memset(seg, 0, sizeof seg); memset(p, 'a', 4096); memset(p + 8192, 'b', 4096); seg[0] = p; seg[2] = p + 8192; memset(&o, 0, sizeof o); h = CreateFileA("C:\\TEMP\\GATHER.TMP", GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_NO_BUFFERING | FILE_FLAG_DELETE_ON_CLOSE, NULL); r = wg(h, seg, 8192, NULL, &o); printf("gather %lu err %lu size %lu;", r, GetLastError(), GetFileSize(h, NULL)); seg[0] = p + 4096; seg[2] = p + 12288; memset(&o, 0, sizeof o); r = rs(h, seg, 8192, NULL, &o); printf(" scatter %lu: %c%c\n", r, p[4096], p[12288]); CloseHandle(h); DeleteFileA("C:\\TEMP\\GATHER.TMP"); }
    { BOOLEAN (WINAPI *g)(int, LPWSTR, ULONG *) = (void *)f("GetUserNameExW"); n = 100; r = g(2, w, &n); printf("user %lu '%ls' %lu\n", r, w, n); }
    { DWORD (WINAPI *g)(HDC, LPCSTR, int, int, void *, DWORD) = (void *)f("GetCharacterPlacementA"); struct { DWORD cb; LPSTR out; UINT *ord; int *dx, *car; LPSTR cls; LPWSTR gl; UINT n; int fit; } x; int dx[16]; HDC dc = GetDC(NULL); memset(&x, 0, sizeof x); x.cb = sizeof x; x.dx = dx; x.n = 16; r = g(dc, "Hello", 5, 0, &x, 0); printf("placement %lux%lu, dx %d %d %d %d %d\n", r & 0xFFFF, r >> 16, dx[0], dx[1], dx[2], dx[3], dx[4]); ReleaseDC(NULL, dc); }
    { SECURITY_DESCRIPTOR sd; BOOL (WINAPI *c)(void *, DWORD, DWORD) = (void *)f("SetSecurityDescriptorControl"); SECURITY_ATTRIBUTES sa; InitializeSecurityDescriptor(&sd, 1); SetSecurityDescriptorDacl(&sd, TRUE, NULL, FALSE); r = c(&sd, 0x1000, 0x1000); sa.nLength = 12; sa.lpSecurityDescriptor = &sd; sa.bInheritHandle = 0; h = CreateEventA(&sa, 0, 0, "RexSdc"); printf("descriptor control %lu, object with it %p err %lu; folder", r, h, GetLastError()); r = CreateDirectoryA("C:\\TEMP\\SDCDIR", &sa); printf(" %lu err %lu\n", r, GetLastError()); RemoveDirectoryA("C:\\TEMP\\SDCDIR"); }
    fflush(stdout); ExitProcess(0); return 0;
}
