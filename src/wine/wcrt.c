/*
 * wcrt.c - functions of the newer C runtimes that MSVCRT.DLL has not, for the
 *          modules tools/mkwine.sh builds (linked where one is needed)
 * by the Retro Driver Consortium (initial development: ages2001)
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

/* VKD3D (D3DCOMPILER) */
size_t strnlen(const char *s, size_t n) { size_t i; for (i = 0; i < n && s[i]; i++) ; return i; }
/* C99's rounding mode and exception flags, for musl's fmaf(): the numbers are those of Microsoft's _RC_... and _SW_... */
unsigned _controlfp(unsigned, unsigned); unsigned _statusfp(void);
int fegetround(void) { return (int)(_controlfp(0, 0) & 0x300); }
int fetestexcept(int m) { return (int)(_statusfp() & (unsigned)m & 0x1F); }

/* A string that is not there: Wine's own C library answers with none, and its modules rely on it everywhere.  The MSVCRT.DLL of Windows
 * NT 4.0 SP6a reads from address 0 (measured: RPCRT4's CreateConnection for a server's endpoint; Office 2007's source engine ended). */
void *__cdecl malloc(size_t);
char *__cdecl _strdup(const char *s)
{
    char *d; size_t n = 0; if (!s) return NULL;
    while (s[n]) n++; if ((d = malloc(n + 1)) == NULL) return NULL;
    do d[n] = s[n]; while (n--);
    return d;
}
wchar_t *__cdecl _wcsdup(const wchar_t *s)
{
    wchar_t *d; size_t n = 0; if (!s) return NULL;
    while (s[n]) n++; if ((d = malloc((n + 1) * sizeof *d)) == NULL) return NULL;
    do d[n] = s[n]; while (n--);
    return d;
}
