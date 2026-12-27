/*
 * RetroExtender - REXSHIM: a thread that waits for a pipe can be called back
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
 *   kernel32  CancelSynchronousIo (Windows Vista), and for its sake ReadFile
 *             on a pipe without an OVERLAPPED (shimapi26.c asks here)
 *
 * libuv - Node.js, Electron, and what is built with it - reads the output of
 * a child process in a thread that sits in ReadFile, and calls it back with
 * CancelSynchronousIo when the pipe is to be closed, again and again until
 * that thread has said that it is out of the call.  Before Windows Vista
 * nothing gets a thread out of such a read from outside, only its own end:
 * the kernel waits for the pipe and for nothing else.  Visual Studio Code,
 * closed on Windows NT 3.1, stayed in that loop with the whole processor
 * (measured).
 *
 * So the thread does not go into the kernel before there is something to
 * read: it looks (PeekNamedPipe) and waits for an event of its own in
 * between, not at all at first, longer when nothing comes for long; the
 * event is what CancelSynchronousIo sets.  The read then ends with
 * ERROR_OPERATION_ABORTED, as on later systems.  That is done only in a
 * process with a module that has CancelSynchronousIo, imported or asked for
 * with GetProcAddress (REXCORE tells it: RexSyncCancelUsed); every other
 * program reads as before.
 *
 * Not called back (ERROR_NOT_FOUND, "nothing to cancel", as for a thread that
 * waits for nothing): writes, opening a file, consoles, and pipes that carry
 * messages - there a message of no bytes cannot be told from none.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

DWORD WINAPI rex_GetThreadId(HANDLE t);                                      /* shimapi9.c */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

typedef struct { LONG volatile used, waits, cancel; DWORD tid; HANDLE ev; } RD367;
#define RDN367 64
static RD367 g_rd[RDN367];
static LONG volatile g_want367;

/* does this module import it?  (under any DLL's name: the import is bound to REXSHIM) */
static int has367(HMODULE m)
{
    const BYTE *b = (const BYTE *)m; const IMAGE_NT_HEADERS *nt; const IMAGE_IMPORT_DESCRIPTOR *d; const ULONG_PTR *t; DWORD size; int i;
    if (!b || IsBadReadPtr(b, 0x40) || *(const WORD *)b != 0x5A4D) return 0;
    nt = (const IMAGE_NT_HEADERS *)(b + *(const LONG *)(b + 0x3C));
    if (IsBadReadPtr(nt, sizeof *nt) || nt->Signature != 0x4550 || nt->OptionalHeader.NumberOfRvaAndSizes < 2) return 0;
    size = nt->OptionalHeader.SizeOfImage; i = 0;
    if (!nt->OptionalHeader.DataDirectory[1].VirtualAddress || nt->OptionalHeader.DataDirectory[1].VirtualAddress >= size) return 0;
    for (d = (const IMAGE_IMPORT_DESCRIPTOR *)(b + nt->OptionalHeader.DataDirectory[1].VirtualAddress); i < 512 && !IsBadReadPtr(d, sizeof *d) && d->Name; d++, i++) {
        DWORD o = d->OriginalFirstThunk;
        if (!o || o >= size) continue;                                       /* (bound without a list of names: nothing to see) */
        for (t = (const ULONG_PTR *)(b + o); !IsBadReadPtr(t, sizeof *t) && *t; t++) {
            const char *n;
            if (*t >= size) continue;                                        /* by number, or an address already */
            n = (const char *)(b + *t + 2);
            if (!IsBadReadPtr(n, 20) && n[0] == 'C' && !memcmp(n, "CancelSynchronousIo", 20)) return 1;
        }
    }
    return 0;
}
#if !defined(_WIN64)
#if defined(__WATCOMC__)
void *teb367_(void);
#pragma aux teb367_ = "mov eax, fs:[18h]" value [eax] modify exact [eax];
#define TEB367() teb367_()
#else
#define TEB367() ((void *)NtCurrentTeb())
#endif
#endif
/* is there such a module in this process?  Modules that came later are looked at as well: at most once in two seconds. */
static int want367(void)
{
    static DWORD last; static LONG busy; DWORD now;
    if (g_want367) return g_want367 > 0;
    now = GetTickCount();
    if (last && now - last < 2000) return 0;
    if (InterlockedExchange(&busy, 1)) return 0;
    last = now | 1;
    if (has367(GetModuleHandleA(NULL))) { g_want367 = 1; rexsh_trace("reads of pipes can be called back (CancelSynchronousIo)", "the program", 0, 0); }
#if !defined(_WIN64)
    else if (!(GetVersion() & 0x80000000UL)) {                               /* the loader's list (shimapi227.c has the same) */
        static HMODULE seen[256]; static int n; int i, k; BYTE *peb = *(BYTE **)((BYTE *)TEB367() + 0x30), *ldr = peb ? *(BYTE **)(peb + 0x0C) : NULL; LIST_ENTRY *h, *e;
        if (ldr) for (h = (LIST_ENTRY *)(ldr + 0x0C), e = h->Flink, i = 0; e && e != h && i < 1024 && !IsBadReadPtr(e, 0x20); e = e->Flink, i++) {
            HMODULE m = *(HMODULE *)((BYTE *)e + 0x18);
            for (k = 0; k < n && seen[k] != m; k++) ;
            if (k < n || !m) continue;
            if (n < 256) seen[n++] = m;
            if (has367(m)) { g_want367 = 1; rexsh_trace("reads of pipes can be called back (CancelSynchronousIo)", "a DLL", (DWORD)(ULONG_PTR)m, 0); break; }
        }
    }
#endif
    InterlockedExchange(&busy, 0);
    return g_want367 > 0;
}
/* REXCORE: the program has asked GetProcAddress for it */
REXAPI void WINAPI rex_RexSyncCancelUsed(void) { g_want367 = 1; }

/* before a read without an OVERLAPPED.  1: go on, 0: *r is the answer (called back) */
int rexsh_syncread(HANDLE h, BOOL *r)
{
    RD367 *s = NULL; DWORD avail, fl, wait, e = GetLastError(), me = GetCurrentThreadId(); int i, go = 1, n = 0;
    if (!want367() || GetFileType(h) != FILE_TYPE_PIPE) return 1;
    if (!(PeekNamedPipe)(h, NULL, 0, NULL, &avail, NULL) || avail) { SetLastError(e); return 1; }      /* something is there, or its error */
    fl = 0; if ((GetNamedPipeInfo)(h, &fl, NULL, NULL, NULL) && (fl & PIPE_TYPE_MESSAGE)) return 1;
    fl = 0; if ((GetNamedPipeHandleStateA)(h, &fl, NULL, NULL, NULL, NULL, 0) && (fl & PIPE_NOWAIT)) return 1;
    for (i = 0; i < RDN367; i++) if (!g_rd[i].used && !InterlockedExchange((LONG *)&g_rd[i].used, 1)) { s = &g_rd[i]; break; }
    if (!s) return 1;
    if (!s->ev) s->ev = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!s->ev) { InterlockedExchange((LONG *)&s->used, 0); return 1; }
    ResetEvent(s->ev); s->cancel = 0; s->tid = me; InterlockedExchange((LONG *)&s->waits, 1);
    for (;;) {                                                                             /* (counted, not timed: every GetTickCount is a call into the kernel on NT 3.1) */
        if ((DWORD)s->cancel == me) { go = 0; break; }
        if (!(PeekNamedPipe)(h, NULL, 0, NULL, &avail, NULL) || avail) break;
        n++; wait = n < 20 ? 0 : n < 60 ? 1 : n < 200 ? 10 : n < 1000 ? 30 : 60;      /* (the one that answers may only need the processor: the shortest wait is a tick of 10 or 15 ms) */
        if (!wait) Sleep(0); else WaitForSingleObject(s->ev, wait);
    }
    InterlockedExchange((LONG *)&s->waits, 0);
    if (go && (DWORD)s->cancel == me) go = 0;                                              /* (told so a moment ago: whoever called back relies on it) */
    s->tid = 0; InterlockedExchange((LONG *)&s->used, 0);
    if (!go) { *r = FALSE; SetLastError(ERROR_OPERATION_ABORTED); } else SetLastError(e);
    return go;
}

REXAPI BOOL WINAPI rex_CancelSynchronousIo(HANDLE thread)
{
    typedef BOOL (WINAPI *P)(HANDLE); P f = (P)rexl_proc("KERNEL32.DLL", "CancelSynchronousIo"); DWORD t; int i;
    if (f) return f(thread);
    t = rex_GetThreadId(thread);
    if (!t) { if (GetLastError() != ERROR_ACCESS_DENIED) SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    for (i = 0; i < RDN367; i++)
        if (g_rd[i].used && g_rd[i].tid == t && g_rd[i].waits) {
            InterlockedExchange((LONG *)&g_rd[i].cancel, (LONG)t);
            if (g_rd[i].waits && g_rd[i].tid == t) { SetEvent(g_rd[i].ev); return TRUE; }
        }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}
