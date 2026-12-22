/*
 * wcrt.c - functions of the newer C runtimes that MSVCRT.DLL has not, for the
 *          modules tools/mkwine.sh builds (linked where one is needed)
 * by ages2001
 */
#include <stddef.h>
void *malloc(size_t); void *realloc(void *, size_t); void *memset(void *, int, size_t); size_t _msize(void *);

void *_recalloc(void *p, size_t n, size_t size)         /* the new part is 0 */
{
    size_t old = p ? _msize(p) : 0, all = n * size;
    if (size && all / size != n) return NULL;
    if ((p = realloc(p, all)) != NULL && all > old) memset((char *)p + old, 0, all - old);
    return p;
}
