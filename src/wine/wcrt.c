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

/* FluidSynth (DMSYNTH): its files are sound banks well below 2 GB, and one that is not has to fail */
typedef struct _iobuf FILE;
int fseek(FILE *, long, int); int *_errno(void);
int _fseeki64(FILE *f, long long pos, int whence)
{
    if (pos != (long)pos) { *_errno() = 22 /* EINVAL */; return -1; }
    return fseek(f, (long)pos, whence);
}
FILE *__p__iob(void);
FILE *__acrt_iob_func(unsigned i) { return (FILE *)((char *)__p__iob() + 32 * i); }      /* (a FILE of MSVCRT.DLL's has 32 bytes) */
