def edit(p,reps):
    s=open(p,encoding='latin-1').read()
    for a,b in reps:
        c=s.count(a)
        if c!=1: raise SystemExit('%s: count %d for: %s'%(p,c,a[:90]))
        s=s.replace(a,b)
    open(p,'w',encoding='latin-1').write(s)
edit('shim/shimapi158.c',[
(""" *                of few colours
 * by ages2001
""",""" *                of few colours; the later flags of SetWindowPos
 * by ages2001
"""),
(""" * colour is close to one of the display's is made of that one (NT 3.x only).
 */
""",""" * colour is close to one of the display's is made of that one (NT 3.x only).
 *
 * Flags of SetWindowPos.  SWP_NOSENDCHANGING (400h), SWP_DEFERERASE (2000h) and
 * SWP_ASYNCWINDOWPOS (4000h) came later.  NT 3.1 takes flags up to 3FFh (its
 * WINSRV: test eax, 0FFFFFC00h, error 87) and with any other does nothing at
 * all: the window stays where it was and as large as it was.  Winamp's skins
 * pass SWP_DEFERERASE with every call - its main window kept the 275 x 116
 * pixels it was made with (measured with POSTEST).
 */
"""),
("""int rexsh_dlglook_override(const char *name)                /* (rexh_dlglook in rexhost.h) */
{
    return nt3x158() && (!rexl_ncmp(name, "MapDialogRect") || !rexl_ncmp(name, "CreateSolidBrush"));
}""","""/* ---- the later flags of SetWindowPos ---- */
#define NOSEND158 0x0400u
#define ASYNC158 0x4000u
#define LATER158 (NOSEND158 | 0x2000u | ASYNC158)
void rexsh_quiet_pos(HWND h, int on);                                     /* shimapi80.c */
/* those this system refuses: asked once, with a window of no size */
static UINT refused158(void)
{
    static UINT m = ~0u; static const UINT f[3] = { NOSEND158, 0x2000u, ASYNC158 }; HWND h; UINT r = 0; int i; DWORD e;
    if (m != ~0u) return m;
    if (!nt3x158()) return m = 0;
    e = GetLastError(); h = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, GetModuleHandleA(NULL), NULL);
    for (i = 0; i < 3; i++) if (!h || !SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | f[i])) r |= f[i];
    if (h) DestroyWindow(h);
    SetLastError(e);
    return m = r;
}
static BOOL pos158(HWND h, HWND a, int x, int y, int cx, int cy, UINT f)
{
    BOOL r; UINT bad = f & refused158();
    if (bad & NOSEND158) rexsh_quiet_pos(h, 1);
    r = SetWindowPos(h, a, x, y, cx, cy, f & ~bad);
    if (bad & NOSEND158) { DWORD e = GetLastError(); rexsh_quiet_pos(h, 0); SetLastError(e); }
    return r;
}
/* SWP_ASYNCWINDOWPOS: who moves the window of another thread does not wait
 * for that thread.  One thread of our own does it, in the order asked for, and
 * ends when nothing is left to do. */
typedef struct POS158 { struct POS158 *next; HWND h, a; int x, y, cx, cy; UINT f; } POS158;
static POS158 *g_first158, *g_last158; static int g_on158; static CRITICAL_SECTION g_cs158; static LONG volatile g_ci158;
static DWORD WINAPI mover158(LPVOID u)
{
    POS158 *p; (void)u;
    for (;;) {
        EnterCriticalSection(&g_cs158);
        p = g_first158;
        if (p) { g_first158 = p->next; if (!g_first158) g_last158 = NULL; } else g_on158 = 0;
        LeaveCriticalSection(&g_cs158);
        if (!p) return 0;
        pos158(p->h, p->a, p->x, p->y, p->cx, p->cy, p->f);
        HeapFree(GetProcessHeap(), 0, p);
    }
}
static int later158(HWND h, HWND a, int x, int y, int cx, int cy, UINT f)
{
    POS158 *p = (POS158 *)HeapAlloc(GetProcessHeap(), 0, sizeof *p); HANDLE t; DWORD id; int ok = 1;
    if (!p) return 0;
    p->next = NULL; p->h = h; p->a = a; p->x = x; p->y = y; p->cx = cx; p->cy = cy; p->f = f;
    rexl_cs_once(&g_ci158, &g_cs158); EnterCriticalSection(&g_cs158);
    if (g_last158) g_last158->next = p; else g_first158 = p;
    g_last158 = p;
    if (!g_on158) {
        t = CreateThread(NULL, 0, mover158, NULL, 0, &id);
        if (t) { g_on158 = 1; CloseHandle(t); }
        else { g_first158 = g_last158 = NULL; ok = 0; }      /* (nobody works: this one was the only entry) */
    }
    LeaveCriticalSection(&g_cs158);
    if (!ok) HeapFree(GetProcessHeap(), 0, p);
    return ok;
}
REXAPI BOOL WINAPI rex_SetWindowPos(HWND h, HWND a, int x, int y, int cx, int cy, UINT f)
{
    if (!(f & LATER158) || !(f & refused158())) return SetWindowPos(h, a, x, y, cx, cy, f);
    if ((f & refused158() & ASYNC158) && IsWindow(h) && GetWindowThreadProcessId(h, NULL) != GetCurrentThreadId() && later158(h, a, x, y, cx, cy, f)) return TRUE;
    return pos158(h, a, x, y, cx, cy, f);
}
/* (SWP_NOSENDCHANGING is left out here: the window hears of the move before,
 * as on every NT 3.1, when EndDeferWindowPos makes it) */
REXAPI HDWP WINAPI rex_DeferWindowPos(HDWP d, HWND h, HWND a, int x, int y, int cx, int cy, UINT f)
{
    return DeferWindowPos(d, h, a, x, y, cx, cy, f & LATER158 ? f & ~refused158() : f);
}

int rexsh_dlglook_override(const char *name)                /* (rexh_dlglook in rexhost.h) */
{
    return nt3x158() && (!rexl_ncmp(name, "MapDialogRect") || !rexl_ncmp(name, "CreateSolidBrush") || !rexl_ncmp(name, "SetWindowPos") || !rexl_ncmp(name, "DeferWindowPos"));
}"""),
])
edit('common/rexhost.h',[
("""    return !rexl_ncmp(fn, "MapDialogRect") || !rexl_ncmp(fn, "CreateSolidBrush");
""","""    return !rexl_ncmp(fn, "MapDialogRect") || !rexl_ncmp(fn, "CreateSolidBrush") || !rexl_ncmp(fn, "SetWindowPos") || !rexl_ncmp(fn, "DeferWindowPos");
"""),
])
