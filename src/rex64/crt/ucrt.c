/* RetroExtender - REX64: names Wine's sources use inside UCRTBASE.DLL
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <stdarg.h>
#include <stddef.h>
int __cdecl __stdio_common_vsprintf(unsigned long long o, char *s, size_t n, const char *f, void *l, va_list v);
int __cdecl _vsnprintf(char *s, size_t n, const char *f, va_list v) { return __stdio_common_vsprintf(1, s, n, f, 0, v); }
