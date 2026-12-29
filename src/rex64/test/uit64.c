/* UIT: the limits of a job on the user interface: what is forbidden fails, windows of others stay */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static int bad; static void t(const char *n, int ok) { printf("  %s: %s", n, ok ? "right" : "WRONG"); if (!ok) { printf(" (error %lu)", GetLastError()); bad++; } printf("\n"); fflush(stdout); }
int main(int c, char **v)
{
    int fs[] = { 0, 2, 4, 6, 8, 0x10, 0x40, 0x80, 0xDE, 1, 0x21 }, i; char me[200], cmd[300];
    if (c > 1) {
        DWORD f = strtoul(v[1], 0, 16), q = 0; HWND w = FindWindowA("Progman", 0), e; RECT r; HANDLE h; DEVMODEA dm; int x; printf("limits %lx\n", f);
        t("the query says so", QueryInformationJobObject(0, 4, &q, 4, 0) && q == f); if (f & 1) { char nm[40]; ATOM a = GlobalFindAtomA("UITglobal"); t("windows of others are out of reach", w && !GetClientRect(w, &r) && GetLastError() == 1400); if (f & 0x20) { t("atoms of others too", !a); a = GlobalAddAtomA("UITown"); t("atoms of its own", a && GlobalFindAtomA("UITown") == a && GlobalGetAtomNameA(a, nm, 40) == 6); } else t("atoms of others", a != 0); e = CreateWindowA("STATIC", "x", WS_POPUP, 0, 0, 90, 20, 0, 0, 0, 0); t("a window of its own", GetClientRect(e, &r) && r.right == 90); return bad; }
        t("a window of another program", IsWindow(w) && GetClientRect(w, &r) && r.right > 0);
        OpenClipboard(0); EmptyClipboard(); CloseClipboard(); e = CreateWindowA("EDIT", "secret", WS_POPUP, 0, 0, 90, 20, 0, 0, 0, 0); { SendMessageA(e, EM_SETSEL, 0, -1); SendMessageA(e, WM_COPY, 0, 0); if (f & 4) { x = OpenClipboard(0); t("an edit field cannot copy", x && !IsClipboardFormatAvailable(CF_TEXT)); CloseClipboard(); } else { x = OpenClipboard(0); t("an edit field can copy", x && IsClipboardFormatAvailable(CF_TEXT)); CloseClipboard(); } }
        x = OpenClipboard(0); if (f & 2) t("the clipboard is not read", x && !GetClipboardData(CF_TEXT)); else if (!(f & 4)) t("the clipboard is read", x && GetClipboardData(CF_TEXT)); EmptyClipboard(); h = GlobalAlloc(GMEM_MOVEABLE, 4); x = SetClipboardData(CF_TEXT, h) != 0; t(f & 4 ? "nothing goes to the clipboard" : "the clipboard is written", x == !(f & 4)); EmptyClipboard(); CloseClipboard();
        SystemParametersInfoA(SPI_GETBEEP, 0, &x, 0); i = SystemParametersInfoA(SPI_SETBEEP, x, 0, 0); t(f & 8 ? "no system parameter is changed" : "a system parameter is changed", i == !(f & 8)); t("one is asked for", SystemParametersInfoA(SPI_GETWORKAREA, 0, &r, 0) && r.right > 0);
        memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm; EnumDisplaySettingsA(0, -1, &dm); x = ChangeDisplaySettingsA(&dm, CDS_TEST); t(f & 0x10 ? "the display is not changed" : "the display may be changed", (x == 0) == !(f & 0x10));
        { HDESK d = CreateDesktopA("UITD", 0, 0, 0, 0x10000000, 0); if (!d && !(f & 0x40) && GetLastError() == 50) printf("  (no new desktops on this Windows)\n"); else t(f & 0x40 ? "no new desktop" : "a new desktop", (d != 0) == !(f & 0x40)); if (d) CloseDesktop(d); }
        if (f & 0x80) t("Windows is not shut down", !ExitWindowsEx(EWX_LOGOFF, 0) && GetLastError() == 5); return bad; }
    GetModuleFileNameA(0, me, 200); GlobalAddAtomA("UITglobal");
    for (i = 0; i < 11; i++) { DWORD f = fs[i], q = 0, x = 99; HANDLE j = CreateJobObjectA(0, 0); STARTUPINFOA s; PROCESS_INFORMATION p; if (f && !SetInformationJobObject(j, 4, &f, 4)) { if ((GetFileAttributesA("C:\\MSDOS.SYS") != ~0u) && GetLastError() == 50) { printf("limits %lx: not on this Windows, says so\n", f); continue; } printf("limits %lx: refused, error %lu\n", f, GetLastError()); bad++; continue; } if (!QueryInformationJobObject(j, 4, &q, 4, 0) || q != f) { printf("asked back: %lx WRONG\n", q); bad++; }
        sprintf(cmd, "\"%s\" %lx", me, f); memset(&s, 0, sizeof s); s.cb = sizeof s; fflush(stdout); if (CreateProcessA(0, cmd, 0, 0, 1, CREATE_SUSPENDED, 0, 0, &s, &p)) { if (!AssignProcessToJobObject(j, p.hProcess)) printf("not put into the job: error %lu WRONG\n", GetLastError()); ResumeThread(p.hThread); WaitForSingleObject(p.hProcess, 60000); GetExitCodeProcess(p.hProcess, &x); } bad += x; CloseHandle(j); }
    printf("%d wrong\n", bad); return bad;
}
