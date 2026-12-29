/* midup.c - what a menu keeps of items with the same identifier: owner-drawn items (all 1FFh) and separators with data of their own,
 * one put in before them, one taken out, one with another identifier, one that opens a submenu.  MIDUP OUT.TXT
 * by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { UINT size, mask, type, state, id; HMENU sub; HBITMAP a, b; DWORD data; LPSTR text; UINT cch; } MI;
typedef BOOL (WINAPI *G)(HMENU, UINT, BOOL, MI *); typedef BOOL (WINAPI *S)(HMENU, UINT, BOOL, const MI *);
static G g; static S s, n; static FILE *o; static int bad;
static void look(const char *t, HMENU m, const DWORD *want, int c)
{
    int i, k = GetMenuItemCount(m), w = k != c; MI q; char l[200]; l[0] = 0;
    for (i = 0; i < k; i++) { memset(&q, 0, sizeof q); q.size = 44; q.mask = 0x23; if (!g(m, i, TRUE, &q)) q.data = 0xEEEE; sprintf(l + strlen(l), " %lx", q.data); if (i < c && q.data != want[i]) w = 1; }
    fprintf(o, "%-40s%s  %s\n", t, l, w ? "WRONG" : "ok"); bad += w;
}
static void putin(HMENU m, UINT p, UINT id, DWORD d) { InsertMenuA(m, p, MF_BYPOSITION | MF_OWNERDRAW, id, (LPCSTR)d); }
int main(int ac, char **av)
{
    HMENU m = CreatePopupMenu(), sub = CreatePopupMenu(); HMODULE u = GetModuleHandleA("USER32.DLL"); MI q; int i;
    static const DWORD a[4] = { 0x11, 0x22, 0x33, 0x44 }, b[5] = { 0x55, 0x11, 0x22, 0x33, 0x44 }, c[4] = { 0x55, 0x22, 0x33, 0x44 }, d[6] = { 0x55, 0x22, 0x66, 0x33, 0x77, 0x44 }, e[6] = { 0x55, 0x99, 0x66, 0x33, 0x77, 0x44 }, f[7] = { 0x55, 0x99, 0x66, 0x33, 0x77, 0x44, 0x88 };
    o = fopen(ac > 1 ? av[1] : "C:\\MIDUP.TXT", "w"); if (!o) return 99;
    g = (G)GetProcAddress(u, "GetMenuItemInfoA"); s = (S)GetProcAddress(u, "SetMenuItemInfoA"); n = (S)GetProcAddress(u, "InsertMenuItemA"); if (!g || !s || !n) { fprintf(o, "no MENUITEMINFO here\n"); return 1; }
    for (i = 0; i < 4; i++) AppendMenuA(m, MF_OWNERDRAW, 0x1FF, (LPCSTR)a[i]);
    look("four of one identifier", m, a, 4); putin(m, 0, 0x1FF, 0x55); look("one before them", m, b, 5); DeleteMenu(m, 1, MF_BYPOSITION); look("the second taken out", m, c, 4);
    InsertMenuA(m, 2, MF_BYPOSITION | MF_SEPARATOR | MF_OWNERDRAW, 0, (LPCSTR)0x66); InsertMenuA(m, 4, MF_BYPOSITION | MF_SEPARATOR | MF_OWNERDRAW, 0, (LPCSTR)0x77); look("separators with data", m, d, 6);
    memset(&q, 0, sizeof q); q.size = 44; q.mask = 0x22; q.id = 0x300; q.data = 0x99; s(m, 1, TRUE, &q); look("another identifier and data", m, e, 6);
    memset(&q, 0, sizeof q); q.size = 44; q.mask = 0x36; q.type = MF_OWNERDRAW; q.id = 0x1FF; q.sub = sub; q.data = 0x88; n(m, 6, TRUE, &q); look("with a submenu", m, f, 7);
    fprintf(o, "%d wrong\n", bad); fclose(o); return bad;
}
