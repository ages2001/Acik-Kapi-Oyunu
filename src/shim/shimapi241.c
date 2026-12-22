/*
 * shimapi241.c - RetroExtender shim, batch 241: the shell's icon lists for the
 *                common controls programs get from RetroExtender
 * by ages2001
 *
 * SHGetFileInfo(SHGFI_SYSICONINDEX) answers with the shell's own image list,
 * made by the system's COMCTL32.  Where that is too old for today's programs
 * (Windows 95, NT 4.0) they get ReactOS's common controls beside them
 * (RXCOMCTL.DLL), and an image list of one COMCTL32 means nothing to the
 * other.  Measured on Windows 95 RTM: 7-Zip's file list had no icons.
 *
 * So the program gets a copy of the list for its own COMCTL32: the same
 * pictures at the same places, copied when they are first asked for, with the
 * overlay pictures of the shell (shared, link).  A system whose COMCTL32 is
 * new enough, and a program without RXCOMCTL.DLL, keep the shell's list.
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

typedef struct { HANDLE sys, rx; int n; } MIR241;
static MIR241 g_mir[6]; static CRITICAL_SECTION g_mcs; static LONG volatile g_mci;
static int g_want = 40;                  /* the shell's own forty at once */

/* the system's COMCTL32, by its path: the name alone may be another one's */
static HMODULE syscc241(void)
{
    char p[MAX_PATH]; UINT n = GetSystemDirectoryA(p, MAX_PATH - 16); HMODULE m;
    if (!n) return NULL;
    lstrcpyA(p + n, "\\COMCTL32.DLL");
    m = (GetModuleHandleA)(p);
    return m ? m : (GetModuleHandleA)("COMCTL32.DLL");
}
HANDLE rexsh_il_mirror(HANDLE sys, int idx)
{
    typedef int (WINAPI *CNT)(HANDLE); typedef BOOL (WINAPI *SIZ)(HANDLE, int *, int *); typedef HICON (WINAPI *GIC)(HANDLE, int, UINT);
    typedef HANDLE (WINAPI *CRE)(int, int, UINT, int, int); typedef int (WINAPI *REP)(HANDLE, int, HICON); typedef BOOL (WINAPI *OVL)(HANDLE, int, int);
    HMODULE rx = GetModuleHandleA("RXCOMCTL.DLL"), sc; CNT cnt; SIZ siz; GIC gic; CRE cre; REP rep; OVL ovl; int i, k, n, want, cx = 0, cy = 0; MIR241 *m = NULL; HANDLE r = sys;
    if (!rx || !sys || (sc = syscc241()) == NULL || sc == rx) return sys;
    cnt = (CNT)GetProcAddress(sc, "ImageList_GetImageCount"); siz = (SIZ)GetProcAddress(sc, "ImageList_GetIconSize"); gic = (GIC)GetProcAddress(sc, "ImageList_GetIcon");
    cre = (CRE)GetProcAddress(rx, "ImageList_Create"); rep = (REP)GetProcAddress(rx, "ImageList_ReplaceIcon"); ovl = (OVL)GetProcAddress(rx, "ImageList_SetOverlayImage");
    if (!cnt || !siz || !gic || !cre || !rep) return sys;
    rexl_cs_once(&g_mci, &g_mcs);
    EnterCriticalSection(&g_mcs);
    if (idx + 1 > g_want) g_want = idx + 1;
    for (i = 0; i < 6; i++) if (g_mir[i].sys == sys || !g_mir[i].sys) { m = &g_mir[i]; break; }
    if (m && !m->sys && siz(sys, &cx, &cy) && cx > 0) {
        m->rx = cre(cx, cy, 0x21 /* ILC_MASK | ILC_COLOR32 */, 64, 32);
        if (m->rx) m->sys = sys;
    }
    if (m && m->rx && m->sys == sys) r = m->rx;
    /* all of them up to the highest number asked for: a picture has the same
     * number in the lists of small and of large icons, and programs ask with
     * the one and draw with the other (7-Zip: "Computer") */
    for (k = 0; k < 6 && g_mir[k].sys; k++) {
        m = &g_mir[k]; n = cnt(m->sys); want = g_want < n ? g_want : n;
        while (m->n < want) {
            HICON ic = gic(m->sys, m->n, 0x0001 /* ILD_TRANSPARENT */);
            i = ic ? rep(m->rx, -1, ic) : -1;
            if (ic) DestroyIcon(ic);
            if (i < 0) { rexsh_trace("icon list: a picture could not be copied", "", (DWORD)m->n, GetLastError()); break; }
            m->n++;
            if (ovl && m->n == 29) ovl(m->rx, 28, 1);                        /* shared (INDEXTOOVERLAYMASK(1)) */
            if (ovl && m->n == 30) ovl(m->rx, 29, 2);                        /* link   (INDEXTOOVERLAYMASK(2)) */
        }
    }
    LeaveCriticalSection(&g_mcs);
    return r;
}

/* SHGetFileInfo is taken over where the shell has lists the program's common
 * controls cannot read: a COMCTL32 without InitCommonControlsEx (rexh_sysil in
 * rexhost.h is the same rule for imports) */
int rexsh_sysil_override(const char *name)
{
    static int old = -1;
    if (rexl_ncmp(name, "SHGetFileInfoA") && rexl_ncmp(name, "SHGetFileInfo")) return 0;
    if (old < 0) {
        DWORD v = GetVersion(); HMODULE m = NULL;
        if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) == 4) { m = syscc241(); if (!m) m = (LoadLibraryA)("COMCTL32.DLL"); }
        old = m && !GetProcAddress(m, "InitCommonControlsEx");
    }
    return old;
}
