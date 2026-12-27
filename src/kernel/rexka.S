/*
 * RetroExtender - REXK.SYS: the parts written in assembly.
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 * Licensed under the GNU General Public License version 2.
 *
 * Helpers MSVC-built drivers import from NTOSKRNL.EXE that Windows NT 3.1's
 * kernel does not export, with the register conventions of their callers:
 *   - 64-bit arithmetic (_allmul, _alldiv, _aullrem, _allshl, ...);
 *   - _alloca_probe / _chkstk;
 *   - the fastcall Interlocked* functions and RtlU*ByteSwap;
 *   - the calls into a frame's __except filter / handler / __finally code
 *     for _except_handler3 (src/kernel/rexkx.c), _global_unwind2 and
 *     _abnormal_termination.
 */
    .text

/* ---- 64-bit arithmetic: arguments on the stack, callee pops (16 bytes) ---- */
    .globl _rk_impl__allmul
_rk_impl__allmul:                       /* (a, b) -> edx:eax = a * b */
    movl 8(%esp), %eax                  /* a hi */
    movl 16(%esp), %ecx                 /* b hi */
    orl %eax, %ecx
    movl 12(%esp), %ecx                 /* b lo */
    jnz 1f
    movl 4(%esp), %eax                  /* both hi parts zero */
    mull %ecx
    ret $16
1:  pushl %ebx
    mull %ecx                           /* a hi * b lo */
    movl %eax, %ebx
    movl 8(%esp), %eax                  /* a lo */
    mull 20(%esp)                       /* a lo * b hi */
    addl %eax, %ebx
    movl 8(%esp), %eax                  /* a lo */
    mull %ecx                           /* a lo * b lo */
    addl %ebx, %edx
    popl %ebx
    ret $16

/* the division helpers call libgcc's 64-bit division (cdecl) */
    .globl _rk_impl__aulldiv
_rk_impl__aulldiv:
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    call ___udivdi3
    addl $16, %esp
    ret $16

    .globl _rk_impl__aullrem
_rk_impl__aullrem:
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    call ___umoddi3
    addl $16, %esp
    ret $16

    .globl _rk_impl__alldiv
_rk_impl__alldiv:
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    call ___divdi3
    addl $16, %esp
    ret $16

    .globl _rk_impl__allrem
_rk_impl__allrem:
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    call ___moddi3
    addl $16, %esp
    ret $16

/* _aulldvrm / _alldvrm: quotient in edx:eax, remainder in ebx:ecx */
    .globl _rk_impl__aulldvrm
_rk_impl__aulldvrm:
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    call ___umoddi3
    addl $16, %esp
    pushl %edx
    pushl %eax
    pushl 24(%esp)
    pushl 24(%esp)
    pushl 24(%esp)
    pushl 24(%esp)
    call ___udivdi3
    addl $16, %esp
    popl %ecx
    popl %ebx
    ret $16

    .globl _rk_impl__alldvrm
_rk_impl__alldvrm:
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    pushl 16(%esp)
    call ___moddi3
    addl $16, %esp
    pushl %edx
    pushl %eax
    pushl 24(%esp)
    pushl 24(%esp)
    pushl 24(%esp)
    pushl 24(%esp)
    call ___divdi3
    addl $16, %esp
    popl %ecx
    popl %ebx
    ret $16

/* shifts: value in edx:eax, count in cl */
    .globl _rk_impl__allshl
_rk_impl__allshl:
    cmpb $64, %cl
    jae 2f
    cmpb $32, %cl
    jae 1f
    shldl %cl, %eax, %edx
    shll %cl, %eax
    ret
1:  movl %eax, %edx
    xorl %eax, %eax
    andb $31, %cl
    shll %cl, %edx
    ret
2:  xorl %eax, %eax
    xorl %edx, %edx
    ret

    .globl _rk_impl__allshr
_rk_impl__allshr:
    cmpb $64, %cl
    jae 2f
    cmpb $32, %cl
    jae 1f
    shrdl %cl, %edx, %eax
    sarl %cl, %edx
    ret
1:  movl %edx, %eax
    sarl $31, %edx
    andb $31, %cl
    sarl %cl, %eax
    ret
2:  sarl $31, %edx
    movl %edx, %eax
    ret

    .globl _rk_impl__aullshr
_rk_impl__aullshr:
    cmpb $64, %cl
    jae 2f
    cmpb $32, %cl
    jae 1f
    shrdl %cl, %edx, %eax
    shrl %cl, %edx
    ret
1:  movl %edx, %eax
    xorl %edx, %edx
    andb $31, %cl
    shrl %cl, %eax
    ret
2:  xorl %eax, %eax
    xorl %edx, %edx
    ret

/* _alloca_probe / _chkstk: eax = bytes; touch each page down to the new
 * stack top, then return with esp lowered by eax */
    .globl _rk_impl__alloca_probe
    .globl _rk_impl__chkstk
_rk_impl__alloca_probe:
_rk_impl__chkstk:
    pushl %ecx
    leal 8(%esp), %ecx                  /* esp of the caller before the call */
    subl %eax, %ecx                     /* the new top */
    movl %esp, %eax
1:  subl $4096, %eax
    cmpl %ecx, %eax
    jb 2f
    testl %eax, (%eax)
    jmp 1b
2:  testl %eax, (%ecx)
    movl %ecx, %eax                     /* new top */
    popl %ecx
    xchgl %eax, %esp                    /* esp = new top, eax -> return address */
    pushl (%eax)
    ret

/* ---- fastcall interlocked operations (lock prefix: 486 or later) ---- */
    .globl @rk_impl_InterlockedIncrement@4
@rk_impl_InterlockedIncrement@4:
    movl $1, %eax
    lock xaddl %eax, (%ecx)
    incl %eax
    ret

    .globl @rk_impl_InterlockedDecrement@4
@rk_impl_InterlockedDecrement@4:
    movl $-1, %eax
    lock xaddl %eax, (%ecx)
    decl %eax
    ret

    .globl @rk_impl_InterlockedExchange@8
@rk_impl_InterlockedExchange@8:
    movl %edx, %eax
    xchgl %eax, (%ecx)
    ret

    .globl @rk_impl_InterlockedExchangeAdd@8
@rk_impl_InterlockedExchangeAdd@8:
    movl %edx, %eax
    lock xaddl %eax, (%ecx)
    ret

    .globl @rk_impl_InterlockedCompareExchange@12
@rk_impl_InterlockedCompareExchange@12:
    movl 4(%esp), %eax
    lock cmpxchgl %edx, (%ecx)
    ret $4

/* Exfi386Interlocked*Long: ResultNegative 1, ResultZero 0, ResultPositive 2 */
    .globl @rk_impl_Exfi386InterlockedIncrementLong@4
@rk_impl_Exfi386InterlockedIncrementLong@4:
    movl $1, %eax
    lock xaddl %eax, (%ecx)
    incl %eax
    jmp 9f
    .globl @rk_impl_Exfi386InterlockedDecrementLong@4
@rk_impl_Exfi386InterlockedDecrementLong@4:
    movl $-1, %eax
    lock xaddl %eax, (%ecx)
    decl %eax
9:  testl %eax, %eax
    js 1f
    jz 2f
    movl $2, %eax
    ret
1:  movl $1, %eax
    ret
2:  xorl %eax, %eax
    ret

    .globl @rk_impl_ExInterlockedAddLargeStatistic@8
@rk_impl_ExInterlockedAddLargeStatistic@8:
    lock addl %edx, (%ecx)
    lock adcl $0, 4(%ecx)
    ret

/* ExfInterlockedCompareExchange64(dest, &exchange, &comparand) - cmpxchg8b */
    .globl @rk_impl_ExfInterlockedCompareExchange64@12
@rk_impl_ExfInterlockedCompareExchange64@12:
    pushl %ebx
    pushl %esi
    movl %ecx, %esi
    movl (%edx), %ebx
    movl 4(%edx), %ecx
    movl 12(%esp), %eax                 /* &comparand */
    movl 4(%eax), %edx
    movl (%eax), %eax
    lock cmpxchg8b (%esi)
    popl %esi
    popl %ebx
    ret $4

/* ExInterlockedCompareExchange64(dest, &exchange, &comparand, lock) */
    .globl @rk_impl_ExInterlockedCompareExchange64@16
@rk_impl_ExInterlockedCompareExchange64@16:
    pushl %ebx
    pushl %esi
    movl %ecx, %esi
    movl (%edx), %ebx
    movl 4(%edx), %ecx
    movl 12(%esp), %eax
    movl 4(%eax), %edx
    movl (%eax), %eax
    lock cmpxchg8b (%esi)
    popl %esi
    popl %ebx
    ret $8

/* ---- byte order (fastcall) ---- */
    .globl @rk_impl_RtlUshortByteSwap@4
@rk_impl_RtlUshortByteSwap@4:
    movl %ecx, %eax
    xchgb %al, %ah
    ret
    .globl @rk_impl_RtlUlongByteSwap@4
@rk_impl_RtlUlongByteSwap@4:
    movl %ecx, %eax
    bswapl %eax
    ret
    .globl @rk_impl_RtlUlonglongByteSwap@8
@rk_impl_RtlUlonglongByteSwap@8:      /* the 64-bit value is on the stack */
    movl 4(%esp), %edx
    movl 8(%esp), %eax
    bswapl %edx
    bswapl %eax
    ret $8

/* ---- structured exception handling helpers ----
 * rk_seh_call(code, frame_ebp): runs a filter or __finally block of an
 * MSVC frame (they use the frame's ebp) and returns its eax. */
    .globl _rk_seh_call
_rk_seh_call:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    movl 20(%esp), %eax
    movl 24(%esp), %ebp
    call *%eax
    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    ret

/* rk_seh_jump(handler, frame_ebp): enter an __except block; it restores
 * esp from the frame itself and never returns here */
    .globl _rk_seh_jump
_rk_seh_jump:
    movl 4(%esp), %eax
    movl 8(%esp), %ebp
    jmp *%eax

/* _global_unwind2(frame): RtlUnwind up to that registration record */
    .globl _rk_impl__global_unwind2
_rk_impl__global_unwind2:
    pushl %ebp
    movl %esp, %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    pushl %ebp
    pushl $0
    pushl $0
    pushl $1f
    pushl 8(%ebp)
    call *_rk_RtlUnwind
1:  popl %ebp
    popl %edi
    popl %esi
    popl %ebx
    movl %ebp, %esp
    popl %ebp
    ret

/* rk_unwind_mark: the handler of the frame rk_local_unwind registers while
 * it runs __finally blocks for an exception; _abnormal_termination looks
 * for it */
    .globl _rk_unwind_mark
_rk_unwind_mark:
    movl $1, %eax                       /* ExceptionContinueSearch */
    ret

/* rk_local_unwind(reg, stop): call rk_local_unwind_c(reg, stop) inside a
 * registration record whose handler is rk_unwind_mark */
    .globl _rk_local_unwind
_rk_local_unwind:
    pushl %ebp
    movl %esp, %ebp
    pushl 12(%ebp)                      /* [esp+12] stop */
    pushl 8(%ebp)                       /* [esp+8]  reg */
    pushl $_rk_unwind_mark              /* [esp+4]  handler */
    pushl %fs:0                         /* [esp]    next */
    movl %esp, %fs:0
    pushl 12(%ebp)
    pushl 8(%ebp)
    call _rk_local_unwind_c
    addl $8, %esp
    popl %eax
    movl %eax, %fs:0
    movl %ebp, %esp
    popl %ebp
    ret

    .globl _rk_impl__abnormal_termination
_rk_impl__abnormal_termination:
    xorl %eax, %eax
    movl %fs:0, %ecx
    cmpl $_rk_unwind_mark, 4(%ecx)
    jne 1f
    movl $1, %eax
1:  ret

/* RexKDriverEntry: the entry of a driver REXLDR /PREPSYS gave a stub on
 * NT 3.x - "mov eax, <the driver's own DriverEntry>; jmp [REXK!RexKDriverEntry]".
 * Stack: return address, DriverObject, RegistryPath. */
    .globl _rk_impl_RexKDriverEntry
_rk_impl_RexKDriverEntry:
    pushl 8(%esp)                       /* RegistryPath */
    pushl 8(%esp)                       /* DriverObject */
    pushl %eax                          /* the driver's entry */
    call _rk_driver_entry_c@12
    ret $8
