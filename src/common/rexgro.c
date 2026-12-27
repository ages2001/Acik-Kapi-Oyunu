/*
 * rexgro.c - RetroExtender: stack probing for the Open Watcom builds
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The x86 binaries are built with -s (no __CHK stack checks: the run-time
 * library checks against the thread's stack bounds as it recorded them, which
 * is wrong on a fiber's stack - Electron runs its main function on one) and
 * -sg: a function whose frame is a page or larger calls __GRO with its size
 * first.  The library's __GRO goes through the same bounds; this one touches
 * the stack a page at a time from the caller's stack pointer down, so that
 * Windows commits it page by page through the guard page, whatever stack
 * the code runs on.  Without it a large frame on a new thread's stack (a few
 * pages committed) skips the guard page: the access fault cannot even be
 * reported on that stack and the process ends (exit code 80h on NT 3.1,
 * measured with a 16 KB frame on the IP Helper watcher thread).
 *
 * Called as  push <frame size + 4>; call __GRO  with every register live;
 * removes its argument.
 */
#ifdef __WATCOMC__
#pragma aux __GRO "__GRO"
void __declspec(naked) __GRO(void)
{
    _asm {
        push    eax
        push    ecx
        mov     eax, [esp+12]
        lea     ecx, [esp+16]
    next:
        cmp     eax, 4096
        jb      done
        sub     ecx, 4096
        sub     eax, 4096
        test    dword ptr [ecx], eax
        jmp     next
    done:
        pop     ecx
        pop     eax
        ret     4
    }
}
#else
typedef int rexgro_unused;
#endif
