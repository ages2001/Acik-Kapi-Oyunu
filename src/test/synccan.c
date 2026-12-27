/* synccan.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * CancelSynchronousIo: a thread sits in ReadFile on a pipe, another one calls
 * it back, the way libuv does (Node.js, Electron).  Also that such reads still
 * bring data, the end of the pipe, reads of no bytes, and how long a question
 * and its answer take over two pipes.  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef BOOL (WINAPI *CS)(HANDLE);
static int bad; static HANDLE rd, wr, r2, w2; static volatile int state; static DWORD rerr, rgot, rlen; static BOOL rok; static char buf[64];
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-56s %6lu  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
static DWORD WINAPI reader(LPVOID p) { (void)p; rgot = 77; state = 1; rok = ReadFile(rd, buf, rlen, &rgot, NULL); rerr = rok ? 0 : GetLastError(); state = 2; return 0; }
static HANDLE go(DWORD n) { DWORD id; HANDLE h; rlen = n; state = 0; memset(buf, 0, sizeof buf); h = CreateThread(NULL, 0, reader, NULL, 0, &id); while (!state) Sleep(1); Sleep(200); return h; }
static DWORD WINAPI echo(LPVOID p) { char c; DWORD g; (void)p; while (ReadFile(rd, &c, 1, &g, NULL) && g) { c++; WriteFile(w2, &c, 1, &g, NULL); if (c == 1) break; } return 0; }
int main(void)
{
    CS c = (CS)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "CancelSynchronousIo"); HANDLE t; DWORD g, t0, id; BOOL r; int i; char ch;
    if (!c) { printf("no CancelSynchronousIo\n"); return 1; }
    CreatePipe(&rd, &wr, NULL, 0);
    t = go(64); is("the thread is still in the read", state == 1, state); r = c(t); is("called back: TRUE", r, r ? 0 : GetLastError());
    is("it is out within a second", WaitForSingleObject(t, 1000) == 0, state); if (state != 2) { printf("  (it stays in there)\n%d wrong\n", bad); ExitProcess(bad); }
    is("ReadFile: FALSE, ERROR_OPERATION_ABORTED", !rok && rerr == 995, rerr); CloseHandle(t);
    t = go(0); r = c(t); is("a read of no bytes: called back", r && WaitForSingleObject(t, 1000) == 0 && !rok && rerr == 995, rerr); CloseHandle(t);
    t = go(64); WriteFile(wr, "hello", 5, &g, NULL); is("data: the read ends", WaitForSingleObject(t, 2000) == 0 && rok && rgot == 5 && !memcmp(buf, "hello", 5), rgot);
    r = c(t); is("a thread that is over: FALSE, ERROR_NOT_FOUND", !r && GetLastError() == 1168, GetLastError()); CloseHandle(t);
    t = go(0); WriteFile(wr, "xy", 2, &g, NULL); is("a read of no bytes ends when there is data", WaitForSingleObject(t, 2000) == 0 && rok && rgot == 0, rgot); CloseHandle(t);
    r = ReadFile(rd, buf, 64, &g, NULL); is("... and leaves it in the pipe", r && g == 2 && buf[0] == 'x', g);
    r = c(GetCurrentThread()); is("this thread waits for nothing: ERROR_NOT_FOUND", !r && GetLastError() == 1168, GetLastError());
    r = c((HANDLE)0x7654); is("no such thread: ERROR_INVALID_HANDLE", !r && GetLastError() == 6, GetLastError());
    CreatePipe(&r2, &w2, NULL, 0); t = CreateThread(NULL, 0, echo, NULL, 0, &id); t0 = GetTickCount();
    for (i = 0; i < 200; i++) { ch = 'a'; WriteFile(wr, &ch, 1, &g, NULL); if (!ReadFile(r2, &ch, 1, &g, NULL) || ch != 'b') break; }
    is("200 questions and answers (milliseconds)", i == 200, GetTickCount() - t0); ch = 0; WriteFile(wr, &ch, 1, &g, NULL); WaitForSingleObject(t, 2000); CloseHandle(t);
    t = go(64); CloseHandle(wr); is("the other end closed: ERROR_BROKEN_PIPE", WaitForSingleObject(t, 2000) == 0 && !rok && rerr == 109, rerr);
    printf("%d wrong\n", bad); fflush(stdout); ExitProcess(bad); return bad;
}
