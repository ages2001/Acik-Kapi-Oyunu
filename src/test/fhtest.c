/*
 * fhtest.c - guest probe: files by handle, fibre-local storage, threads' names, power settings,
 * what is told of a system without composition, themes, large files, debugger
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     FHTEST.EXE OUT [REXSHIM.DLL]        (see rxt.h; shimapi207.c, shimapi208.c)
 *
 * Works in the current folder: a folder FHTEST.DIR and files in it, removed at the end.
 */
#include "rxt.h"

typedef BOOL (WINAPI *PGI)(HANDLE, int, LPVOID, DWORD);
static PGI gi, si; static char g_dir[MAX_PATH]; static int g_nine;
static void wide(const char *a, WCHAR *w) { while ((*w++ = (WCHAR)(BYTE)*a++) != 0) ; }
static HANDLE mk(const char *n, const char *text)
{
    char p[MAX_PATH]; DWORD k; HANDLE h; sprintf(p, "%s\\%s", g_dir, n);
    h = CreateFileA(p, GENERIC_READ | GENERIC_WRITE | DELETE, 7, NULL, CREATE_ALWAYS, 0, NULL); if (h == INVALID_HANDLE_VALUE) h = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, 3, NULL, CREATE_ALWAYS, 0, NULL);
    if (h != INVALID_HANDLE_VALUE && text) WriteFile(h, text, strlen(text), &k, NULL);
    return h;
}
static void t_info(void)
{
    HANDLE h = mk("INFO.TXT", "twelve bytes"); LARGE_INTEGER b[8]; BYTE d[2048]; DWORD k; char p[MAX_PATH]; WCHAR w[MAX_PATH]; BY_HANDLE_FILE_INFORMATION fi; BYTE yes = 1;
    if (!OK2(h != INVALID_HANDLE_VALUE, "create: %lu", GetLastError()) || !gi || !si) return;
    memset(b, 0xEE, sizeof b); OK2(gi(h, 0, b, 40), "basic: %lu", GetLastError()); OK2(!(b[4].LowPart & 0xFFFFFF00UL) && b[2].HighPart > 0x01000000, "attributes %lx", b[4].LowPart);
    memset(b, 0xEE, sizeof b); OK2(gi(h, 1, b, 24), "standard: %lu", GetLastError()); OK4(b[1].QuadPart == 12 && ((DWORD *)b)[4] == 1 && !((BYTE *)b)[21], "%lu bytes, %lu links, folder %u", b[1].LowPart, ((DWORD *)b)[4], ((BYTE *)b)[21]);
    memset(d, 0, sizeof d); OK2(gi(h, 2, d, sizeof d), "name: %lu", GetLastError()); k = *(DWORD *)d / 2; ((WCHAR *)(d + 4))[k] = 0; p[0] = 0; WideCharToMultiByte(CP_ACP, 0, (WCHAR *)(d + 4), -1, p, sizeof p, NULL, NULL);
    OK2(p[0] == '\\' && strlen(p) > 9 && !lstrcmpiA(p + strlen(p) - 9, "\\INFO.TXT"), "is %s", p); SetLastError(0); OK1(!gi(h, 2, d, 8), "8 bytes must fail"); OK3(GetLastError() == ERROR_MORE_DATA && *(DWORD *)d == k * 2, "error %lu, needs %lu", GetLastError(), *(DWORD *)d);
    memset(b, 0xEE, sizeof b); OK2(gi(h, 8, b, 16), "compression: %lu", GetLastError()); OK2(b[0].QuadPart == 12, "%lu bytes", b[0].LowPart); memset(b, 0xEE, sizeof b); OK2(gi(h, 9, b, 8), "attribute tag: %lu", GetLastError()); OK3(!((DWORD *)b)[1] && !(((DWORD *)b)[0] & 0x10), "%lx tag %lx", ((DWORD *)b)[0], ((DWORD *)b)[1]);
    if (gi(h, 16, b, 28)) OK2(((DWORD *)b)[0] >= 512 && ((DWORD *)b)[0] <= 65536, "sectors of %lu", ((DWORD *)b)[0]); else OK2(0, "storage: %lu", GetLastError()); ((DWORD *)b)[0] = 0xEEEE; OK2(gi(h, 17, b, 4), "alignment: %lu", GetLastError()); OK2(((DWORD *)b)[0] < 4096, "%lu", ((DWORD *)b)[0]);
    GetFileInformationByHandle(h, &fi); OK2(gi(h, 18, b, 24), "id: %lu", GetLastError()); OK3(((DWORD *)b)[0] == fi.dwVolumeSerialNumber && ((DWORD *)b)[2] == fi.nFileIndexLow, "volume %lx, file %lx", ((DWORD *)b)[0], ((DWORD *)b)[2]);
    SetLastError(0); OK1(!gi(h, 0, b, 8), "basic in 8 bytes"); OK2(GetLastError() == ERROR_BAD_LENGTH, "error %lu", GetLastError()); SetLastError(0); OK1(!gi(h, 99, b, 40), "class 99"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); SetLastError(0); OK1(!gi(h, 4, b, 40), "disposition cannot be asked"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
    /* times and attributes, length, place, name, end */
    memset(b, 0, sizeof b); b[2].HighPart = 0x01B00000; b[2].LowPart = 0; b[0].QuadPart = b[1].QuadPart = b[3].QuadPart = 0; b[4].LowPart = FILE_ATTRIBUTE_HIDDEN; OK2(si(h, 0, b, 40), "set basic: %lu", GetLastError()); GetFileInformationByHandle(h, &fi); OK3((fi.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) && fi.ftLastWriteTime.dwHighDateTime == 0x01B00000UL - (fi.ftLastWriteTime.dwLowDateTime > 0x80000000UL), "attributes %lx, time %lx", fi.dwFileAttributes, fi.ftLastWriteTime.dwHighDateTime);
    b[0].QuadPart = 5; OK2(si(h, 6, b, 8), "end of file: %lu", GetLastError()); OK2(GetFileSize(h, NULL) == 5, "%lu bytes", GetFileSize(h, NULL)); b[0].QuadPart = 100000; OK2(si(h, 5, b, 8), "allocation: %lu", GetLastError()); OK2(GetFileSize(h, NULL) == 5, "still %lu bytes", GetFileSize(h, NULL));
    SetLastError(0); ((DWORD *)b)[0] = 3; OK1(!si(h, 21, b, 4) || g_nine == 0, "POSIX deletion"); OK2(GetLastError() == 0 || GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); ((DWORD *)b)[0] = 2; OK2(si(h, 12, b, 4), "normal priority: %lu", GetLastError());
    if (!g_nine) {
        HANDLE o = mk("OTHER.TXT", "x"); CloseHandle(o);
        CloseHandle(h); sprintf(p, "%s\\INFO.TXT", g_dir); h = CreateFileA(p, DELETE | GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL); if (!OK2(h != INVALID_HANDLE_VALUE, "open for deletion: %lu", GetLastError())) return;
        sprintf(p, "%s\\OTHER.TXT", g_dir); wide(p, w); memset(d, 0, sizeof d); *(DWORD *)(d + 8) = lstrlenW(w) * 2; lstrcpyW((WCHAR *)(d + 12), w); SetLastError(0); OK1(!si(h, 3, d, 12 + lstrlenW(w) * 2), "rename onto another file"); OK2(GetLastError() == ERROR_ALREADY_EXISTS, "error %lu", GetLastError());
        d[0] = 1; OK2(si(h, 3, d, 12 + lstrlenW(w) * 2), "in its place: %lu", GetLastError()); OK2(GetFileAttributesA(p) != 0xFFFFFFFFUL && GetFileAttributesA(p) & FILE_ATTRIBUTE_HIDDEN, "attributes %lx", GetFileAttributesA(p));
        OK2(si(h, 4, &yes, 1), "delete: %lu", GetLastError()); CloseHandle(h); OK1(GetFileAttributesA(p) == 0xFFFFFFFFUL, "gone when closed");
    } else { CloseHandle(h); sprintf(p, "%s\\INFO.TXT", g_dir); SetFileAttributesA(p, 0x80); DeleteFileA(p); }
}
/* one entry each: layouts of the three classes */
static int entries(HANDLE h, int first, int cls, int head, BYTE *b, DWORD size, int *names, DWORD *err)
{
    int n = 0, c = first; DWORD at;
    *names = 0; *err = 0;
    for (;;) {
        if (!gi(h, c, b, size)) { *err = GetLastError(); return n; }
        for (at = 0; ; at += *(DWORD *)(b + at)) {
            WCHAR *w = (WCHAR *)(b + at + head); DWORD l = *(DWORD *)(b + at + 60) / 2; char a[64]; DWORD i;
            for (i = 0; i < l && i < 63; i++) a[i] = (char)w[i];
            a[i] = 0; n++;
            if (!strncmp(a, "NUM", 3) && l == 9) { (*names)++; if (*(DWORD *)(b + at + 40) != 3) *err = 1000; }
            if (!*(DWORD *)(b + at)) break;
            if (*(DWORD *)(b + at) & 7) *err = 1001;
        }
        c = cls;
        if (n > 1000) return n;
    }
}
static void t_folder(void)
{
    HANDLE h; int i, n, num; DWORD e; static BYTE b[4096]; char p[MAX_PATH];
    if (!gi) return;
    for (i = 0; i < 40; i++) { sprintf(p, "NUM%02d.TXT", i); h = mk(p, "abc"); CloseHandle(h); }
    h = CreateFileA(g_dir, GENERIC_READ, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (!OK2(h != INVALID_HANDLE_VALUE, "the folder: %lu", GetLastError())) return;
    n = entries(h, 11, 10, 104, b, sizeof b, &num, &e); OK4(n == 42 && num == 40 && e == ERROR_NO_MORE_FILES, "both: %d entries, %d of mine, error %lu", n, num, e);
    n = entries(h, 11, 10, 104, b, 700, &num, &e); OK4(n == 42 && num == 40 && e == ERROR_NO_MORE_FILES, "in small pieces: %d entries, %d of mine, error %lu", n, num, e);
    n = entries(h, 15, 14, 68, b, sizeof b, &num, &e); OK4(n == 42 && num == 40 && e == ERROR_NO_MORE_FILES, "full: %d entries, %d of mine, error %lu", n, num, e);
    n = entries(h, 20, 19, 88, b, sizeof b, &num, &e); OK4((n == 42 && num == 40 && e == ERROR_NO_MORE_FILES) || e == ERROR_INVALID_PARAMETER, "extended: %d entries, %d of mine, error %lu", n, num, e);
    CloseHandle(h); h = mk("NUM00.TXT", "abc"); SetLastError(0); OK1(!gi(h, 11, b, sizeof b), "a file is no folder"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); CloseHandle(h);
    for (i = 0; i < 40; i++) { sprintf(p, "%s\\NUM%02d.TXT", g_dir, i); DeleteFileA(p); }
}
static void t_open(void)
{
    typedef HANDLE (WINAPI *PC2)(LPCWSTR, DWORD, DWORD, DWORD, PVOID); typedef HANDLE (WINAPI *PRO)(HANDLE, DWORD, DWORD, DWORD); typedef HANDLE (WINAPI *PFN)(LPCWSTR, DWORD, LPDWORD, PWSTR); typedef BOOL (WINAPI *PNN)(HANDLE, LPDWORD, PWSTR); typedef BOOL (WINAPI *PHL)(LPCSTR, LPCSTR, LPVOID); typedef HANDLE (WINAPI *PFS)(LPCWSTR, int, LPVOID, DWORD);
    PC2 c2 = (PC2)t_fn("CreateFile2"); PRO ro = (PRO)t_fn("ReOpenFile"); PFN fn = (PFN)t_fn("FindFirstFileNameW"); PNN nn = (PNN)t_fn("FindNextFileNameW"); PHL hl = (PHL)t_fn("CreateHardLinkA"); PFS fs = (PFS)t_fn("FindFirstStreamW");
    struct { DWORD cb, attr, flags, qos; LPVOID sa; HANDLE t; } x; char p[MAX_PATH], q[MAX_PATH], b[16]; WCHAR w[MAX_PATH], v[MAX_PATH]; HANDLE h, r; DWORD k; BYTE d[1024]; char fsn[32];
    sprintf(p, "%s\\OPEN.TXT", g_dir); wide(p, w);
    if (c2) {
        memset(&x, 0, sizeof x); x.cb = sizeof x; x.attr = FILE_ATTRIBUTE_NORMAL; h = c2(w, GENERIC_READ | GENERIC_WRITE, 3, CREATE_ALWAYS, &x); OK2(h != INVALID_HANDLE_VALUE, "CreateFile2: %lu", GetLastError()); if (h != INVALID_HANDLE_VALUE) { WriteFile(h, "0123456789", 10, &k, NULL); CloseHandle(h); }
        h = c2(w, GENERIC_READ, 1, OPEN_EXISTING, NULL); OK2(h != INVALID_HANDLE_VALUE, "without parameters: %lu", GetLastError()); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); x.cb = 4; SetLastError(0); OK1(c2(w, GENERIC_READ, 1, OPEN_EXISTING, &x) == INVALID_HANDLE_VALUE, "a wrong size must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
    }
    h = CreateFileA(p, GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL);
    if (ro && h != INVALID_HANDLE_VALUE) {
        r = ro(h, GENERIC_READ | GENERIC_WRITE, 3, 0); OK2(r != INVALID_HANDLE_VALUE, "ReOpenFile: %lu", GetLastError()); if (r != INVALID_HANDLE_VALUE) { SetFilePointer(h, 7, NULL, FILE_BEGIN); memset(b, 0, sizeof b); OK2(ReadFile(r, b, 3, &k, NULL) && !strcmp(b, "012"), "its own place in the file: %s", b); OK2(WriteFile(r, "X", 1, &k, NULL), "writing: %lu", GetLastError()); CloseHandle(r); }
        SetLastError(0); r = ro(h, GENERIC_WRITE, 0, 0); OK1(r == INVALID_HANDLE_VALUE, "not shared must fail"); OK2(GetLastError() == ERROR_SHARING_VIOLATION, "error %lu", GetLastError()); SetLastError(0); OK1(ro((HANDLE)(ULONG_PTR)0xDEAD0, GENERIC_READ, 3, 0) == INVALID_HANDLE_VALUE, "no handle"); OK2(GetLastError() == ERROR_INVALID_HANDLE, "error %lu", GetLastError());
    }
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (fn && nn && !g_nine) { k = MAX_PATH; h = fn(w, 0, &k, v); OK2(h != INVALID_HANDLE_VALUE, "FindFirstFileNameW: %lu", GetLastError()); if (h != INVALID_HANDLE_VALUE) { OK3(v[0] == '\\' && k == (DWORD)lstrlenW(v) + 1 && k == strlen(p) - 1, "%lu letters of %lu", k, (DWORD)strlen(p)); SetLastError(0); k = MAX_PATH; OK1(!nn(h, &k, v), "one name only"); OK2(GetLastError() == ERROR_HANDLE_EOF, "error %lu", GetLastError()); FindClose(h); } k = 2; SetLastError(0); OK1(fn(w, 0, &k, v) == INVALID_HANDLE_VALUE, "2 letters must fail"); OK3(GetLastError() == ERROR_MORE_DATA && k == strlen(p) - 1, "error %lu, needs %lu", GetLastError(), k); }
    k = 0; fsn[0] = 0; q[0] = p[0]; q[1] = ':'; q[2] = '\\'; q[3] = 0; GetVolumeInformationA(q, NULL, 0, NULL, &k, &k, fsn, sizeof fsn); t_say("  the file system is %s", fsn);
    if (fs) { memset(d, 0, sizeof d); SetLastError(0); h = fs(w, 0, d, 0); if (!strcmp(fsn, "NTFS")) { OK2(h != INVALID_HANDLE_VALUE, "streams: %lu", GetLastError()); OK2(((WCHAR *)(d + 8))[0] == ':' && *(DWORD *)d == 10, "%lu bytes", *(DWORD *)d); if (h != INVALID_HANDLE_VALUE) FindClose(h); } else { OK1(h == INVALID_HANDLE_VALUE, "no streams here"); OK2(GetLastError() == ERROR_INVALID_PARAMETER || GetLastError() == ERROR_HANDLE_EOF, "error %lu", GetLastError()); } }
    if (hl) { sprintf(q, "%s\\LINK.TXT", g_dir); SetLastError(0); if (!strcmp(fsn, "NTFS")) { BY_HANDLE_FILE_INFORMATION fi; OK2(hl(q, p, NULL), "hard link: %lu", GetLastError()); h = CreateFileA(q, GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL); OK2(h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &fi) && fi.nNumberOfLinks == 2, "links: %lu", fi.nNumberOfLinks); CloseHandle(h); DeleteFileA(q); } else { OK1(!hl(q, p, NULL), "no hard links here"); OK2(GetLastError() == ERROR_INVALID_FUNCTION, "error %lu", GetLastError()); } }
    DeleteFileA(p);
}

typedef DWORD (WINAPI *PFA)(PVOID); typedef PVOID (WINAPI *PFG)(DWORD); typedef BOOL (WINAPI *PFV)(DWORD, PVOID); typedef BOOL (WINAPI *PFF)(DWORD);
static PFA fa; static PFG fg; static PFV fv; static PFF ff; static DWORD g_fi, g_f2; static volatile LONG g_called, g_sum; static HANDLE g_ev;
static void WINAPI fcb(PVOID v) { InterlockedIncrement((LONG *)&g_called); g_sum += (LONG)(ULONG_PTR)v; }
static DWORD WINAPI fthr(LPVOID p) { OK1(fg(g_fi) == NULL, "a new thread has nothing"); fv(g_fi, p); fv(g_f2, (PVOID)1); if (p == (LPVOID)500) { SetEvent(g_ev); Sleep(600); } OK1(fg(g_fi) == p || p == (LPVOID)500, "its own value"); return 0; }
static void t_fls(void)
{
    HANDLE t[4]; DWORD id, a[200]; int i, n; fa = (PFA)t_fn("FlsAlloc"); fg = (PFG)t_fn("FlsGetValue"); fv = (PFV)t_fn("FlsSetValue"); ff = (PFF)t_fn("FlsFree"); if (!fa || !fg || !fv || !ff) return;
    g_ev = CreateEventA(NULL, TRUE, FALSE, NULL); g_fi = fa((PVOID)fcb); g_f2 = fa(NULL); OK3(g_fi != 0xFFFFFFFFUL && g_f2 != 0xFFFFFFFFUL && g_fi != g_f2 && g_fi, "numbers %lu, %lu", g_fi, g_f2); SetLastError(77); OK1(fg(g_fi) == NULL, "nothing yet"); OK2(GetLastError() == 0, "error %lu", GetLastError()); OK1(fv(g_fi, (PVOID)7) && fg(g_fi) == (PVOID)7, "a value");
    for (i = 0; i < 3; i++) t[i] = CreateThread(NULL, 0, fthr, (LPVOID)(ULONG_PTR)(100 + i), 0, &id); WaitForMultipleObjects(3, t, TRUE, 5000); Sleep(100); OK3(g_called == 3 && g_sum == 303, "three threads ended: %ld callbacks, sum %ld", g_called, g_sum); OK1(fg(g_fi) == (PVOID)7, "mine is there still");
    g_called = g_sum = 0; t[3] = CreateThread(NULL, 0, fthr, (LPVOID)500, 0, &id); WaitForSingleObject(g_ev, 5000); OK1(ff(g_fi), "FlsFree"); OK3(g_called == 2 && g_sum == 507, "both values given back: %ld callbacks, sum %ld", g_called, g_sum); WaitForSingleObject(t[3], 5000); Sleep(50); OK2(g_called == 2, "none twice: %ld", g_called); SetLastError(0); OK1(!fv(g_fi, (PVOID)1), "a freed number must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
    for (n = 0; n < 120; n++) if ((a[n] = fa(NULL)) == 0xFFFFFFFFUL) break; OK2(n == 120, "%d more numbers (an old Windows has 64 TLS slots)", n); for (i = 0; i < n; i++) fv(a[i], (PVOID)(ULONG_PTR)(i + 1)); for (i = 0; i < n; i++) if (fg(a[i]) != (PVOID)(ULONG_PTR)(i + 1)) break; OK2(i == n, "value %d is another one", i); for (i = 0; i < n; i++) ff(a[i]); ff(g_f2);
}
static DWORD g_pn, g_pv; static LRESULT CALLBACK pw(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == 0x218 && w == 0x8013) { g_pn++; g_pv = *(DWORD *)(l + 20); } return DefWindowProcA(h, m, w, l); }
static DWORD g_cn, g_cv; static ULONG CALLBACK pcb(PVOID c, ULONG t, PVOID s) { if (t == 0x8013 && c == (PVOID)99) { g_cn++; g_cv = *(DWORD *)((BYTE *)s + 20); } return 0; }
static void t_rest(void)
{
    typedef LONG (WINAPI *PSD)(HANDLE, PCWSTR); typedef LONG (WINAPI *PGD)(HANDLE, PWSTR *); typedef PVOID (WINAPI *PRP)(HANDLE, const GUID *, DWORD); typedef BOOL (WINAPI *PUP)(PVOID); typedef DWORD (WINAPI *PRC)(const GUID *, DWORD, HANDLE, PVOID *); typedef DWORD (WINAPI *PUC)(PVOID); typedef HANDLE (WINAPI *PMP)(POINT, DWORD); typedef HANDLE (WINAPI *PMW)(HWND, DWORD);
    typedef BOOL (WINAPI *PAM)(HANDLE, PDWORD_PTR, PDWORD_PTR); typedef BOOL (WINAPI *PSM)(HANDLE, DWORD_PTR); typedef BOOL (WINAPI *PB0)(void); typedef BOOL (WINAPI *PH1)(HANDLE); typedef BOOL (WINAPI *PHV)(HANDLE, DWORD, LPCVOID); typedef LONG (WINAPI *PTF)(HANDLE, int, LOGFONTW *); typedef LONG (WINAPI *PDW)(HWND, DWORD, LPCVOID, DWORD); typedef LONG (WINAPI *PDC)(BOOL *); typedef LANGID (WINAPI *PL)(void); typedef BOOL (WINAPI *PTA)(PDWORD, PDWORD, PBOOL);
    static const GUID mon = { 0x6FE69556, 0x704A, 0x47A0, { 0x8F, 0x24, 0xC2, 0x8D, 0x93, 0x6F, 0xDA, 0x47 } }, ac = { 0x5D3E9A59, 0xE9D5, 0x4B00, { 0xA6, 0xBD, 0xFF, 0x34, 0xFF, 0x51, 0x65, 0x48 } };
    PSD sd = (PSD)t_fn("SetThreadDescription"); PGD gd = (PGD)t_fn("GetThreadDescription"); PRP rp = (PRP)t_fn("RegisterPowerSettingNotification"); PUP up = (PUP)t_fn("UnregisterPowerSettingNotification"); PRC rc = (PRC)t_fn("PowerSettingRegisterNotification"); PUC uc = (PUC)t_fn("PowerSettingUnregisterNotification"); PMP mp = (PMP)t_fn("MonitorFromPoint"); PMW mw = (PMW)t_fn("MonitorFromWindow");
    PAM am = (PAM)t_fn("GetProcessAffinityMask"); PSM sm = (PSM)t_fn("SetProcessAffinityMask"); PB0 dp = (PB0)t_fn("IsDebuggerPresent"); PH1 hl = (PH1)t_fn("HeapLock"), hu = (PH1)t_fn("HeapUnlock"); PHV hv = (PHV)t_fn("HeapValidate"); PTF tf = (PTF)t_fn("GetThemeSysFont"); PDW dw = (PDW)t_fn("DwmSetWindowAttribute"); PDC dc = (PDC)t_fn("DwmIsCompositionEnabled"); PL ul = (PL)t_fn("GetUserDefaultUILanguage"); PTA ta = (PTA)t_fn("GetSystemTimeAdjustment");
    WCHAR w[40]; PWSTR s; LONG hr; WNDCLASSA c; HWND win; MSG m; PVOID r; struct { PVOID cb, ctx; } sub; POINT z; DWORD_PTR a, b; HANDLE h; LPVOID mem; LOGFONTW lf; BOOL on; DWORD t0, x, y;
    if (sd && gd) { s = (PWSTR)1; hr = gd(GetCurrentThread(), &s); OK3(hr >= 0 && s && s != (PWSTR)1 && !s[0], "no name yet: %lx %p", hr, s); if (hr >= 0) LocalFree(s); wide("worker 1", w); hr = sd(GetCurrentThread(), w); OK2(hr >= 0, "SetThreadDescription %lx", hr); s = NULL; hr = gd(GetCurrentThread(), &s); OK2(hr >= 0 && s && !lstrcmpW(s, w), "read back: %lx", hr); if (s) LocalFree(s); hr = sd((HANDLE)(ULONG_PTR)0xDEAD0, w); OK2(hr < 0, "no thread: %lx", hr); }
    memset(&c, 0, sizeof c); c.lpfnWndProc = pw; c.lpszClassName = "FhTest"; c.hInstance = GetModuleHandleA(NULL); RegisterClassA(&c); win = CreateWindowA("FhTest", "FhTest", WS_OVERLAPPEDWINDOW, 10, 10, 200, 100, NULL, NULL, c.hInstance, NULL);
    if (rp && up) { r = rp(win, &mon, 0); OK2(r != NULL, "RegisterPowerSettingNotification: %lu", GetLastError()); for (t0 = GetTickCount(); GetTickCount() - t0 < 500 && !g_pn; Sleep(10)) while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); OK3(g_pn == 1 && g_pv == 1, "the display's state came %lu times: %lu", g_pn, g_pv); if (r) OK1(up(r), "unregistered"); SetLastError(0); OK1(!rp((HWND)(ULONG_PTR)0xDEAD0, &mon, 0), "no window must fail"); }
    if (rc && uc) { sub.cb = (PVOID)pcb; sub.ctx = (PVOID)99; r = NULL; x = rc(&ac, 2, (HANDLE)&sub, &r); OK2(!x && r, "PowerSettingRegisterNotification: %lu", x); for (t0 = GetTickCount(); GetTickCount() - t0 < 1000 && !g_cn; Sleep(10)) ; OK3(g_cn == 1 && g_cv < 3, "the power source came %lu times: %lu", g_cn, g_cv); if (r) OK1(!uc(r), "unregistered"); }
    if (mp && mw) { z.x = z.y = 5; OK1(mp(z, 0) != NULL, "a point on the screen"); z.x = -30000; OK1(mp(z, 0) == NULL, "one off it"); OK1(mp(z, 1) != NULL, "the first one instead"); OK1(mw(win, 0) == mw(win, 2) && mw(win, 0), "a window's"); OK1(mw(NULL, 0) == NULL, "no window's"); }
    if (am) { a = b = 0; OK2(am(GetCurrentProcess(), &a, &b), "processors: %lu", GetLastError()); OK3(a && b && !(a & ~b), "%lx of %lx", (DWORD)a, (DWORD)b); SetLastError(0); OK1(!am((HANDLE)(ULONG_PTR)0xDEAD0, &a, &b), "no process"); if (sm) { am(GetCurrentProcess(), &a, &b); OK2(sm(GetCurrentProcess(), a), "set: %lu", GetLastError()); SetLastError(0); OK1(!sm(GetCurrentProcess(), 0), "none must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError()); } }
    if (dp) OK1(!dp(), "no debugger"); if (hl && hu && hv) { h = HeapCreate(0, 0x10000, 0); mem = HeapAlloc(h, 0, 100); OK2(hl(h), "HeapLock: %lu", GetLastError()); OK2(hu(h), "HeapUnlock: %lu", GetLastError()); OK1(hv(h, 0, NULL) && hv(h, 0, mem), "HeapValidate"); HeapDestroy(h); }
    if (tf) { memset(&lf, 0, sizeof lf); hr = tf(NULL, 805, &lf); OK3(hr == 0 && lf.lfHeight && lf.lfFaceName[0], "message font %lx, height %ld", hr, lf.lfHeight); OK1(tf(NULL, 5, &lf) < 0, "font 5"); } if (dc && dw) { on = 7; hr = dc(&on); OK3(hr == 0 && (on == 0 || on == 1), "composition %lx %d", hr, on); x = 2; hr = dw(win, 2, &x, 4); OK2(on ? hr == 0 : hr == (LONG)0x80263001UL || hr == 0, "attribute %lx", hr); }
    if (ul) OK2(ul() >= 0x400 || ul() < 0x100, "language %x", ul()); if (ta) { OK2(ta(&x, &y, &on), "time adjustment: %lu", GetLastError()); OK3(x >= 9000 && y >= 9000 && y < 600000, "%lu each %lu", x, y); } t_say("  language %x, clock %lu", ul ? ul() : 0, y); DestroyWindow(win);
}
int main(int argc, char **argv)
{
    int r = t_begin(argc, argv); if (r) return r;
    g_nine = (GetVersion() & 0x80000000UL) != 0; gi = (PGI)t_fn("GetFileInformationByHandleEx"); si = (PGI)t_fn("SetFileInformationByHandle");
    GetCurrentDirectoryA(sizeof g_dir, g_dir); if (g_dir[strlen(g_dir) - 1] == '\\') g_dir[strlen(g_dir) - 1] = 0; strcat(g_dir, "\\FHTEST.DIR"); CreateDirectoryA(g_dir, NULL);
    t_say("classes of a file"); t_info(); t_say("folders"); t_folder(); t_say("opening"); t_open(); t_say("fibre-local storage"); t_fls(); t_say("the rest"); t_rest();
    RemoveDirectoryA(g_dir);
    return t_end("FHTEST");
}
