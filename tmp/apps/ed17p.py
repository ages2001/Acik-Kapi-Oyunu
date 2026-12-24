p='shimapi17.c'; s=open(p,encoding='latin-1').read()
def rep(a,b,n=1):
    global s
    c=s.count(a)
    if c!=n: raise SystemExit('count %d (want %d) for: %s'%(c,n,a[:110]))
    s=s.replace(a,b)
rep("""static struct { HDC mdc; HBITMAP bm; int w, h; BYTE *buf; DWORD bufsz, rowbytes; } g_pr;
""","""/* the bitmaps the pixels go through: one of the width asked for last, and for
 * parts up to 512 pixels wide one for each 32, 64 ... 512 - a window shown in
 * parts of all widths made and deleted one for each part */
typedef struct { HBITMAP bm; int w, h; DWORD rowbytes; } PR17;
static struct { HDC mdc; PR17 b[6]; BYTE *buf; DWORD bufsz; } g_pr;
""")
rep("""    static P_GOT got; BITMAP b; int y, ok = 0; DWORD need; HGDIOBJ old;
    if (w <= 0""","""    static P_GOT got; BITMAP b; int y, ok = 0, bw = w; DWORD need; HGDIOBJ old; PR17 *p = &g_pr.b[5];
    if (w <= 0""")
rep("""    if (g_pr.mdc && (!g_pr.bm || g_pr.w != w || g_pr.h < h)) {
""","""    if (w <= 512) for (p = g_pr.b, bw = 32; bw < w; bw *= 2) p++;
    if (g_pr.mdc && (!p->bm || p->w != bw || p->h < h)) {
""")
i=s.index("static int present17(HDC dc, int dx"); j=s.index("\n}\n",i)
body=s[i:j]
body=body.replace("g_pr.bm","p->bm").replace("g_pr.rowbytes","p->rowbytes").replace("g_pr.w ","p->w ").replace("g_pr.h ","p->h ").replace("g_pr.h;","p->h;")
s=s[:i]+body+s[j:]
open(p,'w',encoding='latin-1').write(s)
