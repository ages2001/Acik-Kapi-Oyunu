/*
 * vertest.c - guest probe: which Windows does a program see?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   VERTEST            writes VERTEST.TXT next to itself
 *
 * Prints every way a program asks for the Windows version, so the
 * compatibility mode (profile CompatMode=, REXCFG, system-wide default) can
 * be checked on a guest: GetVersion, GetVersionExA/W with the plain and the
 * extended structure, RtlGetVersion, VerifyVersionInfoW ("at least 5.1 / 6.1
 * / 10.0?", "workstation?"), GetProductInfo.  GetVersion and GetVersionExA
 * are ordinary imports; the others are looked up with GetProcAddress, as
 * programs that also run on older systems do.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { DWORD size, major, minor, build, plat; char csd[128]; WORD spmaj, spmin, suite; BYTE product, res; } VXA;
typedef struct { DWORD size, major, minor, build, plat; WCHAR csd[128]; WORD spmaj, spmin, suite; BYTE product, res; } VXW;

static FILE *out;
static void say(const char *fmt, ...)
{
    char b[600]; va_list a;
    va_start(a, fmt); vsprintf(b, fmt, a); va_end(a);
    fputs(b, stdout); if (out) fputs(b, out);
}

int main(int argc, char **argv)
{
    char path[MAX_PATH], *p; DWORD v; VXA a; VXW w; int i;
    HMODULE k32 = GetModuleHandleA("KERNEL32.DLL"), nt = GetModuleHandleA("NTDLL.DLL");
    typedef BOOL (WINAPI *PGW)(void *);
    typedef LONG (WINAPI *PRV)(void *);
    typedef BOOL (WINAPI *PVV)(void *, DWORD, ULONGLONG);
    typedef BOOL (WINAPI *PGP)(DWORD, DWORD, DWORD, DWORD, DWORD *);
    PGW gw = (PGW)GetProcAddress(k32, "GetVersionExW");
    PRV rv = nt ? (PRV)GetProcAddress(nt, "RtlGetVersion") : NULL;
    PVV vv = (PVV)GetProcAddress(k32, "VerifyVersionInfoW");
    PGP gp = (PGP)GetProcAddress(k32, "GetProductInfo");
    (void)argc; (void)argv;

    GetModuleFileNameA(NULL, path, MAX_PATH);
    p = strrchr(path, '\\'); if (p) strcpy(p + 1, "VERTEST.TXT"); else strcpy(path, "VERTEST.TXT");
    out = fopen(path, "w");

    v = GetVersion();
    say("GetVersion        %08lX  -> %lu.%lu %s build %lu\n", v, v & 0xFF, (v >> 8) & 0xFF,
        (v & 0x80000000UL) ? "DOS-based" : "NT", (v & 0x80000000UL) ? 0 : (v >> 16) & 0x7FFF);

    memset(&a, 0, sizeof a); a.size = 148;
    if (GetVersionExA((OSVERSIONINFOA *)&a))
        say("GetVersionExA     %lu.%lu build %lu (%08lX) platform %lu csd \"%s\"\n", a.major, a.minor,
            a.plat == 1 ? (a.build & 0xFFFF) : a.build, a.build, a.plat, a.csd);
    else say("GetVersionExA     failed %lu\n", GetLastError());
    memset(&a, 0, sizeof a); a.size = 156;
    if (GetVersionExA((OSVERSIONINFOA *)&a))
        say("GetVersionExA(EX) %lu.%lu build %lu sp %u.%u suite %04X product %u\n", a.major, a.minor,
            a.plat == 1 ? (a.build & 0xFFFF) : a.build, a.spmaj, a.spmin, a.suite, a.product);
    else say("GetVersionExA(EX) failed %lu\n", GetLastError());

    if (gw) {
        memset(&w, 0, sizeof w); w.size = 284;
        if (gw(&w)) {
            char c[130]; for (i = 0; i < 127 && w.csd[i]; i++) c[i] = (char)w.csd[i]; c[i] = 0;
            say("GetVersionExW(EX) %lu.%lu build %lu platform %lu csd \"%s\" sp %u product %u\n", w.major, w.minor,
                w.plat == 1 ? (w.build & 0xFFFF) : w.build, w.plat, c, w.spmaj, w.product);
        } else say("GetVersionExW(EX) failed %lu\n", GetLastError());
    } else say("GetVersionExW     not found\n");

    if (rv) {
        LONG st;
        memset(&w, 0, sizeof w); w.size = 284;
        st = rv(&w);
        say("RtlGetVersion     status %08lX  %lu.%lu build %lu platform %lu sp %u product %u\n", st, w.major, w.minor,
            w.build, w.plat, w.spmaj, w.product);
    } else say("RtlGetVersion     not found\n");

    if (vv) {
        static const struct { DWORD maj, min; } q[] = { {3, 51}, {4, 0}, {5, 0}, {5, 1}, {6, 0}, {6, 1}, {6, 2}, {10, 0} };
        say("VerifyVersionInfoW at least:");
        for (i = 0; i < (int)(sizeof q / sizeof q[0]); i++) {
            /* VER_MINORVERSION 1 (cond bits 0..2), VER_MAJORVERSION 2 (bits 3..5), VER_GREATER_EQUAL 3 */
            memset(&w, 0, sizeof w); w.size = 284; w.major = q[i].maj; w.minor = q[i].min;
            say(" %lu.%lu=%s", q[i].maj, q[i].min, vv(&w, 3, (ULONGLONG)3 | ((ULONGLONG)3 << 3)) ? "yes" : "no");
        }
        memset(&w, 0, sizeof w); w.size = 284; w.product = 1;      /* VER_PRODUCT_TYPE 0x80 (bits 21..23), VER_EQUAL 1 */
        say("\nVerifyVersionInfoW workstation=%s", vv(&w, 0x80, (ULONGLONG)1 << 21) ? "yes" : "no");
        memset(&w, 0, sizeof w); w.size = 284; w.plat = 2;         /* VER_PLATFORMID 8 (bits 9..11) */
        say(" platform-NT=%s\n", vv(&w, 0x08, (ULONGLONG)1 << 9) ? "yes" : "no");
    } else say("VerifyVersionInfoW not found\n");

    if (gp) {
        DWORD t = 0xFFFFFFFF; BOOL r = gp(6, 1, 0, 0, &t);
        say("GetProductInfo    %s type %08lX\n", r ? "ok" : "failed", t);
    } else say("GetProductInfo    not found\n");

    if (out) fclose(out);
    return 0;
}
