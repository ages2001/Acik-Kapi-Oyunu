/*
 * RetroExtender - REX64: x87 instructions of the guest, done by the host's
 * own unit: load the guest's state, the instruction itself, save the state.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
static const u8 *x87_op(CPU *c, const u8 *p, int op)
{
    u32 m = *p, *k = (u32*)c->stub, f; void *q = c->fpu; u8 *addr = 0;
    p = modrm(c, p, 0);
    if (c->mod != 3) { addr = H(c, c->ea, 0); (void)*(volatile u8*)addr; m = (m & 0x38) | 1; }                       /* [ecx] */
    if (op == 0xDF && m == 0xE0) { *(u16*)&c->r[RAX] = (u16)c->fpu[1]; return p; }       /* fnstsw ax */
    if (op == 0xDD && c->mod != 3 && (c->reg & 7) == 7) { *(u16*)H(c, c->ea, 1) = (u16)c->fpu[1]; return p; }
    if (op == 0xD9 && c->mod != 3 && (c->reg & 7) == 7) { *(u16*)H(c, c->ea, 1) = (u16)c->fpu[0]; return p; }
    if (op == 0xDB && m == 0xE3) { c->fpu[0] = 0xFFFF037F; c->fpu[1] = 0xFFFF0000; c->fpu[2] = 0xFFFFFFFF; return p; }
    /* push eax; popfd; frstor [edx]; OP; fnsave [edx]; pushfd; pop eax; ret */
    if (k[0] != 0x22DD9D50u) { u8 *s = c->stub; static const u8 t[] = { 0x50, 0x9D, 0xDD, 0x22, 0x90, 0x90, 0xDD, 0x32, 0x9C, 0x58, 0xC3 }; for (f = 0; f < sizeof t; f++) s[f] = t[f]; }
    if (*(u16*)(c->stub + 4) != (u16)(op | m << 8)) { *(volatile u16*)(c->stub + 4) = (u16)(op | m << 8); __asm__ __volatile__("pushl %%ebx\n cpuid\n popl %%ebx" : "=a"(f) : "0"(0) : "ecx", "edx", "cc"); }
    f = flags(c) | 0x202;
    __asm__ __volatile__("call *%3\n\tcld" : "+a"(f), "+c"(addr), "+d"(q) : "r"(c->stub) : "memory", "cc");
    __asm__ __volatile__("fldcw %0" : : "m"(c->xprec));
    if ((op == 0xDB || op == 0xDF) && c->mod == 3 && ((c->reg & 7) == 5 || (c->reg & 7) == 6)) setf(c, f & (F_Z | F_P | F_C));
    return p;
}
