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
#ifndef PMDDE_CLASS
#define PMDDE_CLASS "RexPmDde"
#endif
typedef struct { HWND me, srv; int answer, items; const char *want; char found[80]; } PMDDE;          /* answer: 1 yes, 2 no, 3 the other end is gone */
/* the lines after the first are the items: "name","command",...  Program Manager keeps the beginning of a long name only (40
 * characters, seen on NT 3.51), and knows the item by that alone: Free Pascal's "Free Pascal code documenter Reference manual"
 * stayed after its uninstaller.  The name d->want has there goes to d->found. */
static void pmdde_name(PMDDE *d, const char *s, const char *e)
{
    int n, w = lstrlenA(d->want);
    while (s < e && *s) {
        while (s < e && *s && *s != '\n') s++;
        while (s < e && (*s == '\n' || *s == '\r')) s++;
        if (s >= e || *s != '"') continue;
        for (s++, n = 0; s + n < e && s[n] && s[n] != '"'; n++) ;
        if (n < (int)sizeof d->found && (n == w || (n >= 24 && n < w)) && !strncmp(s, d->want, (size_t)n)) {
            memcpy(d->found, s, (size_t)n); d->found[n] = 0;
            if (n == w) return;
        }
        s += n;
    }
}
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
#ifdef PMDDE_SHOW
            PMDDE_SHOW(s, e);                      /* (a probe looks at the answer) */
#endif
            if (d->want) pmdde_name(d, s, e);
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
    memset(&c, 0, sizeof c); c.lpfnWndProc = pmdde_proc; c.cbWndExtra = sizeof(void *); c.hInstance = hi; c.lpszClassName = PMDDE_CLASS; RegisterClassA(&c);
    d->me = CreateWindowExA(0, PMDDE_CLASS, "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, hi, NULL); if (!d->me) return 0;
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
/* A group as Windows NT 3.5x keeps it in the registry (HKEY_CURRENT_USER\UNICODE Program Groups\<name>, the common ones under
 * HKEY_LOCAL_MACHINE\SOFTWARE\Program Groups), read without a word to Program Manager: it reads too far when it answers for a group whose
 * items have a working directory (the entry is so many bytes long, and it copies as many characters).  At the end of its heap it crashed,
 * and the desktop was gone (NT 3.51, Internet Download Manager's set-up: 14 links one after the other).
 * "PMUC"; 30h: number of slots; 38h: a DWORD for each, the item's offset, 0 = free; an item has its name's offset at 14h; the rest is
 * not used here.  A new item is there at once, a deleted one stays until Program Manager writes the group again (probe pmlong): good for the
 * names, not for the number.  (That is asked for when a group's folder was deleted: without items there is nothing to read too far.)
 * Returns the number of items, -1: not there or not like that (then Program Manager is asked). */
static int pmreg_text(const BYTE *b, DWORD n, DWORD at, char *out, int cb)
{
    WCHAR w[128]; DWORD i;
    if (at < 0x38 || at + 2 > n || (at & 1)) return 0;
    for (i = 0; i < 127 && at + 2 * i + 2 <= n; i++) if ((w[i] = *(const WCHAR *)(b + at + 2 * i)) == 0) break;
    if (i == 127 || at + 2 * i + 2 > n) return 0;
    w[i] = 0; return WideCharToMultiByte(CP_ACP, 0, w, -1, out, cb, NULL, NULL) > 0;
}
static int pmreg_one(HKEY root, const char *where, const char *group, PMDDE *d)
{
    char k[320], t[200]; HKEY h; DWORD ty = 0, n = 0, i, c, it; BYTE *b; int items = -1, w;
    if (lstrlenA(where) + lstrlenA(group) + 2 > (int)sizeof k || strchr(group, '\\')) return -1;
    lstrcpyA(k, where); lstrcatA(k, "\\"); lstrcatA(k, group);
    if (RegOpenKeyExA(root, k, 0, KEY_READ, &h)) return -1;
    if (!RegQueryValueExA(h, NULL, 0, &ty, NULL, &n) && ty == REG_BINARY && n > 0x40 && n < 0x400000UL && (b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, n)) != NULL) {
        if (!RegQueryValueExA(h, NULL, 0, &ty, b, &n) && !memcmp(b, "PMUC", 4) && (c = *(WORD *)(b + 0x30)) < 1024 && 0x38 + 4 * c <= n) {
            for (i = 0, items = 0; i < c && items >= 0; i++) {
                if ((it = *(DWORD *)(b + 0x38 + 4 * i)) == 0) continue;
                if (it + 0x18 > n || !pmreg_text(b, n, *(DWORD *)(b + it + 0x14), t, sizeof t)) { items = -1; break; }
                items++; w = lstrlenA(t);
                if (d->want && w < (int)sizeof d->found && (w == lstrlenA(d->want) || (w >= 24 && w < lstrlenA(d->want))) && !strncmp(t, d->want, (size_t)w) && w > lstrlenA(d->found)) lstrcpyA(d->found, t);
            }
        }
        HeapFree(GetProcessHeap(), 0, b);
    }
    RegCloseKey(h); return items;
}
static int pmreg_items(PMDDE *d, const char *group)
{
    int u = pmreg_one(HKEY_CURRENT_USER, "UNICODE Program Groups", group, d), c = pmreg_one(HKEY_LOCAL_MACHINE, "SOFTWARE\\Program Groups", group, d);
    return u >= 0 && c >= 0 ? -1 : u >= 0 ? u : c;            /* (one of each: which is meant only Program Manager knows) */
}
/* the number of items in a group (its name without quotation marks); -1: no such group, or not to be learnt */
static int pmdde_items(PMDDE *d, const char *group)
{
    ATOM a; if (!d->srv || d->answer == 3 || (a = GlobalAddAtomA(group)) == 0) return -1;
    d->answer = 0; d->items = -1;
    if (!PostMessageA(d->srv, WM_DDE_REQUEST, (WPARAM)d->me, MAKELPARAM(CF_TEXT, a))) { GlobalDeleteAtom(a); return -1; }
    pmdde_wait(d, 5000); return d->answer == 1 ? d->items : -1;
}
/* the name an item has in a group (both without quotation marks): the one it was made with, or the beginning of it that was kept */
static const char *pmdde_stored(PMDDE *d, const char *group, const char *name)
{
    if (lstrlenA(name) < 24) return name;                 /* (never cut) */
    d->want = name; d->found[0] = 0;
    if (pmreg_items(d, group) < 0) { d->found[0] = 0; pmdde_items(d, group); }
    d->want = NULL;
    return d->found[0] ? d->found : name;
}
static void pmdde_close(PMDDE *d)
{
    if (d->srv && d->answer != 3) { d->answer = 0; if (PostMessageA(d->srv, WM_DDE_TERMINATE, (WPARAM)d->me, 0)) pmdde_wait(d, 3000); }
    if (d->me) DestroyWindow(d->me);
    d->me = d->srv = NULL;
}
