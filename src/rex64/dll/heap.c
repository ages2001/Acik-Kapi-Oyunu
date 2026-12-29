/*
 * RetroExtender - REX64: the heap of x64 programs (part of KERNEL32.DLL).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Blocks up to 1024 bytes come from lists kept here, so a program that asks
 * for ten thousands of them does not cross into 32-bit Windows each time.
 * Larger ones are Windows' own (REX64.EXE, r64k32.c).  A block begins at a
 * multiple of 16; the 16 bytes before it: heap, mark, size.
 */
void *WINAPI RexHeapAlloc(HANDLE, DWORD, SIZE_T); void *WINAPI RexHeapReAlloc(HANDLE, DWORD, void*, SIZE_T); BOOL WINAPI RexHeapFree(HANDLE, DWORD, void*); SIZE_T WINAPI RexHeapSize(HANDLE, DWORD, const void*); HANDLE WINAPI RexHeapCreate(DWORD, SIZE_T, SIZE_T); BOOL WINAPI RexHeapDestroy(HANDLE); BOOL WINAPI RexHeapValidate(HANDLE, DWORD, const void*);
#define HMARK 0x34365853u
#define HMAX 1024
typedef struct HB { u32 heap, cls, mark, size; } HB;             /* before every block */
typedef struct HH { struct HH *next; u32 heap; void *fl[HMAX / 16 + 1]; u8 *at, *end; void *chunks; } HH;
static CRITICAL_SECTION hcs; static HH *hhs;
static HH *hh_of(u32 h, int make)
{
    HH *p; for (p = hhs; p; p = p->next) if (p->heap == h) return p;
    if (!make || !(p = RexHeapAlloc((HANDLE)(u64)h, 8, sizeof *p))) return 0; p->heap = h; p->next = hhs; hhs = p; return p;
}
static void fill(void *d, u64 v, u64 n) { __asm__ __volatile__("rep; stosb" : "+D"(d), "+c"(n) : "a"(v) : "memory"); }
static HB *hb_of(const void *q) { HB *b = (HB*)q - 1; return !((u64)q & 15) && b->mark == HMARK ? b : 0; }
EXP LPVOID WINAPI HeapAlloc(HANDLE h, DWORD f, SIZE_T n)
{
    HH *p; HB *b = 0; u32 c = (u32)((n + 15) >> 4);
    if (n > HMAX || (f & HEAP_GENERATE_EXCEPTIONS)) return RexHeapAlloc(h, f, n);
    if (!c) c = 1;
    EnterCriticalSection(&hcs); p = hh_of((u32)(u64)h, 1);
    if (p) {
        if (p->fl[c]) { b = (HB*)p->fl[c] - 1; p->fl[c] = *(void**)p->fl[c]; }
        else {
            u32 z = c * 16 + 16;
            if (p->end - p->at < z) { u8 *m = RexHeapAlloc(h, 0, 0x8000 - 32); if (m) { *(void**)m = p->chunks; p->chunks = m; p->at = m + 16; p->end = m + 0x8000 - 32; } }
            if (p->end - p->at >= z) { b = (HB*)p->at; p->at += z; }
        }
    }
    if (b) { b->heap = (u32)(u64)h; b->cls = c; b->size = (u32)n; b->mark = HMARK; }
    LeaveCriticalSection(&hcs);
    if (!b) return RexHeapAlloc(h, f, n);
    if (f & HEAP_ZERO_MEMORY) fill(b + 1, 0, n); return b + 1;
}
EXP BOOL WINAPI HeapFree(HANDLE h, DWORD f, LPVOID q)
{
    HB *b; HH *p; if (!q) return 1; b = hb_of(q); if (!b) return RexHeapFree(h, f, q);
    EnterCriticalSection(&hcs); p = hh_of(b->heap, 0);
    if (p && b->mark == HMARK) { b->mark = 0; *(void**)q = p->fl[b->cls]; p->fl[b->cls] = q; } LeaveCriticalSection(&hcs); return 1;
}
EXP SIZE_T WINAPI HeapSize(HANDLE h, DWORD f, LPCVOID q) { HB *b = q ? hb_of(q) : 0; return b ? b->size : RexHeapSize(h, f, q); }
EXP LPVOID WINAPI HeapReAlloc(HANDLE h, DWORD f, LPVOID q, SIZE_T n)
{
    HB *b = q ? hb_of(q) : 0; void *r; u64 k;
    if (!b) return RexHeapReAlloc(h, f, q, n);
    if (n <= (u64)b->cls * 16) { if (n > b->size && (f & HEAP_ZERO_MEMORY)) fill((u8*)q + b->size, 0, n - b->size); b->size = (u32)n; return q; }
    if (f & HEAP_REALLOC_IN_PLACE_ONLY) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    r = HeapAlloc(h, f, n); if (!r) return 0; k = b->size; { void *d = r; const void *s = q; __asm__ __volatile__("rep; movsb" : "+D"(d), "+S"(s), "+c"(k) : : "memory"); } HeapFree(h, 0, q); return r;
}
EXP HANDLE WINAPI HeapCreate(DWORD f, SIZE_T i, SIZE_T m) { return RexHeapCreate(f, i, m); }
EXP BOOL WINAPI HeapDestroy(HANDLE h) { HH **p, *d = 0; EnterCriticalSection(&hcs); for (p = &hhs; *p; p = &(*p)->next) if ((*p)->heap == (u32)(u64)h) { d = *p; *p = d->next; break; } LeaveCriticalSection(&hcs); (void)d; return RexHeapDestroy(h); }       /* (its pieces and HH lie in that heap) */
EXP BOOL WINAPI HeapValidate(HANDLE h, DWORD f, LPCVOID q) { return q && hb_of(q) ? 1 : RexHeapValidate(h, f, q); }
/* NTDLL's names for it (forwards).  A place of its own, or a lock of the program, is not possible here */
EXP void *WINAPI RexRtlCreateHeap(ULONG f, void *at, SIZE_T res, SIZE_T com, void *lock, void *par) { (void)par; if (at || lock) return 0; return HeapCreate(f & (HEAP_NO_SERIALIZE | HEAP_GENERATE_EXCEPTIONS | HEAP_CREATE_ENABLE_EXECUTE), com, f & 2 ? 0 : res); }
EXP void *WINAPI RexRtlDestroyHeap(void *h) { return h == GetProcessHeap() || !HeapDestroy(h) ? h : 0; }
