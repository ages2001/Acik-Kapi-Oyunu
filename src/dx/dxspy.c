/*
 * dxspy.c - RetroExtender DirectX: what a program calls, for finding out why it is not content
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REX_DXAPI=<n> together with REX_TRACE=<file>: the first n calls of any
 * method of any DirectX object become a line each - table, number of the
 * method, the first words on the stack, the result - and further ones while
 * Scroll Lock is on.  tools/dxspy.py puts the methods' names in.
 *
 * The method tables are changed in place when the DLL is loaded: every entry
 * leads to a few bytes that note the call, let the method return here, and
 * note its result.
 */
#include <stdlib.h>
#include "rexdx.h"

typedef struct { void *fn; const char *t; int i; } ENT;              /* the method, its table's name, its number in it */
typedef struct { struct { DWORD ret, a[7]; ENT *e; } s[64]; int n; } STACK;
static DWORD g_tls; static LONG g_left; static BYTE *g_leave;

static void WINAPI enter(DWORD *p)                                   /* p: the registers (8), the ENT, the way back, the arguments */
{
    STACK *k = (STACK *)TlsGetValue(g_tls); ENT *e = (ENT *)p[8];
    if (!k) { k = (STACK *)rx_alloc(sizeof *k); TlsSetValue(g_tls, k); }
    p[8] = (DWORD)e->fn;
    if (!k || k->n >= 64) return;
    k->s[k->n].ret = p[9]; k->s[k->n].e = e; memcpy(k->s[k->n].a, p + 10, 28); k->n++;
    p[9] = (DWORD)g_leave;
}
static void WINAPI leave(DWORD *p)                                   /* p: the registers, the place for the way back; p[7] is eax */
{
    STACK *k = (STACK *)TlsGetValue(g_tls); ENT *e; DWORD *a; DWORD le = GetLastError();
    k->n--; p[8] = k->s[k->n].ret; e = k->s[k->n].e; a = k->s[k->n].a;
    if (g_left > 0) g_left--; else if (!(GetKeyState(VK_SCROLL) & 1)) { SetLastError(le); return; }
    rx_log("%s%s.%d(%lX,%lX,%lX,%lX,%lX,%lX,%lX) = %lX", (LPSTR)(k->n ? k->n > 1 ? "    " : "  " : ""), (LPSTR)e->t, e->i, a[0], a[1], a[2], a[3], a[4], a[5], a[6], p[7]);
    SetLastError(le);
}
static BYTE *call(BYTE *c, void *f) { *c++ = 0xE8; *(DWORD *)c = (DWORD)f - (DWORD)(c + 4); return c + 4; }
void rx_spy(const RXTAB *t)                                          /* t: the tables, the last one with a name only */
{
    static BYTE *code, *common; static ENT *ent; static int n; BYTE *c; int i; char b[16]; DWORD old;
#ifdef _WIN64
    return;                                                         /* (the code made here is 32-bit code) */
#endif
    if (!rx_tracing) return;
    if (!code) {
        g_left = GetEnvironmentVariableA("REX_DXAPI", b, sizeof b) ? atoi(b) : 0; if (!g_left) return;
        g_tls = TlsAlloc(); code = (BYTE *)VirtualAlloc(NULL, 65536, MEM_COMMIT, PAGE_EXECUTE_READWRITE); ent = (ENT *)rx_alloc(2000 * sizeof *ent); if (!code || !ent) { code = NULL; return; }
        c = common = code; *c++ = 0x60; *c++ = 0x54; c = call(c, enter); *c++ = 0x61; *c++ = 0xC3;      /* pushad; push esp; call enter; popad; ret (to the method) */
        g_leave = c; *c++ = 0x50; *c++ = 0x60; *c++ = 0x54; c = call(c, leave); *c++ = 0x61; *c++ = 0xC3;
        code += 64;
    }
    for (; t->t; t++) {
        if (!VirtualProtect((void *)t->t, t->n * 4, PAGE_READWRITE, &old)) continue;
        for (i = 0; i < t->n && n < 2000; i++, n++) {
            ENT *e = &ent[n]; e->fn = (void *)t->t[i]; e->t = t->name; e->i = i;
            ((void **)t->t)[i] = code; *code++ = 0x68; *(DWORD *)code = (DWORD)e; code += 4; *code++ = 0xE9; *(DWORD *)code = (DWORD)common - (DWORD)(code + 4); code += 4;
        }
    }
}
