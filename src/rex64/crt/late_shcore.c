/* RetroExtender - REX64: SHCORE.DLL for x64: what Wine's source takes from a newer C runtime
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <stddef.h>
void *__cdecl realloc(void *p, size_t n); size_t __cdecl _msize(void *p); void *__cdecl memset(void *d, int v, size_t n);
void *__cdecl _recalloc(void *p, size_t n, size_t z) { size_t was = p ? _msize(p) : 0; char *q; n *= z; q = realloc(p, n); if (q && n > was) memset(q + was, 0, n - was); return q; }       /* the new part is 0 */
