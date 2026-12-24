/* nw.c - CREATE_NO_WINDOW (test tool of the games worker): NW starts itself as a console program with a pipe; writes D:\NW.TXT */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int ac, char **av)
{
    FILE *o; STARTUPINFOA si; STARTUPINFOW sw; PROCESS_INFORMATION pi; SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE }; HANDLE r, w; char b[200]; DWORD n, e; int k; char me[MAX_PATH], c[300]; WCHAR wc[300];
    if (ac > 1) { CONSOLE_SCREEN_BUFFER_INFO i; HANDLE h = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL); printf("child: console %d (%lu)\n", h != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(h, &i), GetLastError()); fflush(stdout); Sleep(6000); return 7; }
    o = fopen("D:\\NW.TXT", "w"); GetModuleFileNameA(NULL, me, MAX_PATH);
    for (k = 0; k < 2; k++) {
        CreatePipe(&r, &w, &sa, 0); memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = w; memcpy(&sw, &si, sizeof sw);
        wsprintfA(c, "\"%s\" child", ac > 0 && strstr(me, "NWG") ? "A:\\NW.EXE" : me); MultiByteToWideChar(CP_ACP, 0, c, -1, wc, 300);
        if (k ? CreateProcessW(NULL, wc, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &sw, &pi) : CreateProcessA(NULL, c, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            CloseHandle(w); n = 0; ReadFile(r, b, sizeof b - 1, &n, NULL); b[n] = 0; WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &e); fprintf(o, "%c: %s   exit %lu\n", k ? 'W' : 'A', b, e);
        } else fprintf(o, "%c: error %lu\n", k ? 'W' : 'A', GetLastError());
        CloseHandle(r);
    }
    fclose(o); return 0;
}
