/* RetroExtender - REX64: fibres as 64-bit code.  Part of kernel32.c.
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
/* The first field is what GetFiberData() of the program's own headers reads.  The switch keeps what a function must keep, on the stack that is left;
   REX64.EXE is told whose stack is used now (it lets stacks grow), and every fibre has its own values of FlsAlloc. */
typedef struct FIB { void *param; u64 rsp, base, limit, dealloc, exc; LPFIBER_START_ROUTINE start; u64 *fls; int thread; } FIB;
u64 WINAPI RexStack(u64 dealloc, u64 limit, u64 base);
static inline void sgs64(u32 o, u64 v) { __asm__ __volatile__("movq %1,%%gs:(%0)" : : "r"((u64)o), "r"(v)); }
#define FIBNOW ((FIB*)gs64(0x20))
void fib_swap(u64 *was, u64 now);
__asm__(".text\n.globl fib_swap\nfib_swap:\n pushq %rbx\n pushq %rbp\n pushq %rsi\n pushq %rdi\n pushq %r12\n pushq %r13\n pushq %r14\n pushq %r15\n subq $184,%rsp\n stmxcsr 160(%rsp)\n fnstcw 164(%rsp)\n"
    " movaps %xmm6,(%rsp)\n movaps %xmm7,16(%rsp)\n movaps %xmm8,32(%rsp)\n movaps %xmm9,48(%rsp)\n movaps %xmm10,64(%rsp)\n movaps %xmm11,80(%rsp)\n movaps %xmm12,96(%rsp)\n movaps %xmm13,112(%rsp)\n movaps %xmm14,128(%rsp)\n movaps %xmm15,144(%rsp)\n"
    " movq %rsp,(%rcx)\n movq %rdx,%rsp\n"
    " movaps (%rsp),%xmm6\n movaps 16(%rsp),%xmm7\n movaps 32(%rsp),%xmm8\n movaps 48(%rsp),%xmm9\n movaps 64(%rsp),%xmm10\n movaps 80(%rsp),%xmm11\n movaps 96(%rsp),%xmm12\n movaps 112(%rsp),%xmm13\n movaps 128(%rsp),%xmm14\n movaps 144(%rsp),%xmm15\n"
    " ldmxcsr 160(%rsp)\n fldcw 164(%rsp)\n addq $184,%rsp\n popq %r15\n popq %r14\n popq %r13\n popq %r12\n popq %rdi\n popq %rsi\n popq %rbp\n popq %rbx\n ret\n");
void fib_run(void); __asm__(".text\n.globl fib_run\nfib_run: subq $32,%rsp\n call fib_main\n int3\n");
void __attribute__((used)) fib_main(void) { FIB *f = FIBNOW; f->start(f->param); ExitThread(0); }
static void fls_swap(FIB *a, FIB *b)                            /* the values of a go into a, those of b come in */
{
    u32 i; if (!a->fls) a->fls = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 1088 * 8); if (!a->fls) return;
    for (i = 0; i < 1088; i++) if (fls_is[i]) { u64 *p = slot(i, 0), v = b->fls ? b->fls[i] : 0; a->fls[i] = p ? *p : 0; if (p || (v && (p = slot(i, 1)))) *p = v; }
}
EXP LPVOID WINAPI ConvertThreadToFiberEx(LPVOID p, DWORD fl)
{
    FIB *f; if (*(u16*)(TEBP + 0x17EE) & 4) { SetLastError(ERROR_ALREADY_FIBER); return 0; } f = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *f); if (!f) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    f->param = p; f->thread = 1; f->dealloc = gs64(0x1478); sgs64(0x20, (u64)f); *(u16*)(TEBP + 0x17EE) |= 4; return f;
}
EXP LPVOID WINAPI ConvertThreadToFiber(LPVOID p) { return ConvertThreadToFiberEx(p, 0); }
EXP BOOL WINAPI IsThreadAFiber(void) { return *(u16*)(TEBP + 0x17EE) >> 2 & 1; }
EXP BOOL WINAPI ConvertFiberToThread(void) { FIB *f = FIBNOW; if (!IsThreadAFiber()) { SetLastError(ERROR_ALREADY_THREAD); return 0; } sgs64(0x20, 0); *(u16*)(TEBP + 0x17EE) &= ~4; if (f->fls) HeapFree(GetProcessHeap(), 0, f->fls); HeapFree(GetProcessHeap(), 0, f); return 1; }
EXP LPVOID WINAPI CreateFiberEx(SIZE_T commit, SIZE_T reserve, DWORD fl, LPFIBER_START_ROUTINE s, LPVOID p)
{
    FIB *f = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *f); u8 *m, *pe = *(u8**)(PEBP + 0x10); u64 top, *q; if (!f) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    pe += *(u32*)(pe + 60); if (!reserve) reserve = *(u64*)(pe + 24 + 72); if (reserve < commit) reserve = (commit + 0xfffff) & ~0xfffffull; if (reserve < 0x10000) reserve = 0x10000; reserve = (reserve + 0xffff) & ~0xffffull; if (commit < 0x4000) commit = 0x4000; commit = (commit + 0xfff) & ~0xfffull; if (commit > reserve - 0x2000) commit = reserve - 0x2000;
    m = VirtualAlloc(0, reserve, MEM_RESERVE, PAGE_READWRITE); if (!m || !VirtualAlloc(m + reserve - commit, commit, MEM_COMMIT, PAGE_READWRITE)) { if (m) VirtualFree(m, 0, MEM_RELEASE); HeapFree(GetProcessHeap(), 0, f); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    top = (u64)m + reserve; f->param = p; f->start = s; f->dealloc = (u64)m; f->limit = top - commit; f->base = top; f->exc = 0;
    q = (u64*)(top - 0x108); *q = (u64)fib_run; q -= 8; q -= 23; *(u32*)((u8*)q + 160) = 0x1F80; *(u16*)((u8*)q + 164) = 0x27F; f->rsp = (u64)q; return f;
}
EXP LPVOID WINAPI CreateFiber(SIZE_T n, LPFIBER_START_ROUTINE s, LPVOID p) { return CreateFiberEx(n, 0, 0, s, p); }
EXP VOID WINAPI SwitchToFiber(LPVOID to)
{
    FIB *a = FIBNOW, *b = to; if (a == b) return; a->base = gs64(8); a->limit = gs64(0x10); a->dealloc = gs64(0x1478); a->exc = gs64(0); fls_swap(a, b);
    sgs64(0x20, (u64)b); sgs64(0, b->exc); RexStack(b->dealloc, b->limit, b->base); fib_swap(&a->rsp, b->rsp);
}
EXP VOID WINAPI DeleteFiber(LPVOID p) { FIB *f = p; if (!f) return; if (f == FIBNOW && IsThreadAFiber()) ExitThread(1); if (!f->thread) VirtualFree((void*)f->dealloc, 0, MEM_RELEASE); if (f->fls) HeapFree(GetProcessHeap(), 0, f->fls); HeapFree(GetProcessHeap(), 0, f); }
