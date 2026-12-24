#include <stdio.h>
typedef struct { float *r; int n; const float *k; } T;
extern void __cdecl sse_mad(T *t); extern int __cdecl sse_sel(const char *p, int k); extern void __cdecl x87_mad(T *t);
int main(void) { static float a[40]; float k = 2; T t; int i; for (i = 0; i < 40; i++) a[i] = i; t.r = a + 1; t.n = 33; t.k = &k; sse_mad(&t); x87_mad(&t); for (i = 0; i < 8; i++) printf("%g ", a[i]); printf("%d %d\n", sse_sel("abcdefghijk", 4), sse_sel("abcdefghijk", 6)); return 0; }
