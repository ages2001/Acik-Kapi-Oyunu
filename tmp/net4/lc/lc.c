/* lc.c - load counts of all modules while a DLL is loaded and freed again and again; result D:\LC.TXT */
#include <windows.h>
#include <stdio.h>
typedef struct { USHORT L, M; WCHAR *B; } US;
typedef struct E { struct E *n, *p; LIST_ENTRY mem, init; void *base; void *entry; ULONG size; US full, name; ULONG flags; USHORT lc, tls; } E;
static int cnt[200]; static void *bas[200]; static int nm;
static void look(FILE *f, const char *what)
{
    char *teb, *peb, *ldr; E *h, *e; int i;
    __asm__("movl %%fs:0x18,%0" : "=r"(teb));
    peb = *(char **)(teb + 0x30); ldr = *(char **)(peb + 0xc); h = (E *)(ldr + 0xc);
    fprintf(f, "%s\r\n", what);
    for (e = h->n; e != h; e = e->n) {
        for (i = 0; i < nm; i++) if (bas[i] == e->base) break;
        if (i == nm) { bas[nm] = e->base; cnt[nm++] = -9999; }
        if (cnt[i] != e->lc) { fprintf(f, "   %ls %p count %d -> %d flags %lx\r\n", e->name.B, e->base, cnt[i], (short)e->lc, e->flags); cnt[i] = e->lc; }
    }
    fflush(f);
}
int main(int c, char **v)
{
    FILE *f = fopen("D:\\LC.TXT", "wb"); int i, n = c > 2 ? atoi(v[2]) : 4; HMODULE m; char b[80];
    if (!f) return 1;
    look(f, "start");
    for (i = 0; i < n; i++) {
        m = LoadLibraryA(v[1]); sprintf(b, "load %d: %p (%lu)", i, m, GetLastError()); look(f, b);
        FreeLibrary(m); sprintf(b, "free %d", i); look(f, b);
    }
    fclose(f); return 0;
}
