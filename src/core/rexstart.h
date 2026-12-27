/*
 * rexstart.h - REXCORE: what a program's first thread does not catch reaches
 *              the program's own filter on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Part of rexcore.c.  x86 only.
 *
 * Since NT 4.0 the first thread of a program starts inside KERNEL32, whose
 * exception frame hands everything nobody caught to UnhandledExceptionFilter,
 * and so to the filter the program has given to SetUnhandledExceptionFilter:
 * crash reports, the end of an uncaught C++ exception (std::terminate), the
 * signals of programs built with mingw.  Measured on NT 3.1: the first thread
 * starts at the entry point itself with an empty list of frames (fs:[0] = -1),
 * and NT 3.51's KERNEL32 has only the one frame for CreateThread's threads as
 * well.  A program without a frame of its own around main() - every one of
 * mingw's - or with one that lets the unknown pass, as Visual C++ makes it
 * since 2015, ended without a word there: its filter was never asked, while
 * the same exception in a second thread came to it.
 *
 * When a program starts, REXCORE's DllMain runs before the first instruction
 * of the program, and the registers the thread will start with lie on its own
 * stack (the CONTEXT the loader continues with).  The entry point in them is
 * replaced by first_start(), which puts such a frame below everything else and
 * goes on to the program with the stack as it would have found it.
 */
#if defined(__WATCOMC__) && !defined(_WIN64)
void *first_teb(void);
#pragma aux first_teb = "mov eax, fs:[18h]" value [eax] modify exact [eax];
static DWORD g_first_ep, g_first_n;                         /* the program's entry point; words on its stack */
void __cdecl first_unwind(void *frame);
void __cdecl first_start(void);
int __cdecl first_frame(EXCEPTION_RECORD *r, void *frame, CONTEXT *c, void *disp);
int __cdecl first_frame(EXCEPTION_RECORD *r, void *frame, CONTEXT *c, void *disp)
{
    EXCEPTION_POINTERS p; LONG a; DWORD code = r->ExceptionCode;
    (void)disp;
    if (r->ExceptionFlags & 6) return 1;                    /* another exception's way out: nothing to clean up */
    p.ExceptionRecord = r; p.ContextRecord = c;
    a = UnhandledExceptionFilter(&p);
    if (a == EXCEPTION_CONTINUE_EXECUTION) return 0;
    if (a != EXCEPTION_EXECUTE_HANDLER) return 1;           /* (a debugger gets it) */
    first_unwind(frame);                                    /* the "finally" blocks of the program */
    ExitProcess(code);
    return 1;
}
__declspec(naked) void __cdecl first_unwind(void *frame)
{
    __asm {
        push ebp
        push ebx
        push esi
        push edi
        mov eax, [esp + 20]
        push 0
        push 0
        push 0
        push eax
        call dword ptr RtlUnwind
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}
__declspec(naked) void __cdecl first_start(void)
{
    __asm {
        mov ecx, esp
        push offset first_frame
        push dword ptr fs:[0]
        mov fs:[0], esp
        mov edx, g_first_n
    again:
        or edx, edx
        jz go
        dec edx
        push dword ptr [ecx + edx*4]
        jmp again
    go:
        jmp dword ptr g_first_ep
    }
}
/* process start: is the CONTEXT this thread goes on with there?  (NT 3.x's has 204 bytes) */
static void first_thread(LPVOID with_process)
{
    DWORD v = GetVersion(), *t = (DWORD *)first_teb(), hi, p, ep, sp, *slot; BYTE *img = (BYTE *)GetModuleHandleA(NULL);
    if (!with_process || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || g_first_ep || !img) return;
    ep = (DWORD)(ULONG_PTR)img + *(DWORD *)(img + *(DWORD *)(img + 0x3C) + 24 + 16);
    if (ep == (DWORD)(ULONG_PTR)img) return;
    hi = t[1];
    for (p = (hi - 204) & ~3UL; p > (DWORD)(ULONG_PTR)&hi; p -= 4) {
#define FC_(o) (*(DWORD *)(ULONG_PTR)(p + (o)))
        sp = FC_(0xC4);
        if ((FC_(0xBC) & 0xFFFF) != 0x1B || (FC_(0xC8) & 0xFFFF) != 0x23 || sp <= p || sp > hi) continue;
        slot = FC_(0xB8) == ep ? &FC_(0xB8) : FC_(0xB0) == ep ? &FC_(0xB0) : NULL;       /* EIP, or EAX for a start inside KERNEL32 */
        if (!slot) continue;
#undef FC_
        g_first_n = (hi - sp) / 4; if (g_first_n > 3) g_first_n = 3;
        g_first_ep = ep;
        *slot = (DWORD)(ULONG_PTR)first_start;
        return;
    }
    rexc_trace("first thread: the registers it starts with were not found", NULL, ep, hi);
}
#else
#define first_thread(p) ((void)(p))
#endif
