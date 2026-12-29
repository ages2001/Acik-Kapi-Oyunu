/* RetroExtender - REX64: the guest's side of tools/x64vm/vx.py: takes files and commands from the second disk (raw sectors,
   so nothing is cached) and writes the output back.   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
#define SEC 512
typedef struct { char magic[4]; DWORD seq, files, show, wait, outmax; char cmd[480]; } JOB;
typedef struct { char name[56]; DWORD sec, size; } ENT;
typedef struct { char magic[4]; DWORD seq, code, size, state, pad[123]; } DONE;
static BYTE buf[0x10000]; static HANDLE dk;
static BOOL io(DWORD sec, void *p, DWORD n, BOOL w) { DWORD k; LONG hi = (LONG)(sec >> 23); SetFilePointer(dk, sec << 9, &hi, FILE_BEGIN); return w ? WriteFile(dk, p, n, &k, 0) : ReadFile(dk, p, n, &k, 0) && k == n; }
static void cp(char *d, const char *s) { while ((*d++ = *s++)) ; }
void __stdcall start(void)
{
    static BYTE raw[SEC * 24]; JOB *j; ENT *e; DONE *d; DWORD last = 0, i, n, k; char p[80], me[MAX_PATH];
    j = (JOB*)(((DWORD)raw + 511) & ~511); e = (ENT*)((BYTE*)j + SEC); d = (DONE*)((BYTE*)j + SEC * 20);
    GetModuleFileNameA(0, me, MAX_PATH); CreateDirectoryA("C:\\J", 0);
    if (me[0] == 'A' || me[0] == 'a') { STARTUPINFOA s; PROCESS_INFORMATION q; for (i = 0; i < sizeof s; i++) ((BYTE*)&s)[i] = 0; s.cb = sizeof s; CopyFileA(me, "C:\\J\\AGENT.EXE", 0); if (CreateProcessA("C:\\J\\AGENT.EXE", 0, 0, 0, 0, DETACHED_PROCESS, 0, "C:\\J", &s, &q)) ExitProcess(0); }
    CreateMutexA(0, 0, "REX64VXAGENT"); if (GetLastError() == ERROR_ALREADY_EXISTS) ExitProcess(0);      /* (vx.py starts it again when the first one is slow: then every command would run twice) */
    for (i = 1;; i++) {
        if (i > 3) { Sleep(1000); i = 1; }
        cp(p, "\\\\.\\PhysicalDrive0"); p[17] = (char)('0' + i); dk = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
        if (dk == INVALID_HANDLE_VALUE) continue;
        if (io(0, j, SEC, 0) && j->magic[0] == 'R' && j->magic[1] == 'J' && j->magic[2] == 'O' && j->magic[3] == 'B') break;
        CloseHandle(dk);
    }
    last = j->seq;
    for (;;) {
        STARTUPINFOA s; PROCESS_INFORMATION q; HANDLE f; SECURITY_ATTRIBUTES sa; BYTE *b = (BYTE*)(((DWORD)buf + 511) & ~511);
        Sleep(250); if (!io(0, j, SEC, 0) || j->magic[0] != 'R' || j->magic[3] != 'B' || j->seq == last) continue;
        last = j->seq; io(2, e, SEC * 16, 0);
        for (i = 0; i < j->files; i++) {
            if (e[i].name[1] == ':') cp(p, e[i].name); else { cp(p, "C:\\J\\"); cp(p + 5, e[i].name); } for (n = 3; p[n]; n++) if (p[n] == '\\') { p[n] = 0; CreateDirectoryA(p, 0); p[n] = '\\'; } f = CreateFileA(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
            for (n = 0; n < e[i].size; n += k) { DWORD w; k = e[i].size - n; if (k > 0xF000) k = 0xF000; io(e[i].sec + n / SEC, b, (k + 511) & ~511, 0); WriteFile(f, b, k, &w, 0); }
            CloseHandle(f);
        }
        for (i = 0; i < SEC; i++) ((BYTE*)d)[i] = 0;
        d->magic[0] = 'R'; d->magic[1] = 'D'; d->magic[2] = 'O'; d->magic[3] = 'N'; d->seq = last; d->state = 1; io(16, d, SEC, 1);
        for (i = 0; i < sizeof s; i++) ((BYTE*)&s)[i] = 0;
        s.cb = sizeof s; sa.nLength = sizeof sa; sa.lpSecurityDescriptor = 0; sa.bInheritHandle = 1; f = CreateFileA("C:\\J\\OUT.TXT", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, 0, 0);
        { static HANDLE nul; if (!nul) nul = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, 0);      /* (XP's FIND.EXE crashes without a standard input) */
        if (!j->show) { s.dwFlags = STARTF_USESTDHANDLES; s.hStdOutput = s.hStdError = f; s.hStdInput = nul; } }
        d->code = 0xDEAD0000; if (CreateProcessA(0, j->cmd, 0, 0, 1, j->show ? CREATE_NEW_CONSOLE : j->show == 2 ? 0 : CREATE_NEW_CONSOLE, 0, "C:\\J", &s, &q)) {
            if (WaitForSingleObject(q.hProcess, j->wait) == WAIT_TIMEOUT) d->code = 0xDEAD0102; else GetExitCodeProcess(q.hProcess, &d->code); if (d->code == 0xDEAD0102 && !(j->show & 4)) TerminateProcess(q.hProcess, 1); CloseHandle(q.hProcess); CloseHandle(q.hThread); } else d->code |= GetLastError() & 0xffff;
        SetFilePointer(f, 0, 0, FILE_BEGIN); d->size = 0;
        while (ReadFile(f, b, 0xF000, &k, 0) && k && d->size < j->outmax) { io(0x10000 + d->size / SEC, b, (k + 511) & ~511, 1); d->size += k; if (k & 511) break; }
        CloseHandle(f); d->state = 2; io(16, d, SEC, 1);
    }
}
