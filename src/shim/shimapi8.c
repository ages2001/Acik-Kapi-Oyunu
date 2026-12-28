/*
 * shimapi8.c - RetroExtender missing-API implementations, batch 8
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * kernel32 / advapi32 calls that Windows 9x and NT 3.x lack outright (no
 * stub at all, so a static import stops the program from loading):
 *
 *   IsProcessorFeaturePresent  CPUID, with the SIMD answers gated on the OS
 *                              really preserving the registers (98 SE/ME/NT 4
 *                              and later natively; WINSIMD 1.3 and later elsewhere)
 *   SetProcessAffinityMask     single-processor hosts: accepted
 *   LsaOpenPolicy / LsaClose / LsaAddAccountRights / LsaRemoveAccountRights /
 *   LsaNtStatusToWinError      9x has no LSA: STATUS_NOT_IMPLEMENTED
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
#define ST_NOT_IMPLEMENTED ((LONG)0xC0000002L)

/* ---- CPUID ---------------------------------------------------------------- */
#if defined(__WATCOMC__)
void rex_cpuid(unsigned long leaf, unsigned long *r);
#pragma aux rex_cpuid = \
    "push ebx" "push edi" "mov edi, esi" "cpuid" \
    "mov [edi], eax" "mov [edi+4], ebx" "mov [edi+8], ecx" "mov [edi+12], edx" \
    "pop edi" "pop ebx" parm [eax] [esi] modify [eax ecx edx];
void rex_cpuid7(unsigned long *r);
#pragma aux rex_cpuid7 = \
    "push ebx" "push edi" "mov edi, esi" "mov eax, 7" "xor ecx, ecx" "cpuid" \
    "mov [edi], eax" "mov [edi+4], ebx" "mov [edi+8], ecx" "mov [edi+12], edx" \
    "pop edi" "pop ebx" parm [esi] modify [eax ecx edx];
#elif defined(__GNUC__)
#include <cpuid.h>
static void rex_cpuid7(unsigned long *r)
{
    unsigned int a, b, c, d;
    __cpuid_count(7, 0, a, b, c, d);
    r[0] = a; r[1] = b; r[2] = c; r[3] = d;
}
static void rex_cpuid(unsigned long leaf, unsigned long *r)
{
    unsigned int a, b, c, d;
    __cpuid((unsigned int)leaf, a, b, c, d);
    r[0] = a; r[1] = b; r[2] = c; r[3] = d;
}
#endif

#if defined(__WATCOMC__)
unsigned long rex_eflags_id(void);
#pragma aux rex_eflags_id = \
    "pushfd" "pop eax" "mov ecx, eax" "xor eax, 200000h" "push eax" "popfd" \
    "pushfd" "pop eax" "push ecx" "popfd" "xor eax, ecx" value [eax] modify [ecx];
#endif

static int has_cpuid(void)
{
#if defined(_WIN64)
    return 1;
#elif defined(__WATCOMC__)
    return (rex_eflags_id() & 0x200000UL) != 0;   /* EFLAGS.ID toggles */
#else
    unsigned long a, b;
    __asm__ volatile ("pushfl; popl %0; movl %0, %1; xorl $0x200000, %0; pushl %0; popfl;"
                      "pushfl; popl %0; pushl %1; popfl" : "=&r"(a), "=&r"(b));
    return ((a ^ b) & 0x200000UL) != 0;
#endif
}

/* does the OS preserve XMM across thread switches? */
static int os_saves_xmm(void)
{
    DWORD v = GetVersion();
    int maj = LOBYTE(LOWORD(v)), min = HIBYTE(LOWORD(v));
    if (!(v & 0x80000000UL)) {                     /* NT */
        HKEY k; DWORD f = 0, cb = sizeof f, t;
        if (maj >= 5) return 1;                    /* 2000 / XP save XMM */
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                "SYSTEM\\CurrentControlSet\\Services\\winsimd\\Runtime", 0, KEY_READ, &k) == 0) {
            if (RegQueryValueExA(k, "GuardFlags", NULL, &t, (LPBYTE)&f, &cb) != 0) f = 0;
            RegCloseKey(k);
        }
        return (f & 3) == 3;                       /* WINSIMD 1.3 and later guard active */
    }
    /* 9x: 98 SE (4.10.2222) and ME save XMM; 95 / 98 first edition need WINSIMD */
    if (maj == 4 && (min > 10 || (min == 10 && (HIWORD(v) & 0x7FFF) >= 2222))) return 1;
    {
        HANDLE h = CreateFileA("\\\\.\\WINSIMD", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL);
        if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 1; }
    }
    return 0;
}

/* XCR0: which registers the system lets programs use with AVX (only where CPUID says OSXSAVE) */
#if defined(__WATCOMC__)
unsigned long rex_xcr0(void);
#pragma aux rex_xcr0 = "xor ecx, ecx" 0x0F 0x01 0xD0 value [eax] modify [ecx edx];
#elif defined(__GNUC__)
static unsigned long rex_xcr0(void) { unsigned int a, d; __asm__ volatile (".byte 0x0F, 0x01, 0xD0" : "=a"(a), "=d"(d) : "c"(0)); return a; }
#endif
/* The system's own is asked first; what it denies is looked up here, because it only knows the features of its time:
 * Windows NT 4.0 answers FALSE for SSE2 on every processor, also with WINSIMD (a tester's report: Firefox 115's set-up
 * "requires a processor with SSE2 support"); 98 and 2000 know nothing after SSE2, XP nothing after SSE3. */
REXAPI BOOL WINAPI rex_IsProcessorFeaturePresent(DWORD f)
{
    typedef BOOL (WINAPI *PF)(DWORD);
    unsigned long r[4] = {0, 0, 0, 0}, e[4] = {0, 0, 0, 0}, x[4] = {0, 0, 0, 0}, max, xcr = 0;
    PF own = (PF)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "IsProcessorFeaturePresent");
    if (own && own(f)) return TRUE;
    if (!has_cpuid()) return FALSE;
    rex_cpuid(0, r); max = r[0];
    if (max < 1) return FALSE;
    rex_cpuid(1, r);
    rex_cpuid(0x80000000UL, e);
    if (e[0] >= 0x80000001UL) rex_cpuid(0x80000001UL, e); else e[0] = e[1] = e[2] = e[3] = 0;
    if (f >= 39 && f <= 41 && max >= 7) rex_cpuid7(x);
    if ((r[2] >> 27) & 1) xcr = rex_xcr0();
    switch (f) {
    case 0:  return FALSE;                               /* FP precision errata  */
    case 1:  return FALSE;                               /* FP emulated          */
    case 2:  return (r[3] >> 8) & 1;                     /* CMPXCHG8B            */
    case 3:  return (r[3] >> 23) & 1;                    /* MMX                  */
    case 7:  return (e[3] >> 31) & 1;                    /* 3DNow!               */
    case 8:  return (r[3] >> 4) & 1;                     /* RDTSC                */
    case 9:  return (r[3] >> 6) & 1;                     /* PAE                  */
    case 12: return (e[3] >> 20) & 1;                    /* NX                   */
    case 6:  return ((r[3] >> 25) & 1) && os_saves_xmm();            /* SSE    */
    case 10: return ((r[3] >> 26) & 1) && os_saves_xmm();            /* SSE2   */
    case 13: return (r[2] & 1) && os_saves_xmm();                     /* SSE3   */
    case 17: return ((r[2] >> 27) & 1);                               /* XSAVE, switched on by the system (WINSIMD) */
    case 28: return (r[2] >> 30) & 1;                                 /* RDRAND */
    case 32: return (e[3] >> 27) & 1;                                 /* RDTSCP */
    case 36: return ((r[2] >> 9) & 1) && os_saves_xmm();              /* SSSE3  */
    case 37: return ((r[2] >> 19) & 1) && os_saves_xmm();             /* SSE4.1 */
    case 38: return ((r[2] >> 20) & 1) && os_saves_xmm();             /* SSE4.2 */
    case 39: return ((r[2] >> 28) & 1) && (xcr & 6) == 6;             /* AVX    */
    case 40: return ((x[1] >> 5) & 1) && (xcr & 6) == 6;              /* AVX2   */
    case 41: return ((x[1] >> 16) & 1) && (xcr & 0xE6) == 0xE6;       /* AVX512F */
    default: return FALSE;
    }
}


/* ---- LSA (absent on 9x) ------------------------------------------------------ */
REXAPI LONG WINAPI rex_LsaOpenPolicy(PVOID sys, PVOID attr, DWORD acc, PVOID *h)
{ (void)sys;(void)attr;(void)acc; if (h) *h = NULL; return ST_NOT_IMPLEMENTED; }
REXAPI LONG WINAPI rex_LsaClose(PVOID h) { (void)h; return 0; }
REXAPI LONG WINAPI rex_LsaAddAccountRights(PVOID h, PVOID sid, PVOID r, ULONG n)
{ (void)h;(void)sid;(void)r;(void)n; return ST_NOT_IMPLEMENTED; }
REXAPI LONG WINAPI rex_LsaRemoveAccountRights(PVOID h, PVOID sid, BOOLEAN all, PVOID r, ULONG n)
{ (void)h;(void)sid;(void)all;(void)r;(void)n; return ST_NOT_IMPLEMENTED; }
REXAPI ULONG WINAPI rex_LsaNtStatusToWinError(LONG st)
{ return st == ST_NOT_IMPLEMENTED ? ERROR_CALL_NOT_IMPLEMENTED : (st >= 0 ? 0 : ERROR_GEN_FAILURE); }
REXAPI LONG WINAPI rex_LsaFreeMemory(PVOID p) { (void)p; return 0; }

/* ---- dnsapi: DnsFree (XP) over DnsRecordListFree (Windows 2000) --------- *
 * Programs such as Firefox 52 look it up with GetProcAddress and give up on
 * DNS entirely when it is missing; REXCORE's GetProcAddress fallback finds
 * it here.  DnsFreeFlat = 0, DnsFreeRecordList = 1, DnsFreeParsedMessageFields = 2 */
REXAPI void WINAPI rex_DnsFree(PVOID data, int type)
{
    typedef void (WINAPI *P)(PVOID, int);
    HMODULE m;
    if (!data) return;
    if (type == 1) {
        m = GetModuleHandleA("DNSAPI.DLL");
        if (!m) m = LoadLibraryA("DNSAPI.DLL");
        if (m) {
            P f = (P)GetProcAddress(m, "DnsRecordListFree");
            if (f) { f(data, 1 /* DnsFreeRecordListDeep */); return; }
        }
    } else if (type == 0) LocalFree(data);
}
