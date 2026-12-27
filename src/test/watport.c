/* watport.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A watched folder on a completion port whose handle is closed while the call
 * waits: the packet comes all the same, and says that the call has ended
 * (libuv waits for it before a program ends: VS Code stayed in memory for ever
 * without a window).  Also a change that is reported, and CancelIo.  Run it
 * through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef HANDLE (WINAPI *CIO)(HANDLE, HANDLE, DWORD, DWORD); typedef BOOL (WINAPI *GQ)(HANDLE, DWORD *, DWORD *, OVERLAPPED **, DWORD); typedef BOOL (WINAPI *RDC)(HANDLE, void *, DWORD, BOOL, DWORD, DWORD *, OVERLAPPED *, void *);
static int bad; static CIO cio; static GQ gq; static RDC rdc; static HANDLE port; static DWORD buf[1024];
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-60s %8lx  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
static HANDLE watch(const char *d, OVERLAPPED *o, DWORD key)
{
    HANDLE h = CreateFileA(d, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | 4, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
    is("the folder opened", h != INVALID_HANDLE_VALUE, GetLastError()); is("on the port", cio(h, port, key, 0) == port, GetLastError()); memset(o, 0, sizeof *o);
    is("ReadDirectoryChangesW waits", rdc(h, buf, sizeof buf, TRUE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE, NULL, o, NULL), GetLastError()); return h;
}
static void packet(const char *what, OVERLAPPED *o, DWORD key, int change)
{
    DWORD n = 77, k = 0, e; OVERLAPPED *p = NULL; BOOL r = gq(port, &n, &k, &p, 5000); e = r ? 0 : GetLastError();
    printf("    %s: result %d, error %lu, %lu bytes, key %lx, status %08lx\n", what, r, e, n, k, (DWORD)o->Internal); is("the packet is there, with its key", p == o && k == key, (DWORD)p);
    if (change) is("... a change", r && n >= 12, n); else is("... ended: 995 or no bytes", p && ((!r && e == 995) || (r && !n)), e);
}
int main(void)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); HANDLE h, f; OVERLAPPED o; char d[MAX_PATH], c[MAX_PATH + 20]; BOOL r;
    cio = (CIO)GetProcAddress(k, "CreateIoCompletionPort"); gq = (GQ)GetProcAddress(k, "GetQueuedCompletionStatus"); rdc = (RDC)GetProcAddress(k, "ReadDirectoryChangesW"); if (!cio || !gq || !rdc) { printf("not here\n"); return 1; }
    port = cio(INVALID_HANDLE_VALUE, NULL, 0, 0); GetModuleFileNameA(NULL, d, sizeof d); *strrchr(d, '\\') = 0; strcat(d, "\\WATCHED"); CreateDirectoryA(d, NULL); sprintf(c, "%s\\A.TXT", d); DeleteFileA(c);
    printf(" a change:\n"); h = watch(d, &o, 0x11); Sleep(300); f = CreateFileA(c, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); CloseHandle(f); packet("a new file", &o, 0x11, 1); CloseHandle(h); DeleteFileA(c);
    printf(" closed while it waits:\n"); h = watch(d, &o, 0x22); Sleep(100); CloseHandle(h); packet("CloseHandle", &o, 0x22, 0);
    printf(" cancelled while it waits:\n"); h = watch(d, &o, 0x33); Sleep(100); r = CancelIo(h); is("CancelIo", r, GetLastError()); packet("CancelIo", &o, 0x33, 0); CloseHandle(h);
    printf("%d wrong\n", bad); fflush(stdout); return bad;
}
