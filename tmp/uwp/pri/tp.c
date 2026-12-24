#include <stdio.h>
#include "/home/claude/wt/uwp/src/common/rexpri.h"
int main(int n, char **a)
{
    REXPRI p; REXPRIQ q = { "tr-TR;en-US", 100, 0, 0 }; REXPRIV v; int i; WCHAR w[300], t[600]; char b[700];
    if (!rexp_open(a[1], &p)) { printf("cannot be opened\n"); return 1; }
    if (n > 3 && a[2][0] == '-') { q.lang = a[2] + 1; q.scale = atoi(a[3]); a += 2; n -= 2; }
    for (i = 2; i < n; i++) { MultiByteToWideChar(CP_ACP, 0, a[i], -1, w, 300); if (!rexp_get(&p, w, &q, &v)) { printf("%s: none\n", a[i]); continue; } printf("%s: kind %x, %lu bytes", a[i], v.kind, v.n); if ((v.kind & 255) < 2) { rexp_text(&v, t, 600); WideCharToMultiByte(CP_UTF8, 0, t, -1, b, 700, 0, 0); printf(" \"%s\"", b); } printf("\n"); }
    return 0;
}
