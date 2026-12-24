/*
 * msi_tree.c - RetroExtender: the feature tree of Windows Installer's dialogs
 * by ages2001
 *
 * The pictures beside a feature (a disk drive: installed there; with a "1":
 * installed when it is needed; a red cross: not installed; with a cable: run
 * from its source) and the menu that opens on a click at them, with the texts
 * of the package (table UIText) and the same pictures.  Own drawings, 32 by 16
 * points; the first 18 are the state, the rest is the menu's arrow.
 *
 * LGPL 2.1 or later (part of a build of Wine's dlls/msi).
 */
#include <windows.h>

static const char *const g_pic[4][16] =
{
    {   /* advertised */
        "gggggggggggggggggggggggggggggggg",
        "g..............................g",
        "g.............##...............g",
        "g...........##Y#...............g",
        "g...........#YY#...............g",
        "g....ggggggg##Y#...............g",
        "g...g........#Y#.....#######...g",
        "g..g.........#Y#......#####....g",
        "g..gggggggggg#Y#.......###.....g",
        "g..glllllllll###........#......g",
        "g..glllllllGdll#...............g",
        "g..glggggglllll#...............g",
        "g..glllllllllll#...............g",
        "g..#############...............g",
        "g..............................g",
        "gggggggggggggggggggggggggggggggg",
    },
    {   /* absent */
        "gggggggggggggggggggggggggggggggg",
        "g..............................g",
        "g..............................g",
        "g....RR.....RR.................g",
        "g....RRR...RRR.................g",
        "g.....RRR.RRR..................g",
        "g......RRRRR.........#######...g",
        "g.......RRR...........#####....g",
        "g......RRRRR...........###.....g",
        "g.....RRR.RRR...........#......g",
        "g....RRR...RRR.................g",
        "g....RR.....RR.................g",
        "g..............................g",
        "g..............................g",
        "g..............................g",
        "gggggggggggggggggggggggggggggggg",
    },
    {   /* local */
        "gggggggggggggggggggggggggggggggg",
        "g..............................g",
        "g..............................g",
        "g..............................g",
        "g....ggggggggggg...............g",
        "g...g.........l#...............g",
        "g..g.........l##.....#######...g",
        "g..gggggggggggg#......#####....g",
        "g..glllllllllll#.......###.....g",
        "g..glllllllGdll#........#......g",
        "g..glggggglllll#...............g",
        "g..glllllllllll#...............g",
        "g..#############...............g",
        "g..............................g",
        "g..............................g",
        "gggggggggggggggggggggggggggggggg",
    },
    {   /* source */
        "gggggggggggggggggggggggggggggggg",
        "g..............................g",
        "g....ggggggggggg...............g",
        "g...g.........l#...............g",
        "g..g.........l##...............g",
        "g..gggggggggggg#...............g",
        "g..glllllllllll#.....#######...g",
        "g..glllllllGdll#......#####....g",
        "g..glggggglllll#.......###.....g",
        "g..glllllllllll#........#......g",
        "g..#############...............g",
        "g........gg....................g",
        "g.......BBBB...................g",
        "g..BBBBBBBBBBBBB...............g",
        "g..............................g",
        "gggggggggggggggggggggggggggggggg",
    }
};
static COLORREF colour( char c )
{
    switch (c)
    {
    case '#': return RGB(0,0,0);     case 'g': return RGB(128,128,128); case 'l': return RGB(192,192,192); case 'G': return RGB(0,255,0);
    case 'd': return RGB(0,128,0);   case 'R': return RGB(255,0,0);     case 'Y': return RGB(255,255,0);   case 'B': return RGB(0,0,128);
    }
    return RGB(255,255,255);
}

/* state: INSTALLSTATE_ADVERTISED 1, ABSENT 2, LOCAL 3, SOURCE 4; a bitmap of the screen's format */
HBITMAP rex_tree_picture( int state )
{
    HDC screen = GetDC( NULL ), dc = CreateCompatibleDC( screen );
    HBITMAP bmp = CreateCompatibleBitmap( screen, 32, 16 ), old;
    int x, y;

    if (dc && bmp && state >= 1 && state <= 4)
    {
        old = SelectObject( dc, bmp );
        for (y = 0; y < 16; y++) for (x = 0; x < 32; x++) SetPixel( dc, x, y, colour( g_pic[state - 1][y][x] ) );
        SelectObject( dc, old );
    }
    if (dc) DeleteDC( dc );
    ReleaseDC( NULL, screen );
    return bmp;
}

/* the menu's lines: owner-drawn, a picture in front of the text */
struct line { const WCHAR *text; int state; };
static HFONT menu_font( void )
{
    NONCLIENTMETRICSW m;

    memset( &m, 0, sizeof m ); m.cbSize = 500;              /* (the size before Windows Vista) */
    if (SystemParametersInfoW( SPI_GETNONCLIENTMETRICS, 500, &m, 0 ) && m.lfMenuFont.lfHeight) return CreateFontIndirectW( &m.lfMenuFont );
    return NULL;                                             /* Windows NT 3.x: the system's font */
}
BOOL rex_tree_measure( LPARAM lp )
{
    MEASUREITEMSTRUCT *mi = (MEASUREITEMSTRUCT *)lp;
    const struct line *l; HDC dc; HFONT f, old; SIZE s;

    if (mi->CtlType != ODT_MENU) return FALSE;
    l = (const struct line *)mi->itemData;
    dc = GetDC( NULL ); f = menu_font(); old = SelectObject( dc, f ? f : GetStockObject( SYSTEM_FONT ) );
    GetTextExtentPoint32W( dc, l->text, lstrlenW( l->text ), &s );
    SelectObject( dc, old ); if (f) DeleteObject( f ); ReleaseDC( NULL, dc );
    mi->itemWidth = s.cx + 28; mi->itemHeight = max( s.cy + 4, 18 );
    return TRUE;
}
BOOL rex_tree_draw( LPARAM lp )
{
    DRAWITEMSTRUCT *di = (DRAWITEMSTRUCT *)lp;
    const struct line *l; HFONT f, old; RECT r; int x, y, on, top; char c;

    if (di->CtlType != ODT_MENU) return FALSE;
    l = (const struct line *)di->itemData; on = (di->itemState & ODS_SELECTED) != 0; r = di->rcItem;
    FillRect( di->hDC, &r, (HBRUSH)(ULONG_PTR)((on ? COLOR_HIGHLIGHT : COLOR_MENU) + 1) );
    top = r.top + (r.bottom - r.top - 14) / 2;
    for (y = 1; y < 15; y++) for (x = 2; x < 18; x++)
        if ((c = g_pic[l->state - 1][y][x]) != '.') SetPixel( di->hDC, r.left + x, top + y - 1, colour( c ) );
    f = menu_font(); old = SelectObject( di->hDC, f ? f : GetStockObject( SYSTEM_FONT ) );
    SetBkMode( di->hDC, TRANSPARENT ); SetTextColor( di->hDC, GetSysColor( on ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT ) );
    r.left += 24;
    DrawTextW( di->hDC, l->text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
    SelectObject( di->hDC, old ); if (f) DeleteObject( f );
    return TRUE;
}
/* text[0] LOCAL, [1] LOCAL with everything below, [2] ADVERTISED, [3] ABSENT; NULL: not offered.  -> 1 to 4, 0: none chosen */
int rex_tree_menu( HWND owner, int x, int y, const WCHAR *const *text )
{
    static const int state[4] = { 3, 3, 1, 2 };
    struct line l[4]; HMENU menu = CreatePopupMenu(); int i, r;

    for (i = 0; i < 4; i++) if (text[i])
    {
        l[i].text = text[i]; l[i].state = state[i];
        AppendMenuW( menu, MF_ENABLED | MF_OWNERDRAW, i + 1, (const WCHAR *)&l[i] );
    }
    r = TrackPopupMenu( menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD, x, y, 0, owner, NULL );
    DestroyMenu( menu );
    return r;
}
