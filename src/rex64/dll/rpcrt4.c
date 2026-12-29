/*
 * RetroExtender - REX64: RPCRT4.DLL for x64 programs on 32-bit Windows: the numbers (UUID).  Calls
 * to other computers and proxies between processes are not here.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
typedef LONG ST;                                                /* RPC_STATUS */
BOOLEAN WINAPI SystemFunction036(PVOID p, ULONG n);
static const u8 od[16] = { 3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15 };
EXP ST WINAPI UuidCreateNil(GUID *g) { ((u64*)g)[0] = ((u64*)g)[1] = 0; return 0; }
EXP ST WINAPI UuidCreate(GUID *g) { if (!SystemFunction036(g, 16)) return ERROR_GEN_FAILURE; g->Data3 = (g->Data3 & 0xfff) | 0x4000; g->Data4[0] = (g->Data4[0] & 0x3f) | 0x80; return 0; }
/* version 1: 100 ns since 1582, a counter, a node.  No network card is asked: the node is random and marked so, and the answer is "unique on this computer only" */
EXP ST WINAPI UuidCreateSequential(GUID *g)
{
    static u8 node[8]; static volatile LONG once, seq; FILETIME f; u64 t; int i; if (!InterlockedExchange(&once, 1)) { SystemFunction036(node, 8); node[2] |= 1; }
    GetSystemTimeAsFileTime(&f); t = ((u64)f.dwHighDateTime << 32 | f.dwLowDateTime) + 0x146BF33E42C000ull + (u32)(InterlockedIncrement(&seq) & 0x3fff);
    g->Data1 = (u32)t; g->Data2 = (u16)(t >> 32); g->Data3 = (u16)((t >> 48 & 0xfff) | 0x1000); g->Data4[0] = (u8)((node[0] & 0x3f) | 0x80); g->Data4[1] = node[1]; for (i = 0; i < 6; i++) g->Data4[2 + i] = node[2 + i]; return 1824;      /* RPC_S_UUID_LOCAL_ONLY */
}
static u32 text(const GUID *g, char *s) { const u8 *b = (const u8*)(g ? g : &(GUID){ 0 }); u32 i, k = 0; for (i = 0; i < 16; i++) { u8 v = b[od[i]]; if (i == 4 || i == 6 || i == 8 || i == 10) s[k++] = '-'; s[k++] = "0123456789abcdef"[v >> 4]; s[k++] = "0123456789abcdef"[v & 15]; } s[k] = 0; return k; }
EXP ST WINAPI UuidToStringA(const GUID *g, u8 **s) { if (!(*s = HeapAlloc(GetProcessHeap(), 0, 37))) return ERROR_OUTOFMEMORY; text(g, (char*)*s); return 0; }
EXP ST WINAPI UuidToStringW(const GUID *g, WCHAR **s) { char b[40]; int i; if (!(*s = HeapAlloc(GetProcessHeap(), 0, 74))) return ERROR_OUTOFMEMORY; text(g, b); for (i = 0; i < 37; i++) (*s)[i] = b[i]; return 0; }
EXP ST WINAPI RpcStringFreeA(u8 **s) { if (s && *s) HeapFree(GetProcessHeap(), 0, *s); if (s) *s = 0; return 0; }
EXP ST WINAPI RpcStringFreeW(WCHAR **s) { return RpcStringFreeA((u8**)s); }
static int hx(u32 c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (int)(c | 32) - 'a' + 10 : -1; }
static ST from(const WCHAR *s, GUID *g)
{
    u32 i; GUID t; if (!s) return UuidCreateNil(g);
    for (i = 0; i < 16; i++) { int a, b; if ((i == 4 || i == 6 || i == 8 || i == 10) && *s++ != '-') return RPC_S_INVALID_STRING_UUID; if ((a = hx(s[0])) < 0 || (b = hx(s[1])) < 0) return RPC_S_INVALID_STRING_UUID; ((u8*)&t)[od[i]] = (u8)(a << 4 | b); s += 2; }
    if (*s) return RPC_S_INVALID_STRING_UUID; *g = t; return 0;
}
EXP ST WINAPI UuidFromStringW(const WCHAR *s, GUID *g) { return from(s, g); }
EXP ST WINAPI UuidFromStringA(const u8 *s, GUID *g) { WCHAR w[38]; int i; if (!s) return UuidCreateNil(g); for (i = 0; i < 37 && s[i]; i++) w[i] = s[i]; w[i] = 0; return from(w, g); }
EXP int WINAPI UuidCompare(const GUID *a, const GUID *b, ST *st) { int i; static const GUID z; const u8 *x = (const u8*)(a ? a : &z), *y = (const u8*)(b ? b : &z); if (st) *st = 0; for (i = 0; i < 16; i++) if (x[od[i]] != y[od[i]]) return x[od[i]] < y[od[i]] ? -1 : 1; return 0; }
EXP int WINAPI UuidEqual(const GUID *a, const GUID *b, ST *st) { return !UuidCompare(a, b, st); }
EXP int WINAPI UuidIsNil(const GUID *a, ST *st) { return !UuidCompare(a, 0, st); }
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
