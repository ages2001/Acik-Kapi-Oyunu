/*
 * rexvol.h - names of volumes for systems without Windows 2000's mount manager
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * "\\?\Volume{52455856-0000-0000-0000-0000000000LL}\" is the volume of drive
 * letter LL (two hexadecimal digits: 43 = C).  Like the real names it belongs
 * to the drive, not to the medium in it.  REXSHIM gives them out
 * (shimapi213.c); its path functions and REXUNI's take them.
 */
#ifndef REXVOL_H
#define REXVOL_H
#define REXVOL_LEN 44                                    /* "Volume{" + 36 + "}" */
#define REXVOL_MATCH(T, name) \
static char name(const T *p)                             /* p: behind the "\\?\"; the drive letter, or 0 */ \
{ \
    static const char v[] = "volume{52455856-0000-0000-0000-0000000000"; int i, a, b; \
    if (!p) return 0; \
    for (i = 0; v[i]; i++) { T c = p[i]; if (c >= 'A' && c <= 'Z') c = (T)(c + 32); if (c != (T)(unsigned char)v[i]) return 0; } \
    a = p[i] - '0'; if (a != 4 && a != 5) return 0; \
    b = p[i + 1]; if (b >= '0' && b <= '9') b -= '0'; else if ((b | 32) >= 'a' && (b | 32) <= 'f') b = (b | 32) - 'a' + 10; else return 0; \
    if (p[i + 2] != '}') return 0; \
    a = a * 16 + b; \
    return (char)(a >= 'A' && a <= 'Z' ? a : 0); \
}
#endif
