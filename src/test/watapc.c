/* watapc.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A watched folder with a completion routine, the way @parcel/watcher (VS Code)
 * does it: hEvent holds a pointer of the program's own, the routine is called in
 * an alertable wait of the thread that asked, changes buffers and asks again
 * inside itself; CancelIo ends the call with 995.  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef BOOL (WINAPI *RDC)(HANDLE, void *, DWORD, BOOL, DWORD, DWORD *, OVERLAPPED *, void *);
static int bad; static RDC rdc; static HANDLE dir; static OVERLAPPED ov; static BYTE *rb, *wb; static int calls, own; static DWORD lerr, lbytes, thr; static char names[512];
static struct { DWORD guard[4]; } mine = { { 0x11111111, 0x22222222, 0x33333333, 0x44444444 } };
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-60s %8lx  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
static BOOL ask(void);
static void CALLBACK done(DWORD err, DWORD n, OVERLAPPED *o)
{
    BYTE *t; DWORD at = 0;
    calls++; lerr = err; lbytes = n; own = o == &ov && (void *)o->hEvent == (void *)&mine; thr = GetCurrentThreadId(); if (err) return;
    t = wb; wb = rb; rb = t; if (!ask()) { printf("  asking again failed: %lu\n", GetLastError()); bad++; }
    while (n) { DWORD *r = (DWORD *)(rb + at); char a[64]; int l = WideCharToMultiByte(CP_ACP, 0, (WCHAR *)(r + 3), (int)(r[2] / 2), a, 60, NULL, NULL); a[l] = 0; sprintf(names + strlen(names), "%lu:%s ", r[1], a); if (!r[0] || strlen(names) > 400) break; at += r[0]; }
}
static BOOL ask(void) { return rdc(dir, wb, 1024 * 1024, TRUE, 1 | 2 | 4 | 8 | 16, NULL, &ov, (void *)done); }
static void wait4(int n) { DWORD t = GetTickCount(); while (calls < n && GetTickCount() - t < 8000) SleepEx(500, TRUE); }
static void touch(const char *p) { HANDLE f = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD n; WriteFile(f, "x", 1, &n, NULL); CloseHandle(f); }
int main(void)
{
    char d[MAX_PATH], c[MAX_PATH + 20]; BOOL r; int k;
    rdc = (RDC)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "ReadDirectoryChangesW"); if (!rdc) { printf("no ReadDirectoryChangesW\n"); return 1; }
    GetModuleFileNameA(NULL, d, sizeof d); *strrchr(d, '\\') = 0; strcat(d, "\\WATCHED"); CreateDirectoryA(d, NULL); sprintf(c, "%s\\B.TXT", d); DeleteFileA(c); sprintf(c, "%s\\A.TXT", d); DeleteFileA(c);
    rb = (BYTE *)VirtualAlloc(NULL, 1024 * 1024, MEM_COMMIT, PAGE_READWRITE); wb = (BYTE *)VirtualAlloc(NULL, 1024 * 1024, MEM_COMMIT, PAGE_READWRITE);
    dir = CreateFileA(d, FILE_LIST_DIRECTORY, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL); is("the folder opened", dir != INVALID_HANDLE_VALUE, GetLastError());
    ov.hEvent = (HANDLE)&mine; SetLastError(0); r = ask(); is("ReadDirectoryChangesW with a completion routine", r, GetLastError()); if (!r) { printf("%d wrong\n", bad); return bad; }
    SleepEx(200, TRUE); is("nothing happened yet", calls == 0, (DWORD)calls);
    touch(c); Sleep(1500); is("not called outside an alertable wait", calls == 0, (DWORD)calls); wait4(1); is("called in the alertable wait", calls >= 1 && !lerr && thr == GetCurrentThreadId(), (DWORD)calls); is("the program's own number kept in hEvent", own && mine.guard[0] == 0x11111111, (DWORD)own);
    SleepEx(1000, TRUE); printf("    %s\n", names); is("A.TXT is named", strstr(names, "A.TXT") != NULL, lbytes);
    names[0] = 0; k = calls; sprintf(c, "%s\\B.TXT", d); touch(c); wait4(k + 1); SleepEx(1000, TRUE); printf("    %s\n", names); is("the second question, asked inside the routine, answers too", calls > k && strstr(names, "1:B.TXT") != NULL, (DWORD)calls);
    names[0] = 0; k = calls; DeleteFileA(c); wait4(k + 1); SleepEx(500, TRUE); printf("    %s\n", names); is("... and a removed file", strstr(names, "2:B.TXT") != NULL, (DWORD)calls);
    k = calls; r = CancelIo(dir); is("CancelIo", r, GetLastError()); wait4(k + 1); is("... calls the routine with 995", calls == k + 1 && lerr == ERROR_OPERATION_ABORTED, lerr); CloseHandle(dir);
    printf("%d wrong\n", bad); fflush(stdout); return bad;
}
