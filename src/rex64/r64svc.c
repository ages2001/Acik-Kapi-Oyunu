/*
 * RetroExtender - REX64.EXE: lists of services, and x64 programs that are a
 * service themselves.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "r64.h"
#include <winsvc.h>
#define LE(e) lasterr(e)
static void *adv(const char *n) { HMODULE h = LoadLibraryA("ADVAPI32.DLL"); return h ? (void*)GetProcAddress(h, n) : 0; }
static u32 bytes(u32 s, int w) { return w ? 2 * wlen((WCHAR*)s) + 2 : xlen((char*)s) + 1; }
/* entries { name, display name, 7 or 9 numbers } at the front of the buffer, their texts at its end.  All of them are asked for at once; what
 * the program has room for goes over, from the one it has come to */
static void pack(CPU *c, const u8 *b, u32 cnt, int nums, int w, u8 *out, u64 g, u32 size, u32 *need, u32 *got, u32 *res)
{
    u32 z32 = 8 + 4 * nums, z64 = (16 + 4 * nums + 7) & ~7u, i, k = 0, first = res ? *res : 0, front = 0, end = size & ~1u, rest = 0; if (first > cnt) first = cnt;
    for (i = first; i < cnt; i++) {
        const u32 *e = (u32*)(b + z32 * i); u32 l1 = (bytes(e[0], w) + 1) & ~1u, l2 = (bytes(e[1], w) + 1) & ~1u;
        if (!rest && out && front + z64 + l1 + l2 <= end) { u8 *o = out + front; end -= l1; xcpy(out + end, (void*)e[0], bytes(e[0], w)); *(u64*)o = g + end; end -= l2; xcpy(out + end, (void*)e[1], bytes(e[1], w)); *(u64*)(o + 8) = g + end; xcpy(o + 16, e + 2, 4 * nums); if (z64 > 16 + 4 * nums) *(u32*)(o + 16 + 4 * nums) = 0; front += z64; k++; }
        else rest += z64 + l1 + l2;
    }
    if (got) *got = k; if (need) *need = rest; if (res) *res = rest ? first + k : 0; if (rest) { LE(ERROR_MORE_DATA); RET(0); } else RET(1);
}
static void list(CPU *c, int w, int ex)
{
    const char *n = ex ? w ? "EnumServicesStatusExW" : "EnumServicesStatusExA" : w ? "EnumServicesStatusW" : "EnumServicesStatusA"; void *f = adv(n); u8 *b; u32 z = 0x10000, need, got, res; BOOL r; int q = ex ? 1 : 0;      /* (the Ex one has a number first) */
    if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; } if (ex && (u32)ARG(c, 1)) { LE(ERROR_INVALID_LEVEL); RET(0); return; }
    for (;;) {
        if (!(b = xalloc(z))) { LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; } need = got = res = 0;
        r = ex ? ((BOOL (WINAPI*)(u32, u32, u32, u32, void*, u32, u32*, u32*, u32*, void*))f)(A32(0), 0, A32(2), A32(3), b, z, &need, &got, &res, PA(void, 9)) : ((BOOL (WINAPI*)(u32, u32, u32, void*, u32, u32*, u32*, u32*))f)(A32(0), A32(1), A32(2), b, z, &need, &got, &res);
        if (r) break; { u32 e = GetLastError(); xfree(b); if (e != ERROR_MORE_DATA || z > 0x800000) { LE(e); RET(0); return; } } z = z * 2 + need;
    }
    pack(c, b, got, ex ? 9 : 7, w, PA(u8, 3 + q), ARG(c, 3 + q), (u32)ARG(c, 4 + q), PA(u32, 5 + q), PA(u32, 6 + q), PA(u32, 7 + q)); xfree(b);
}
SYS(EnumServicesStatusA) { list(c, 0, 0); }
SYS(EnumServicesStatusW) { list(c, 1, 0); }
SYS(EnumServicesStatusExA) { list(c, 0, 1); }
SYS(EnumServicesStatusExW) { list(c, 1, 1); }
static void dep(CPU *c, int w)
{
    BOOL (WINAPI *f)(u32, u32, void*, u32, u32*, u32*) = adv(w ? "EnumDependentServicesW" : "EnumDependentServicesA"); u8 *b; u32 z = 0x4000, need, got; if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    for (;;) { if (!(b = xalloc(z))) { LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; } need = got = 0; if (f(A32(0), A32(1), b, z, &need, &got)) break; { u32 e = GetLastError(); xfree(b); if (e != ERROR_MORE_DATA || z > 0x800000) { LE(e); RET(0); return; } } z = z * 2 + need; }
    pack(c, b, got, 7, w, PA(u8, 2), ARG(c, 2), (u32)ARG(c, 3), PA(u32, 4), PA(u32, 5), 0); xfree(b);
}
SYS(EnumDependentServicesA) { dep(c, 0); }
SYS(EnumDependentServicesW) { dep(c, 1); }
/* ---- a service: its main functions get their arguments as 64-bit pointers ---- */
#define MAXS 8
static u64 smain[MAXS]; static int swide;
static void start(int i, u32 n, u32 *a) { u64 *g = xalloc(8 * n + 8), v[2]; u32 k; if (!g) return; for (k = 0; k < n; k++) g[k] = a[k]; v[0] = n; v[1] = (u32)g; guest_call(smain[i], 2, v); xfree(g); }
#define SM(i) static void WINAPI sm##i(u32 n, u32 *a) { start(i, n, a); }
SM(0) SM(1) SM(2) SM(3) SM(4) SM(5) SM(6) SM(7)
static void disp(CPU *c, int w)
{
    static void (WINAPI *const sm[MAXS])(u32, u32*) = { sm0, sm1, sm2, sm3, sm4, sm5, sm6, sm7 }; BOOL (WINAPI *f)(void*) = adv(w ? "StartServiceCtrlDispatcherW" : "StartServiceCtrlDispatcherA"); u64 *t = PA(u64, 0); u32 v[2 * MAXS + 2]; int i; BOOL r;
    if (!f || !t) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; } xset(v, 0, sizeof v); swide = w; for (i = 0; i < MAXS && t[2 * i]; i++) { v[2 * i] = h32(t[2 * i]); v[2 * i + 1] = (u32)sm[i]; smain[i] = t[2 * i + 1]; } r = f(v); if (!r) LE(GetLastError()); RET(r);
}
SYS(StartServiceCtrlDispatcherA) { disp(c, 0); }
SYS(StartServiceCtrlDispatcherW) { disp(c, 1); }
