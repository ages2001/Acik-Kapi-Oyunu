/*
 * jscript_late.c - RetroExtender: what Wine's JSCRIPT.DLL wants of a newer C runtime
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <windows.h>
#include <math.h>
long lround(double x) { return (long)(x < 0 ? ceil(x - 0.5) : floor(x + 0.5)); }
int _ltow_s(long v, WCHAR *out, size_t cap, int radix)
{
    WCHAR t[36]; int n = 0, k = 0; unsigned long u = v; 
    if (!out || !cap || radix < 2 || radix > 36) return 22;                    /* EINVAL */
    if (radix == 10 && v < 0) { u = 0UL - (unsigned long)v; if (cap < 2) { out[0] = 0; return 34; } out[k++] = '-'; }
    do { int d = (int)(u % radix); t[n++] = (WCHAR)(d < 10 ? '0' + d : 'a' + d - 10); u /= radix; } while (u);
    if ((size_t)(k + n) >= cap) { out[0] = 0; return 34; }                     /* ERANGE */
    while (n) out[k++] = t[--n];
    out[k] = 0;
    return 0;
}
int _itow_s(int v, WCHAR *out, size_t cap, int radix) { return _ltow_s(v, out, cap, radix); }
