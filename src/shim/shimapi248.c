/*
 * shimapi248.c - RetroExtender shim, batch 248: NTDLL's empty functions of Windows 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 95's NTDLL.DLL exports fifteen functions that consist of a "ret":
 * no result, and eight of them take fewer arguments off the stack than their
 * callers put there (read from 95 RTM: RtlAllocateHeap and RtlFreeHeap "ret
 * 8" for twelve bytes).  A caller goes on with the wrong registers.  Measured
 * with Rufus 4.16: its search for the programs that use a disk lost the
 * handle in EDI, ended, and Rufus with it.
 *
 * On these systems they are KERNEL32's functions; the test that finds such an
 * empty function is rexl_empty9x() in rexlegacy.h.  RtlGrowHeap, DbgPrompt and
 * the two for values of handles are not here: no later program uses them.
 *
 *   ntdll  RtlCreateHeap RtlDestroyHeap RtlAllocateHeap RtlReAllocateHeap RtlFreeHeap RtlSizeHeap RtlValidateHeap
 *          RtlImageNtHeader RtlMultiByteToUnicodeN RtlUnicodeToMultiByteN NtQueryPerformanceCounter
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define N248(P, n) P f = (P)rexl_proc("NTDLL.DLL", n)

#define HFL248 (HEAP_NO_SERIALIZE | HEAP_GENERATE_EXCEPTIONS)
/* flag 2: the heap grows; the lock and the parameters' limits are not KERNEL32's to give, a heap at a given address neither */
REXAPI PVOID WINAPI rex_RtlCreateHeap(ULONG fl, PVOID base, SIZE_T reserve, SIZE_T commit, PVOID lock, PVOID par)
{
    typedef PVOID (WINAPI *P)(ULONG, PVOID, SIZE_T, SIZE_T, PVOID, PVOID); N248(P, "RtlCreateHeap");
    if (f) return f(fl, base, reserve, commit, lock, par);
    if (base || lock) return NULL;
    if (commit > reserve && reserve) commit = reserve;
    return (PVOID)HeapCreate(fl & HFL248, commit, fl & 2 ? 0 : reserve ? reserve : 0x100000UL);        /* (nothing said: 64 pages committed, 1 MB, as on Windows NT) */
}
REXAPI PVOID WINAPI rex_RtlDestroyHeap(PVOID h)
{
    typedef PVOID (WINAPI *P)(PVOID); N248(P, "RtlDestroyHeap");
    if (f) return f(h);
    return h == (PVOID)GetProcessHeap() || !HeapDestroy((HANDLE)h) ? h : NULL;
}
REXAPI PVOID WINAPI rex_RtlAllocateHeap(PVOID h, ULONG fl, SIZE_T n)
{
    typedef PVOID (WINAPI *P)(PVOID, ULONG, SIZE_T); N248(P, "RtlAllocateHeap");
    if (f) return f(h, fl, n);
    return HeapAlloc((HANDLE)h, fl & (HFL248 | HEAP_ZERO_MEMORY), n);
}
REXAPI PVOID WINAPI rex_RtlReAllocateHeap(PVOID h, ULONG fl, PVOID p, SIZE_T n)
{
    typedef PVOID (WINAPI *P)(PVOID, ULONG, PVOID, SIZE_T); N248(P, "RtlReAllocateHeap");
    if (f) return f(h, fl, p, n);
    return p ? HeapReAlloc((HANDLE)h, fl & (HFL248 | HEAP_ZERO_MEMORY | HEAP_REALLOC_IN_PLACE_ONLY), p, n) : NULL;
}
REXAPI BYTE WINAPI rex_RtlFreeHeap(PVOID h, ULONG fl, PVOID p)
{
    typedef BYTE (WINAPI *P)(PVOID, ULONG, PVOID); N248(P, "RtlFreeHeap");
    if (f) return f(h, fl, p);
    return (BYTE)(!p || HeapFree((HANDLE)h, fl & HEAP_NO_SERIALIZE, p));
}
REXAPI SIZE_T WINAPI rex_RtlSizeHeap(PVOID h, ULONG fl, PVOID p)
{
    typedef SIZE_T (WINAPI *P)(PVOID, ULONG, PVOID); N248(P, "RtlSizeHeap");
    if (f) return f(h, fl, p);
    return HeapSize((HANDLE)h, fl & HEAP_NO_SERIALIZE, p);
}
BOOL WINAPI rex_HeapValidate(HANDLE h, DWORD fl, LPCVOID p);
REXAPI BYTE WINAPI rex_RtlValidateHeap(PVOID h, ULONG fl, PVOID p)
{
    typedef BYTE (WINAPI *P)(PVOID, ULONG, PVOID); N248(P, "RtlValidateHeap");
    if (f) return f(h, fl, p);
    return (BYTE)(rex_HeapValidate((HANDLE)h, fl & HEAP_NO_SERIALIZE, p) != 0);
}
REXAPI PIMAGE_NT_HEADERS WINAPI rex_RtlImageNtHeader(PVOID base)
{
    typedef PIMAGE_NT_HEADERS (WINAPI *P)(PVOID); N248(P, "RtlImageNtHeader"); const IMAGE_DOS_HEADER *d = (const IMAGE_DOS_HEADER *)base; PIMAGE_NT_HEADERS h;
    if (f) return f(base);
    if (!base || base == (PVOID)(LONG_PTR)-1 || IsBadReadPtr(d, sizeof *d) || d->e_magic != IMAGE_DOS_SIGNATURE || d->e_lfanew < 0 || d->e_lfanew >= 0x10000000) return NULL;
    h = (PIMAGE_NT_HEADERS)((BYTE *)base + d->e_lfanew);
    return IsBadReadPtr(h, 4) || h->Signature != IMAGE_NT_SIGNATURE ? NULL : h;
}
/* sizes in bytes, no closing zero; what does not fit is left out and is no error */
REXAPI LONG WINAPI rex_RtlMultiByteToUnicodeN(LPWSTR out, ULONG max, PULONG got, LPCSTR in, ULONG n)
{
    typedef LONG (WINAPI *P)(LPWSTR, ULONG, PULONG, LPCSTR, ULONG); N248(P, "RtlMultiByteToUnicodeN"); int w, cap = (int)(max / sizeof(WCHAR));
    if (f) return f(out, max, got, in, n);
    w = n ? MultiByteToWideChar(CP_ACP, 0, in, (int)n, NULL, 0) : 0;
    if (w > cap) { WCHAR *t = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * sizeof(WCHAR)); if (!t) return (LONG)0xC0000017L; w = MultiByteToWideChar(CP_ACP, 0, in, (int)n, t, w); if (w > cap) w = cap; CopyMemory(out, t, (SIZE_T)w * sizeof(WCHAR)); HeapFree(GetProcessHeap(), 0, t); }
    else if (w) w = MultiByteToWideChar(CP_ACP, 0, in, (int)n, out, cap);
    if (got) *got = (ULONG)w * sizeof(WCHAR);
    return 0;
}
REXAPI LONG WINAPI rex_RtlUnicodeToMultiByteN(LPSTR out, ULONG max, PULONG got, LPCWSTR in, ULONG n)
{
    typedef LONG (WINAPI *P)(LPSTR, ULONG, PULONG, LPCWSTR, ULONG); N248(P, "RtlUnicodeToMultiByteN"); int c, w = (int)(n / sizeof(WCHAR));
    if (f) return f(out, max, got, in, n);
    while (w > 0 && (c = WideCharToMultiByte(CP_ACP, 0, in, w, NULL, 0, NULL, NULL)) > (int)max) w -= c - (int)max > w ? w : (c - (int)max + 1) / 2;      /* (whole characters: at most two bytes for each) */
    c = w > 0 ? WideCharToMultiByte(CP_ACP, 0, in, w, out, (int)max, NULL, NULL) : 0;
    if (got) *got = (ULONG)c;
    return 0;
}
REXAPI LONG WINAPI rex_NtQueryPerformanceCounter(PLARGE_INTEGER t, PLARGE_INTEGER fr)
{
    typedef LONG (WINAPI *P)(PLARGE_INTEGER, PLARGE_INTEGER); N248(P, "NtQueryPerformanceCounter");
    if (f) return f(t, fr);
    if (IsBadWritePtr(t, sizeof *t) || (fr && IsBadWritePtr(fr, sizeof *fr))) return (LONG)0xC0000005L;
    if (!QueryPerformanceCounter(t)) return (LONG)0xC00000BBL;                  /* STATUS_NOT_SUPPORTED */
    if (fr) QueryPerformanceFrequency(fr);
    return 0;
}
