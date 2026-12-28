/* RetroExtender - REX64: what Wine's C runtime wants of Wine's own debugging functions and start-up: errors go to REX64's trace
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <stdarg.h>
unsigned long long __stdcall RexTrace(const char *s, unsigned long long v);
unsigned char __cdecl __wine_dbg_get_channel_flags(void *c) { return 3; }        /* ERR, FIXME */
const char *__cdecl __wine_dbg_strdup(const char *s) { return s; }
int __cdecl __wine_dbg_output(const char *s) { RexTrace(s, 0); return 0; }
int __cdecl __wine_dbg_header(int cls, void *ch, const char *fn) { RexTrace(fn, cls); return 0; }
/* setjmp, longjmp: the buffer as Microsoft's x64 compilers know it (frame, rbx, rsp, rbp, rsi, rdi, r12 - r15, rip, mxcsr / fpcw, xmm6 - xmm15) */
__asm__(".text\n.globl _setjmp\n.globl _setjmpex\n_setjmp:\n_setjmpex:\n movq %rdx,(%rcx)\n movq %rbx,8(%rcx)\n leaq 8(%rsp),%rax\n movq %rax,16(%rcx)\n movq %rbp,24(%rcx)\n movq %rsi,32(%rcx)\n movq %rdi,40(%rcx)\n"
    " movq %r12,48(%rcx)\n movq %r13,56(%rcx)\n movq %r14,64(%rcx)\n movq %r15,72(%rcx)\n movq (%rsp),%rax\n movq %rax,80(%rcx)\n stmxcsr 88(%rcx)\n fnstcw 92(%rcx)\n"
    " movdqu %xmm6,0x60(%rcx)\n movdqu %xmm7,0x70(%rcx)\n movdqu %xmm8,0x80(%rcx)\n movdqu %xmm9,0x90(%rcx)\n movdqu %xmm10,0xA0(%rcx)\n movdqu %xmm11,0xB0(%rcx)\n movdqu %xmm12,0xC0(%rcx)\n movdqu %xmm13,0xD0(%rcx)\n movdqu %xmm14,0xE0(%rcx)\n movdqu %xmm15,0xF0(%rcx)\n xorl %eax,%eax\n ret\n"
    ".globl rex_jump\nrex_jump:\n movslq %edx,%rax\n movq 8(%rcx),%rbx\n movq 24(%rcx),%rbp\n movq 32(%rcx),%rsi\n movq 40(%rcx),%rdi\n movq 48(%rcx),%r12\n movq 56(%rcx),%r13\n movq 64(%rcx),%r14\n movq 72(%rcx),%r15\n ldmxcsr 88(%rcx)\n"
    " movdqu 0x60(%rcx),%xmm6\n movdqu 0x70(%rcx),%xmm7\n movdqu 0x80(%rcx),%xmm8\n movdqu 0x90(%rcx),%xmm9\n movdqu 0xA0(%rcx),%xmm10\n movdqu 0xB0(%rcx),%xmm11\n movdqu 0xC0(%rcx),%xmm12\n movdqu 0xD0(%rcx),%xmm13\n movdqu 0xE0(%rcx),%xmm14\n movdqu 0xF0(%rcx),%xmm15\n"
    " movq 16(%rcx),%rsp\n jmpq *80(%rcx)\n");
void rex_jump(void*, int);
void __stdcall RtlUnwind(void *frame, void *ip, void *rec, void *rv);
void __cdecl longjmp(void *b, int v)
{
    struct { unsigned code, flags; void *next, *at; unsigned n, pad; unsigned long long info[15]; } r; unsigned long long *j = b; int i;
    if (!v) v = 1;
    if (j[0]) { for (i = 0; i < sizeof r; i++) ((volatile char*)&r)[i] = 0; r.code = 0x80000026; r.n = 1; r.info[0] = (unsigned long long)b; RtlUnwind((void*)j[0], (void*)j[10], &r, (void*)(long long)v); }
    rex_jump(b, v);
}
