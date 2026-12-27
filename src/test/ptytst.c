/* ptytst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A pseudo console (Windows 10): the command interpreter runs in one, gets
 * keys as a terminal sends them, its screen comes back as a terminal's
 * sequences (PTYOUT.TXT: all of them, for an emulator that is not REX's).
 * Also the size from inside, a new size, Ctrl+C, the end of the program and of
 * the console.  "ptytst SIZE": what the program sees inside.  Run it through
 * REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef HRESULT (WINAPI *CRE)(COORD, HANDLE, HANDLE, DWORD, void **); typedef HRESULT (WINAPI *RSZ)(void *, COORD); typedef void (WINAPI *CLO)(void *);
typedef BOOL (WINAPI *INI)(void *, DWORD, DWORD, DWORD *); typedef BOOL (WINAPI *UPD)(void *, DWORD, DWORD, void *, DWORD, void *, DWORD *);
typedef struct { STARTUPINFOA s; void *list; } SIX;
static int bad; static HANDLE pin, pout; static char all[200000]; static volatile LONG n; static volatile int over; static FILE *log_;
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-58s %8lx  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
static DWORD WINAPI rd(LPVOID p) { char b[4096]; DWORD g; (void)p; while (ReadFile(pout, b, sizeof b, &g, NULL) && g) { if (n + (LONG)g < (LONG)sizeof all - 1) { memcpy(all + n, b, g); n += (LONG)g; } } over = 1; return 0; }
/* waits until the text (its cells one behind the other) is in what came since "from" */
static int wait(const char *t, LONG from, DWORD ms) { DWORD t0 = GetTickCount(); do { all[n] = 0; if (strstr(all + from, t)) return 1; Sleep(20); } while (GetTickCount() - t0 < ms); return 0; }
static void keys(const char *s) { DWORD g; WriteFile(pin, s, strlen(s), &g, NULL); }
static BOOL start(void *pc, const char *cmd, PROCESS_INFORMATION *pi)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); INI ini = (INI)GetProcAddress(k, "InitializeProcThreadAttributeList"); UPD upd = (UPD)GetProcAddress(k, "UpdateProcThreadAttribute"); SIX x; DWORD z = 0; char c[300]; BOOL r;
    memset(&x, 0, sizeof x); x.s.cb = sizeof x; ini(NULL, 1, 0, &z); x.list = malloc(z); if (!ini(x.list, 1, 0, &z) || !upd(x.list, 0, 0x00020016UL, pc, sizeof pc, NULL, NULL)) { printf("  attribute: error %lu\n", GetLastError()); return FALSE; }
    strcpy(c, cmd); r = CreateProcessA(NULL, c, NULL, NULL, FALSE, 0x00080000UL, NULL, NULL, &x.s, pi); if (!r) printf("  CreateProcess: error %lu\n", GetLastError()); free(x.list); return r;
}
int main(int argc, char **argv)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); CRE cre = (CRE)GetProcAddress(k, "CreatePseudoConsole"); RSZ rsz = (RSZ)GetProcAddress(k, "ResizePseudoConsole"); CLO clo = (CLO)GetProcAddress(k, "ClosePseudoConsole");
    HANDLE a, b, t; COORD c; void *pc = NULL; HRESULT hr; PROCESS_INFORMATION pi; DWORD id, e, t0; LONG at; char me[MAX_PATH], cmd[MAX_PATH + 20];
    if (argc > 1) { CONSOLE_SCREEN_BUFFER_INFO i; HANDLE o = GetStdHandle(STD_OUTPUT_HANDLE); GetConsoleScreenBufferInfo(o, &i); printf("inside: %d x %d\n", i.dwSize.X, i.srWindow.Bottom - i.srWindow.Top + 1); fflush(stdout); SetConsoleTextAttribute(o, FOREGROUND_RED | FOREGROUND_INTENSITY); printf("in red"); fflush(stdout); SetConsoleTextAttribute(o, 7); printf(" and not\n"); return 42; }
    if (!cre || !rsz || !clo) { printf("no pseudo console here\n"); return 1; }
    c.X = 0; c.Y = 5; hr = cre(c, NULL, NULL, 0, &pc); is("a size of nothing: E_INVALIDARG", hr == (HRESULT)0x80070057L && !pc, hr);
    CreatePipe(&a, &pin, NULL, 0); CreatePipe(&pout, &b, NULL, 0); c.X = 60; c.Y = 12; hr = cre(c, a, b, 0, &pc); is("CreatePseudoConsole", hr == S_OK, hr); if (hr != S_OK) return 1;
    CloseHandle(a); CloseHandle(b); t = CreateThread(NULL, 0, rd, NULL, 0, &id);
    GetModuleFileNameA(NULL, me, sizeof me); sprintf(cmd, "\"%s\" SIZE", me); at = n; if (!start(pc, cmd, &pi)) { clo(pc); return 2; }
    is("the program ends with its own code", WaitForSingleObject(pi.hProcess, 30000) == 0 && GetExitCodeProcess(pi.hProcess, &e) && e == 42, e); CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    is("it sees 60 columns, 12 lines", wait("inside: 60 x 12", at, 2000), 0); is("a colour arrives", wait("\033[0;91min red", at, 1000), 0);
    at = n; if (!start(pc, "cmd.exe", &pi)) { clo(pc); return 3; } is("the command interpreter asks", wait(">", at, 15000), 0);
    at = n; keys("echo one two\r"); is("a line typed: its answer", wait("one two", at, 5000) && wait("one two", strstr(all + at, "one two") - all + 3, 5000), 0);
    at = n; keys("\033[A"); is("cursor up brings the line back", wait("echo one two", at, 5000), 0); keys("\033"); Sleep(300);
    at = n; keys("for %i in (1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20) do @echo line %i.\r"); is("20 lines on 12: the last one", wait("line 20.", at, 10000), 0); { int i, m = 0; char s[12]; for (i = 1; i <= 20; i++) { sprintf(s, "line %d.", i); if (strstr(all + at, s)) m++; } is("... and all the others", m == 20, m); }
    c.X = 90; c.Y = 20; hr = rsz(pc, c); is("ResizePseudoConsole", hr == S_OK, hr); Sleep(300); at = n; sprintf(cmd, "%s SIZE\r", me); keys(cmd); is("the program sees the new size", wait("inside: 90 x 20", at, 15000), 0);
    at = n; keys("pause\r"); Sleep(500); t0 = GetTickCount(); keys("\003"); is("Ctrl+C ends a wait", wait(">", at + 8, 5000), GetTickCount() - t0);
    at = n; keys("exit 7\r"); e = WaitForSingleObject(pi.hProcess, 10000); is("\"exit 7\": the interpreter is over", e == 0, e); GetExitCodeProcess(pi.hProcess, &e); printf("    its code: %lu (NT 3.1's takes none from \"exit\")\n", e); CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    if (start(pc, "cmd.exe", &pi)) { Sleep(1500); t0 = GetTickCount(); clo(pc); is("ClosePseudoConsole ends the program in it", WaitForSingleObject(pi.hProcess, 5000) == 0, GetTickCount() - t0); }
    is("... and the pipe", WaitForSingleObject(t, 5000) == 0 && over, over);
    log_ = fopen("C:\\PRB\\PTYOUT.TXT", "wb"); if (log_) { fwrite(all, 1, n, log_); fclose(log_); } printf("%ld bytes of the screen\n%d wrong\n", n, bad); fflush(stdout); return bad;
}
