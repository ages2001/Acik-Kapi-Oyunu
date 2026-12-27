/*
 * RetroExtender - REXSHIM: pseudo consoles before Windows 10 (1809)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 *   kernel32  CreatePseudoConsole ResizePseudoConsole ClosePseudoConsole
 *             ReleasePseudoConsole
 *             RexPtyOf RexPtyRun (REXCORE's CreateProcess, for a program that
 *             is started with PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE)
 *
 * The terminal of Visual Studio Code, and most terminal windows written since
 * 2018, are made with these: "Cannot launch conpty".  Here a process of
 * RetroExtender's own (REXNONE.EXE /PTY, src/loader/rexpty.c) has a hidden
 * console and does what Windows 10's console host does; this file starts it,
 * tells it the size and has it start the programs.  REXCORE has prepared the
 * program as for any CreateProcess before it comes here.
 *
 * The environment and the current folder are this process's when the program
 * names none, not the ones the host was started with.
 *
 * Not there: PSEUDOCONSOLE_INHERIT_CURSOR (the screen begins empty), and
 * handles a program inherits without naming them as its standard handles: the
 * program is the host's child.  AttachConsole does not reach the console.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "attrlist.h"
#include "rexpty.h"
#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define PC_MAGIC369 0x43505852UL
typedef struct { DWORD magic; HANDLE proc, map, req, size, shut, ans; REXPTY *p; CRITICAL_SECTION cs; } PC369;
typedef HRESULT (WINAPI *CR369)(COORD, HANDLE, HANDLE, DWORD, void **);
typedef HRESULT (WINAPI *RS369)(void *, COORD);
typedef void (WINAPI *CL369)(void *);
static HRESULT hr369(DWORD e) { return e ? (HRESULT)(0x80070000UL | (e & 0xFFFF)) : E_FAIL; }
static PC369 *pc369(void *h) { PC369 *c = (PC369 *)h; return c && !IsBadReadPtr(c, sizeof *c) && c->magic == PC_MAGIC369 ? c : NULL; }
static DWORD give369(HANDLE h, HANDLE to, BOOL inh) { HANDLE x = NULL; return h && h != INVALID_HANDLE_VALUE && DuplicateHandle(GetCurrentProcess(), h, to, &x, 0, inh, DUPLICATE_SAME_ACCESS) ? (DWORD)(ULONG_PTR)x : 0; }
static void end369(PC369 *c)
{
    c->magic = 0;
    if (c->p) UnmapViewOfFile(c->p);
    if (c->map) CloseHandle(c->map); if (c->req) CloseHandle(c->req); if (c->size) CloseHandle(c->size); if (c->shut) CloseHandle(c->shut); if (c->ans) CloseHandle(c->ans);
    if (c->proc) { if (WaitForSingleObject(c->proc, 0) != WAIT_OBJECT_0) TerminateProcess(c->proc, 0); CloseHandle(c->proc); }
    DeleteCriticalSection(&c->cs); HeapFree(GetProcessHeap(), 0, c);
}
/* the host has answered (or is gone) */
static int answer369(PC369 *c, DWORD ms) { HANDLE h[2]; h[0] = c->ans; h[1] = c->proc; return WaitForMultipleObjects(2, h, FALSE, ms) == WAIT_OBJECT_0; }

REXAPI HRESULT WINAPI rex_CreatePseudoConsole(COORD size, HANDLE in, HANDLE out, DWORD flags, void **ph)
{
    static LONG count; char name[40], n[48], app[MAX_PATH], cmd[MAX_PATH + 64]; PC369 *c; STARTUPINFOA si; PROCESS_INFORMATION pi; int k; DWORD e; CR369 f = (CR369)rexl_proc("KERNEL32.DLL", "CreatePseudoConsole");
    if (f) return f(size, in, out, flags, ph);
    if (!ph) return E_INVALIDARG;
    *ph = NULL;
    if (size.X <= 0 || size.Y <= 0) return E_INVALIDARG;
    k = (int)GetEnvironmentVariableA("REX_LDR", app, MAX_PATH - 12); if (k <= 0 || k >= MAX_PATH - 12) return hr369(ERROR_FILE_NOT_FOUND);
    while (k > 0 && app[k - 1] != '\\') k--;
    lstrcpyA(app + k, "REXNONE.EXE"); if (GetFileAttributesA(app) == 0xFFFFFFFFUL) return hr369(ERROR_FILE_NOT_FOUND);
    if (!(c = (PC369 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *c))) return E_OUTOFMEMORY;
    c->magic = PC_MAGIC369; InitializeCriticalSection(&c->cs);
    wsprintfA(name, "REXPTY%lx-%lx", GetCurrentProcessId(), rexl_add(&count, 1));
    c->map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, PTY_SIZE, name);
    c->p = c->map ? (REXPTY *)MapViewOfFile(c->map, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, 0) : NULL;
    wsprintfA(n, "%sq", name); c->req = CreateEventA(NULL, FALSE, FALSE, n); wsprintfA(n, "%ss", name); c->size = CreateEventA(NULL, FALSE, FALSE, n);
    wsprintfA(n, "%sc", name); c->shut = CreateEventA(NULL, FALSE, FALSE, n); wsprintfA(n, "%sa", name); c->ans = CreateEventA(NULL, FALSE, FALSE, n);
    if (!c->p || !c->req || !c->size || !c->shut || !c->ans) { e = GetLastError(); end369(c); return hr369(e); }
    c->p->magic = PTY_MAGIC; c->p->cols = (DWORD)size.X; c->p->rows = (DWORD)size.Y;
    wsprintfA(cmd, "\"%s\" /PTY %s", app, name);
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; si.lpTitle = name;
    /* (suspended: the handles are put into it before it looks for them; by its name as well: NT 3.x takes no quoted one from a command line) */
    if (!CreateProcessA(app, cmd, NULL, NULL, FALSE, CREATE_NEW_CONSOLE | CREATE_SUSPENDED, NULL, NULL, &si, &pi)) { e = GetLastError(); rexsh_trace("pseudo console: its host does not start", app, e, 0); end369(c); return hr369(e); }
    c->proc = pi.hProcess;
    c->p->in = give369(in, pi.hProcess, FALSE); c->p->out = give369(out, pi.hProcess, FALSE); { HANDLE me = NULL; if (DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), pi.hProcess, &me, SYNCHRONIZE, FALSE, 0)) c->p->parent = (DWORD)(ULONG_PTR)me; }       /* (its own handle is -1: not one give369 takes) */
    if (!c->p->in || !c->p->out || !c->p->parent) { e = GetLastError(); CloseHandle(pi.hThread); end369(c); return hr369(e ? e : ERROR_INVALID_HANDLE); }
    ResumeThread(pi.hThread); CloseHandle(pi.hThread);
    if (!answer369(c, 60000) || c->p->state != 1) { e = c->p->err; rexsh_trace("pseudo console: its host has no console", name, e, (DWORD)c->p->state); end369(c); return hr369(e); }
    rexsh_trace("pseudo console", name, MAKELONG(size.X, size.Y), flags);
    *ph = c;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_ResizePseudoConsole(void *h, COORD size)
{
    PC369 *c = pc369(h); RS369 f = (RS369)rexl_proc("KERNEL32.DLL", "ResizePseudoConsole");
    if (f) return f(h, size);
    if (!c || size.X <= 0 || size.Y <= 0) return E_INVALIDARG;
    if (WaitForSingleObject(c->proc, 0) == WAIT_OBJECT_0) return hr369(ERROR_BROKEN_PIPE);
    c->p->cols = (DWORD)size.X; c->p->rows = (DWORD)size.Y; SetEvent(c->size);
    return S_OK;
}
REXAPI void WINAPI rex_ClosePseudoConsole(void *h)
{
    PC369 *c = pc369(h); CL369 f = (CL369)rexl_proc("KERNEL32.DLL", "ClosePseudoConsole");
    if (f) { f(h); return; }
    if (!c) return;
    SetEvent(c->shut); WaitForSingleObject(c->proc, 3000);                                             /* (it may be stuck in a pipe nobody reads: end369 ends it) */
    end369(c);
}
/* Windows 11: the console ends with its last program.  Here it stays until it is closed: nothing to do is the truth */
REXAPI HRESULT WINAPI rex_ReleasePseudoConsole(void *h)
{
    RS369 f = (RS369)rexl_proc("KERNEL32.DLL", "ReleasePseudoConsole");
    if (f) return ((HRESULT (WINAPI *)(void *))f)(h);
    return pc369(h) ? S_OK : E_INVALIDARG;
}

/* ---- for REXCORE ------------------------------------------------------------ */
/* the pseudo console a STARTUPINFOEX names, or NULL */
REXAPI void *WINAPI rex_RexPtyOf(const void *si)
{
    const STARTUPINFOA *s = (const STARTUPINFOA *)si; const RXAL *l; DWORD i;
    if (!s || s->cb < sizeof(STARTUPINFOA) + sizeof(PVOID)) return NULL;
    l = *(const RXAL * const *)((const BYTE *)si + sizeof(STARTUPINFOA));
    if (l) for (i = 0; i < l->count && i < l->size; i++) if (l->a[i].attr == 0x00020016UL) return pc369(l->a[i].value);
    return NULL;
}
static DWORD room369(REXPTY *p, DWORD *at, const void *s, DWORD n, int *bad)
{
    DWORD a = (*at + 7) & ~7UL;
    if (!s) return 0xFFFFFFFFUL;
    if (n > PTY_DATA || a + n > PTY_DATA) { *bad = 1; return 0xFFFFFFFFUL; }
    memcpy(p->data + a, s, n); *at = a + n;
    return a;
}
REXAPI BOOL WINAPI rex_RexPtyRun(void *h, const void *app, const void *cmd, int wide, DWORD flags, const void *env, const void *dir, const STARTUPINFOA *si, LPPROCESS_INFORMATION pi)
{
    PC369 *c = pc369(h); REXPTY *p; DWORD at = 0, e = 0, w = wide ? 2 : 1; int bad = 0, i; char here[MAX_PATH]; WCHAR herew[MAX_PATH]; char *own = NULL; BOOL ok = FALSE;
#define LEN(s) (!(s) ? 0 : wide ? ((DWORD)lstrlenW((const WCHAR *)(s)) + 1) * w : (DWORD)lstrlenA((const char *)(s)) + 1)
    if (!c || !pi) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    EnterCriticalSection(&c->cs); p = c->p;
    if (!dir) { if (wide ? GetCurrentDirectoryW(MAX_PATH, herew) - 1 < MAX_PATH - 1 : GetCurrentDirectoryA(MAX_PATH, here) - 1 < MAX_PATH - 1) dir = wide ? (const void *)herew : here; }
    p->uenv = env && (flags & 0x400UL) ? 1 : 0;
    if (!env) {                                                /* NT 3.1 has only the name without a letter, and nothing to give it back with */
        typedef char *(WINAPI *GE)(void); GE g = (GE)rexl_proc("KERNEL32.DLL", "GetEnvironmentStringsA"); if (!g) g = (GE)rexl_proc("KERNEL32.DLL", "GetEnvironmentStrings");
        env = own = g ? g() : NULL;
    }
    { DWORD n = 0; if (env) { if (p->uenv) { const WCHAR *q = (const WCHAR *)env; while (q[n] || q[n + 1]) n++; n = (n + 2) * 2; } else { const char *q = (const char *)env; while (q[n] || q[n + 1]) n++; n += 2; } }
      p->env = room369(p, &at, env, n, &bad); p->nenv = n; }
    p->app = room369(p, &at, app, LEN(app), &bad); p->cmd = room369(p, &at, cmd, LEN(cmd), &bad); p->dir = room369(p, &at, dir, LEN(dir), &bad);
    if (own) { typedef BOOL (WINAPI *FE)(char *); FE g = (FE)rexl_proc("KERNEL32.DLL", "FreeEnvironmentStringsA"); if (g) g(own); }
    p->wide = (DWORD)wide; p->flags = flags; p->siflags = si ? si->dwFlags : 0; p->show = si ? si->wShowWindow : 0;
    for (i = 0; i < 3; i++) p->std[i] = si && (si->dwFlags & STARTF_USESTDHANDLES) ? give369(i == 0 ? si->hStdInput : i == 1 ? si->hStdOutput : si->hStdError, c->proc, TRUE) : 0;
    p->ok = 0; p->werr = 0;
    if (bad) e = ERROR_FILENAME_EXCED_RANGE;
    else {
        ResetEvent(c->ans); SetEvent(c->req);
        if (!answer369(c, 120000)) e = ERROR_BROKEN_PIPE;
        else if (!p->ok) e = p->werr ? p->werr : ERROR_GEN_FAILURE;
        else {
            memset(pi, 0, sizeof *pi); pi->dwProcessId = p->pid; pi->dwThreadId = p->tid; ok = TRUE;
            if (!DuplicateHandle(c->proc, (HANDLE)(ULONG_PTR)p->proc, GetCurrentProcess(), &pi->hProcess, 0, FALSE, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE) ||
                !DuplicateHandle(c->proc, (HANDLE)(ULONG_PTR)p->thread, GetCurrentProcess(), &pi->hThread, 0, FALSE, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE)) { e = GetLastError(); if (pi->hProcess) { TerminateProcess(pi->hProcess, 1); CloseHandle(pi->hProcess); } memset(pi, 0, sizeof *pi); ok = FALSE; }
        }
    }
    rexsh_trace(ok ? "pseudo console: a program started in it" : "pseudo console: a program does not start", "", ok ? pi->dwProcessId : e, flags);
    LeaveCriticalSection(&c->cs);
    SetLastError(e);
    return ok;
}
