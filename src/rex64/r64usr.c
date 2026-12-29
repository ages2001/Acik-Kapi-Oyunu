/*
 * RetroExtender - REX64.EXE: windows: messages and window procedures.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * The windows are 32-bit Windows' own.  A message goes to a procedure of
 * the program with its structure in the 64-bit form and back again.  Most
 * messages of controls need nothing: the common controls are 64-bit code
 * themselves (SYSTEM64\COMCTL32.DLL), so both ends speak the same form.
 */
#include "r64.h"
#define LE(e) lasterr(e)

static HMODULE us(void) { static HMODULE h; if (!h) h = LoadLibraryA("USER32.DLL"); return h; }
static void *u32f(const char *n) { return (void*)GetProcAddress(us(), n); }
#define U(type, name, args) static type (WINAPI *p_##name) args; if (!p_##name) p_##name = u32f(#name)

static const char *shape(u32 m, u32 wp)                         /* the structure lParam points to; 0: a number, or the same in both worlds */
{
    switch (m) {
    case 0x01: case 0x81: return "phppdddddppd";                /* WM_CREATE, WM_NCCREATE */
    case 0x46: case 0x47: return "ppddddd";                     /* WM_WINDOWPOSCHANGING, ...ED */
    case 0x2B: return "dddddppB16;p";                           /* WM_DRAWITEM */
    case 0x2C: return "dddddp";                                 /* WM_MEASUREITEM */
    case 0x2D: return "dddpp";                                  /* WM_DELETEITEM */
    case 0x39: return "ddpdpdpd";                               /* WM_COMPAREITEM */
    case 0x4A: return "pdp";                                    /* WM_COPYDATA */
    case 0x53: return "cddppB8;";                               /* WM_HELP */
    case 0x83: return wp ? "B48;p" : 0;                         /* WM_NCCALCSIZE */
    case 0x87: return "pdppdB8;";                               /* WM_GETDLGCODE: a MSG */
    case 0x213: return "ppp";                                   /* WM_NEXTMENU */
    case 0x220: return "pphdddddp";                             /* WM_MDICREATE */
    }
    return 0;
}
u32 wnd_call(u64 fn, u32 *a)                                    /* Windows calls a procedure of the program */
{
    u64 v[4], b[24], pos[8]; const char *f = a[3] ? shape(a[1], a[2]) : 0; u32 r, opos = 0;
    v[0] = a[0]; v[1] = a[1]; v[2] = g64s(a[2]); v[3] = g64s(a[3]);
    if (f && a[1] == 0x87 && IsBadReadPtr((void*)a[3], 28)) f = 0;
    if (f) {
        xset(b, 0, sizeof b); str_to64(f, (u8*)a[3], (u8*)b); v[3] = (u32)b;
        if (a[1] == 0x53) { *(u32*)b = 40; }
        if (a[1] == 0x83 && (opos = *(u32*)(a[3] + 48)) != 0) { xset(pos, 0, sizeof pos); str_to64("ppddddd", (u8*)opos, (u8*)pos); b[6] = (u32)pos; }
    }
    if (r64_trace > 2) trace("message %x (%x, %x) to %x", a[1], a[2], a[3], a[0]);
    { THR *t = thr_cur(); u32 was = t->ncw; if (a[1] == 0x85 || a[1] == 0x86 || a[1] == 0xAE || a[1] == 0xAF) t->ncw = a[0]; else if (a[1] != 0x14 && a[1] != 0x0F) t->ncw = 0; r = (u32)guest_call(fn, 4, v); t->ncw = was; }
    if (f && a[1] != 0x4A) { if (opos) { str_to32("ppddddd", (u8*)pos, (u8*)opos); b[6] = opos; } if (a[1] != 0x01 && a[1] != 0x81) str_to32(f, (u8*)b, (u8*)a[3]); else { u32 o = *(u32*)a[3], z = *(u32*)(a[3] + 4), t1 = *(u32*)(a[3] + 36), t2 = *(u32*)(a[3] + 40); str_to32(f, (u8*)b, (u8*)a[3]); *(u32*)a[3] = o; *(u32*)(a[3] + 4) = z; *(u32*)(a[3] + 36) = t1; *(u32*)(a[3] + 40) = t2; } }
    return r;
}
typedef LONG (WINAPI *SND)(HWND, UINT, WPARAM, LPARAM);
/* the program gives a message to Windows: how = the function that takes (hwnd, msg, wp, lp) at the end of its arguments */
typedef struct { u32 l32; const char *f; u8 *at64; u32 b[32], pos[8]; } CV;
static u32 cv_in(CV *k, u32 m, u64 wp, u64 lp)
{
    k->f = (u32)lp ? shape(m, (u32)wp) : 0; k->at64 = (u8*)h32(lp); k->l32 = h32(lp);
    if (k->f && m == 0x87 && IsBadReadPtr(k->at64, 48)) k->f = 0;
    if (k->f) { xset(k->b, 0, sizeof k->b); str_to32(k->f, k->at64, (u8*)k->b); k->l32 = (u32)k->b; if (m == 0x83 && *(u32*)(k->at64 + 48)) { str_to32("ppddddd", (u8*)*(u32*)(k->at64 + 48), (u8*)k->pos); k->b[12] = (u32)k->pos; } }
    return k->l32;
}
static void cv_out(CV *k, u32 m)
{
    if (!k->f || m == 0x4A) return;
    if (m == 0x83 && *(u32*)(k->at64 + 48)) { u32 p = *(u32*)(k->at64 + 48); str_to64("ppddddd", (u8*)k->pos, (u8*)p); str_to64("B48;", (u8*)k->b, k->at64); return; }
    str_to64(k->f, (u8*)k->b, k->at64);
}
static void le_in(void) { SetLastError(TEB64(thr_cur(), 0x68, u32)); }
static void le_out(void) { lasterr(GetLastError()); }
/* ---- the frame of a window when nobody composes the screen ----
 * Programs of today know Windows only with a desktop composition: the frame is a picture of its own there, in front of whatever a program or
 * DefWindowProc paints in its place.  Here both paint on the screen.  Measured with Firefox 162: it fills the whole window, frame and all, once
 * when it shows it (a white frame on XP and 2000), and its own tabs, where a caption would be, were painted over by DefWindowProc.
 * So: a window with a system frame is painted by the program inside the frame only, unless Windows has just asked it to paint the frame; and
 * where the program's client area takes the place of the caption, DefWindowProc paints only what is left of the frame. */
static int framed(HWND h, RECT *w, RECT *k)                      /* 1: a system frame around the client area, 2: the client area lies where the caption would be */
{
    LONG s = GetWindowLongA(h, GWL_STYLE); POINT p; if ((s & WS_CAPTION) != WS_CAPTION || (s & WS_CHILD) || IsIconic(h) || !GetWindowRect(h, w) || !GetClientRect(h, k)) return 0;
    p.x = p.y = 0; ClientToScreen(h, &p); OffsetRect(k, p.x, p.y); if (IsRectEmpty(k)) return 0;
    return p.y - w->top >= GetSystemMetrics(SM_CYCAPTION) ? 1 : k->right - k->left > (w->right - w->left) / 2 ? 2 : 0;
}
static void own_dc(CPU *c, HWND h) { RECT w, k; HDC d = (HDC)(u32)c->r[RAX]; if (d && h && thr_cur()->ncw != (u32)h && framed(h, &w, &k) == 1) IntersectClipRect(d, k.left - w.left, k.top - w.top, k.right - w.left, k.bottom - w.top); }
static void usr(CPU *c, API *a) { if (!a->dll) { int i; for (i = 0; r64_dlls[i]; i++) if (!xicmp(r64_dlls[i], "USER32.DLL")) break; a->dll = i; } generic(c, a); }
SYS(GetWindowDC) { static API a = { "GetWindowDC", "l" }; HWND h = (HWND)A32(0); usr(c, &a); own_dc(c, h); }
SYS(GetDCEx) { static API a = { "GetDCEx", "lll" }; HWND h = (HWND)A32(0); u32 f = A32(2); usr(c, &a); if (f & 1) own_dc(c, h); }
static int defframe(HWND h, u32 m, SND p, u32 wp, u32 l, u32 *r)     /* 1: done here */
{
    RECT w, k; if (m != 0x85 && m != 0x86 && m != 0x0C && m != 0x80 && m != 0xAE && m != 0xAF && m != 0xA0 && m != 0x2A2) return 0; if (framed(h, &w, &k) != 2) return 0;
    if (m != 0x85 && m != 0x86 && m != 0x0C && m != 0x80) { *r = 0; return 1; }      /* themes: caption, frame, buttons under the mouse */
    if (m == 0x85) {
        HRGN a = CreateRectRgn(w.left, w.top, w.right, w.bottom), b = CreateRectRgn(k.left, k.top, k.right, k.bottom); int e; if (!a || !b) return 0; e = CombineRgn(a, a, b, RGN_DIFF); if (wp > 1) e = CombineRgn(a, a, (HRGN)wp, RGN_AND);
        *r = 0; if (e != NULLREGION && e != ERROR) *r = p(h, m, (WPARAM)a, l); DeleteObject(a); DeleteObject(b); return 1; }
    { LONG s = GetWindowLongA(h, GWL_STYLE); if (!(s & WS_VISIBLE)) return 0; SetWindowLongA(h, GWL_STYLE, s & ~WS_VISIBLE); *r = p(h, m, wp, l); s = GetWindowLongA(h, GWL_STYLE); SetWindowLongA(h, GWL_STYLE, s | WS_VISIBLE); }      /* text, icon, active or not: kept, not painted (themes of XP do not heed the -1 of WM_NCACTIVATE) */
    if (m == 0x86) { u32 q; defframe(h, 0x85, p, 1, 0, &q); } return 1;
}
static void snd(CPU *c, const char *fn)
{
    SND p = u32f(fn); CV k; u32 m = (u32)ARG(c, 1), l, r; if (!p) die("USER32!%s", fn);
    if (r64_trace > 2) trace("%s(%x, %x, %I, %I)", fn, (u32)ARG(c, 0), m, ARG(c, 2), ARG(c, 3));
    l = cv_in(&k, m, ARG(c, 2), ARG(c, 3)); le_in(); if (fn[0] != 'D' || !defframe((HWND)A32(0), m, p, h32(ARG(c, 2)), l, &r)) r = p((HWND)A32(0), m, h32(ARG(c, 2)), l); le_out(); cv_out(&k, m); RET(g64s(r));
}
SYS(SendMessageW) { snd(c, "SendMessageW"); }
SYS(SendMessageA) { snd(c, "SendMessageA"); }
SYS(DefWindowProcW) { snd(c, "DefWindowProcW"); }
SYS(DefWindowProcA) { snd(c, "DefWindowProcA"); }
SYS(DefDlgProcW) { snd(c, "DefDlgProcW"); }
SYS(DefDlgProcA) { snd(c, "DefDlgProcA"); }
SYS(DefMDIChildProcW) { snd(c, "DefMDIChildProcW"); }
SYS(DefMDIChildProcA) { snd(c, "DefMDIChildProcA"); }
static void frame(CPU *c, const char *fn) { LONG (WINAPI *p)(HWND, HWND, UINT, WPARAM, LPARAM) = u32f(fn); CV k; u32 m = (u32)ARG(c, 2), l = cv_in(&k, m, ARG(c, 3), ARG(c, 4)), r; r = p((HWND)A32(0), (HWND)A32(1), m, A32(3), l); cv_out(&k, m); RET(g64s(r)); }
SYS(DefFrameProcW) { frame(c, "DefFrameProcW"); }
SYS(DefFrameProcA) { frame(c, "DefFrameProcA"); }
static void sdi(CPU *c, const char *fn) { LONG (WINAPI *p)(HWND, int, UINT, WPARAM, LPARAM) = u32f(fn); CV k; u32 m = (u32)ARG(c, 2), l = cv_in(&k, m, ARG(c, 3), ARG(c, 4)), r; le_in(); r = p((HWND)A32(0), (int)ARG(c, 1), m, A32(3), l); le_out(); cv_out(&k, m); RET(g64s(r)); }
SYS(SendDlgItemMessageW) { sdi(c, "SendDlgItemMessageW"); }
SYS(SendDlgItemMessageA) { sdi(c, "SendDlgItemMessageA"); }
static void smt(CPU *c, const char *fn)
{
    LONG (WINAPI *p)(HWND, UINT, WPARAM, LPARAM, UINT, UINT, DWORD*) = u32f(fn); CV k; u32 m = (u32)ARG(c, 1), l = cv_in(&k, m, ARG(c, 2), ARG(c, 3)), r; DWORD o = 0;
    le_in(); r = p((HWND)A32(0), m, A32(2), l, (u32)ARG(c, 4), (u32)ARG(c, 5), &o); le_out(); cv_out(&k, m); if (PA(u64, 6)) *PA(u64, 6) = g64s(o); RET(r);
}
SYS(SendMessageTimeoutW) { smt(c, "SendMessageTimeoutW"); }
SYS(SendMessageTimeoutA) { smt(c, "SendMessageTimeoutA"); }

/* ---- window procedures as values: the program may call what it gets, so a 32-bit one is given out as a small x64 function ---- */
#define P32 0x32505252u
u64 proc64(u32 p)
{
    static u8 *pg; static u32 left; static struct { u32 p; u8 *s; } tab[256]; static int n; u8 *s; u64 o = cb_orig(p); int i;
    if (!p || o != g64s(p)) return o;
    if (p >= 0xffff0000u) return g64s(p);
    for (i = 0; i < n; i++) if (tab[i].p == p) return (u32)tab[i].s;
    if (left < 32) { pg = VirtualAlloc(0, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); left = 4096; if (!pg) return p; }
    s = pg; pg += 32; left -= 32; *(u32*)s = P32; *(u32*)(s + 4) = p; s += 8;
    s[0] = 0x41; s[1] = 0xBA; *(u32*)(s + 2) = p; s[6] = 0xB8; *(u32*)(s + 7) = N_RexWndProc; s[11] = 0xCD; s[12] = 0x2E; s[13] = 0xC3;       /* mov r10d,p ; mov eax,number ; int 2Eh ; ret */
    if (n < 256) { tab[n].p = p; tab[n++].s = s; } return (u32)s;
}
u32 proc32(u64 fn)                                              /* the reverse, for cb_make */
{
    u32 a = (u32)fn; if (a - (u32)-0x10000 < 0x10000 || !a) return a;
    if ((u32)(fn >> 32) || (a & 31) != 8 || IsBadReadPtr((void*)(a - 8), 16)) return 0; return *(u32*)(a - 8) == P32 ? *(u32*)(a - 4) : 0;
}
static u32 callproc(CPU *c, u32 p, int wide, u32 h, u32 m, u64 wp, u64 lp)
{
    LONG (WINAPI *q)(void*, HWND, UINT, WPARAM, LPARAM) = u32f(wide ? "CallWindowProcW" : "CallWindowProcA"); CV k; u32 l = cv_in(&k, m, wp, lp), r = q((void*)p, (HWND)h, m, h32(wp), l); (void)c; cv_out(&k, m); return r;
}
SYS(RexWndProc) { RET(g64s(callproc(c, (u32)c->r[R10], 1, A32(0), (u32)ARG(c, 1), ARG(c, 2), ARG(c, 3)))); }
static void cwp(CPU *c, int wide)
{
    u64 fn = ARG(c, 0); u32 p = proc32(fn); u64 v[4];
    if (p) { RET(g64s(callproc(c, p, wide, A32(1), (u32)ARG(c, 2), ARG(c, 3), ARG(c, 4)))); return; }
    v[0] = ARG(c, 1); v[1] = ARG(c, 2); v[2] = ARG(c, 3); v[3] = ARG(c, 4); { u64 r = guest_call(fn, 4, v); RET(r); }         /* 64-bit to 64-bit: nothing to convert */
}
SYS(CallWindowProcW) { cwp(c, 1); }
SYS(CallWindowProcA) { cwp(c, 0); }
static int isdlg(HWND h) { U(DWORD, GetClassLongA, (HWND, int)); return (p_GetClassLongA(h, -32) & 0xffff) == 0x8002; }
static int ix(HWND h, int i, int *proc) { *proc = i == -4; if ((i == 8 || i == 16) && isdlg(h)) { *proc = i == 8; return i / 2; } return i; }
static void gwl(CPU *c, int wide)
{
    LONG (WINAPI *p)(HWND, int) = u32f(wide ? "GetWindowLongW" : "GetWindowLongA"); int pr, i = ix((HWND)A32(0), (int)ARG(c, 1), &pr); u32 r; le_in(); r = p((HWND)A32(0), i); le_out();
    RET(pr ? proc64(r) : i == -6 ? mod_h64(r) : g64s(r));
}
static void swl(CPU *c, int wide)
{
    LONG (WINAPI *p)(HWND, int, LONG) = u32f(wide ? "SetWindowLongW" : "SetWindowLongA"); int pr, i = ix((HWND)A32(0), (int)ARG(c, 1), &pr); u32 r, v; v = pr ? cb_make(ARG(c, 2), 'W') : i == -6 ? mod_h32(ARG(c, 2)) : A32(2);
    le_in(); r = p((HWND)A32(0), i, v); le_out(); RET(pr ? proc64(r) : i == -6 ? mod_h64(r) : g64s(r));
}
SYS(GetWindowLongPtrW) { gwl(c, 1); }
SYS(GetWindowLongPtrA) { gwl(c, 0); }
SYS(SetWindowLongPtrW) { swl(c, 1); }
SYS(SetWindowLongPtrA) { swl(c, 0); }
static void gcl(CPU *c, int wide, int set)
{
    DWORD (WINAPI *g)(HWND, int) = u32f(wide ? "GetClassLongW" : "GetClassLongA"), (WINAPI *s)(HWND, int, LONG) = u32f(wide ? "SetClassLongW" : "SetClassLongA"); int i = (int)ARG(c, 1); u32 r;
    le_in(); r = set ? s((HWND)A32(0), i, i == -24 ? cb_make(ARG(c, 2), 'W') : i == -16 ? mod_h32(ARG(c, 2)) : A32(2)) : g((HWND)A32(0), i); le_out(); RET(i == -24 ? proc64(r) : i == -16 ? mod_h64(r) : g64s(r));
}
SYS(GetClassLongPtrW) { gcl(c, 1, 0); }
SYS(GetClassLongPtrA) { gcl(c, 0, 0); }
SYS(SetClassLongPtrW) { gcl(c, 1, 1); }
SYS(SetClassLongPtrA) { gcl(c, 0, 1); }

/* ---- hooks: their lParam is a structure of its own for each kind ---- */
typedef struct HF { struct HF *up; u32 l64, l32; } HF;
static const char *hookshape(int id, int code, u32 *what)
{
    *what = 0; switch (id) {
    case -1: case 3: case 6: return "pdppdB8;";                 /* WH_MSGFILTER, WH_GETMESSAGE, WH_SYSMSGFILTER: MSG */
    case 4: return "ppdp"; case 12: return "pppdp";             /* WH_CALLWNDPROC(RET) */
    case 7: return "B8;pdp";                                    /* WH_MOUSE */
    case 5: if (code == 3) { *what = 1; return "pp"; } if (code == 5) return 0; return 0;        /* WH_CBT: HCBT_CREATEWND */
    case 13: return "ddddp"; case 14: return "B8;dddp"; }       /* WH_KEYBOARD_LL, WH_MOUSE_LL */
    return 0;
}
u32 hook_call(u64 fn, int id, u32 *a)
{
    static const char cs[] = "phppdddddppd"; u64 v[3], b[16], d[16]; u32 cre, o = 0, r; const char *f = a[2] ? hookshape(id, (int)a[0], &cre) : 0; HF h; THR *t = thr_cur();
    v[0] = (u64)(s64)(s32)a[0]; v[1] = g64s(a[1]); v[2] = g64s(a[2]);
    if (f) { xset(b, 0, sizeof b); str_to64(f, (u8*)a[2], (u8*)b); v[2] = (u32)b; if (cre && (o = *(u32*)a[2]) != 0) { xset(d, 0, sizeof d); str_to64(cs, (u8*)o, (u8*)d); b[0] = (u32)d; } h.l64 = (u32)b; h.l32 = a[2]; h.up = t ? t->hooks : 0; if (t) t->hooks = &h; }
    r = (u32)guest_call(fn, 3, v);
    if (f) { if (t) t->hooks = h.up; if (cre) *(u32*)(a[2] + 4) = h32(b[1]); else if (id == 3 || id == -1) str_to32(f, (u8*)b, (u8*)a[2]); }
    return r;
}
static void swh(CPU *c, int wide)
{
    HHOOK (WINAPI *p)(int, void*, HINSTANCE, DWORD) = u32f(wide ? "SetWindowsHookExW" : "SetWindowsHookExA"); int id = (int)ARG(c, 0); u32 tid = (u32)ARG(c, 3); HHOOK r;
    if (!tid && id != 13 && id != 14) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }              /* into other programs: a 64-bit DLL cannot go there */
    r = p(id, (void*)cb_make(ARG(c, 1), 0x40 + id), tid ? 0 : (HINSTANCE)mod_h32(ARG(c, 2)), tid); if (!r) LE(GetLastError()); RET((u32)r);
}
SYS(SetWindowsHookExW) { swh(c, 1); }
SYS(SetWindowsHookExA) { swh(c, 0); }
SYS(CallNextHookEx) { U(LONG, CallNextHookEx, (HHOOK, int, WPARAM, LPARAM)); HF *h; u32 l = A32(3); for (h = thr_cur()->hooks; h; h = h->up) if (h->l64 == l) { l = h->l32; break; } RET(g64s(p_CallNextHookEx((HHOOK)A32(0), (int)ARG(c, 1), A32(2), l))); }

/* ---- single functions ---- */
SYS(SendInput)
{
    U(UINT, SendInput, (UINT, void*, int)); u32 n = (u32)ARG(c, 0), i, *b, r; u8 *s = PA(u8, 1); if (!p_SendInput || n > 1000) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    b = xalloc(28 * n + 4); for (i = 0; i < n; i++, s += 40) { u32 *d = b + 7 * i; d[0] = *(u32*)s; xcpy(d + 1, s + 8, 24); if (d[0] == 0) d[6] = *(u32*)(s + 32); else if (d[0] == 1) d[4] = *(u32*)(s + 24); }
    r = p_SendInput(n, b, 28); LE(GetLastError()); xfree(b); RET(r);
}
/* wsprintf: the arguments lie in 8 bytes each */
static u32 wsp(CPU *c, int wide, u64 *v, u64 regs, int max)
{
    u32 a[64], n = 0, k = 0; const char *f = PA(char, wide == 0 || wide == 1 ? max : max); const WCHAR *w = (const WCHAR*)f; u32 i = 0; int (WINAPI *p)(void*, const void*, void*) = u32f(wide ? "wvsprintfW" : "wvsprintfA"); (void)regs;
#define CH (wide ? w[i] : (u8)f[i])
#define NEXT (k++, v[k - 1])
    while (CH && n < 60) {
        if (CH != '%') { i++; continue; } i++; if (CH == '%') { i++; continue; }
        while (CH == '-' || CH == '#' || CH == '0' || CH == ' ' || CH == '+') i++;
        if (CH == '*') { a[n++] = (u32)NEXT; i++; } while (CH >= '0' && CH <= '9') i++; if (CH == '.') { i++; if (CH == '*') { a[n++] = (u32)NEXT; i++; } while (CH >= '0' && CH <= '9') i++; }
        if (CH == 'I' && (wide ? w[i + 1] : f[i + 1]) == '6') { u64 q = NEXT; a[n++] = (u32)q; a[n++] = (u32)(q >> 32); i += 3; } else { while (CH == 'l' || CH == 'h' || CH == 'w' || CH == 'I') i++; if (CH) a[n++] = h32(NEXT); }
        if (CH) i++;
    }
    return p(PA(void, 0), f, a);
}
static void wspr(CPU *c, int wide) { u64 v[40]; int i; for (i = 0; i < 40; i++) v[i] = i < 2 ? ARG(c, i + 2) : ARG(c, i + 2); RETS(wsp(c, wide, v, 0, 1)); }
SYS(wsprintfW) { wspr(c, 1); }
SYS(wsprintfA) { wspr(c, 0); }
SYS(wvsprintfW) { RETS(wsp(c, 1, PA(u64, 2), 0, 1)); }
SYS(wvsprintfA) { RETS(wsp(c, 0, PA(u64, 2), 0, 1)); }
/* A display with 16 colours has four planes of one bit (VGA on NT 3.x and 9x).  No x64 Windows ever had that; its programs multiply nothing and make
 * bitmaps of "1 plane, the bits of the screen": black and white here (the pictures of COMCTL32's lists).  They see one plane of 4 bits. */
static void gdi(CPU *c, API *a);
static int planes(void) { static int n; if (!n) { HDC d = CreateCompatibleDC(0); n = d ? GetDeviceCaps(d, PLANES) : 1; if (n < 1 || GetDeviceCaps(d, BITSPIXEL) != 1) n = 1; if (d) DeleteDC(d); } return n; }
SYS(GetDeviceCaps)
{
    static API a = { "GetDeviceCaps", "ll", 0, 0, 0, 0, 1 }; u32 i = (u32)ARG(c, 1); HDC d = (HDC)A32(0); gdi(c, &a);
    if (planes() > 1 && (i == 12 || i == 14)) { int p = GetDeviceCaps(d, PLANES), b = GetDeviceCaps(d, BITSPIXEL); if (p > 1) RET(i == 14 ? 1 : p * b); }
}
SYS(CreateBitmap) { static API a = { "CreateBitmap", "llllp", 0, 0, 0, 0, 1 }; if (planes() > 1 && (u32)ARG(c, 2) == 1 && (int)ARG(c, 3) == planes() && !ARG(c, 4)) { c->r[R8] = planes(); c->r[R9] = 1; } gdi(c, &a); }
/* GetObject: by the size of the object and of the buffer */
static void gob(CPU *c, int wide)
{
    static HMODULE g; int (WINAPI *p)(HANDLE, int, void*); DWORD (WINAPI *ty)(HANDLE); HANDLE h = (HANDLE)A32(0); int n = (int)ARG(c, 1), r; u8 *d = PA(u8, 2); u32 b[24], t;
    if (!g) g = LoadLibraryA("GDI32.DLL"); p = (void*)GetProcAddress(g, wide ? "GetObjectW" : "GetObjectA"); ty = (void*)GetProcAddress(g, "GetObjectType"); t = ty(h); xset(b, 0, sizeof b);
    if (t == 7) {                                                /* bitmap: BITMAP 32 bytes, DIBSECTION 104 */
        if (!d) { RET(32); return; } if (n < 32) { RET(0); return; }
        r = p(h, n >= 104 ? 84 : 24, b); if (!r) { LE(GetLastError()); RET(0); return; } if ((u16)b[4] > 1) { b[3] *= (u16)b[4]; b[4] = 1 | (b[4] >> 16) * (u16)b[4] << 16; } str_to64("ddddwwp", (u8*)b, d); if (r == 84) { xcpy(d + 32, (u8*)b + 24, 52); *(u64*)(d + 88) = b[19]; *(u32*)(d + 96) = b[20]; RET(104); } else RET(32); return; }
    if (t == 2) { if (!d) { RET(16); return; } if (n < 16) { RET(0); return; } r = p(h, 12, b); str_to64("ddp", (u8*)b, d); RET(r ? 16 : 0); return; }        /* brush */
    r = p(h, n, d); if (!r) LE(GetLastError()); RET(r);
}
SYS(GetObjectW) { gob(c, 1); }
SYS(GetObjectA) { gob(c, 0); }
extern HMODULE r64_uni; HMODULE r64_shim(void);
static void *gdi32(const char *n)                               /* GDI32's; on Windows 9x, whose W functions only say that they are none, REXUNI's or REXSHIM's */
{
    void *p = 0; if (GetVersion() >> 31) { if (r64_uni) p = (void*)GetProcAddress(r64_uni, n); if (!p && r64_shim()) p = (void*)GetProcAddress(r64_shim(), n); }
    return p ? p : (void*)GetProcAddress(LoadLibraryA("GDI32.DLL"), n);
}
/* GetOutlineTextMetrics: the same up to its end, where four pointers stand (offsets from its beginning), and the names behind them.  How a too
 * small buffer is met is left to the Windows below: it gets the size which the 32-bit structure would have. */
static void otm(CPU *c, int wide)
{
    UINT (WINAPI *p)(HANDLE, UINT, void*); u32 P = wide ? sizeof(OUTLINETEXTMETRICW) - 16 : sizeof(OUTLINETEXTMETRICA) - 16, Q = (P + 7) & ~7u, D = Q + 32 - (P + 16), i;
    u32 n = (u32)ARG(c, 1), all, r, m; u8 *d = PA(u8, 2), *b; HANDLE h = (HANDLE)A32(0);
    p = gdi32(wide ? "GetOutlineTextMetricsW" : "GetOutlineTextMetricsA");
    if (!p) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    all = p(h, 0, 0); if (!all) { LE(GetLastError()); RET(0); return; } if (!d) { RET(all + D); return; }
    m = n <= P ? n : n < Q + 32 ? P : n - D; if (m > all) m = all; b = xalloc(all + 16); xset(b, 0, all + 16); r = p(h, m, b); if (!r) LE(GetLastError());
    if (r) {
        if (*(u32*)b) *(u32*)b += D; xcpy(d, b, n < P ? n : P);
        if (n > P) { xset(d + P, 0, (n < Q + 32 ? n : Q + 32) - P); for (i = 0; i < 4 && Q + 8 * i + 8 <= n; i++) { u32 v = *(u32*)(b + P + 4 * i); *(u64*)(d + Q + 8 * i) = v ? v + D : 0; } if (m > P + 16) xcpy(d + Q + 32, b + P + 16, m - P - 16); }
    }
    xfree(b); RET(r > 1 ? r + D : r);
}
SYS(GetOutlineTextMetricsW) { otm(c, 1); }
SYS(GetOutlineTextMetricsA) { otm(c, 0); }
/* ScriptGetProperties: gives a table of pointers that belongs to USP10 */
SYS(ScriptGetProperties)
{
    static HRESULT (WINAPI *p)(void***, int*); static u64 *t; static int n; void **s = 0; int k = 0, i; HRESULT r;
    if (!p) { HMODULE g = LoadLibraryA("USP10.DLL"); p = g ? (void*)GetProcAddress(g, "ScriptGetProperties") : 0; if (!p) p = u32f("ScriptGetProperties"); if (!p) { RETS(0x80004001u); return; } }
    r = p(&s, &k);
    if (r >= 0 && !t && s) { u64 *m = xalloc(8 * k + 8); for (i = 0; i < k; i++) m[i] = (u32)s[i]; m[k] = 0; n = k; t = m; }
    if (r >= 0) { if (A32(0)) *PA(u64, 0) = (u32)t; if (A32(1)) *PA(int, 1) = n; } RETS(r);
}
/* PolyTextOut: an array of structures with two pointers in each */
static void ptxt(CPU *c, int wide)
{
    BOOL (WINAPI *p)(HANDLE, void*, int); int i, n = (int)ARG(c, 2); u8 *s = PA(u8, 1); u32 *b, *o; BOOL r;
    p = gdi32(wide ? "PolyTextOutW" : "PolyTextOutA"); if (!p || n < 0 || n > 0x100000) { LE(p ? ERROR_INVALID_PARAMETER : ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    o = b = xalloc(40 * n + 4); for (i = 0; i < n; i++, s += 56, o += 10) { xcpy(o, s, 12); o[3] = h32(*(u64*)(s + 16)); xcpy(o + 4, s + 24, 20); o[9] = h32(*(u64*)(s + 48)); }
    r = p((HANDLE)A32(0), b, n); if (!r) LE(GetLastError()); xfree(b); RET(r);
}
SYS(PolyTextOutW) { ptxt(c, 1); }
SYS(PolyTextOutA) { ptxt(c, 0); }
/* SystemParametersInfo: Windows' own answer; what it refuses because it is newer (larger NONCLIENTMETRICS, animations, ClearType ...) RetroExtender's
 * function answers.  Measured on XP: with the size of Vista's NONCLIENTMETRICS it says 0, and Firefox drew its dialogs in Times. */
static void spi(CPU *c, int wide)
{
    static BOOL (WINAPI *own[2])(UINT, UINT, void*, UINT), (WINAPI *rex[2])(UINT, UINT, void*, UINT); const char *n = wide ? "SystemParametersInfoW" : "SystemParametersInfoA";
    UINT a = A32(0), p = A32(1), f = A32(3); void *v = (void*)A32(2); struct { u32 z, fl; void *s; } hc; u8 *d = v; BOOL r;
    if (!rex[wide]) { own[wide] = own_proc(us(), n); rex[wide] = u32f(n); if (!own[wide]) own[wide] = rex[wide]; }
    if (a == 0x3E || a == 0x3F) { trace("%s(%x): serial keys are not handed on", n, a); LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }      /* (seven pointers in it) */
    if ((a == 0x42 || a == 0x43) && d) { hc.z = 12; hc.fl = a == 0x43 ? *(u32*)(d + 4) : 0; hc.s = a == 0x43 ? (void*)h32(*(u64*)(d + 8)) : 0; v = &hc; if (p) p = 12; }
    SetLastError(0); r = own[wide](a, p, v, f); if (!r && rex[wide] != own[wide]) r = rex[wide](a, p, v, f);
    if (r && a == 0x42 && d) { *(u32*)(d + 4) = hc.fl; *(u64*)(d + 8) = g64s((u32)hc.s); }
    if (!r) LE(GetLastError()); RET(r);
}
SYS(SystemParametersInfoW) { spi(c, 1); }
SYS(SystemParametersInfoA) { spi(c, 0); }
/* LoadStringW with no room asks for the text in the resource itself: its address goes where the buffer would be, with 8 bytes here */
SYS(LoadStringW)
{
    static API a = { "LoadStringW", "mlpl" }; u32 id = A32(1), k; HMODULE m; HRSRC r; WCHAR *p; u64 *o = PA(u64, 2); if ((int)ARG(c, 3) || !o) { usr(c, &a); return; }
    *o = 0; m = (HMODULE)mod_h32(ARG(c, 0)); r = FindResourceA(m, (LPCSTR)(((id >> 4) & 0xfff) + 1), (LPCSTR)6); p = r ? (WCHAR*)LockResource(LoadResource(m, r)) : 0; if (!p) { LE(ERROR_RESOURCE_NAME_NOT_FOUND); RET(0); return; }
    for (k = id & 15; k; k--) p += *p + 1; if (*p) *o = g64((u32)(p + 1)); RET(*p);
}
/* pictures whose bits are memory of the program: the kernel gives it and takes it back, NTDLL is not asked (r64drv.c) */
static void gdi(CPU *c, API *a) { if (!a->dll) { int i; for (i = 0; r64_dlls[i]; i++) if (!xicmp(r64_dlls[i], "GDI32.DLL")) break; a->dll = i; } generic(c, a); }
static void bits_gone(HANDLE h) { DIBSECTION d; if (r64_direct && h && GetObjectType(h) == OBJ_BITMAP && GetObjectA(h, sizeof d, &d) == sizeof d) drv_gone((u32)d.dsBm.bmBits); }
SYS(DeleteObject) { static API a = { "DeleteObject", "l" }; bits_gone((HANDLE)A32(0)); gdi(c, &a); }
SYS(CreateDIBSection) { static API a = { "CreateDIBSection", "lplHll" }; gdi(c, &a); bits_gone((HANDLE)(u32)c->r[RAX]); }
SYS(CommandLineToArgvW)                                         /* an array of 64-bit pointers, then the strings: one block of LocalFree */
{
    const WCHAR *s = PA(WCHAR, 0); int *cnt = PA(int, 1); u32 n = 0, len; u64 *v; WCHAR *o; int q = 0, bs, first = 1; if (!*s) s = r64_main->path;
    len = wlen(s); v = LocalAlloc(LMEM_FIXED, (len / 2 + 3) * 8 + (len + 2) * 4); if (!v) { LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; } o = (WCHAR*)(v + len / 2 + 3);
    while (*s) {
        if (!first) while (*s == ' ' || *s == '\t') s++;
        if (!*s) break; v[n++] = (u32)o; q = 0;
        if (first) { first = 0; if (*s == '"') { for (s++; *s && *s != '"'; ) *o++ = *s++; if (*s) s++; } else while (*s && *s != ' ' && *s != '\t') *o++ = *s++; *o++ = 0; continue; }
        for (; *s && (q || (*s != ' ' && *s != '\t')); ) {
            for (bs = 0; *s == '\\'; s++) bs++;
            if (*s == '"') { while (bs >= 2) { *o++ = '\\'; bs -= 2; } if (bs) { *o++ = '"'; s++; } else { if (q && s[1] == '"') { *o++ = '"'; s++; } q = !q; s++; } }
            else { while (bs--) *o++ = '\\'; if (*s && (q || (*s != ' ' && *s != '\t'))) *o++ = *s++; }
        }
        *o++ = 0;
    }
    v[n] = 0; *cnt = n; RET((u32)v);
}

/* SHGetKnownFolderPath (the id, flags, user, room for 520 letters): Windows' or RetroExtender's own allocates the text in the 32-bit heap, SHELL32 of ours gives a copy */
SYS(RexKnownFolder)
{
    HMODULE h; HRESULT (WINAPI *f)(void*, u32, HANDLE, WCHAR**) = 0; void (WINAPI *fr)(void*); WCHAR *w = 0; HRESULT r; char k[MAX_PATH]; int i;
    for (i = 0; i < 2 && !f; i++) { if (i) fmt(k, MAX_PATH, "%sREXSHIM.DLL", r64_rex); else lstrcpyA(k, "SHELL32.DLL"); if ((h = LoadLibraryA(k)) != 0) f = (void*)GetProcAddress(h, "SHGetKnownFolderPath"); }
    if (!f) { RETS(0x80004001u); return; } r = f(PA(void, 0), (u32)ARG(c, 1), (HANDLE)A32(2), &w); if (r >= 0 && w) { u32 n = wlen(w); if (n >= 520) r = 0x8007007Au; else xcpy(PA(void, 3), w, 2 * n + 2); }
    if (w && (h = LoadLibraryA("OLE32.DLL")) != 0 && (fr = (void*)GetProcAddress(h, "CoTaskMemFree")) != 0) fr(w); RETS(r);
}
