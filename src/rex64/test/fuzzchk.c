/* RetroExtender - REX64: runs the vectors of fuzzgen through the interpreter (32-bit Windows program)
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
#include <stdio.h>
#include "fuzz.h"
#include "../r64cpu.h"
void __stdcall r64_yield(void) { Sleep(0); }
int main(int ac, char **av)
{
    FILE *f = fopen(av[1], "rb"); VEC v; static CPU c; int bad = 0, n = 0, i, lastform = -1, perform = 0; u8 *m = VirtualAlloc((void*)MEMAT, 4096, MEM_RESERVE|MEM_COMMIT, PAGE_EXECUTE_READWRITE), *code = VirtualAlloc(0, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    u8 *stub = VirtualAlloc(0, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    int lim = ac > 2 ? atoi(av[2]) : 3;
    if (!m || !f) { printf("no memory at the address\n"); return 1; }
    while (fread(&v, sizeof v, 1, f) == 1) {
        char why[600] = ""; int ev; u32 fm = 0x8D5 & ~v.undef;
        n++; cpu_init(&c, stub); memcpy(c.r, v.in.r, 128); c.rflags = v.in.fl; memcpy(c.x, v.in.x, 256); memcpy(m, v.in.mem, 128);
        memcpy(code, v.insn, v.len); code[v.len] = 0xCD; code[v.len + 1] = 0x2E; c.rip = (u32)code;
        ev = cpu_run(&c);
        if (v.sig) { if (ev != EV_FAULT || (c.code != 0xC0000094 && c.code != 0xC0000095) || c.rip != (u32)code) sprintf(why, "no divide fault (ev %d %x)", ev, c.code); }
        else if (ev != EV_CALL) sprintf(why, "event %d code %x at %I64x", ev, c.code, c.info[1]);
        else {
            /* BSF/BSR of 0 leave the register undefined; the 16-bit SHLD with a count above 16 too */
            for (i = 0; i < 16; i++) if (c.r[i] != v.out.r[i]) { sprintf(why + strlen(why), " r%d %I64x want %I64x", i, c.r[i], v.out.r[i]); break; }
            if ((c.rflags ^ v.out.fl) & (fm | 0x400)) sprintf(why + strlen(why), " fl %x want %x (in %x)", (u32)c.rflags & 0xCD5, (u32)v.out.fl & 0xCD5, (u32)v.in.fl & 0xCD5);
            for (i = 0; i < 32; i++) if (c.x[i / 2].q[i & 1] != v.out.x[i]) { sprintf(why + strlen(why), " x%d.%d %I64x want %I64x (in %I64x)", i / 2, i & 1, c.x[i / 2].q[i & 1], v.out.x[i], v.in.x[i]); break; }
            for (i = 0; i < 16; i++) if (((u64*)m)[i] != v.out.mem[i]) { sprintf(why + strlen(why), " mem%d %I64x want %I64x", i, ((u64*)m)[i], v.out.mem[i]); break; }
        }
        if (*why) { bad++; if ((int)v.form != lastform) { lastform = v.form; perform = 0; } if (perform++ < lim) { printf("form %u [", v.form); for (i = 0; i < (int)v.len; i++) printf("%02X ", v.insn[i]); printf("]%s\n", why); } }
    }
    printf("%d vectors, %d wrong\n", n, bad); return bad != 0;
}
