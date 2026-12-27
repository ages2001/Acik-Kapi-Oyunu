/* uvread.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * How libuv (Node.js, Electron) reads what a child writes: a named pipe of its
 * own on a completion port, a read of no bytes to hear that something is
 * there, PeekNamedPipe and a read for it, and so on until the child has closed
 * its end.  What matters are the status in the OVERLAPPED and the error it
 * stands for: libuv takes ERROR_BROKEN_PIPE for the end and everything it does
 * not know for a failure ("read UNKNOWN").  "uvread CHILD": the writer.  Run
 * it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef HANDLE (WINAPI *CIO)(HANDLE, HANDLE, DWORD, DWORD); typedef BOOL (WINAPI *GQ)(HANDLE, DWORD *, DWORD *, OVERLAPPED **, DWORD); typedef ULONG (WINAPI *N2D)(LONG);
static int bad; static CIO cio; static GQ gq; static N2D n2d; static HANDLE port;
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-60s %8lx  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
/* one read of no bytes and its packet: the error in it (0: data is there) */
static DWORD zero(HANDLE s, OVERLAPPED *o)
{
    static char z[1]; DWORD n = 99, key = 0, e; OVERLAPPED *p = NULL; BOOL r;
    memset(o, 0, sizeof *o); r = ReadFile(s, z, 0, NULL, o); e = r ? 0 : GetLastError();
    if (!r && e != ERROR_IO_PENDING) { printf("    ReadFile says it at once: %lu\n", e); return e | 0x10000; }
    r = gq(port, &n, &key, &p, 20000); e = r ? 0 : GetLastError(); if (!p) { printf("    no packet: %lu\n", e); return 0xFFFF; }
    printf("    packet: %d, error %lu, %lu bytes, key %lx, status %08lx = error %lu\n", r, e, n, key, (DWORD)p->Internal, n2d((LONG)p->Internal)); return n2d((LONG)p->Internal);
}
static void run(const char *how)
{
    char n[80], me[MAX_PATH], c[MAX_PATH + 60], b[200]; HANDLE s, w; SECURITY_ATTRIBUTES sa; STARTUPINFOA si; PROCESS_INFORMATION pi; OVERLAPPED o; DWORD e, a, g, all = 0; int i; static int k;
    printf(" the child %s\n", how); sprintf(n, "\\\\?\\pipe\\uv\\%08x-%lu", 0x4560000 + k++, GetCurrentProcessId());
    s = CreateNamedPipeA(n, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | 0x00080000 | WRITE_DAC, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 65536, 65536, 0, NULL);
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = TRUE; w = CreateFileA(n, GENERIC_READ | GENERIC_WRITE | FILE_WRITE_ATTRIBUTES, 0, &sa, OPEN_EXISTING, 0, NULL); ConnectNamedPipe(s, NULL);
    is("the port takes the pipe", cio(s, port, 0x77, 0) == port, GetLastError());
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = w; si.hStdInput = w; GetModuleFileNameA(NULL, me, sizeof me); sprintf(c, "\"%s\" CHILD %s", me, how);
    if (!CreateProcessA(NULL, c, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) { printf("no child: %lu\n", GetLastError()); bad++; return; } CloseHandle(w); CloseHandle(pi.hThread);
    for (i = 0; i < 40; i++) {
        e = zero(s, &o); if (e) break;
        a = 0; if (!PeekNamedPipe(s, NULL, 0, NULL, &a, NULL)) { e = GetLastError(); printf("    PeekNamedPipe: %lu\n", e); break; } if (!a) { printf("    nothing there\n"); continue; }
        memset(&o, 0, sizeof o); o.hEvent = (HANDLE)((DWORD)CreateEventA(NULL, TRUE, FALSE, NULL) | 1); g = 0; if (!ReadFile(s, b, a < sizeof b ? a : sizeof b, &g, &o) && (GetLastError() != ERROR_IO_PENDING || !GetOverlappedResult(s, &o, &g, TRUE))) { printf("    ReadFile: %lu\n", GetLastError()); break; } CloseHandle((HANDLE)((DWORD)o.hEvent & ~1UL)); all += g;
    }
    is("everything it wrote", all == (DWORD)(strcmp(how, "talks") ? 0 : 15), all); is("the end is ERROR_BROKEN_PIPE (6D)", (e & 0xFFFF) == ERROR_BROKEN_PIPE, e);
    WaitForSingleObject(pi.hProcess, 5000); CloseHandle(pi.hProcess); CloseHandle(s);
}
int main(int argc, char **argv)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); DWORD g; int i;
    if (argc > 2) { HANDLE o = GetStdHandle(STD_OUTPUT_HANDLE); if (!strcmp(argv[2], "talks")) for (i = 0; i < 3; i++) { WriteFile(o, "12345", 5, &g, NULL); Sleep(200); } else Sleep(500); return 0; }
    cio = (CIO)GetProcAddress(k, "CreateIoCompletionPort"); gq = (GQ)GetProcAddress(k, "GetQueuedCompletionStatus"); n2d = (N2D)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "RtlNtStatusToDosError"); if (!cio || !gq || !n2d) { printf("no completion ports\n"); return 1; }
    port = cio(INVALID_HANDLE_VALUE, NULL, 0, 0); run("talks"); run("says_nothing");
    is("status C007006D (libuv's own for error 109) is 109", n2d((LONG)0xC007006DL) == 109, n2d((LONG)0xC007006DL)); is("8007006D as well", n2d((LONG)0x8007006DL) == 109, n2d((LONG)0x8007006DL));
    is("C0010005 is 5", n2d((LONG)0xC0010005L) == 5, n2d((LONG)0xC0010005L)); is("D000014B is what C000014B is (109)", n2d((LONG)0xD000014BL) == 109, n2d((LONG)0xD000014BL)); is("20000005 stays as it is", n2d(0x20000005L) == 0x20000005UL, n2d(0x20000005L));
    is("C0000022 is 5, as always", n2d((LONG)0xC0000022L) == 5, n2d((LONG)0xC0000022L)); is("one nobody knows is 317", n2d((LONG)0xC000F123L) == 317, n2d((LONG)0xC000F123L)); printf("%d wrong\n", bad); fflush(stdout); return bad;
}
