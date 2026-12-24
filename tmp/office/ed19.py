R='/home/claude/wt/office/'
p=R+'src/shim/shimapi18.c'; s=open(p,encoding='latin1').read()
a=s.index('int rexsh_glyph_override(const char *name)\n{')
s=s[:a]+'''/* GetFontData for the tables of OpenType's layout.  Uniscribe asks for GSUB,
 * GPOS and GDEF at every piece of text it shapes and keeps them only when they
 * are there.  A font of 1993 has none, and on NT 3.x every question goes to
 * CSRSS and back (measured on NT 3.1 while a product key was typed into the
 * setup of Office 2007: 27 000 changes of address space a second, minutes for
 * 25 letters in RichEdit).  That a font has no such table is remembered by its
 * handle until it is deleted. */
#define NOTAB18 32
static struct { HGDIOBJ f; DWORD none; } g_nt[NOTAB18]; static int g_ntn;
static DWORD layout18(DWORD tag) { return tag == 0x42555347UL ? 1 : tag == 0x534F5047UL ? 2 : tag == 0x46454447UL ? 4 : 0; }      /* 'GSUB', 'GPOS', 'GDEF' */
REXAPI DWORD WINAPI rex_GetFontData(HDC dc, DWORD tag, DWORD off, LPVOID buf, DWORD n)
{
    typedef DWORD (WINAPI *PFD)(HDC, DWORD, DWORD, LPVOID, DWORD);
    static PFD h; DWORD b = layout18(tag), r; HGDIOBJ f = NULL; int i;
    if (!h) h = (PFD)p18("GetFontData");
    if (!h) return RX_GDI_ERROR;
    if (b && (f = GetCurrentObject(dc, OBJ_FONT)) != NULL)
        for (i = 0; i < NOTAB18; i++) if (g_nt[i].f == f && (g_nt[i].none & b)) return RX_GDI_ERROR;
    r = h(dc, tag, off, buf, n);
    if (f && r == RX_GDI_ERROR && !off && !buf) {
        lock18();
        for (i = 0; i < NOTAB18 && g_nt[i].f != f; i++) ;
        if (i == NOTAB18) { i = g_ntn; g_ntn = (g_ntn + 1) % NOTAB18; g_nt[i].none = 0; g_nt[i].f = f; }
        g_nt[i].none |= b;
        unlock18();
    }
    return r;
}
void rexsh_font_gone(HGDIOBJ o)                          /* DeleteObject (shimapi17.c): its number may come back as another font */
{ int i; for (i = 0; i < NOTAB18; i++) if (g_nt[i].f == o) { g_nt[i].none = 0; g_nt[i].f = NULL; } }

'''+s[a:]
s=s.replace('''    if (LOBYTE(LOWORD(v)) < 5 && (!rexl_ncmp(name, "GetGlyphOutlineW") || !rexl_ncmp(name, "GetGlyphOutlineA"))) return 1;
    return 0;
}''','''    if (LOBYTE(LOWORD(v)) < 5 && (!rexl_ncmp(name, "GetGlyphOutlineW") || !rexl_ncmp(name, "GetGlyphOutlineA"))) return 1;
    if (LOBYTE(LOWORD(v)) == 3 && !rexl_ncmp(name, "GetFontData")) return 1;       /* CSRSS asked once for a table that is not there */
    return 0;
}''',1)
open(p,'w',encoding='latin1').write(s)
p=R+'src/shim/shimapi17.c'; s=open(p,encoding='latin1').read()
x='''    if (o == (HGDIOBJ)g_brh) g_brh = NULL;               /* (solid17: its number may come back with another colour) */
'''
assert s.count(x)==1
s=s.replace(x,x+'''    rexsh_font_gone(o);
''').replace('REXAPI BOOL WINAPI rex_DeleteObject(HGDIOBJ o)\n','void rexsh_font_gone(HGDIOBJ o);                         /* shimapi18.c */\nREXAPI BOOL WINAPI rex_DeleteObject(HGDIOBJ o)\n',1)
open(p,'w',encoding='latin1').write(s)
p=R+'src/common/rexhost.h'; s=open(p,encoding='latin1').read()
x='''    if (LOBYTE(LOWORD(v)) < 5 && (!rexl_ncmp(fn, "GetGlyphOutlineW") || !rexl_ncmp(fn, "GetGlyphOutlineA"))) return 1;
'''
assert s.count(x)==1
s=s.replace(x,x+'''    if (LOBYTE(LOWORD(v)) == 3 && !rexl_ncmp(fn, "GetFontData")) return 1;                 /* (tables that are not there, remembered) */
''')
open(p,'w',encoding='latin1').write(s)
p=R+'src/shim/exports.txt'; s=open(p,encoding='latin1').read()
if '\nGetFontData ' not in s:
    i=s.index('# shimapi95.c: programs as services'); s=s[:i]+'# shimapi18.c: OpenType tables a font does not have, asked for once\n%-40s rex_%s\n'%('GetFontData','GetFontData')+s[i:]
    open(p,'w',encoding='latin1').write(s)
p=R+'include/rexapis.h'; s=open(p,encoding='latin1').read()
if '"GetFontData"' not in s:
    s=s.replace('"GetGlyphIndicesA", "GetGlyphOutlineW", "GetGlyphOutlineA",','"GetGlyphIndicesA", "GetGlyphOutlineW", "GetGlyphOutlineA", "GetFontData",',1); open(p,'w',encoding='latin1').write(s)
