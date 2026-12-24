#include <windows.h>
const char * __cdecl __wine_dbg_strdup(const char *s) { static char b[16][512]; static LONG i; char *d = b[InterlockedIncrement(&i) & 15]; lstrcpynA(d, s, 511); return d; }
const char * __cdecl debugstr_a(const char *s) { return s ? __wine_dbg_strdup(s) : "(null)"; }
