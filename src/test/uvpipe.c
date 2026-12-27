/* uvpipe.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * The pipe between a program and its child as libuv makes it (Node.js,
 * Electron): a named pipe "\\?\pipe\uv\NAME-PID", its other end opened by the
 * same process, both checked; then a byte each way, and the ways to wait for
 * and to call such a pipe.  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static int bad;
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-58s %6lu  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
static void pair(const char *pre, int wide)
{
    char n[80]; WCHAR w[80]; HANDLE s, c; SECURITY_ATTRIBUTES sa; DWORD mode = 77, g; char b[4]; BOOL r; OVERLAPPED o; static int k;
    sprintf(n, "%spipe\\uv\\%p-%lu", pre, (void *)(0x12340000 + k++), GetCurrentProcessId()); MultiByteToWideChar(CP_ACP, 0, n, -1, w, 80); printf(" %s (%s)\n", n, wide ? "wide" : "ANSI");
    s = wide ? CreateNamedPipeW(w, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | 0x00080000, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 65536, 65536, 0, NULL)
             : CreateNamedPipeA(n, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | 0x00080000 /* FILE_FLAG_FIRST_PIPE_INSTANCE */, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 65536, 65536, 0, NULL);
    is("CreateNamedPipe", s != INVALID_HANDLE_VALUE, s == INVALID_HANDLE_VALUE ? GetLastError() : 0); if (s == INVALID_HANDLE_VALUE) return;
    r = wide ? WaitNamedPipeW(w, 100) : WaitNamedPipeA(n, 100); is("WaitNamedPipe: one end is free", r, r ? 0 : GetLastError());
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = TRUE;
    c = wide ? CreateFileW(w, GENERIC_READ | GENERIC_WRITE | FILE_WRITE_ATTRIBUTES, 0, &sa, OPEN_EXISTING, 0, NULL) : CreateFileA(n, GENERIC_READ | GENERIC_WRITE | FILE_WRITE_ATTRIBUTES, 0, &sa, OPEN_EXISTING, 0, NULL);
    is("CreateFile", c != INVALID_HANDLE_VALUE, c == INVALID_HANDLE_VALUE ? GetLastError() : 0); if (c == INVALID_HANDLE_VALUE) { CloseHandle(s); return; }
    r = GetNamedPipeHandleStateA(c, &mode, NULL, NULL, NULL, NULL, 0); is("its state: bytes, waits", r && mode == 0, r ? mode : GetLastError());
    r = ConnectNamedPipe(s, NULL); is("ConnectNamedPipe: ERROR_PIPE_CONNECTED", !r && GetLastError() == ERROR_PIPE_CONNECTED, r ? 0 : GetLastError());
    r = WriteFile(c, "abc", 3, &g, NULL); is("the child writes", r && g == 3, GetLastError());
    memset(&o, 0, sizeof o); o.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL); memset(b, 0, 4); g = 0; r = ReadFile(s, b, 3, &g, &o); if (!r && GetLastError() == ERROR_IO_PENDING) r = GetOverlappedResult(s, &o, &g, TRUE); is("the parent reads it", r && g == 3 && !memcmp(b, "abc", 3), g); CloseHandle(o.hEvent);
    CloseHandle(c); CloseHandle(s);
}
int main(void)
{
    char b[4]; DWORD g; BOOL r; pair("\\\\.\\", 0); pair("\\\\?\\", 0); pair("\\\\?\\", 1); pair("//./", 0); pair("//./", 1);
    r = CallNamedPipeA("\\\\?\\pipe\\uv\\nobody", "a", 1, b, 4, &g, 100); is("CallNamedPipe, nobody there: ERROR_FILE_NOT_FOUND", !r && GetLastError() == 2, GetLastError());
    printf("%d wrong\n", bad); fflush(stdout); return bad;
}
