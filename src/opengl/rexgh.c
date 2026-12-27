/*
 * rexgh.c - REXGH.DLL: four functions the newer Mesa (REXGAL3.DLL) takes
 *              from other libraries
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * That build of Mesa imports POSIX regular expressions (from libsystre, which
 * brings libtre, libintl and libiconv, 1.6 MB) and one function of zlib.  The
 * expressions are used for one thing: driconf files that name programs by a
 * pattern.  There are no such files here, so a pattern is refused with the
 * error for it - Mesa then says that the pattern is not valid and goes on.
 * The checksum is the real one.
 */
#include <windows.h>
#define EX __declspec(dllexport)
EX int regcomp(void *re, const char *pattern, int flags) { (void)re; (void)pattern; (void)flags; return 12; }      /* REG_ESPACE */
EX int regexec(const void *re, const char *s, size_t n, void *m, int flags) { (void)re; (void)s; (void)n; (void)m; (void)flags; return 1; }       /* REG_NOMATCH */
EX void regfree(void *re) { (void)re; }
EX unsigned long crc32(unsigned long crc, const unsigned char *p, unsigned int n)
{
    static unsigned long t[256]; unsigned long c; int i, k;
    if (!p) return 0;
    if (!t[1]) for (i = 255; i >= 0; i--) { for (c = (unsigned long)i, k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320UL ^ (c >> 1) : c >> 1; t[i] = c; }
    for (c = crc ^ 0xFFFFFFFFUL; n; n--) c = t[(c ^ *p++) & 255] ^ (c >> 8);
    return c ^ 0xFFFFFFFFUL;
}
BOOL WINAPI DllMain(HINSTANCE i, DWORD why, LPVOID r) { (void)i; (void)why; (void)r; return TRUE; }
