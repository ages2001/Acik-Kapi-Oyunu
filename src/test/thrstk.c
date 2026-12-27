/*
 * thrstk.c - where the threads of a running process stand
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   THRSTK OUT.TXT PID [PID ...]       (decimal, or hexadecimal with 0x)
 *
 * Attaches to each process as its debugger and writes, for every thread, the
 * registers and the code addresses on its stack as MODULE+offset.  For a
 * process that hangs and was not started with REX_HANGDUMP.  A process looked
 * at this way ends with this program (Windows NT 3.1 to 2000 have no way to
 * let go of it again).
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { DWORD base, size; char name[40]; } MOD;
static MOD m[400]; static int nm; static struct { DWORD tid; HANDLE h; } t[200]; static int nt;
static HANDLE hp; static FILE *o;

static int rd(DWORD a, void *b, DWORD n) { DWORD g = 0; return ReadProcessMemory(hp, (LPCVOID)a, b, n, &g) && g == n; }
static void module(DWORD base, const char *dflt)
{
    DWORD pe = 0, sz = 0, ex = 0, nm1 = 0; char s[40]; int i;
    if (nm >= 400) return;
    rd(base + 0x3C, &pe, 4); rd(base + pe + 80, &sz, 4); rd(base + pe + 120, &ex, 4);
    s[0] = 0;
    if (ex && rd(base + ex + 12, &nm1, 4) && nm1) for (i = 0; i < 39; i++) { if (!rd(base + nm1 + i, s + i, 1) || !s[i]) break; s[i + 1] = 0; }
    if (!s[0]) strcpy(s, dflt);
    m[nm].base = base; m[nm].size = sz; strcpy(m[nm++].name, s);
}
static const char *where(DWORD a)
{
    static char s[64]; int i;
    for (i = 0; i < nm; i++) if (a >= m[i].base && a < m[i].base + m[i].size) { sprintf(s, "%s+%lx", m[i].name, a - m[i].base); return s; }
    return NULL;
}
/* does a call instruction end just before a? */
static int called(DWORD a)
{
    BYTE b[7];
    if (a < 0x10000 || !rd(a - 7, b, 7)) return 0;
    return b[2] == 0xE8 || (b[5] == 0xFF && (b[6] & 0x38) == 0x10) || (b[4] == 0xFF && (b[5] & 0x38) == 0x10) || (b[1] == 0xFF && (b[2] & 0x38) == 0x10) || (b[0] == 0xFF && (b[1] & 0x38) == 0x10);
}
static void one(DWORD pid)
{
    DEBUG_EVENT e; int i, k, n, go = 1; CONTEXT c; DWORD st[1024], v; const char *w;
    nm = nt = 0; hp = NULL;
    if (!DebugActiveProcess(pid)) { fprintf(o, "process %lx: not attached, error %lu\n", pid, GetLastError()); return; }
    while (go && WaitForDebugEvent(&e, 3000)) {
        switch (e.dwDebugEventCode) {
        case CREATE_PROCESS_DEBUG_EVENT: hp = e.u.CreateProcessInfo.hProcess; t[nt].tid = e.dwThreadId; t[nt++].h = e.u.CreateProcessInfo.hThread; module((DWORD)e.u.CreateProcessInfo.lpBaseOfImage, "PROGRAM"); break;
        case CREATE_THREAD_DEBUG_EVENT: if (nt < 200) { t[nt].tid = e.dwThreadId; t[nt++].h = e.u.CreateThread.hThread; } break;
        case LOAD_DLL_DEBUG_EVENT: module((DWORD)e.u.LoadDll.lpBaseOfDll, "?"); break;
        case EXCEPTION_DEBUG_EVENT: go = 0; break;                   /* (the attach breakpoint: all of it is known now) */
        }
        if (go) ContinueDebugEvent(e.dwProcessId, e.dwThreadId, DBG_CONTINUE);
    }
    fprintf(o, "process %lx: %d threads, %d modules\n", pid, nt, nm);
    for (i = 0; i < nt; i++) {
        memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL;
        if (!GetThreadContext(t[i].h, &c)) { fprintf(o, "thread %lx: no context, error %lu\n", t[i].tid, GetLastError()); continue; }
        w = where(c.Eip);
        fprintf(o, "thread %lx: eip %08lx %s eax %lx ebx %lx ecx %lx edx %lx esi %lx edi %lx ebp %lx esp %lx\n  ", t[i].tid, c.Eip, w ? w : "", c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, c.Esp);
        for (n = 0; n < 1024 && rd(c.Esp + n * 4, &v, 4); n++) st[n] = v;
        fprintf(o, "words:"); for (k = 0; k < 12 && k < n; k++) fprintf(o, " %lx", st[k]);
        fprintf(o, "\n  ");
        for (k = 0; k < n; k++) if ((w = where(st[k])) != NULL && called(st[k])) fprintf(o, "%s ", w);
        fprintf(o, "\n"); fflush(o);
    }
}
int main(int argc, char **argv)
{
    int i;
    if (argc < 3 || (o = fopen(argv[1], "w")) == NULL) { printf("THRSTK OUT.TXT PID [PID ...]\n"); return 2; }
    for (i = 2; i < argc; i++) one(strtoul(argv[i], NULL, 0));
    fclose(o);
    return 0;
}
