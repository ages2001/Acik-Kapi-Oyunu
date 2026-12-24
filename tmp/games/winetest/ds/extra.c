#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
int align(int length, int align) { return (length / align) * align; }
const char *format_string(const WAVEFORMATEX *w) { static char s[64]; sprintf(s, "%5lux%2ux%d", w->nSamplesPerSec, w->wBitsPerSample, w->nChannels); return s; }
#undef IUnknown_Release
ULONG IUnknown_Release(void *p) { return ((ULONG (WINAPI **)(void *))*(void ***)p)[2](p); }
ULONG IUnknown_AddRef(void *p) { return ((ULONG (WINAPI **)(void *))*(void ***)p)[1](p); }
HRESULT IUnknown_QueryInterface(void *p, const void *r, void **o) { return ((HRESULT (WINAPI **)(void *, const void *, void **))*(void ***)p)[0](p, r, o); }
const char *__wine_dbg_strdup(const char *s) { static char b[8][300]; static int n; n = (n + 1) & 7; lstrcpynA(b[n], s, 300); return b[n]; }
