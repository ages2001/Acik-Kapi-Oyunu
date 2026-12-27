/*
 * shimapi241.c - RetroExtender shim, batch 241: the shell's icon lists for the
 *                common controls programs get from RetroExtender
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SHGetFileInfo(SHGFI_SYSICONINDEX) answers with the shell's own image list,
 * made by the system's COMCTL32.  Where that is too old for today's programs
 * (Windows 95, NT 4.0) they get ReactOS's common controls beside them
 * (RXCOMCTL.DLL), and an image list of one COMCTL32 means nothing to the
 * other.  Measured on Windows 95 RTM: 7-Zip's file list had no icons.
 *
 * So the program gets a copy of the list for its own COMCTL32: the same
 * pictures at the same places, each one copied when SHGetFileInfo first names
 * it (all of them at once took seconds), with the overlay pictures of the
 * shell (shared, link).  A system whose COMCTL32 is new enough, and a program
 * without RXCOMCTL.DLL, keep the shell's list.
 *
 *   rexsh_il_mirror(list, index)     used by SHGetFileInfoA / W (shimapi49.c,
 *                                    shimapi50.c)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c */

typedef struct { HANDLE sys, rx; BYTE *have; int cap, count; } MIR241;     /* have: 1 for each number that is copied */
static MIR241 g_mir[6]; static CRITICAL_SECTION g_mcs; static LONG volatile g_mci;
static BYTE *g_ask; static int g_acap;   /* the numbers asked for so far, for a list that comes later */
static int grow241(BYTE **b, int *cap, int n)
{
    BYTE *t; int c = (n + 127) & ~63;
    if (n <= *cap) return 1;
    t = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (DWORD)c);
    if (!t) return 0;
    if (*b) { memcpy(t, *b, (size_t)*cap); HeapFree(GetProcessHeap(), 0, *b); }
    *b = t; *cap = c;
    return 1;
}

/* the system's COMCTL32, by its path: the name alone may be another one's */
static HMODULE syscc241(void)
{
    char p[MAX_PATH]; UINT n = GetSystemDirectoryA(p, MAX_PATH - 16); HMODULE m;
    if (!n) return NULL;
    lstrcpyA(p + n, "\\COMCTL32.DLL");
    m = (GetModuleHandleA)(p);
    return m ? m : (GetModuleHandleA)("COMCTL32.DLL");
}
typedef int (WINAPI *CNT241)(HANDLE); typedef HICON (WINAPI *GIC241)(HANDLE, int, UINT); typedef int (WINAPI *REP241)(HANDLE, int, HICON); typedef BOOL (WINAPI *SET241)(HANDLE, UINT);
static CNT241 p_cnt; static GIC241 p_gic; static REP241 p_rep; static SET241 p_set;
static void copy241(MIR241 *m, int i)
{
    HICON ic;
    if (i < 0 || i >= p_cnt(m->sys) || !grow241(&m->have, &m->cap, i + 1) || m->have[i]) return;
    if (i >= m->count) { int c = (i + 32) & ~31; if (!p_set(m->rx, (UINT)c)) return; m->count = c; }
    ic = p_gic(m->sys, i, 0x0001 /* ILD_TRANSPARENT */);
    if (!ic || p_rep(m->rx, i, ic) < 0) rexsh_trace("icon list: a picture could not be copied", "", (DWORD)i, GetLastError());
    else m->have[i] = 1;
    if (ic) DestroyIcon(ic);
}
HANDLE rexsh_il_mirror(HANDLE sys, int idx)
{
    typedef BOOL (WINAPI *SIZ)(HANDLE, int *, int *); typedef HANDLE (WINAPI *CRE)(int, int, UINT, int, int); typedef BOOL (WINAPI *OVL)(HANDLE, int, int);
    HMODULE rx = GetModuleHandleA("RXCOMCTL.DLL"), sc; SIZ siz; CRE cre; OVL ovl; int i, k, cx = 0, cy = 0; MIR241 *m = NULL; HANDLE r = sys;
    if (!rx || !sys || (sc = syscc241()) == NULL || sc == rx) return sys;
    p_cnt = (CNT241)GetProcAddress(sc, "ImageList_GetImageCount"); siz = (SIZ)GetProcAddress(sc, "ImageList_GetIconSize"); p_gic = (GIC241)GetProcAddress(sc, "ImageList_GetIcon");
    cre = (CRE)GetProcAddress(rx, "ImageList_Create"); p_rep = (REP241)GetProcAddress(rx, "ImageList_ReplaceIcon"); ovl = (OVL)GetProcAddress(rx, "ImageList_SetOverlayImage");
    p_set = (SET241)GetProcAddress(rx, "ImageList_SetImageCount");
    if (!p_cnt || !siz || !p_gic || !cre || !p_rep || !p_set) return sys;
    rexl_cs_once(&g_mci, &g_mcs);
    EnterCriticalSection(&g_mcs);
    for (i = 0; i < 6; i++) if (g_mir[i].sys == sys || !g_mir[i].sys) { m = &g_mir[i]; break; }
    if (m && !m->sys && siz(sys, &cx, &cy) && cx > 0) {
        m->rx = cre(cx, cy, 0x21 /* ILC_MASK | ILC_COLOR32 */, 64, 32);
        if (m->rx) {
            m->sys = sys;
            copy241(m, 28); copy241(m, 29);
            if (ovl) { ovl(m->rx, 28, 1); ovl(m->rx, 29, 2); }               /* shared, link: INDEXTOOVERLAYMASK(1), (2) */
            for (k = 0; k < g_acap; k++) if (g_ask[k]) copy241(m, k);
        }
    }
    if (m && m->rx && m->sys == sys) r = m->rx;
    /* into every list there is: a picture has the same number in the lists of
     * small and of large icons, and programs ask with the one and draw with
     * the other (7-Zip: "Computer") */
    if (idx >= 0 && idx < 0x10000 && grow241(&g_ask, &g_acap, idx + 1)) {
        g_ask[idx] = 1;
        for (k = 0; k < 6 && g_mir[k].sys; k++) copy241(&g_mir[k], idx);
    }
    LeaveCriticalSection(&g_mcs);
    return r;
}

/* SHGetFileInfo is taken over where the shell has lists the program's common
 * controls cannot read: a COMCTL32 before version 5.80 (rexh_sysil in
 * rexhost.h is the same rule for imports) */
int rexsh_sysil_override(const char *name)
{
    static int old = -1;
    if (rexl_ncmp(name, "SHGetFileInfoA") && rexl_ncmp(name, "SHGetFileInfo") && ((GetVersion() & 0x80000000UL) || rexl_ncmp(name, "SHGetFileInfoW"))) return 0;
    if (old < 0) {
        DWORD v = GetVersion(); HMODULE m = NULL;
        if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) == 4) { m = syscc241(); if (!m) m = (LoadLibraryA)("COMCTL32.DLL"); }
        old = m && !GetProcAddress(m, "GetMUILanguage");                /* REX_CC_NEEDS */
    }
    return old;
}
