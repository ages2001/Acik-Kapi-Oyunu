/* semtst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Has every critical section of a process still a semaphore of its own?  The
 * program starts itself as a child in several ways (plain, with handles handed
 * down, with a list of them); each child walks the system's list of critical
 * sections and names the kind of object behind each semaphore, at its start,
 * after loading some of the system's DLLs and after threads had to wait.
 * Anything but "Semaphore" is a handle that was closed under the section.
 * (Case 6: the current directory's handle is handed down as well; closed in the
 * child it was free for the first section, and NTDLL closed it once more.)
 * Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { WORD type, idx; CRITICAL_SECTION *cs; LIST_ENTRY l; } DBG;
typedef LONG (WINAPI *NQO)(HANDLE, int, PVOID, ULONG, PULONG);
typedef BOOL (WINAPI *INITL)(void *, DWORD, DWORD, SIZE_T *);
typedef BOOL (WINAPI *UPDL)(void *, DWORD, DWORD, PVOID, SIZE_T, PVOID, SIZE_T *);
static NQO q;
/* the handle of this process's current directory: ProcessParameters->CurrentDirectory.Handle, marked in its low bits; the system hands it down */
extern DWORD teb30(void);
#pragma aux teb30 = "mov eax,fs:[18h]" "mov eax,[eax+30h]" value [eax] modify exact [eax];
static HANDLE curdir(void) { return (HANDLE)(*(DWORD *)(*(DWORD *)(teb30() + 0x10) + 0x2C) & ~3UL); }
static void kind(HANDLE h, char *out)
{
    struct { WORD len, max; WCHAR *s; } *u; ULONG b[100], n = 0; int i; LONG st;
    u = (void *)b; st = q ? q(h, 2, b, sizeof b, &n) : -1;
    if (st < 0) { sprintf(out, "NO HANDLE (%08lx)", st); return; }
    for (i = 0; i < u->len / 2 && i < 30; i++) out[i] = (char)u->s[i]; out[i] = 0;
}
static int look(const char *when)
{
    CRITICAL_SECTION c; DBG *d; LIST_ENTRY *e, *h; int n = 0, sem = 0, bad = 0; char k[64];
    InitializeCriticalSection(&c); d = (DBG *)c.DebugInfo; h = &d->l;
    for (e = h->Flink; e != h && n < 2000; e = e->Flink, n++) {
        DBG *x = (DBG *)((char *)e - 8); CRITICAL_SECTION *s = x->cs; char m[MAX_PATH]; MEMORY_BASIC_INFORMATION mi;
        if (!s || (x->type != 0 && x->type != 1) || IsBadReadPtr(s, sizeof *s) || !s->LockSemaphore) continue;
        sem++; kind(s->LockSemaphore, k);
        if (!strcmp(k, "Semaphore")) continue;
        bad++; m[0] = 0;
        if (VirtualQuery(s, &mi, sizeof mi) && mi.AllocationBase) GetModuleFileNameA((HMODULE)mi.AllocationBase, m, sizeof m);
        printf("  %s: section %p (%s+%lx) semaphore %lx is: %s\n", when, s, m, (DWORD)((char *)s - (char *)mi.AllocationBase), (DWORD)s->LockSemaphore, k);
    }
    printf("  %s: %d sections, %d with a semaphore, %d wrong\n", when, n, sem, bad); fflush(stdout);
    DeleteCriticalSection(&c);
    return bad;
}
static CRITICAL_SECTION g_c;
static DWORD WINAPI hold(LPVOID x) { int i; (void)x; for (i = 0; i < 20; i++) { EnterCriticalSection(&g_c); Sleep(5); LeaveCriticalSection(&g_c); } return 0; }
static void child(void)
{
    static const char *dll[] = { "OLE32.DLL", "SHELL32.DLL", "COMDLG32.DLL", "WINSPOOL.DRV", "RPCRT4.DLL", "CRTDLL.DLL", "NETAPI32.DLL", "OLECLI32.DLL", "WINMM.DLL" }; int i; HANDLE t[3]; DWORD id;
    printf("  directory handle %lx (%lx in the parameters), output %lx\n", (DWORD)curdir(), *(DWORD *)(*(DWORD *)(teb30() + 0x10) + 0x2C), (DWORD)GetStdHandle(STD_OUTPUT_HANDLE));
    look("start");
    for (i = 0; i < sizeof dll / sizeof *dll; i++) LoadLibraryA(dll[i]);
    look("DLLs");
    InitializeCriticalSection(&g_c);
    for (i = 0; i < 3; i++) t[i] = CreateThread(NULL, 0, hold, NULL, 0, &id);
    WaitForMultipleObjects(3, t, TRUE, 10000);
    look("waited");
}
static void start(const char *how, BOOL inh, HANDLE *list, int n, DWORD fl)
{
    char me[MAX_PATH], cmd[MAX_PATH + 20], buf[256]; PROCESS_INFORMATION pi; struct { STARTUPINFOA s; void *l; } si; SIZE_T z = sizeof buf; INITL in; UPDL up; HMODULE k = GetModuleHandleA("KERNEL32.DLL");
    memset(&si, 0, sizeof si); si.s.cb = sizeof si.s; si.s.dwFlags = STARTF_USESTDHANDLES; si.s.hStdOutput = si.s.hStdError = GetStdHandle(STD_OUTPUT_HANDLE); si.s.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    if (list) {
        in = (INITL)GetProcAddress(k, "InitializeProcThreadAttributeList"); up = (UPDL)GetProcAddress(k, "UpdateProcThreadAttribute");
        if (!in || !up || !in(buf, 1, 0, &z) || !up(buf, 0, 0x20002, list, n * sizeof(HANDLE), NULL, NULL)) { printf("%s: no attribute list (%lu)\n", how, GetLastError()); return; }
        si.s.cb = sizeof si; si.l = buf; fl |= 0x80000UL;
    }
    GetModuleFileNameA(NULL, me, sizeof me); sprintf(cmd, "\"%s\" child", me);
    printf("%s\n", how); fflush(stdout);
    if (!CreateProcessA(me, cmd, NULL, NULL, inh, fl, NULL, NULL, &si.s, &pi)) { printf("  CreateProcess failed: %lu\n", GetLastError()); return; }
    if (fl & CREATE_SUSPENDED) ResumeThread(pi.hThread);
    WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}
int main(int argc, char **argv)
{
    SECURITY_ATTRIBUTES sa; HANDLE h[40], l[3]; int i;
    q = (NQO)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryObject");
    if (argc > 1) { child(); return 0; }
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = TRUE;
    look("this process");
    start("1. plain, nothing handed down", FALSE, NULL, 0, 0);
    start("2. handles handed down", TRUE, NULL, 0, 0);
    if (!SetCurrentDirectoryA("C:\\WINNT31")) printf("no directory C:\\WINNT31\n");
    for (i = 0; i < 40; i++) h[i] = CreateEventA(i & 1 ? &sa : NULL, FALSE, FALSE, NULL);
    start("3. 20 events handed down", TRUE, NULL, 0, 0);
    l[0] = h[1]; l[1] = h[3]; l[2] = GetStdHandle(STD_OUTPUT_HANDLE);
    start("4. a list of three handles", TRUE, l, 3, 0);
    start("5. the same, suspended", TRUE, l, 3, CREATE_SUSPENDED);
    for (i = 1; i < 40; i++) if (i != 1 && i != 3 && (i & 1) && h[i] > curdir()) { CloseHandle(h[i]); h[i] = NULL; }
    if (h[1] < curdir() && h[3] < curdir()) printf("(the directory's handle %lx is the last one)\n", (DWORD)curdir()); else printf("(directory %lx, list %lx %lx)\n", (DWORD)curdir(), (DWORD)h[1], (DWORD)h[3]);
    start("6. the same list, the directory's handle closed last", TRUE, l, 3, 0);
    look("this process at the end");
    return 0;
}
