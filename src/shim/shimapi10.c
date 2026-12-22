/*
 * shimapi10.c - RetroExtender missing-API implementations, batch 10
 * by ages2001
 *
 * The NT 5 surface that Windows 98 / ME / 95 (and partly NT 4 / NT 3.x)
 * lack, as measured for Firefox 115 ESR and the VC++ 14 runtime against the
 * real export tables of 95 RTM, 98 FE and NT 3.1:
 *
 *   ntdll     the C helpers NT's ntdll exports (memcpy ...), the Rtl string
 *             and version helpers, and the Nt* queries - with real answers
 *             where the 9x kernel has them (VirtualQuery, ReadProcessMemory,
 *             the current process) and STATUS_NOT_IMPLEMENTED otherwise
 *   kernel32  VerifyVersionInfoW + VerSetConditionMask, GlobalMemoryStatusEx,
 *             GetComputerNameExA, GetVolumePathNameW, Module32FirstW/NextW,
 *             ProcessIdToSessionId, ReplaceFileA,
 *             OpenThread, job objects (not available: callers fall back)
 *   advapi32  token / SID-string / service / trace calls of NT (no
 *             security on 9x: documented failures)
 *   crypt32   certificate-chain calls IE's crypt32 lacks
 *   netapi32  NetUserGetInfo, NetApiBufferFree
 *   shell32   SHGetFolderPathW (shfolder / special folders, converted)
 *   shlwapi   AssocQueryStringW (no association data: E_NOTIMPL)
 *   usp10     ScriptItemize / ScriptBreak (one item; simple break rules)
 *   user32    AllowSetForegroundWindow
 */
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include "rex.h"
#include "shimhost.h"
#include "rexosver.h"
#include "rexlegacy.h"
#include "rexppid.h"

#define REXAPI
typedef LONG RXSTATUS;
#define RX10_OK            ((RXSTATUS)0)
#define RX10_NOTIMPL       ((RXSTATUS)0xC0000002L)
#define RX10_INVALID_PARAM ((RXSTATUS)0xC000000DL)
#define RX10_INFO_MISMATCH ((RXSTATUS)0xC0000004L)
#define RX10_NO_MEMORY     ((RXSTATUS)0xC0000017L)
#define RX10_ACCESS        ((RXSTATUS)0xC0000005L)

static FARPROC p10(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}

/* the system's export, never REXSHIM's own (a DLL REXSHIM stands in for
 * may resolve to REXSHIM itself, which would recurse) */
static FARPROC h10(const char *dll, const char *fn)
{
    FARPROC f = p10(dll, fn); HMODULE self = GetModuleHandleA("REXSHIM.DLL");
    MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

/* ======================================================================== */
/*  ntdll C helpers (exported by NT's ntdll, imported by name)              */
/* ======================================================================== */
/* Word by word (x86 and x64 take unaligned words): the byte loops here before
 * were the hot spot of whole installations - ReactOS's msi.dll moves the rows
 * of its tables with memmove for every record it adds (measured on NT 3.1 with
 * the .NET Framework 2.0 SP1 setup). */
typedef unsigned long U10;                             /* 32 bits on every Windows */
#define UW10(p, i) (((U10 *)(p))[i])
#define UR10(p, i) (((const U10 *)(p))[i])
static void up_10(unsigned char *a, const unsigned char *b, size_t n)
{
    while (n && ((ULONG_PTR)a & 3)) { *a++ = *b++; n--; }
    for (; n >= 32; n -= 32, a += 32, b += 32) {
        UW10(a, 0) = UR10(b, 0); UW10(a, 1) = UR10(b, 1); UW10(a, 2) = UR10(b, 2); UW10(a, 3) = UR10(b, 3);
        UW10(a, 4) = UR10(b, 4); UW10(a, 5) = UR10(b, 5); UW10(a, 6) = UR10(b, 6); UW10(a, 7) = UR10(b, 7);
    }
    for (; n >= 4; n -= 4, a += 4, b += 4) UW10(a, 0) = UR10(b, 0);
    for (; n; n--) *a++ = *b++;
}
REXAPI void *__cdecl rex_memcpy(void *d, const void *s, size_t n)
{
    up_10((unsigned char *)d, (const unsigned char *)s, n);
    return d;
}
REXAPI void *__cdecl rex_memmove(void *d, const void *s, size_t n)
{
    unsigned char *a = (unsigned char *)d; const unsigned char *b = (const unsigned char *)s;
    if (a <= b || a >= b + n) { up_10(a, b, n); return d; }
    a += n; b += n;                                    /* from the end: the target lies behind the source */
    while (n && ((ULONG_PTR)a & 3)) { *--a = *--b; n--; }
    for (; n >= 32; n -= 32) {
        a -= 32; b -= 32;
        UW10(a, 7) = UR10(b, 7); UW10(a, 6) = UR10(b, 6); UW10(a, 5) = UR10(b, 5); UW10(a, 4) = UR10(b, 4);
        UW10(a, 3) = UR10(b, 3); UW10(a, 2) = UR10(b, 2); UW10(a, 1) = UR10(b, 1); UW10(a, 0) = UR10(b, 0);
    }
    for (; n >= 4; n -= 4) { a -= 4; b -= 4; UW10(a, 0) = UR10(b, 0); }
    for (; n; n--) *--a = *--b;
    return d;
}
REXAPI void *__cdecl rex_memset(void *d, int c, size_t n)
{
    unsigned char *a = (unsigned char *)d; U10 w = (unsigned char)c;
    w |= w << 8; w |= w << 16;
    while (n && ((ULONG_PTR)a & 3)) { *a++ = (unsigned char)c; n--; }
    for (; n >= 32; n -= 32, a += 32) {
        UW10(a, 0) = w; UW10(a, 1) = w; UW10(a, 2) = w; UW10(a, 3) = w; UW10(a, 4) = w; UW10(a, 5) = w; UW10(a, 6) = w; UW10(a, 7) = w;
    }
    for (; n >= 4; n -= 4, a += 4) UW10(a, 0) = w;
    for (; n; n--) *a++ = (unsigned char)c;
    return d;
}
/* how many bytes are the same */
static size_t same10(const unsigned char *a, const unsigned char *b, size_t n)
{
    size_t i = 0;
    for (; i + 16 <= n; i += 16) if (UR10(a + i, 0) != UR10(b + i, 0) || UR10(a + i, 1) != UR10(b + i, 1) || UR10(a + i, 2) != UR10(b + i, 2) || UR10(a + i, 3) != UR10(b + i, 3)) break;
    for (; i + 4 <= n && UR10(a + i, 0) == UR10(b + i, 0); i += 4) ;
    for (; i < n && a[i] == b[i]; i++) ;
    return i;
}
REXAPI int __cdecl rex_memcmp(const void *x, const void *y, size_t n)
{
    const unsigned char *a = (const unsigned char *)x, *b = (const unsigned char *)y; size_t i = same10(a, b, n);
    return i == n ? 0 : a[i] < b[i] ? -1 : 1;
}

typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } RX10_USTR;
typedef struct { USHORT Length, MaximumLength; PSTR Buffer; } RX10_ASTR;

REXAPI void WINAPI rex_RtlInitUnicodeString(RX10_USTR *u, PCWSTR s)
{
    int n = 0;
    if (s) while (s[n]) n++;
    if (n > 32766) n = 32766;
    u->Length = (USHORT)(n * 2);
    u->MaximumLength = (USHORT)(s ? n * 2 + 2 : 0);
    u->Buffer = (PWSTR)s;
}
REXAPI void WINAPI rex_RtlInitAnsiString(RX10_ASTR *u, PCSTR s)
{
    int n = 0;
    if (s) while (s[n]) n++;
    if (n > 65534) n = 65534;
    u->Length = (USHORT)n;
    u->MaximumLength = (USHORT)(s ? n + 1 : 0);
    u->Buffer = (PSTR)s;
}
REXAPI void WINAPI rex_RtlFreeUnicodeString(RX10_USTR *u)
{
    if (u && u->Buffer) { HeapFree(GetProcessHeap(), 0, u->Buffer); u->Buffer = NULL; u->Length = u->MaximumLength = 0; }
}
static WCHAR up10(WCHAR c) { return (WCHAR)(c >= 'a' && c <= 'z' ? c - 32 : c); }
REXAPI LONG WINAPI rex_RtlCompareUnicodeString(const RX10_USTR *a, const RX10_USTR *b, BOOLEAN ci)
{
    int na = a->Length / 2, nb = b->Length / 2, i;
    for (i = 0; i < na && i < nb; i++) {
        WCHAR x = a->Buffer[i], y = b->Buffer[i];
        if (ci) { x = up10(x); y = up10(y); }
        if (x != y) return (LONG)x - (LONG)y;
    }
    return na - nb;
}
REXAPI BOOLEAN WINAPI rex_RtlEqualUnicodeString(const RX10_USTR *a, const RX10_USTR *b, BOOLEAN ci)
{
    if (a->Length != b->Length) return FALSE;
    return (BOOLEAN)(rex_RtlCompareUnicodeString(a, b, ci) == 0);
}
REXAPI SIZE_T WINAPI rex_RtlCompareMemory(const void *x, const void *y, SIZE_T n)
{
    return same10((const unsigned char *)x, (const unsigned char *)y, n);
}

/* ---- the Windows version, as the program is to see it ----------------------
 * REXCORE holds the compatibility mode (rexosver.h); without one the answer is
 * the real system's.  ver10() gives both in one shape. */
typedef struct { DWORD major, minor, build, plat; WORD sp, suite; BYTE product; char csd[128]; DWORD ptype; int mode; } VER10;
static int sp10(const char *csd)
{
    int n = 0;
    while (*csd && (*csd < '0' || *csd > '9')) csd++;
    while (*csd >= '0' && *csd <= '9') n = n * 10 + (*csd++ - '0');
    return n;
}
static int ver10(VER10 *v)
{
    typedef int (WINAPI *PCI)(REX_OSVER *);
    static PCI ci; static int asked;
    REX_OSVER o; OSVERSIONINFOA a; int i;
    memset(v, 0, sizeof *v);
    if (!asked) {
        HMODULE core = GetModuleHandleA("REXCORE.DLL");
        asked = 1;
        if (core) ci = (PCI)GetProcAddress(core, "RexCompatInfo");
    }
    if (ci && ci(&o)) {
        v->major = o.major; v->minor = o.minor; v->build = o.build; v->plat = o.plat;
        v->sp = o.sp; v->product = o.product; v->ptype = o.ptype; v->mode = 1;
        if (o.plat == 2 && o.product == 1 && (o.major > 5 || (o.major == 5 && o.minor >= 1))) v->suite = 0x0100;
        for (i = 0; i < 127 && o.csd && o.csd[i]; i++) v->csd[i] = o.csd[i];
        return 1;
    }
    memset(&a, 0, sizeof a); a.dwOSVersionInfoSize = sizeof a;
    if (!rexl_get_version_ex(&a)) return 0;
    v->major = a.dwMajorVersion; v->minor = a.dwMinorVersion; v->plat = a.dwPlatformId;
    v->build = a.dwPlatformId == 1 ? (a.dwBuildNumber & 0xFFFF) : a.dwBuildNumber;
    v->product = 1;
    for (i = 0; i < 127 && a.szCSDVersion[i]; i++) v->csd[i] = a.szCSDVersion[i];
    v->sp = (WORD)(a.dwPlatformId == 2 ? sp10(v->csd) : 0);
    return 1;
}

/* RTL_OSVERSIONINFOW / ...EXW */
REXAPI RXSTATUS WINAPI rex_RtlGetVersion(OSVERSIONINFOW *vi)
{
    VER10 v; DWORD want; BYTE *b = (BYTE *)vi;
    if (!vi) return RX10_INVALID_PARAM;
    want = vi->dwOSVersionInfoSize;
    if (!ver10(&v)) return RX10_NOTIMPL;
    vi->dwMajorVersion = v.major; vi->dwMinorVersion = v.minor;
    vi->dwBuildNumber = v.build;
    vi->dwPlatformId = v.plat;
    MultiByteToWideChar(CP_ACP, 0, v.csd, -1, vi->szCSDVersion, 128);
    /* SP numbers, suite, product: only for exactly the EX size, as Windows
     * does - Process Explorer 17 passes a 276-byte OSVERSIONINFOW without
     * setting the size; writing the EX fields past it broke its stack
     * cookie (STATUS_STACK_BUFFER_OVERRUN on NT 3.51) */
    if (want == 284) {
        memset(b + 276, 0, 8);
        *(WORD *)(b + 276) = v.sp; *(WORD *)(b + 280) = v.suite; b[282] = v.plat == 2 ? v.product : 0;
    }
    return RX10_OK;
}

/* ---- VerSetConditionMask / VerifyVersionInfo ----------------------------- */
REXAPI ULONGLONG WINAPI rex_VerSetConditionMask(ULONGLONG mask, DWORD type, BYTE cond)
{
    int i;
    if (!type) return mask;
    for (i = 0; i < 8; i++)
        if (type & (1u << i)) {
            mask &= ~((ULONGLONG)7 << (3 * i));
            mask |= (ULONGLONG)(cond & 7) << (3 * i);
        }
    return mask;
}

static int cmp10(DWORD have, DWORD want, int cond)
{
    switch (cond) {
    case 1: return have == want;              /* VER_EQUAL */
    case 2: return have > want;               /* VER_GREATER */
    case 3: return have >= want;              /* VER_GREATER_EQUAL */
    case 4: return have < want;               /* VER_LESS */
    case 5: return have <= want;              /* VER_LESS_EQUAL */
    }
    return 1;
}

/* OSVERSIONINFOEXW: size, major, minor, build, platform, CSD[128], spmaj@276,
 * spmin@278, suite@280, product@282.
 * Type bits: MINOR 1, MAJOR 2, BUILD 4, PLATFORMID 8, SP-MINOR 0x10,
 * SP-MAJOR 0x20, SUITENAME 0x40, PRODUCT_TYPE 0x80; the condition of type
 * bit n sits in mask bits 3n..3n+2. */
REXAPI BOOL WINAPI rex_VerifyVersionInfoW(OSVERSIONINFOW *want, DWORD type, ULONGLONG mask)
{
    VER10 v; DWORD hv[4], wv[4]; int i, c, ex;
    BYTE *w = (BYTE *)want;
    if (!want || !type || !ver10(&v)) { SetLastError(ERROR_BAD_ARGUMENTS); return FALSE; }
    ex = want->dwOSVersionInfoSize >= 284;
    if (type & 0x80 /* PRODUCT_TYPE */) {
        c = (int)((mask >> 21) & 7);
        if (!cmp10(v.product, ex ? w[282] : 0, c ? c : 1)) goto no;
    }
    if (type & 0x40 /* SUITENAME */) {
        WORD ws = ex ? *(WORD *)(w + 280) : 0;
        c = (int)((mask >> 18) & 7);
        if (c == 6 /* VER_AND */) { if ((v.suite & ws) != ws) goto no; }
        else if (c == 7 /* VER_OR */) { if (!(v.suite & ws) && ws) goto no; }
        else if (!cmp10(v.suite, ws, c ? c : 1)) goto no;
    }
    if (type & 0x08 /* PLATFORMID */) {
        c = (int)((mask >> 9) & 7);
        if (!cmp10(v.plat, want->dwPlatformId, c ? c : 1)) goto no;
    }
    if (type & 0x04 /* BUILDNUMBER */) {
        c = (int)((mask >> 6) & 7);
        if (!cmp10(v.build, want->dwBuildNumber, c ? c : 1)) goto no;
    }
    /* major / minor / service pack major / minor are compared as one number,
     * most significant field first, as the real function does */
    hv[0] = v.major; hv[1] = v.minor; hv[2] = v.sp; hv[3] = 0;
    wv[0] = want->dwMajorVersion; wv[1] = want->dwMinorVersion;
    wv[2] = ex ? *(WORD *)(w + 276) : 0;
    wv[3] = ex ? *(WORD *)(w + 278) : 0;
    {
        static const DWORD bits[4] = { 0x02, 0x01, 0x20, 0x10 };   /* MAJOR, MINOR, SP-MAJOR, SP-MINOR */
        static const int shift[4] = { 3, 0, 15, 12 };
        for (i = 0; i < 4; i++) {
            if (!(type & bits[i])) continue;
            c = (int)((mask >> shift[i]) & 7);
            if (hv[i] != wv[i]) { if (!cmp10(hv[i], wv[i], c)) goto no; return TRUE; }
            if (c == 2 || c == 4) {     /* strictly greater/less: decided by a later field */
                int j, any = 0;
                for (j = i + 1; j < 4; j++) if (type & bits[j]) any = 1;
                if (!any) goto no;
            }
        }
    }
    return TRUE;
no:
    SetLastError(ERROR_OLD_WIN_VERSION);
    return FALSE;
}

REXAPI BOOL WINAPI rex_VerifyVersionInfoA(OSVERSIONINFOA *want, DWORD type, ULONGLONG mask)
{
    BYTE w[284];
    memset(w, 0, sizeof w);
    if (!want) { SetLastError(ERROR_BAD_ARGUMENTS); return FALSE; }
    ((OSVERSIONINFOW *)w)->dwOSVersionInfoSize = want->dwOSVersionInfoSize >= 156 ? 284 : 276;
    ((OSVERSIONINFOW *)w)->dwMajorVersion = want->dwMajorVersion;
    ((OSVERSIONINFOW *)w)->dwMinorVersion = want->dwMinorVersion;
    ((OSVERSIONINFOW *)w)->dwBuildNumber = want->dwBuildNumber;
    ((OSVERSIONINFOW *)w)->dwPlatformId = want->dwPlatformId;
    if (want->dwOSVersionInfoSize >= 156) memcpy(w + 276, (BYTE *)want + 148, 8);
    return rex_VerifyVersionInfoW((OSVERSIONINFOW *)w, type, mask);
}

/* GetProductInfo: the edition of the reported Windows (PRODUCT_*), 0 when it
 * has none (everything before Vista).  shimapi9.c forwards here. */
int rexsh_product_info(DWORD *type)
{
    VER10 v;
    if (!ver10(&v) || !v.mode) return 0;
    *type = v.ptype;
    return 1;
}

/* ---- Nt* queries ----------------------------------------------------------- */
/* NT 3.1 knows no parents: InheritedFromUniqueProcessId from rexppid.h */
int rexsh_ppid_override(const char *name)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50 && rexl_ncmp(name, "NtQueryInformationProcess") == 0;
}
REXAPI RXSTATUS WINAPI rex_NtQueryInformationProcess(HANDLE h, int cls, PVOID buf, ULONG len, PULONG ret)
{
    if (!(GetVersion() & 0x80000000UL)) {
        typedef RXSTATUS (WINAPI *QIP)(HANDLE, int, PVOID, ULONG, PULONG);
        QIP q = (QIP)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationProcess"); RXSTATUS r; DWORD lo, hi, *b = (DWORD *)buf;
        if (q) {
            r = q(h, cls, buf, len, ret);
            if (cls == 0 && r >= 0 && sizeof(void *) == 4 && len >= 24 && rexsh_ppid_override("NtQueryInformationProcess"))     /* (what NT 3.1 has there comes from the kernel's stack) */
                b[5] = rexpp_born(h, &lo, &hi) ? rexpp_of(b[4], lo, hi) : 0;
            return r;
        }
    }
    if (cls == 0 /* ProcessBasicInformation */ && (h == GetCurrentProcess() || h == (HANDLE)(LONG_PTR)-1)) {
        struct { LONG exitst; PVOID peb; ULONG_PTR aff; LONG pri; ULONG_PTR pid, ppid; } *b = buf;
        if (len < sizeof *b) return RX10_INFO_MISMATCH;
        memset(b, 0, sizeof *b);
        b->exitst = STILL_ACTIVE;
        b->peb = (PVOID)p10("REXCORE.DLL", "RexPeb");
        b->aff = 1; b->pri = 8;
        b->pid = GetCurrentProcessId();
        if (ret) *ret = sizeof *b;
        return RX10_OK;
    }
    if (ret) *ret = 0;
    return RX10_NOTIMPL;
}

/* NtQuerySystemInformation: shimapi29.c */
REXAPI RXSTATUS WINAPI rex_NtQueryObject(HANDLE h, int cls, PVOID buf, ULONG len, PULONG ret)
{ (void)h; (void)cls; (void)buf; (void)len; if (ret) *ret = 0; return RX10_NOTIMPL; }

REXAPI RXSTATUS WINAPI rex_NtQueryVirtualMemory(HANDLE p, PVOID addr, int cls, PVOID buf, SIZE_T len, PSIZE_T ret)
{
    SIZE_T n;
    if (cls != 0 /* MemoryBasicInformation */) return RX10_NOTIMPL;
    if (len < sizeof(MEMORY_BASIC_INFORMATION)) return RX10_INFO_MISMATCH;
    n = (p == GetCurrentProcess() || p == (HANDLE)(LONG_PTR)-1)
        ? VirtualQuery(addr, (PMEMORY_BASIC_INFORMATION)buf, len)
        : VirtualQueryEx(p, addr, (PMEMORY_BASIC_INFORMATION)buf, len);
    if (ret) *ret = n;
    return n ? RX10_OK : RX10_INVALID_PARAM;
}

REXAPI RXSTATUS WINAPI rex_NtReadVirtualMemory(HANDLE p, PVOID a, PVOID b, SIZE_T n, PSIZE_T got)
{
    SIZE_T r = 0;
    BOOL ok = ReadProcessMemory(p, a, b, n, &r);
    if (got) *got = r;
    return ok ? RX10_OK : RX10_ACCESS;
}

REXAPI RXSTATUS WINAPI rex_NtMapViewOfSection(HANDLE s, HANDLE p, PVOID *base, ULONG_PTR z, SIZE_T c,
                                              PLARGE_INTEGER off, PSIZE_T vs, int inh, ULONG at, ULONG prot)
{ (void)s; (void)p; (void)base; (void)z; (void)c; (void)off; (void)vs; (void)inh; (void)at; (void)prot; return RX10_NOTIMPL; }
REXAPI RXSTATUS WINAPI rex_NtUnmapViewOfSection(HANDLE p, PVOID base)
{
    if (p == GetCurrentProcess() || p == (HANDLE)(LONG_PTR)-1) return UnmapViewOfFile(base) ? RX10_OK : RX10_INVALID_PARAM;
    return RX10_NOTIMPL;
}
/* NtQuerySection.  Chromium's shared-memory code (ipc/chromium in Firefox)
 * asks whether a section it was handed is an image before it maps it:
 *     NtQuerySection(h, SectionBasicInformation, &info, 16, NULL)
 * and looks the function up with GetProcAddress, unchecked - where ntdll has
 * no such export (Windows 9x) the call went to address 0.
 *
 * An NT host's own function is used when there is one.  Windows 9x has no
 * section objects to query; what can be measured there is the size, by
 * mapping the whole section once (VirtualQuery on the view).  The
 * attributes are SEC_COMMIT: CreateFileMapping of Windows 9x takes no
 * SEC_IMAGE, so no handle a program holds is an image section; whether the
 * mapping is backed by a file cannot be told and SEC_FILE is not reported. */
REXAPI RXSTATUS WINAPI rex_NtQuerySection(HANDLE h, int cls, PVOID buf, SIZE_T len, PSIZE_T ret)
{
    typedef RXSTATUS (WINAPI *NQS)(HANDLE, int, PVOID, SIZE_T, PSIZE_T);
    struct basic10 { PVOID base; ULONG attrs; LARGE_INTEGER maxsize; } *b = (struct basic10 *)buf;
    MEMORY_BASIC_INFORMATION mbi; void *view;
    if (!(GetVersion() & 0x80000000UL)) {
        HMODULE nt = GetModuleHandleA("ntdll.dll");
        NQS real = nt ? (NQS)GetProcAddress(nt, "NtQuerySection") : NULL;
        if (real && (FARPROC)real != (FARPROC)rex_NtQuerySection) return real(h, cls, buf, len, ret);
        return RX10_NOTIMPL;
    }
    if (ret) *ret = 0;
    if (cls == 1 /* SectionImageInformation */) return (RXSTATUS)0xC0000049UL;   /* STATUS_SECTION_NOT_IMAGE */
    if (cls != 0 /* SectionBasicInformation */) return (RXSTATUS)0xC0000003UL;   /* STATUS_INVALID_INFO_CLASS */
    if (len != sizeof *b || !b) return RX10_INFO_MISMATCH;
    view = MapViewOfFile(h, FILE_MAP_READ, 0, 0, 0);
    if (!view) return GetLastError() == ERROR_ACCESS_DENIED ? RX10_ACCESS : (RXSTATUS)0xC0000008UL;   /* STATUS_INVALID_HANDLE */
    memset(&mbi, 0, sizeof mbi);
    VirtualQuery(view, &mbi, sizeof mbi);
    UnmapViewOfFile(view);
    b->base = NULL;
    b->attrs = 0x08000000UL;                       /* SEC_COMMIT */
    b->maxsize.QuadPart = (LONGLONG)mbi.RegionSize;
    if (ret) *ret = sizeof *b;
    return RX10_OK;
}
REXAPI RXSTATUS WINAPI rex_NtDeviceIoControlFile(HANDLE h, HANDLE e, PVOID apc, PVOID ctx, PVOID io, ULONG code,
                                                 PVOID in, ULONG nin, PVOID out, ULONG nout)
{ (void)h; (void)e; (void)apc; (void)ctx; (void)io; (void)code; (void)in; (void)nin; (void)out; (void)nout; return RX10_NOTIMPL; }
REXAPI RXSTATUS WINAPI rex_NtOpenDirectoryObject(PHANDLE h, DWORD a, PVOID oa)
{ (void)a; (void)oa; if (h) *h = NULL; return RX10_NOTIMPL; }
REXAPI RXSTATUS WINAPI rex_NtQueryDirectoryObject(HANDLE h, PVOID b, ULONG l, BOOLEAN one, BOOLEAN rs, PULONG ctx, PULONG ret)
{ (void)h; (void)b; (void)l; (void)one; (void)rs; (void)ctx; if (ret) *ret = 0; return RX10_NOTIMPL; }

/* ======================================================================== */
/*  kernel32                                                                */
/* ======================================================================== */
typedef struct { DWORD dwLength, dwMemoryLoad; ULONGLONG ullTotalPhys, ullAvailPhys, ullTotalPageFile,
                 ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual; } RX10_MSEX;
REXAPI BOOL WINAPI rex_GlobalMemoryStatusEx(RX10_MSEX *m)
{
    MEMORYSTATUS s;
    if (!m || m->dwLength != sizeof *m) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    s.dwLength = sizeof s;
    GlobalMemoryStatus(&s);
    m->dwMemoryLoad = s.dwMemoryLoad;
    m->ullTotalPhys = s.dwTotalPhys; m->ullAvailPhys = s.dwAvailPhys;
    m->ullTotalPageFile = s.dwTotalPageFile; m->ullAvailPageFile = s.dwAvailPageFile;
    m->ullTotalVirtual = s.dwTotalVirtual; m->ullAvailVirtual = s.dwAvailVirtual;
    m->ullAvailExtendedVirtual = 0;
    return TRUE;
}

int n43_dnsname(int type, char *out, int cap);                 /* shimapi43.c */
REXAPI BOOL WINAPI rex_GetComputerNameExA(int type, LPSTR buf, LPDWORD n)
{
    typedef BOOL (WINAPI *P)(int, LPSTR, LPDWORD);
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    P h = (P)GetProcAddress(k, "GetComputerNameExA");
    MEMORY_BASIC_INFORMATION mi;
    char dn[300]; int dl;
    if (h && self && VirtualQuery((LPCVOID)h, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) h = NULL;
    if (h) return h(type, buf, n);
    if (!n || type < 0 || type > 7) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    dl = n43_dnsname(type, dn, sizeof dn);             /* DNS names: TCP/IP settings (shimapi43.c) */
    if (dl < 0) return GetComputerNameA(buf, n);       /* NetBIOS names */
    if (!buf || *n <= (DWORD)dl) { *n = (DWORD)dl + 1; SetLastError(ERROR_MORE_DATA); return FALSE; }
    memcpy(buf, dn, (size_t)dl + 1);
    *n = (DWORD)dl;
    return TRUE;
}

REXAPI BOOL WINAPI rex_GetVolumePathNameW(LPCWSTR path, LPWSTR out, DWORD n)
{
    WCHAR r[MAX_PATH]; int L = 0;
    if (!path || !out || n < 4) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (path[0] && path[1] == ':') { r[0] = path[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0; L = 3; }
    else if (path[0] == '\\' && path[1] == '\\') {             /* \\server\share\ */
        int sl = 0;
        while (path[L] && L < MAX_PATH - 2) { r[L] = path[L]; if (path[L] == '\\' && ++sl == 4) { L++; break; } L++; }
        if (sl < 4) r[L++] = '\\';
        r[L] = 0;
    } else {
        DWORD k = GetCurrentDirectoryA(0, NULL); char cd[MAX_PATH];
        (void)k;
        GetCurrentDirectoryA(MAX_PATH, cd);
        r[0] = (WCHAR)cd[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0; L = 3;
    }
    if ((DWORD)L + 1 > n) { SetLastError(ERROR_FILENAME_EXCED_RANGE); return FALSE; }
    memcpy(out, r, (L + 1) * sizeof(WCHAR));
    return TRUE;
}

/* Module32FirstW / NextW: shimapi29.c (Toolhelp) */

REXAPI BOOL WINAPI rex_ProcessIdToSessionId(DWORD pid, DWORD *sid)
{ (void)pid; if (!sid) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } *sid = 0; return TRUE; }

/* OpenThread (Windows ME, 2000).  Windows NT has had the native call from
 * the start: NtOpenThread with the thread id in a CLIENT_ID.  Windows 95 /
 * 98 have no way from a thread id to a handle that this code knows of -
 * there only the calling thread can be opened (by duplicating its handle). */
DWORD rexsh_rights195(DWORD a, int thread);      /* shimapi195.c: rights since Vista */
REXAPI HANDLE WINAPI rex_OpenThread(DWORD access, BOOL inh, DWORD tid)
{
    typedef HANDLE (WINAPI *P)(DWORD, BOOL, DWORD);
    typedef LONG (WINAPI *NOT_)(PHANDLE, ULONG, PVOID, PVOID);
    P host = (P)p10("KERNEL32.DLL", "OpenThread");
    access = rexsh_rights195(access, 1);
    if (host) return host(access, inh, tid);
    if (!(GetVersion() & 0x80000000UL)) {
        NOT_ nt = (NOT_)p10("NTDLL.DLL", "NtOpenThread");
        struct { ULONG Length; HANDLE Root; PVOID Name; ULONG Attributes; PVOID Sd, Qos; } oa;
        struct { HANDLE Process, Thread; } cid;
        HANDLE h = NULL; LONG st;
        if (nt) {
            memset(&oa, 0, sizeof oa); oa.Length = sizeof oa; oa.Attributes = inh ? 2 /* OBJ_INHERIT */ : 0;
            cid.Process = NULL; cid.Thread = (HANDLE)(ULONG_PTR)tid;
            st = nt(&h, access, &oa, &cid);
            if (st >= 0 && h) return h;
            SetLastError(st == (LONG)0xC0000022L ? ERROR_ACCESS_DENIED : ERROR_INVALID_PARAMETER);
            return NULL;
        }
    }
    if (tid == GetCurrentThreadId()) {       /* a real handle to ourselves */
        HANDLE h = NULL;
        if (DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h, access, inh, 0)) return h;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

REXAPI BOOL WINAPI rex_ReplaceFileA(LPCSTR replaced, LPCSTR repl, LPCSTR backup, DWORD f, PVOID e, PVOID r)
{
    (void)f; (void)e; (void)r;
    if (!replaced || !repl) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (backup && !CopyFileA(replaced, backup, FALSE)) return FALSE;
    SetFileAttributesA(replaced, FILE_ATTRIBUTE_NORMAL);
    if (!DeleteFileA(replaced) && GetLastError() != ERROR_FILE_NOT_FOUND) return FALSE;
    return MoveFileA(repl, replaced);
}
REXAPI BOOL WINAPI rex_ReplaceFileW(LPCWSTR replaced, LPCWSTR repl, LPCWSTR backup, DWORD f, PVOID e, PVOID r)
{
    char a[MAX_PATH], b[MAX_PATH], c[MAX_PATH];
    if (!replaced || !repl) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    WideCharToMultiByte(CP_ACP, 0, replaced, -1, a, MAX_PATH, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, repl, -1, b, MAX_PATH, NULL, NULL);
    if (backup) WideCharToMultiByte(CP_ACP, 0, backup, -1, c, MAX_PATH, NULL, NULL);
    return rex_ReplaceFileA(a, b, backup ? c : NULL, f, e, r);
}

/* ---- job objects: not available (callers treat failure as "no job") ---- */
/* job objects: shimapi40.c */

/* RegisterWaitForSingleObject, UnregisterWait(Ex): shimapi201.c */

/* ======================================================================== */
/*  advapi32 (no NT security model on 9x)                                   */
/* ======================================================================== */
/* CheckTokenMembership (Windows 2000): on Windows 9x everyone counts as an
 * administrator (shimapi60.c); on NT 3.x / 4.0 the enabled groups of the
 * token given - or of the thread's / the process's - are compared */
int rexsh_tok9x_member(PSID sid);
REXAPI BOOL WINAPI rex_CheckTokenMembership(HANDLE t, PSID sid, PBOOL is)
{
    HANDLE own = NULL; BYTE *g; DWORD need = 0, i, n; int m;
    if (!is || !sid) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *is = FALSE;
    if ((m = rexsh_tok9x_member(sid)) >= 0) { *is = m == 1; return TRUE; }
    if (!t) {
        if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &own) &&
            !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &own)) return FALSE;
        t = own;
    }
    GetTokenInformation(t, TokenGroups, NULL, 0, &need);
    g = need ? (BYTE *)HeapAlloc(GetProcessHeap(), 0, need) : NULL;
    if (!g || !GetTokenInformation(t, TokenGroups, g, need, &need)) {
        DWORD e = GetLastError();
        if (g) HeapFree(GetProcessHeap(), 0, g);
        if (own) CloseHandle(own);
        SetLastError(e);
        return FALSE;
    }
    n = ((TOKEN_GROUPS *)g)->GroupCount;
    for (i = 0; i < n; i++) {
        SID_AND_ATTRIBUTES *a = &((TOKEN_GROUPS *)g)->Groups[i];
        if ((a->Attributes & SE_GROUP_ENABLED) && EqualSid(a->Sid, sid)) { *is = TRUE; break; }
    }
    HeapFree(GetProcessHeap(), 0, g);
    if (own) CloseHandle(own);
    return TRUE;
}
REXAPI BOOL WINAPI rex_IsTokenRestricted(HANDLE t) { (void)t; SetLastError(ERROR_SUCCESS); return FALSE; }
REXAPI BOOL WINAPI rex_CreateRestrictedToken(HANDLE t, DWORD f, DWORD n1, PVOID a, DWORD n2, PVOID b, DWORD n3, PVOID c, PHANDLE o)
{ (void)t; (void)f; (void)n1; (void)a; (void)n2; (void)b; (void)n3; (void)c; if (o) *o = NULL; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
/* the SDDL functions: shimapi38.c */
REXAPI BOOL WINAPI rex_QueryServiceStatusEx(SC_HANDLE s, int l, LPBYTE b, DWORD n, LPDWORD need)
{ (void)s; (void)l; (void)b; (void)n; if (need) *need = 0; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI BOOL WINAPI rex_ChangeServiceConfig2W(SC_HANDLE s, DWORD l, LPVOID i)
{ (void)s; (void)l; (void)i; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI LONG WINAPI rex_RegDisablePredefinedCache(void) { return ERROR_SUCCESS; }
REXAPI ULONG WINAPI rex_RegisterTraceGuidsW(PVOID cb, PVOID ctx, const GUID *g, ULONG n, PVOID r, LPCWSTR m, LPCWSTR res, ULONGLONG *h)
{ (void)cb; (void)ctx; (void)g; (void)n; (void)r; (void)m; (void)res; if (h) *h = 0; return ERROR_CALL_NOT_IMPLEMENTED; }
REXAPI ULONG WINAPI rex_UnregisterTraceGuids(ULONGLONG h) { (void)h; return ERROR_SUCCESS; }
REXAPI ULONG WINAPI rex_TraceEvent(ULONGLONG h, PVOID e) { (void)h; (void)e; return ERROR_INVALID_HANDLE; }
REXAPI ULONGLONG WINAPI rex_GetTraceLoggerHandle(PVOID b) { (void)b; SetLastError(ERROR_INVALID_HANDLE); return 0; }

/* ======================================================================== */
/*  crypt32 / netapi32 / shell32 / shlwapi / user32                         */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_CertGetCertificateChain(HANDLE e, PVOID c, LPFILETIME t, HANDLE s, PVOID p, DWORD f, PVOID r, PVOID *out)
{ (void)e; (void)c; (void)t; (void)s; (void)p; (void)f; (void)r; if (out) *out = NULL; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI void WINAPI rex_CertFreeCertificateChain(PVOID c) { (void)c; }
REXAPI PVOID WINAPI rex_CertFindChainInStore(HANDLE s, DWORD e, DWORD f, DWORD t, const void *p, PVOID prev)
{ (void)s; (void)e; (void)f; (void)t; (void)p; (void)prev; SetLastError((DWORD)0x80092004L); return NULL; }
REXAPI DWORD WINAPI rex_CertGetNameStringW(PVOID c, DWORD t, DWORD f, PVOID p, LPWSTR out, DWORD n)
{ (void)c; (void)t; (void)f; (void)p; if (out && n) out[0] = 0; return 1; }
REXAPI DWORD WINAPI rex_CertGetNameStringA(PVOID c, DWORD t, DWORD f, PVOID p, LPSTR out, DWORD n)
{ (void)c; (void)t; (void)f; (void)p; if (out && n) out[0] = 0; return 1; }
REXAPI BOOL WINAPI rex_CryptAcquireCertificatePrivateKey(PVOID c, DWORD f, PVOID r, ULONG_PTR *k, DWORD *spec, BOOL *fr)
{ (void)c; (void)f; (void)r; if (k) *k = 0; if (spec) *spec = 0; if (fr) *fr = FALSE; SetLastError((DWORD)0x8009200BL); return FALSE; }
REXAPI BOOL WINAPI rex_CryptQueryObject(DWORD t, const void *o, DWORD ct, DWORD ft, DWORD f, DWORD *a, DWORD *b,
                                        DWORD *c, HANDLE *d, PVOID *e, const void **g)
{
    (void)t; (void)o; (void)ct; (void)ft; (void)f;
    if (a) *a = 0; if (b) *b = 0; if (c) *c = 0; if (d) *d = NULL; if (e) *e = NULL; if (g) *g = NULL;
    SetLastError((DWORD)0x80092009L);
    return FALSE;
}

REXAPI DWORD WINAPI rex_NetApiBufferFree(PVOID b) { if (b) HeapFree(GetProcessHeap(), 0, b); return 0; }
REXAPI DWORD WINAPI rex_NetUserGetInfo(LPCWSTR srv, LPCWSTR user, DWORD lvl, LPBYTE *buf)
{ (void)srv; (void)user; (void)lvl; if (buf) *buf = NULL; return 2221; /* NERR_UserNotFound */ }

/* Windows 95 / 98 / ME and NT 4.0 have a shell, and its folders are the
 * answer: the Start menu, the desktop, the fonts.  What this shell does not
 * know yet lies where the later versions of the same systems keep it (98:
 * C:\\WINDOWS\\Application Data).  Measured on Windows 95 RTM: the Start menu
 * and desktop entries of 7-Zip's and Notepad++'s installers went to a
 * REXDATA folder of their own, where nobody sees them. */
static void mkdirs10(char *p)
{
    int i;
    for (i = 3; p[i]; i++) if (p[i] == '\\') { p[i] = 0; if (GetFileAttributesA(p) == 0xFFFFFFFFUL) CreateDirectoryA(p, NULL); p[i] = '\\'; }
    if (GetFileAttributesA(p) == 0xFFFFFFFFUL) CreateDirectoryA(p, NULL);
}
static int shell10(int csidl, char *out)
{
    typedef HRESULT (WINAPI *PL)(HWND, int, void **); typedef BOOL (WINAPI *PP)(const void *, LPSTR); typedef HRESULT (WINAPI *PM)(void **);
    HMODULE m = GetModuleHandleA("SHELL32.DLL"); PL loc; PP path; PM gm; void *id = NULL; int ok = 0;
    if (!m) m = LoadLibraryA("SHELL32.DLL");
    if (!m) return 0;
    loc = (PL)GetProcAddress(m, "SHGetSpecialFolderLocation"); path = (PP)GetProcAddress(m, "SHGetPathFromIDListA"); gm = (PM)GetProcAddress(m, "SHGetMalloc");
    if (!path) path = (PP)GetProcAddress(m, "SHGetPathFromIDList");
    out[0] = 0;
    if (loc && path && loc(NULL, csidl, &id) >= 0 && id) {
        void *mal = NULL;
        ok = path(id, out) && out[0] && out[1] == ':';
        if (gm && gm(&mal) >= 0 && mal) { typedef void (WINAPI *FR)(void *, void *); ((FR)(*(void ***)mal)[5])(mal, id); }       /* IMalloc::Free */
    }
    return ok;
}
static int folder4x10(int csidl, char *out)
{
    /* same: another folder of this system, sub: below it; or a folder below the user's (U) or everybody's (A) */
    static const struct { int c, same; char base; const char *sub; } m[] = {
        { 0x17, 0x02, 0, NULL }, { 0x16, 0x0b, 0, NULL }, { 0x18, 0x07, 0, NULL }, { 0x19, 0x10, 0, NULL }, { 0x1d, 0x07, 0, NULL }, { 0x1e, 0x07, 0, NULL },
        { 0x1f, 0x06, 0, NULL }, { 0x2d, 0x15, 0, NULL }, { 0x2e, 0x05, 0, NULL }, { 0x2f, 0x02, 0, "Administrative Tools" }, { 0x30, 0x02, 0, "Administrative Tools" },
        { 0x27, 0x05, 0, "My Pictures" }, { 0x36, 0x05, 0, "My Pictures" }, { 0x0d, 0x05, 0, "My Music" }, { 0x35, 0x05, 0, "My Music" }, { 0x0e, 0x05, 0, "My Videos" }, { 0x37, 0x05, 0, "My Videos" },
        { 0x28, 0, 'U', "" }, { 0x1a, 0, 'U', "Application Data" }, { 0x1c, 0, 'U', "Local Settings\\Application Data" }, { 0x3b, 0, 'U', "Local Settings\\Application Data\\Microsoft\\CD Burning" },
        { 0x23, 0, 'A', "Application Data" }, { 0x20, 0, 'U', "Temporary Internet Files" }, { 0x21, 0, 'U', "Cookies" }, { 0x22, 0, 'U', "History" },
        { 0x06, 0, 'U', "Favorites" }, { 0x13, 0, 'U', "NetHood" }, { 0x1b, 0, 'U', "PrintHood" }, { 0x08, 0, 'U', "Recent" }, { 0x09, 0, 'U', "SendTo" },
        { 0x15, 0, 'U', "ShellNew" }, { 0x05, 0, 'D', "My Documents" } };
    int i, n; DWORD v = GetVersion();
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) != 4) return 0;
    if (shell10(csidl, out)) return 1;
    for (i = 0; i < (int)(sizeof m / sizeof m[0]) && m[i].c != csidl; i++) ;
    if (i == (int)(sizeof m / sizeof m[0])) return 0;
    if (!m[i].base) { if (!folder4x10(m[i].same, out)) return 0; }
    else {
        if (!GetWindowsDirectoryA(out, MAX_PATH - 80)) return 0;
        n = lstrlenA(out); if (n && out[n - 1] == '\\') out[--n] = 0;
        if (m[i].base == 'D') out[2] = 0;                              /* the drive */
        else if (m[i].base == 'A') lstrcatA(out, (v & 0x80000000UL) ? "\\All Users" : "\\Profiles\\All Users");
        else {                                                         /* the folder that holds the user's desktop */
            char d[MAX_PATH];
            if (shell10(0x10, d)) { for (n = lstrlenA(d); n > 3 && d[n - 1] != '\\'; n--) ; if (n > 3) { d[n - 1] = 0; lstrcpyA(out, d); } }
        }
    }
    if (m[i].sub && m[i].sub[0]) { lstrcatA(out, "\\"); lstrcatA(out, m[i].sub); }
    mkdirs10(out);
    return 1;
}

/* Special folders on hosts with neither SHGetFolderPath nor
 * SHGetSpecialFolderPath (NT 3.x, Windows 95 RTM).  Root: %REX_DATADIR%
 * (REXSETUP sets it for long-name programs when the Windows drive keeps only
 * 8.3 names), else %USERPROFILE%, else <Windows drive>\REXDATA.  The
 * sub-folders have 8.3 names so they work on every file system. */
int rexsh_folder_fallback(int csidl, int create, char *out)
{
    static const struct { int c; const char *sub; } m[] = {
        { 0x1a, "APPDATA" },  { 0x1c, "LOCALAPP" }, { 0x05, "MYDOCS" },   { 0x2e, "MYDOCS" },
        { 0x10, "DESKTOP" },  { 0x19, "DESKTOP" },  { 0x23, "COMAPP" },   { 0x20, "INETCACH" },
        { 0x21, "COOKIES" },  { 0x22, "HISTORY" },  { 0x08, "RECENT" },   { 0x06, "FAVORITE" },
        { 0x27, "MYPICS" },   { 0x0d, "MYMUSIC" },  { 0x0e, "MYVIDEO" },  { 0x15, "TEMPLATE" },
        { 0x09, "SENDTO" },   { 0x02, "PROGRAMS" }, { 0x0b, "STARTMNU" }, { 0x07, "STARTUP" },
        { 0x17, "PROGRAMS" }, { 0x16, "STARTMNU" }, { 0x18, "STARTUP" },  { 0x28, "" },
        { 0x13, "NETHOOD" },  { 0x1b, "PRNHOOD" },  { 0x1d, "STARTUP" },  { 0x1e, "STARTUP" },
        { 0x1f, "FAVORITE" }, { 0x2d, "TEMPLATE" }, { 0x2f, "ADMTOOLS" }, { 0x30, "ADMTOOLS" },
        { 0x35, "MYMUSIC" },  { 0x36, "MYPICS" },   { 0x37, "MYVIDEO" },  { 0x3b, "CDBURN" },
    };
    char root[MAX_PATH]; int i, n;
    csidl &= 0xFF;
    if (GetEnvironmentVariableA("REX_DATADIR", root, MAX_PATH) <= 0 && folder4x10(csidl, out)) return 1;
    switch (csidl) {
    case 0x24: return GetWindowsDirectoryA(out, MAX_PATH) != 0;           /* Windows */
    case 0x25: case 0x29: return GetSystemDirectoryA(out, MAX_PATH) != 0; /* System  */
    case 0x14:                                                            /* Fonts   */
        if (!GetWindowsDirectoryA(out, MAX_PATH)) return 0;
        lstrcatA(out, "\\FONTS");                     /* (NT 3.x: \SYSTEM is meant, shimapi90.c fonts90) */
        return 1;
    case 0x26: case 0x2a: case 0x2b: case 0x2c:                           /* Program Files, its Common Files */
        {   /* where the registry says (REXLDR writes it on NT 3.x): installers
             * and Windows Installer read it there, both must agree */
            HKEY k; DWORD ty = 0, cb = MAX_PATH - 1; int ok = 0;
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion", 0, KEY_READ, &k) == ERROR_SUCCESS) {
                ok = RegQueryValueExA(k, csidl == 0x2b || csidl == 0x2c ? "CommonFilesDir" : "ProgramFilesDir", NULL, &ty, (BYTE *)out, &cb) == ERROR_SUCCESS &&
                     ty == REG_SZ && out[0];
                RegCloseKey(k);
            }
            if (ok) { if (create) CreateDirectoryA(out, NULL); return 1; }
        }
        if (!GetWindowsDirectoryA(out, MAX_PATH)) return 0;
        lstrcpyA(out + 2, "\\WIN32APP");          /* NT 3.x's own folder for programs */
        if (GetFileAttributesA(out) == 0xFFFFFFFF) lstrcpyA(out + 2, "\\PROGRAMS");
        if (create) CreateDirectoryA(out, NULL);
        return 1;
    }
    for (i = 0; i < (int)(sizeof m / sizeof m[0]); i++)
        if (m[i].c == csidl) break;
    if (i == (int)(sizeof m / sizeof m[0])) return 0;
    n = (int)GetEnvironmentVariableA("REX_DATADIR", root, MAX_PATH);
    if (n <= 0 || n >= MAX_PATH) n = (int)GetEnvironmentVariableA("USERPROFILE", root, MAX_PATH);
    if (n <= 0 || n >= MAX_PATH) {
        if (!GetWindowsDirectoryA(root, MAX_PATH)) return 0;
        lstrcpyA(root + 2, "\\REXDATA");
    }
    /* The folders of a user are there on Windows, from the first log-on on:
     * they are made when somebody asks, also without CSIDL_FLAG_CREATE
     * (measured on NT 3.1: Mozilla's installer, "Error creating shortcut" for
     * the desktop, whose folder nobody had made). */
    CreateDirectoryA(root, NULL);
    lstrcpyA(out, root);
    if (*m[i].sub) {
        lstrcatA(out, "\\");
        lstrcatA(out, m[i].sub);
        CreateDirectoryA(out, NULL);
    }
    return 1;
}

/* USERENV's profile folders on hosts without USERENV.DLL (NT 3.x, Windows
 * 9x): the user's profile is the root of the special folders above
 * (%USERPROFILE% where it is set, else REXSHIM's per-user data root), the
 * profiles folder is the folder that holds it.  libuv's os.homedir (Node,
 * Electron) asks GetUserProfileDirectoryW when USERPROFILE is not set. */
static int profile10(int parent, char *out)
{
    char *p, *b;
    DWORD n = GetEnvironmentVariableA("USERPROFILE", out, MAX_PATH);
    if (!n || n >= MAX_PATH) { if (!rexsh_folder_fallback(0x28, 1, out)) return 0; }
    if (parent) {
        for (b = NULL, p = out; *p; p++) if (*p == '\\') b = p;
        if (!b || b - out < 3) return 0;               /* a drive root has no parent folder */
        *b = 0;
    }
    return 1;
}
static BOOL profret10A(const char *path, LPSTR dir, LPDWORD size)
{
    DWORD need = (DWORD)lstrlenA(path) + 1;
    if (!size) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!dir || *size < need) { *size = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    lstrcpyA(dir, path); *size = need;
    return TRUE;
}
static BOOL profret10W(const char *path, LPWSTR dir, LPDWORD size)
{
    WCHAR w[MAX_PATH]; int n = MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH);
    if (n <= 0) return FALSE;
    if (!size) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!dir || *size < (DWORD)n) { *size = (DWORD)n; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memcpy(dir, w, n * sizeof(WCHAR)); *size = (DWORD)n;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetUserProfileDirectoryA(HANDLE tok, LPSTR dir, LPDWORD size)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPSTR, LPDWORD);
    P f = (P)h10("USERENV.DLL", "GetUserProfileDirectoryA"); char a[MAX_PATH];
    if (f) return f(tok, dir, size);
    if (!tok) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!profile10(0, a)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
    return profret10A(a, dir, size);
}
REXAPI BOOL WINAPI rex_GetUserProfileDirectoryW(HANDLE tok, LPWSTR dir, LPDWORD size)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPWSTR, LPDWORD);
    P f = (P)h10("USERENV.DLL", "GetUserProfileDirectoryW"); char a[MAX_PATH];
    if (f) return f(tok, dir, size);
    if (!tok) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!profile10(0, a)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
    return profret10W(a, dir, size);
}
REXAPI BOOL WINAPI rex_GetProfilesDirectoryA(LPSTR dir, LPDWORD size)
{
    typedef BOOL (WINAPI *P)(LPSTR, LPDWORD);
    P f = (P)h10("USERENV.DLL", "GetProfilesDirectoryA"); char a[MAX_PATH];
    if (f) return f(dir, size);
    if (!profile10(1, a)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
    return profret10A(a, dir, size);
}
REXAPI BOOL WINAPI rex_GetProfilesDirectoryW(LPWSTR dir, LPDWORD size)
{
    typedef BOOL (WINAPI *P)(LPWSTR, LPDWORD);
    P f = (P)h10("USERENV.DLL", "GetProfilesDirectoryW"); char a[MAX_PATH];
    if (f) return f(dir, size);
    if (!profile10(1, a)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
    return profret10W(a, dir, size);
}

REXAPI HRESULT WINAPI rex_SHGetFolderPathW(HWND h, int csidl, HANDLE tok, DWORD fl, LPWSTR out)
{
    typedef HRESULT (WINAPI *PA)(HWND, int, HANDLE, DWORD, LPSTR);
    typedef BOOL (WINAPI *PS)(HWND, LPSTR, int, BOOL);
    PA fa = (PA)p10("SHELL32.DLL", "SHGetFolderPathA");
    PS sp; char a[MAX_PATH]; HRESULT r = E_FAIL;
    if (!out) return E_INVALIDARG;
    if (!fa) fa = (PA)p10("SHFOLDER.DLL", "SHGetFolderPathA");
    if (fa) r = fa(h, csidl, tok, fl, a);
    if (r != S_OK) {
        sp = (PS)p10("SHELL32.DLL", "SHGetSpecialFolderPathA");
        r = (sp && sp(h, a, csidl & 0xFF, (csidl & 0x8000) != 0)) ? S_OK : E_FAIL;
    }
    if (r != S_OK && rexsh_folder_fallback(csidl, (csidl & 0x8000) != 0, a)) r = S_OK;
    if (r == S_OK) MultiByteToWideChar(CP_ACP, 0, a, -1, out, MAX_PATH);
    else out[0] = 0;
    return r;
}

/* AssocQueryStringW: shimapi52.c */

REXAPI BOOL WINAPI rex_AllowSetForegroundWindow(DWORD pid) { (void)pid; return TRUE; }
REXAPI BOOL WINAPI rex_LockSetForegroundWindow(UINT c) { (void)c; return TRUE; }

/* ======================================================================== */
/*  usp10: one script item for the whole run, simple break opportunities    */
/* ======================================================================== */
/* SCRIPT_ITEM = { int iCharPos; SCRIPT_ANALYSIS a (4 bytes) } */
REXAPI HRESULT WINAPI rex_ScriptItemize(const WCHAR *s, int n, int max, const void *ctl, const void *st,
                                        BYTE *items, int *count)
{
    (void)s; (void)ctl; (void)st;
    if (!s || n <= 0 || max < 2 || !items) return E_INVALIDARG;
    memset(items, 0, 16);
    *(int *)(items + 8) = n;            /* terminating item: iCharPos = n */
    if (count) *count = 1;
    return S_OK;
}

/* SCRIPT_LOGATTR: bit0 fSoftBreak, bit1 fWhiteSpace, bit2 fCharStop, bit3 fWordStop */
REXAPI HRESULT WINAPI rex_ScriptBreak(const WCHAR *s, int n, const void *sa, BYTE *la)
{
    int i;
    (void)sa;
    if (!s || n <= 0 || !la) return E_INVALIDARG;
    for (i = 0; i < n; i++) {
        WCHAR c = s[i], p = i ? s[i - 1] : 0;
        BYTE b = 0x04;                                         /* every char a stop */
        if (c == ' ' || c == '\t' || c == 0x3000) b |= 0x02;
        if (i && (p == ' ' || p == '\t' || p == '-' || p == 0x3000 || (p >= 0x3040 && p < 0xA000)
                  || (c >= 0x3040 && c < 0xA000)) && !(c == ' ' || c == '\t')) b |= 0x01 | 0x08;
        la[i] = b;
    }
    return S_OK;
}
