/*
 * rexpmdde.h - commands for Program Manager, sent to its window alone
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DdeConnect asks every top-level window of the computer, one after the other,
 * and waits for each.  One that belongs to a thread which waits for something
 * else holds the caller for good: Chrome's setup.exe has a second setup.exe
 * make the shortcuts and waits for it, and the first one's thread has OLE's
 * hidden window (measured on NT 3.1, both stood still).  Program Manager has a
 * window of a class of its own, so the conversation is opened with that one:
 * plain DDE messages, as programs did it before DDEML.
 */
#ifdef _WIN64
#define PMDDE_SET(w, p) SetWindowLongPtrA(w, 0, (LONG_PTR)(p))
#define PMDDE_GET(w)    ((PMDDE *)GetWindowLongPtrA(w, 0))
#else
#define PMDDE_SET(w, p) SetWindowLongA(w, 0, (LONG)(p))
#define PMDDE_GET(w)    ((PMDDE *)GetWindowLongA(w, 0))
#endif
typedef struct { HWND me, srv; int answer, items; } PMDDE;          /* answer: 1 yes, 2 no, 3 the other end is gone */
static LRESULT CALLBACK pmdde_proc(HWND w, UINT m, WPARAM a, LPARAM l)
{
    PMDDE *d = PMDDE_GET(w);
    if (m == WM_DDE_ACK && d) {
        if (!d->srv) { if (LOWORD(l)) GlobalDeleteAtom(LOWORD(l)); if (HIWORD(l)) GlobalDeleteAtom(HIWORD(l)); d->srv = (HWND)a; }     /* sent: the answer to WM_DDE_INITIATE */
        else { UINT_PTR lo = 0, hi = 0; if (UnpackDDElParam(m, l, &lo, &hi)) FreeDDElParam(m, l); d->answer = lo & 0x8000 ? 1 : 2; if (hi) GlobalFree((HGLOBAL)hi); }
        return 0;
    }
    if (m == WM_DDE_DATA && d) {                      /* the answer to WM_DDE_REQUEST; a group: "name","file",number of items,... */
        UINT_PTR lo = 0, hi = 0; int q = 0, c = 0; const DDEDATA *t; const char *s, *e;
        if (UnpackDDElParam(m, l, &lo, &hi)) FreeDDElParam(m, l);
        if (hi) GlobalDeleteAtom((ATOM)hi);
        if (lo && (t = (const DDEDATA *)GlobalLock((HGLOBAL)lo)) != NULL) {
            int rel = t->fRelease;
            s = (const char *)t->Value; e = (const char *)t + GlobalSize((HGLOBAL)lo);
            for (; s < e && *s && c < 2; s++) { if (*s == '"') q = !q; else if (*s == ',' && !q) c++; }
            if (c == 2 && s < e && *s >= '0' && *s <= '9') for (d->items = 0; s < e && *s >= '0' && *s <= '9'; s++) d->items = d->items * 10 + *s - '0';
            GlobalUnlock((HGLOBAL)lo); if (rel) GlobalFree((HGLOBAL)lo);
        }
        d->answer = 1; return 0;
    }
    if (m == WM_DDE_TERMINATE && d) { d->answer = 3; return 0; }
    return DefWindowProcA(w, m, a, l);
}
static void pmdde_wait(PMDDE *d, DWORD ms)
{
    MSG m; DWORD t0 = GetTickCount();
    while (!d->answer && GetTickCount() - t0 < ms) {
        if (PeekMessageA(&m, d->me, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        else if (!IsWindow(d->srv)) { d->answer = 3; break; }
        else Sleep(20);
    }
}
static int pmdde_open(PMDDE *d)
{
    WNDCLASSA c; HWND pm = FindWindowA("Progman", NULL); ATOM a; HINSTANCE hi = (HINSTANCE)GetModuleHandleA(NULL);
    memset(d, 0, sizeof *d); if (!pm) return 0;
    memset(&c, 0, sizeof c); c.lpfnWndProc = pmdde_proc; c.cbWndExtra = sizeof(void *); c.hInstance = hi; c.lpszClassName = "RexPmDde"; RegisterClassA(&c);
    d->me = CreateWindowExA(0, "RexPmDde", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, hi, NULL); if (!d->me) return 0;
    PMDDE_SET(d->me, d);
    a = GlobalAddAtomA("PROGMAN"); SendMessageA(pm, WM_DDE_INITIATE, (WPARAM)d->me, MAKELPARAM(a, a)); GlobalDeleteAtom(a);
    if (d->srv) return 1;
    DestroyWindow(d->me); d->me = NULL; return 0;
}
static int pmdde_exec(PMDDE *d, const char *cmd)
{
    HGLOBAL g; char *p; if (!d->srv || d->answer == 3) return 0;
    g = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, (DWORD)lstrlenA(cmd) + 1); p = g ? (char *)GlobalLock(g) : NULL; if (!p) return 0;
    lstrcpyA(p, cmd); GlobalUnlock(g); d->answer = 0;
    if (!PostMessageA(d->srv, WM_DDE_EXECUTE, (WPARAM)d->me, (LPARAM)g)) { GlobalFree(g); return 0; }
    pmdde_wait(d, 10000); return d->answer == 1;
}
/* the number of items in a group (its name without quotation marks); -1: no such group, or not to be learnt */
static int pmdde_items(PMDDE *d, const char *group)
{
    ATOM a; if (!d->srv || d->answer == 3 || (a = GlobalAddAtomA(group)) == 0) return -1;
    d->answer = 0; d->items = -1;
    if (!PostMessageA(d->srv, WM_DDE_REQUEST, (WPARAM)d->me, MAKELPARAM(CF_TEXT, a))) { GlobalDeleteAtom(a); return -1; }
    pmdde_wait(d, 5000); return d->answer == 1 ? d->items : -1;
}
static void pmdde_close(PMDDE *d)
{
    if (d->srv && d->answer != 3) { d->answer = 0; if (PostMessageA(d->srv, WM_DDE_TERMINATE, (WPARAM)d->me, 0)) pmdde_wait(d, 3000); }
    if (d->me) DestroyWindow(d->me);
    d->me = d->srv = NULL;
}
