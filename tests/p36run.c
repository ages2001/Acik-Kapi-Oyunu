/* p36run.c - test runner service for PSE36NT's tests on NT images whose account password is
 * not known: installed (by hand, offline) as an auto-start service running as LocalSystem, it
 * renames D:\RUN.TXT to D:\RUN.DON and carries out its lines one by one, logging to D:\RUN.LOG:
 *   sleep N        wait N seconds
 *   anything else  "cmd /c <line>", waited for (at most 30 minutes)
 * Prefix a line with "start " for a program that must keep running. The log tells what ran,
 * with exit codes; the programs' own output goes where the line sends it (> / >>).
 *
 * Service key (REG_EXPAND_SZ ImagePath to this file, Type 0x10, Start 2, ObjectName
 * LocalSystem). Built like P36TEST (no C runtime), for NT 3.1 and later.
 * by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>

static SERVICE_STATUS_HANDLE g_ss;
static SERVICE_STATUS g_st;
static HANDLE g_log;

static int s_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void out(const char *s)
{
    DWORD w;
    if (g_log != INVALID_HANDLE_VALUE) { SetFilePointer(g_log, 0, NULL, FILE_END); WriteFile(g_log, s, (DWORD)s_len(s), &w, NULL); }
}
static void outn(DWORD v)
{
    char b[16]; int i = 15; b[i] = 0;
    do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    out(b + i);
}
static void stamp(void)
{
    SYSTEMTIME t; GetLocalTime(&t);
    outn(t.wHour); out(":");
    if (t.wMinute < 10) out("0");
    outn(t.wMinute); out(":");
    if (t.wSecond < 10) out("0");
    outn(t.wSecond); out(" ");
}
static void run_line(char *l)
{
    if (l[0] == 's' && l[1] == 'l' && l[2] == 'e' && l[3] == 'e' && l[4] == 'p' && l[5] == ' ') {
        DWORD n = 0; char *p = l + 6;
        while (*p >= '0' && *p <= '9') n = n * 10 + (DWORD)(*p++ - '0');
        stamp(); out("sleep "); outn(n); out("\r\n");
        Sleep(n * 1000);
        return;
    }
    {
        static char cmd[600]; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD rc = 0xFFFFFFFF; int i;
        lstrcpyA(cmd, "cmd /c "); lstrcatA(cmd, l);
        for (i = 0; i < (int)sizeof(si); i++) ((char *)&si)[i] = 0;
        si.cb = sizeof(si);
        stamp(); out(l);
        if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, "C:\\", &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 30 * 60 * 1000);
            GetExitCodeProcess(pi.hProcess, &rc);
            CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
            out(" -> "); outn(rc); out("\r\n");
        } else { out(" -> cannot start, error "); outn(GetLastError()); out("\r\n"); }
    }
}
static DWORD WINAPI worker(LPVOID p)
{
    static char buf[16384]; DWORD n = 0; HANDLE f; char *l, *e;
    (void)p;
    g_log = CreateFileA("D:\\RUN.LOG", GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    f = CreateFileA("D:\\RUN.TXT", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) { stamp(); out("p36run: no D:\\RUN.TXT\r\n"); return 0; }
    ReadFile(f, buf, sizeof(buf) - 1, &n, NULL); buf[n] = 0;
    CloseHandle(f);
    DeleteFileA("D:\\RUN.DON");
    MoveFileA("D:\\RUN.TXT", "D:\\RUN.DON");
    stamp(); out("p36run: start\r\n");
    for (l = buf; *l; l = e) {
        e = l; while (*e && *e != '\r' && *e != '\n') e++;
        if (*e) { *e++ = 0; while (*e == '\r' || *e == '\n') e++; }
        if (*l && *l != ';') run_line(l);
    }
    stamp(); out("p36run: end\r\n");
    return 0;
}
static VOID WINAPI ctrl(DWORD c)
{
    if (c == SERVICE_CONTROL_STOP) { g_st.dwCurrentState = SERVICE_STOPPED; SetServiceStatus(g_ss, &g_st); return; }
    SetServiceStatus(g_ss, &g_st);
}
static VOID WINAPI svc_main(DWORD argc, LPSTR *argv)
{
    DWORD tid;
    (void)argc; (void)argv;
    g_ss = RegisterServiceCtrlHandlerA("P36RUN", ctrl);
    g_st.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    g_st.dwCurrentState = SERVICE_RUNNING;
    g_st.dwControlsAccepted = SERVICE_ACCEPT_STOP;
    SetServiceStatus(g_ss, &g_st);
    CloseHandle(CreateThread(NULL, 0, worker, NULL, 0, &tid));
}
void start(void)
{
    static SERVICE_TABLE_ENTRYA t[] = { { "P36RUN", svc_main }, { NULL, NULL } };
    StartServiceCtrlDispatcherA(t);
    ExitProcess(0);
}
