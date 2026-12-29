/*
 * shimapi461.c - RetroExtender shim, batch 461: a Gecko program's child process is on the line at once
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Firefox (seen with 115 ESR) gives each new process of web content ten seconds, from its start to the moment it opens the pipe to
 * the main process; there is no setting for it.  The child loads all of XUL.DLL (115 MB) before that.  On a slow machine, or a busy
 * one, the ten seconds pass; the main process closes the pipe, ends the child and shows an empty page or "Your tab just crashed",
 * for the New Tab page, for every address, and for the settings, which wait for the same (measured on Windows 2000: 12 s and more;
 * XP the same).
 *
 * What the main process waits for is only that somebody opens the pipe.  Its name is on the child's command line
 * (-contentproc --channel="PID.N.RANDOM\SECRET"; the pipe is \\.\pipe\chrome.PID.N.RANDOM without its last digit, which Gecko cuts
 * off on both sides).  So the child's end is opened here, in the main process, before it starts the child, and given to the child
 * as soon as there is one; the child gets it when it asks for the pipe.  (To open it at the very start of the child was not enough:
 * on XP with 512 MB it took 17 s until its first DLL ran.)  A child that ends before it has asked takes its end along, and the
 * main process hears of it as it always did.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"
#undef CreateFileA
#undef CloseHandle
#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#define HOW461 (SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION | FILE_FLAG_OVERLAPPED)        /* as Gecko opens it (ipc_channel_win.cc) */
static const char g_pre461[] = "\\\\.\\pipe\\chrome.";
/* what both processes know of one pipe, in a section named after it: state 0 the child's end is on its way, 1 it is there (h: in the
 * child), 2 there is none, 3 the child has it */
typedef struct { LONG state; DWORD h, pid; } SH461;
typedef struct { char name[MAX_PATH]; HANDLE end, map; SH461 *s; } L461;
static HANDLE g_map461[16]; static LONG g_at461;                      /* the last ones: kept until their place is needed */
static int old461(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 6; }
static void sect461(const char *pipe, char *o) { lstrcpyA(o, "REXLINE."); lstrcatA(o, pipe + sizeof g_pre461 - 1); }

/* CreateProcess (REXCORE, shimapi62.c) with this command line: before it.  NULL: nothing to do */
REXAPI void *WINAPI rex_RexLineBefore(LPCWSTR cmd)
{
    static const WCHAR a1[] = L" -contentproc ", a2[] = L" --channel="; const WCHAR *p, *q; L461 *l; int i, k; char sn[MAX_PATH + 16]; SECURITY_DESCRIPTOR sd; SECURITY_ATTRIBUTES sa; DWORD e;
    if (!cmd || !old461()) return NULL;
    for (p = cmd; *p; p++) if (*p == ' ' && p[1] == '-' && p[2] == 'c') { for (i = 0; a1[i] && p[i] == a1[i]; i++) ; if (!a1[i]) break; }
    if (!*p) return NULL;
    for (q = p; *q; q++) if (*q == ' ' && q[1] == '-' && q[2] == '-') { for (i = 0; a2[i] && q[i] == a2[i]; i++) ; if (!a2[i]) break; }
    if (!*q) return NULL;
    q += 11; if (*q == '"') q++;
    e = GetLastError(); l = (L461 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *l); if (!l) { SetLastError(e); return NULL; }
    lstrcpyA(l->name, g_pre461); i = (int)sizeof g_pre461 - 1;
    while (((*q >= '0' && *q <= '9') || *q == '.') && i < MAX_PATH - 1) l->name[i++] = (char)*q++;
    l->end = INVALID_HANDLE_VALUE;
    if (*q == '\\' && i > (int)sizeof g_pre461 + 4) for (k = i - 1; k <= i && l->end == INVALID_HANDLE_VALUE; k++) {
        char c = l->name[k]; l->name[k] = 0; l->end = CreateFileA(l->name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, HOW461, NULL); if (l->end == INVALID_HANDLE_VALUE) l->name[k] = c;
    }
    if (l->end != INVALID_HANDLE_VALUE) {                             /* (a child with few rights shall be able to read it: no list of who may) */
        InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION); SetSecurityDescriptorDacl(&sd, TRUE, NULL, FALSE); sa.nLength = sizeof sa; sa.lpSecurityDescriptor = &sd; sa.bInheritHandle = FALSE;
        sect461(l->name, sn); l->map = CreateFileMappingA(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(SH461), sn);
        l->s = l->map ? (SH461 *)MapViewOfFile(l->map, FILE_MAP_WRITE, 0, 0, sizeof(SH461)) : NULL;
        if (l->s) { rexsh_trace("the child's end of its pipe opened", l->name, (DWORD)(ULONG_PTR)l->end, 0); SetLastError(e); return l; }
        if (l->map) CloseHandle(l->map);
        CloseHandle(l->end);
    }
    HeapFree(GetProcessHeap(), 0, l); SetLastError(e); return NULL;
}
/* after it */
REXAPI void WINAPI rex_RexLineAfter(void *st, BOOL ok, HANDLE child)
{
    L461 *l = (L461 *)st; HANDLE h = NULL, was; DWORD e = GetLastError(); LONG i;
    if (!l) return;
    if (ok && child && DuplicateHandle(GetCurrentProcess(), l->end, child, &h, 0, FALSE, DUPLICATE_SAME_ACCESS)) { l->s->h = (DWORD)(ULONG_PTR)h; InterlockedExchange(&l->s->state, 1); }
    else { rexsh_trace("the child did not get its end of the pipe", l->name, ok, GetLastError()); InterlockedExchange(&l->s->state, 2); }
    CloseHandle(l->end); UnmapViewOfFile(l->s);
    i = InterlockedIncrement(&g_at461) & 15; was = g_map461[i]; g_map461[i] = l->map; if (was) CloseHandle(was);
    HeapFree(GetProcessHeap(), 0, l); SetLastError(e);
}
/* CreateFile in the child: is it that one?  NULL: no */
HANDLE rexsh_line_w(LPCWSTR n, DWORD acc, DWORD disp, DWORD fl)
{
    char a[MAX_PATH], sn[MAX_PATH + 16]; HANDLE m, h = NULL; SH461 *s; DWORD e, t; int i;
    if (!n || n[0] != '\\' || n[1] != '\\' || n[4] != 'p' || acc != (GENERIC_READ | GENERIC_WRITE) || disp != OPEN_EXISTING || !(fl & FILE_FLAG_OVERLAPPED) || !old461()) return NULL;
    for (i = 0; g_pre461[i]; i++) if (n[i] != (WCHAR)g_pre461[i]) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, n, -1, a, MAX_PATH, NULL, NULL)) return NULL;
    e = GetLastError(); sect461(a, sn); m = OpenFileMappingA(FILE_MAP_WRITE, FALSE, sn);
    if (m && (s = (SH461 *)MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, sizeof(SH461))) != NULL) {
        for (t = GetTickCount(); !*(volatile LONG *)&s->state && GetTickCount() - t < 60000; ) Sleep(10);      /* (this process runs before CreateProcess has come back) */
        if (*(volatile LONG *)&s->state == 1) { h = (HANDLE)(ULONG_PTR)s->h; InterlockedExchange(&s->state, 3); }
        UnmapViewOfFile(s);
    }
    if (m) CloseHandle(m);
    if (h) rexsh_trace("its end of the pipe was there already", a, (DWORD)(ULONG_PTR)h, 0);
    SetLastError(h ? 0 : e); return h;
}
