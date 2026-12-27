/*
 * dinput.c - RetroExtender DirectX: DirectInput 1 to 8, keyboard, mouse, joysticks
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Where the input comes from: hooks on the thread of the program's window see
 * every key and mouse message when the program takes it from its queue - with
 * scan code, extended bit and time, so that no short press is missed and the
 * order is right.  A program that does not look at its messages, or that wants
 * input in the background, is served by asking for the keys one by one; that
 * is slow on Windows NT 3.x (every GetAsyncKeyState is a call to another
 * process), so it is done only then, and at most every 10 ms.  What was found
 * out by asking is not taken again from the message that comes later (pend[]).
 * A program that waits for an event of ours gets a thread that looks for it.
 *
 * GetDeviceState shows a key that was pressed as down for 50 ms from the first
 * look on, also when it has been let go before: at a few pictures a second (no
 * graphics card draws for us) a short press fell between two looks, or between
 * two for the same picture, and was lost.
 *
 * Mouse movement is the way of the pointer.  With exclusive access the pointer
 * is hidden and put back to the middle after every look, so that it never
 * meets the edge of the screen, and the window gets no mouse messages, as with
 * the real thing.
 *
 * Joysticks and gamepads are those of the multimedia system (WINMM): up to six
 * axes, a hat, 32 buttons, with range, dead zone and saturation as DirectInput
 * has them.  They are read when the program looks, and by the thread for those
 * that wait for an event.
 *
 * One object serves the ANSI and the wide interface and all versions up to 7;
 * version 8's differs from the ninth method on.  Not there, and said so: force
 * feedback, action maps.  The wheel exists where Windows has it (not on NT 3.x
 * and 95).
 */
#define DIRECTINPUT_VERSION 0x0800
#include "rexdx.h"
#include <stddef.h>
#include <objbase.h>
#include <mmsystem.h>
#include <dinput.h>
#include "rexlegacy.h"

typedef struct DIO DIO;
typedef struct DID DID;
typedef struct { const void *vt; void *o; int w; } FACE;             /* w: the wide version */
struct DIO { FACE f[2]; long ref, held; int v8; DWORD ver; };         /* held: devices made by it, which it does not count aloud */
#define NOBJ 256
struct DID {
    FACE f[2]; long ref; DIO *di; DID *next; int mouse; HWND w; DWORD tid, coop;
    int acq, lost, hidden; HHOOK hk, hw; HANDLE ev; DWORD when[NOBJ], scan, gain;      /* hw: the hook for the wheel; when: a message has told of the key */
    DWORD ask[NOBJ], told, looked; int asks; RECT clip; POINT home; BYTE pend[NOBJ];                          /* ask: which of two keys is it? told: time of the newest event; pend: changes seen before their messages came */
    int fmt; DWORD size; int ofs[NOBJ]; DWORD app[NOBJ], pov[8]; int npov, absax; /* the data format: where each object goes, -1 nowhere */
    BYTE down[NOBJ], held[NOBJ]; DWORD tap[NOBJ], seen[NOBJ]; LONG ax[3], sum[3]; POINT at;                  /* ax: since the last look; sum: since Acquire */
    DIDEVICEOBJECTDATA *q; DWORD qn, qat, qc; int over;
    struct JOY *joy;                                                /* a joystick (then mouse is 0) */
};
/* axes in WINMM's order: X Y Z R U V, for DirectInput X Y Z, rotation about Z, two sliders */
#define JAX 6
#define JBTN 32
#define JPOV (JAX + JBTN)                                           /* objects: axes, buttons, the hat */
typedef struct JOY { int id, axes, btns, hat; LONG lo[JAX], hi[JAX], rlo[JAX], rhi[JAX], v[JAX]; DWORD dead[JAX], sat[JAX], pov, ids, last; char name[40]; } JOY;
#define AXIS(d, o) ((d)->joy ? (o) < JAX : (d)->mouse && (o) < MOUSE_BTN)
static CRITICAL_SECTION g_cs; static LONG g_csi; static DID *g_devs; static DWORD g_seq; static HANDLE g_thr;
static void in(void) { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
static HRESULT out(HRESULT h) { LeaveCriticalSection(&g_cs); return h; }
static int eq(const GUID *a, const GUID *b) { return !memcmp(a, b, 16); }

/* ---- the objects of the two devices --------------------------------------------- */
#define MOUSE_BTN 3                                                 /* objects of the mouse: x y z, then the buttons */
static int nobj(DID *d) { return d->joy ? JPOV + 1 : d->mouse ? MOUSE_BTN + 3 : NOBJ; }
static BYTE g_vk[NOBJ], g_two[NOBJ];                                /* the virtual key of a DIK_ code, 0: not asked for; the other key with the same one */
#define PAD(o) ((o) == DIK_NUMPADENTER || ((o) >= DIK_NUMPAD7 && (o) <= DIK_DECIMAL) || (o) == DIK_RSHIFT || (o) == DIK_RCONTROL || (o) == DIK_RMENU)      /* the second of the two */
static void keymap(void)
{
    static const BYTE t[][2] = { { DIK_LCONTROL, 0xA2 }, { DIK_RCONTROL, 0xA3 }, { DIK_LSHIFT, 0xA0 }, { DIK_RSHIFT, 0xA1 }, { DIK_LMENU, 0xA4 }, { DIK_RMENU, 0xA5 }, { DIK_DIVIDE, VK_DIVIDE }, { DIK_SYSRQ, VK_SNAPSHOT }, { DIK_PAUSE, VK_PAUSE },
        { DIK_HOME, VK_HOME }, { DIK_UP, VK_UP }, { DIK_PRIOR, VK_PRIOR }, { DIK_LEFT, VK_LEFT }, { DIK_RIGHT, VK_RIGHT }, { DIK_END, VK_END }, { DIK_DOWN, VK_DOWN }, { DIK_NEXT, VK_NEXT }, { DIK_INSERT, VK_INSERT }, { DIK_DELETE, VK_DELETE },
        { DIK_LWIN, 0x5B }, { DIK_RWIN, 0x5C }, { DIK_APPS, 0x5D }, { DIK_NUMPAD7, VK_NUMPAD7 }, { DIK_NUMPAD8, VK_NUMPAD8 }, { DIK_NUMPAD9, VK_NUMPAD9 }, { DIK_NUMPAD4, VK_NUMPAD4 }, { DIK_NUMPAD5, VK_NUMPAD5 }, { DIK_NUMPAD6, VK_NUMPAD6 },
        { DIK_NUMPAD1, VK_NUMPAD1 }, { DIK_NUMPAD2, VK_NUMPAD2 }, { DIK_NUMPAD3, VK_NUMPAD3 }, { DIK_NUMPAD0, VK_NUMPAD0 }, { DIK_DECIMAL, VK_DECIMAL }, { DIK_NUMLOCK, VK_NUMLOCK }, { DIK_SCROLL, VK_SCROLL }, { DIK_MULTIPLY, VK_MULTIPLY } };
    /* Enter, and the keys of the number pad while Num Lock is off */
    static const BYTE two[][2] = { { DIK_RETURN, DIK_NUMPADENTER }, { DIK_HOME, DIK_NUMPAD7 }, { DIK_UP, DIK_NUMPAD8 }, { DIK_PRIOR, DIK_NUMPAD9 }, { DIK_LEFT, DIK_NUMPAD4 }, { DIK_RIGHT, DIK_NUMPAD6 }, { DIK_END, DIK_NUMPAD1 }, { DIK_DOWN, DIK_NUMPAD2 }, { DIK_NEXT, DIK_NUMPAD3 }, { DIK_INSERT, DIK_NUMPAD0 }, { DIK_DELETE, DIK_DECIMAL },
        { DIK_LSHIFT, DIK_RSHIFT }, { DIK_LCONTROL, DIK_RCONTROL }, { DIK_LMENU, DIK_RMENU } };
    int i, w9x = (GetVersion() & 0x80000000UL) != 0;
    if (g_vk[DIK_ESCAPE]) return;
    for (i = 1; i <= DIK_F12; i++) g_vk[i] = (BYTE)MapVirtualKeyA((UINT)i, 1);
    for (i = 0; i < sizeof t / sizeof t[0]; i++) g_vk[t[i][0]] = t[i][1];
    for (i = 0; i < (w9x ? 14 : 11); i++) { g_two[two[i][0]] = two[i][1]; g_two[two[i][1]] = two[i][0]; }
    if (w9x) for (i = 11; i < 14; i++) { g_vk[two[i][0]] = (BYTE)(VK_SHIFT + i - 11); g_vk[two[i][1]] = 0; }      /* Windows 9x has no VK_LSHIFT and the like */
}
static int wheel(void) { return GetSystemMetrics(75 /* SM_MOUSEWHEELPRESENT */) != 0; }
static int there(DID *d, int o) { return d->joy ? (o < JAX ? d->joy->axes >> o & 1 : o < JPOV ? o - JAX < d->joy->btns : d->joy->hat) : d->mouse ? o < nobj(d) && (o != 2 || wheel()) : (keymap(), g_vk[o] != 0 || g_two[o]); }
static DWORD otype(DID *d, int o)
{
    if (d->joy) return o < JAX ? DIDFT_ABSAXIS | DIDFT_MAKEINSTANCE(o) : o < JPOV ? DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(o - JAX) : DIDFT_POV | DIDFT_MAKEINSTANCE(0);
    return (d->mouse && o < MOUSE_BTN ? DIDFT_RELAXIS : DIDFT_PSHBUTTON) | DIDFT_MAKEINSTANCE(o);
}
static const GUID *oguid(DID *d, int o)
{
    static const GUID *const j[JAX] = { &GUID_XAxis, &GUID_YAxis, &GUID_ZAxis, &GUID_RzAxis, &GUID_Slider, &GUID_Slider };
    if (d->joy) return o < JAX ? j[o] : o < JPOV ? &GUID_Button : &GUID_POV;
    return !d->mouse ? &GUID_Key : o == 0 ? &GUID_XAxis : o == 1 ? &GUID_YAxis : o == 2 ? &GUID_ZAxis : &GUID_Button;
}
/* where the object is when no data format was set */
static DWORD ofs0(DID *d, int o) { return (DWORD)(d->joy ? (o < JAX ? o * 4 : o < JPOV ? 28 + o - JAX : 24) : d->mouse ? (o < MOUSE_BTN ? o * 4 : 12 + o - MOUSE_BTN) : o); }
static void oname(DID *d, int o, char *s)
{
    static const char *const ax[3] = { "X-axis", "Y-axis", "Wheel" }, *const jx[JAX] = { "X Axis", "Y Axis", "Z Axis", "Z Rotation", "Slider 1", "Slider 2" };
    if (d->joy) { if (o < JAX) lstrcpyA(s, jx[o]); else if (o < JPOV) wsprintfA(s, "Button %d", o - JAX); else lstrcpyA(s, "Hat Switch"); return; }
    if (d->mouse) { if (o < MOUSE_BTN) lstrcpyA(s, ax[o]); else wsprintfA(s, "Button %d", o - MOUSE_BTN); return; }
    if (GetKeyNameTextA((LONG)(((DWORD)(o & 0x7F) << 16) | (o & 0x80 && o != DIK_PAUSE ? 0x1000000UL : o == DIK_NUMLOCK ? 0x1000000UL : 0)), s, 64) <= 0) wsprintfA(s, "Key %d", o);
}

/* ---- what happens on the devices -------------------------------------------------- */
static void put(DID *d, int o, DWORD v, DWORD t, DWORD seq)          /* into the buffer */
{
    DIDEVICEOBJECTDATA *e;
    d->told = t;
    if (!d->qn || d->ofs[o] < 0) return;
    if (d->qc == d->qn) { d->over = 1; return; }
    e = &d->q[(d->qat + d->qc++) % d->qn]; e->dwOfs = (DWORD)d->ofs[o]; e->dwData = v; e->dwTimeStamp = t; e->dwSequence = seq; e->uAppData = d->app[o];
}
static void key(DID *d, int o, int on, DWORD t)
{
    if (o <= 0 || o >= NOBJ || d->down[o] == (on ? 0x80 : 0)) return;
    d->down[o] = (BYTE)(on ? 0x80 : 0); put(d, o, d->down[o], t, ++g_seq);
    if (on && !d->joy) { d->tap[o] = t | 1; d->seen[o] = 0; }       /* (a stick is asked when the program wants to know) */
    if (d->ev) SetEvent(d->ev);
}
static int async(DID *d, int vk, int o, int *tap)                    /* tap: pressed and let go between two looks, and no message has told of it */
{
    int s = GetAsyncKeyState(vk); *tap = !(s & 0x8000) && (s & 1) && !d->down[o] && (LONG)(d->when[o] - d->scan) <= 0; return (s & 0x8000) != 0;
}
/* Windows NT 3.1 tells the state of a key only to the thread whose window is in
 * front, and 0 to every other one (read in WINSRV: 76728956; NT 3.51 tells it
 * to all threads of that process).  Such a thread must not take the 0 for "let go". */
static int blind(void)
{
    static int old = -1; if (old < 0) { DWORD v = GetVersion(); old = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 51; }
    return old && GetWindowThreadProcessId(GetForegroundWindow(), NULL) != GetCurrentThreadId();
}
static int down_now(int vk) { return vk && (GetAsyncKeyState(vk) & 0x8000) != 0; }
static void keys_ask(DID *d, int quiet)                             /* every key, one by one */
{
    int o, p, on, tap; DWORD t = GetTickCount();
    if (blind()) { if (quiet) { memset(d->down, 0, sizeof d->down); memset(d->held, 0, sizeof d->held); memset(d->pend, 0, sizeof d->pend); } return; }
    keymap();
    for (o = 1; o < NOBJ; o++) if (g_vk[o]) {
        on = async(d, g_vk[o], o, &tap); p = g_two[o];
        if (quiet) { d->down[o] = d->pend[o] = 0; d->held[o] = (BYTE)on; d->ask[o] = 0; continue; }
        if (d->held[o]) { if (!on) d->held[o] = 0; continue; }       /* was down before Acquire: does not count until it is let go */
        if (PAD(o)) { if (!on && d->down[o] && (o == DIK_NUMPAD5 ? down_now(VK_CLEAR) : p && !d->down[p] && down_now(g_vk[p]))) on = 1; }     /* Num Lock is off */
        else if (p && !d->down[o]) {
            /* Two keys, one virtual key: which of them it was only the message says.  A program that takes its messages hears of it there; one that does not gets the first of the two, a little later. */
            if (d->down[p]) { if (!on && !down_now(g_vk[p])) { key(d, p, 0, t); if (d->hk) d->pend[p]++; } continue; }
            if (d->hk) {
                if ((on || tap) && !d->ask[o]) { d->ask[o] = t | 1; d->asks = 0; }
                if (!d->ask[o] || (LONG)(t - d->ask[o]) < (d->asks++ < 3 ? 500 : 60)) continue;       /* (a slow program looks twice before it takes its messages) */
                tap = !on; d->ask[o] = 0;
            }
        }
        if (tap) { key(d, o, 1, t); if (d->hk) d->pend[o]++; }
        if (d->down[o] != (on ? 0x80 : 0)) { key(d, o, on, t); if (d->hk) d->pend[o]++; }
    }
    d->scan = t;
}
/* Where the pointer stays while the mouse is used exclusively: in the program's
 * window, so that a click never reaches (and starts) anything else. */
static void cage(DID *d, RECT *r)
{
    RECT s; POINT p; p.x = p.y = 0;
    SetRect(&s, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    if (d->w && !IsIconic(d->w) && GetClientRect(d->w, r) && ClientToScreen(d->w, &p)) { OffsetRect(r, p.x, p.y); if (IntersectRect(r, r, &s) && r->right - r->left > 7 && r->bottom - r->top > 7) return; }
    *r = s;
}
static void mouse_look(DID *d, int quiet)
{
    POINT p; int k, on, tap, moved = 0, swap = GetSystemMetrics(SM_SWAPBUTTON); DWORD t = GetTickCount(), seq; LONG v; static const int vk[3] = { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON };
    if (!GetCursorPos(&p)) return;
    seq = ++g_seq;
    for (k = 0; k < 2; k++) {
        v = k ? p.y - d->at.y : p.x - d->at.x; if (!v || quiet) continue;
        d->ax[k] += v; d->sum[k] += v; put(d, k, (DWORD)(d->absax ? d->sum[k] : v), t, seq); moved = 1;
    }
    d->at = p;
    if (d->coop & DISCL_EXCLUSIVE) {
        RECT r; POINT c; cage(d, &r); c.x = (r.left + r.right) / 2; c.y = (r.top + r.bottom) / 2;
        if ((c.x != p.x || c.y != p.y) && SetCursorPos(c.x, c.y)) d->at = c;
    }
    if (!blind()) for (k = 0; k < 3; k++) {
        int o = MOUSE_BTN + (swap && k < 2 ? 1 - k : k);
        on = async(d, vk[k], o, &tap);
        if (quiet) { d->down[o] = (BYTE)(on ? 0x80 : 0); continue; }
        if (tap) key(d, o, 1, t);
        key(d, o, on, t);
    }
    d->scan = t;
    if (moved && d->ev) SetEvent(d->ev);
}
/* the multimedia system's joystick; 0: it is not plugged in */
typedef MMRESULT (WINAPI *EX)(UINT, LPJOYINFOEX);
static EX joy_ex(void) { static EX ex; static int asked; if (!asked) { HMODULE m = GetModuleHandleA("WINMM.DLL"); ex = m ? (EX)GetProcAddress(m, "joyGetPosEx") : NULL; asked = 1; } return ex; }
static int joy_read(int id, JOYINFOEX *j)
{
    EX ex = joy_ex(); JOYINFO i;
    memset(j, 0, sizeof *j); j->dwSize = sizeof *j; j->dwFlags = JOY_RETURNALL | JOY_RETURNPOVCTS; j->dwPOV = 0xFFFF;
    if (ex && ex((UINT)id, j) == JOYERR_NOERROR) return 1;          /* (on NT 3.51 a driver may not know it) */
    if (joyGetPos((UINT)id, &i) != JOYERR_NOERROR) return 0;        /* Windows NT 3.x: three axes, four buttons */
    j->dwXpos = i.wXpos; j->dwYpos = i.wYpos; j->dwZpos = i.wZpos; j->dwButtons = i.wButtons; return 1;
}
static int joy_caps(int id, JOYCAPSA *c)
{
    DWORD v = GetVersion(); int old = !joy_ex() || (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3);
    memset(c, 0, sizeof *c);                                        /* Windows NT 3.x fills 72 bytes, and copies its stack for the rest (REXSHIM batch 124) */
    return joyGetDevCapsA((UINT)id, c, old ? offsetof(JOYCAPSA, wRmin) : sizeof *c) == JOYERR_NOERROR;
}
/* What the stick says, on the program's scale.  Both scales have a middle:
 * half of the end when they begin at 0, else the mean.  Each half goes from
 * the dead zone to the saturation (hundredths of a percent of that half). */
static LONG joy_mid(LONG a, LONG b) { double m = ((double)a + b) / 2; return a ? (LONG)(m < 0 ? m - 0.5 : m + 0.5) : b >> 1; }
static LONG joy_scale(const JOY *j, int k, LONG v)
{
    LONG lc = joy_mid(j->lo[k], j->hi[k]), pc = joy_mid(j->rlo[k], j->rhi[k]), end, a, b; int up = v > lc;
    end = (up ? j->hi[k] : j->lo[k]) - lc; v -= lc; a = MulDiv(end, (int)j->dead[k], 10000); b = MulDiv(end, (int)j->sat[k], 10000);
    if (up ? v <= a : v >= a) return pc;
    if (up ? v >= b : v <= b) return up ? j->rhi[k] : j->rlo[k];
    return up ? pc + MulDiv(v - a, j->rhi[k] - pc, b - a) : j->rlo[k] + MulDiv(v - b, pc - j->rlo[k], a - b);
}
static int joy_look(DID *d, int quiet)
{
    JOY *j = d->joy; JOYINFOEX i; DWORD t = GetTickCount(), seq, p; LONG v; int k, moved = 0;
    if (!quiet && t - j->last < 4) return 1;                        /* (reading a game port takes milliseconds) */
    if (!joy_read(j->id, &i)) return 0;
    j->last = t; seq = ++g_seq;
    for (k = 0; k < JAX; k++) if (j->axes >> k & 1) {
        v = joy_scale(j, k, (LONG)(&i.dwXpos)[k]); if (v == j->v[k]) continue;
        j->v[k] = v; if (!quiet) { put(d, k, (DWORD)v, t, seq); moved = 1; }
    }
    p = !j->hat || (i.dwPOV & 0xFFFF) == 0xFFFF ? 0xFFFFFFFFUL : i.dwPOV;
    if (p != j->pov) { j->pov = p; if (!quiet) { put(d, JPOV, p, t, seq); moved = 1; } }
    for (k = 0; k < j->btns; k++) { int on = (int)(i.dwButtons >> k & 1); if (quiet) d->down[JAX + k] = (BYTE)(on ? 0x80 : 0); else key(d, JAX + k, on, t); }
    if (moved && d->ev) SetEvent(d->ev);
    return 1;
}
static JOY *joy_new(int id)
{
    JOYCAPSA c; JOYINFOEX i; JOY *j; int k;
    if (!joy_caps(id, &c) || !joy_read(id, &i)) return NULL;
    j = (JOY *)rx_alloc(sizeof *j); if (!j) return NULL;
    j->id = id; j->btns = (int)(c.wNumButtons > JBTN ? JBTN : c.wNumButtons); j->hat = c.wCaps & JOYCAPS_HASPOV ? c.wCaps & JOYCAPS_POVCTS ? 2 : 1 : 0; j->pov = 0xFFFFFFFFUL; j->ids = MAKELONG(c.wMid, c.wPid);
    j->axes = 3 | (c.wCaps & JOYCAPS_HASZ || (!c.wCaps && !c.wNumAxes && c.wZmax > c.wZmin) ? 4 : 0) | (c.wCaps & JOYCAPS_HASR ? 8 : 0) | (c.wCaps & JOYCAPS_HASU ? 16 : 0) | (c.wCaps & JOYCAPS_HASV ? 32 : 0);
    j->lo[0] = (LONG)c.wXmin; j->hi[0] = (LONG)c.wXmax; j->lo[1] = (LONG)c.wYmin; j->hi[1] = (LONG)c.wYmax; j->lo[2] = (LONG)c.wZmin; j->hi[2] = (LONG)c.wZmax;
    j->lo[3] = (LONG)c.wRmin; j->hi[3] = (LONG)c.wRmax; j->lo[4] = (LONG)c.wUmin; j->hi[4] = (LONG)c.wUmax; j->lo[5] = (LONG)c.wVmin; j->hi[5] = (LONG)c.wVmax;
    for (k = 0; k < JAX; k++) { j->rhi[k] = 65535; j->sat[k] = 10000; }
    c.szPname[31] = 0; lstrcpyA(j->name, c.szPname[0] ? c.szPname : "Joystick");
    return j;
}
static LRESULT CALLBACK kb_hook(int code, WPARAM wp, LPARAM lp)
{
    DID *d; HHOOK h = NULL;
    in();
    for (d = g_devs; d; d = d->next) if (!d->mouse && d->hk && d->tid == GetCurrentThreadId()) {
        h = d->hk;
        if (code == HC_ACTION && d->acq) {
            int o = (int)((lp >> 16) & 0x7F), x = (int)((lp >> 24) & 1);
            if (o == 0x45) o = x ? DIK_NUMLOCK : DIK_PAUSE; else if (x && o != DIK_RSHIFT) o |= 0x80;     /* (Windows marks Num Lock as extended, not Pause) */
            if ((lp & 0xC0000000L) != 0x40000000L) {                 /* (that would be a repetition) */
                /* On NT 3.1 GetMessageTime says here when the message before this one was sent (measured there; the later NT 3.x are taken to be the same). */
                DWORD now = GetTickCount(), v = GetVersion(), t = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 ? now : (DWORD)GetMessageTime();
                if ((LONG)(t - d->told) < 0) t = now;
                d->when[o] = now; d->ask[PAD(o) && g_two[o] ? g_two[o] : o] = 0;
                if (d->pend[o]) d->pend[o]--; else key(d, o, !(lp & 0x80000000L), t);
            }
        }
    }
    out(0);
    return CallNextHookEx(h, code, wp, lp);
}
static LRESULT CALLBACK ms_hook(int code, WPARAM wp, LPARAM lp)
{
    DID *d; HHOOK h = NULL; int eat = 0;
    in();
    for (d = g_devs; d; d = d->next) if (d->mouse && d->hk && d->tid == GetCurrentThreadId()) { h = d->hk; if (code == HC_ACTION && d->acq) { mouse_look(d, 0); if ((d->coop & DISCL_EXCLUSIVE) && wp != 0x020A) eat = 1; } }
    out(0);
    return eat ? 1 : CallNextHookEx(h, code, wp, lp);
}
static LRESULT CALLBACK wh_hook(int code, WPARAM wp, LPARAM lp)       /* WM_MOUSEWHEEL: only the message itself has the distance */
{
    DID *d; HHOOK h = NULL; MSG *m = (MSG *)lp;
    in();
    for (d = g_devs; d; d = d->next) if (d->hw && d->tid == GetCurrentThreadId()) {
        h = d->hw;
        if (code == HC_ACTION && wp == PM_REMOVE && d->acq && m->message == 0x020A) { LONG v = (short)HIWORD(m->wParam); d->ax[2] += v; d->sum[2] += v; put(d, 2, (DWORD)(d->absax ? d->sum[2] : v), m->time, ++g_seq); if (d->ev) SetEvent(d->ev); }
    }
    out(0);
    return CallNextHookEx(h, code, wp, lp);
}
/* for programs that wait for the event instead of looking at their messages */
static HWND toplevel(HWND w) { HWND p; while (w && (GetWindowLongA(w, GWL_STYLE) & WS_CHILD) && (p = GetParent(w)) != NULL) w = p; return w; }
static DWORD WINAPI watcher(LPVOID p)
{
    DID *d; int n, look; DWORD t, last = 0; (void)p;
    for (;;) {
        Sleep(10); in(); n = 0; t = GetTickCount(); look = blind();
        for (d = g_devs; d; d = d->next) if (d->acq && d->ev) {
            n++;
            if ((d->coop & DISCL_FOREGROUND) && GetForegroundWindow() != toplevel(d->w)) continue;
            if (d->joy) joy_look(d, 0); else if (d->mouse) mouse_look(d, 0); else if (!look && t - d->scan >= 30) keys_ask(d, 0);
            if (look && !d->joy && t - last >= 50) SetEvent(d->ev);  /* only the program's own thread can see the keys: let it look */
        }
        if (t - last >= 50) last = t;
        if (!n) { CloseHandle(g_thr); g_thr = NULL; out(0); return 0; }
        out(0);
    }
}
static void let_go(DID *d)
{
    if (!d->acq) return;
    d->acq = 0;
    if (d->hk) { UnhookWindowsHookEx(d->hk); d->hk = NULL; }
    if (d->hw) { UnhookWindowsHookEx(d->hw); d->hw = NULL; }
    if (d->hidden) { ClipCursor(&d->clip); SetCursorPos(d->home.x, d->home.y); ShowCursor(TRUE); d->hidden = 0; }
}
/* DI_OK: the device is ours and what it knows is fresh */
static HRESULT look(DID *d)
{
    if (!d->acq) { if (d->lost) { if (d->lost == 1) d->lost = 0; return DIERR_INPUTLOST; } return DIERR_NOTACQUIRED; }      /* (2: pulled out, until Acquire has been tried) */
    if ((d->coop & DISCL_FOREGROUND) && GetForegroundWindow() != toplevel(d->w)) { let_go(d); return DIERR_INPUTLOST; }
    if (d->joy) { if (!joy_look(d, 0)) { let_go(d); d->lost = 2; return DIERR_INPUTLOST; } }
    else if (d->mouse) mouse_look(d, 0);
    else if (GetTickCount() - d->scan >= 10) {
        int own = d->hk && d->tid == GetCurrentThreadId(), wait = own && ((GetQueueStatus(QS_KEY) >> 16) & QS_KEY);
        if (own && !wait) memset(d->pend, 0, sizeof d->pend);        /* every message has been taken */
        if (!d->hk || wait || (!(d->coop & DISCL_FOREGROUND) && GetForegroundWindow() != toplevel(d->w))) keys_ask(d, 0);
    }
    return DI_OK;
}

/* GUID_Joystick is the first one; the last byte counts */
static GUID joyguid(int id) { GUID g = GUID_Joystick; g.Data4[7] = (BYTE)id; return g; }
static int joyid(const GUID *g) { GUID a = *g; int id = a.Data4[7]; a.Data4[7] = 0; return eq(&a, &GUID_Joystick) && id < (int)joyGetNumDevs() ? id : -1; }
static int isdev(const GUID *g) { return eq(g, &GUID_SysKeyboard) || eq(g, &GUID_SysKeyboardEm) || eq(g, &GUID_SysKeyboardEm2) ? 0 : eq(g, &GUID_SysMouse) || eq(g, &GUID_SysMouseEm) || eq(g, &GUID_SysMouseEm2) ? 1 : joyid(g) >= 0 ? 2 : -1; }

/* ---- devices --------------------------------------------------------------------- */
#define DEV(f) ((DID *)((FACE *)(f))->o)
static HRESULT WINAPI v_QI(FACE *me, const GUID *g, void **o)
{
    static const GUID *const a[] = { &IID_IDirectInputDeviceA, &IID_IDirectInputDevice2A, &IID_IDirectInputDevice7A, &IID_IDirectInputDevice8A }, *const w[] = { &IID_IDirectInputDeviceW, &IID_IDirectInputDevice2W, &IID_IDirectInputDevice7W, &IID_IDirectInputDevice8W };
    DID *d = DEV(me); int k, wide = -1;
    if (!o || !g) return E_POINTER;
    *o = NULL;
    if (eq(g, &IID_IUnknown)) wide = 1;
    for (k = 0; k < 4; k++) if ((k == 3) == d->di->v8) { if (eq(g, a[k])) wide = 0; if (eq(g, w[k])) wide = 1; }
    if (wide < 0) return E_NOINTERFACE;
    rexl_add(&d->ref, 1); *o = &d->f[wide]; return DI_OK;
}
static ULONG WINAPI v_AddRef(FACE *me) { return (ULONG)rexl_add(&DEV(me)->ref, 1); }
static long di_let(DIO *di, long *c) { long n = rexl_add(c, -1); if (di->ref <= 0 && di->held <= 0) rx_free(di); return n; }
static ULONG WINAPI v_Release(FACE *me)
{
    DID *d = DEV(me), **pp; long n = rexl_add(&d->ref, -1);
    if (n > 0) return (ULONG)n;
    in(); let_go(d);
    for (pp = &g_devs; *pp; pp = &(*pp)->next) if (*pp == d) { *pp = d->next; break; }
    out(0); di_let(d->di, &d->di->held); rx_free(d->q); rx_free(d->joy); rx_free(d);
    return 0;
}
static DWORD devtype(DID *d, int mouse, int v8) { (void)d; if (mouse == 2) return v8 ? DI8DEVTYPE_JOYSTICK | (DI8DEVTYPEJOYSTICK_STANDARD << 8) : 4 | (2 << 8); return v8 ? (mouse ? DI8DEVTYPE_MOUSE | (DI8DEVTYPEMOUSE_TRADITIONAL << 8) : DI8DEVTYPE_KEYBOARD | (DI8DEVTYPEKEYBOARD_PCENH << 8)) : (mouse ? 2 | (2 << 8) : 3 | (4 << 8)); }
static HRESULT WINAPI v_GetCapabilities(FACE *me, DIDEVCAPS *c)
{
    DID *d = DEV(me); DWORD n; int o, b = 0;
    if (!c || ((n = c->dwSize) != sizeof(DIDEVCAPS) && n != sizeof(DIDEVCAPS_DX3))) return DIERR_INVALIDPARAM;
    memset(c, 0, n); c->dwSize = n; c->dwFlags = DIDC_ATTACHED | DIDC_EMULATED | (d->joy ? DIDC_POLLEDDEVICE : 0); c->dwDevType = devtype(d, d->joy ? 2 : d->mouse, d->di->v8);
    for (o = d->joy ? JAX : d->mouse ? MOUSE_BTN : 0; o < (d->joy ? JPOV : nobj(d)); o++) if (there(d, o)) b++;
    c->dwAxes = d->mouse ? 2 + wheel() : 0; c->dwButtons = b;
    if (d->joy) { for (o = 0; o < JAX; o++) c->dwAxes += there(d, o); c->dwPOVs = d->joy->hat != 0; }
    return DI_OK;
}
static void w_of(const char *a, WCHAR *w, int n) { if (!MultiByteToWideChar(CP_ACP, 0, a, -1, w, n)) w[0] = 0; }
static void odesc(DID *d, int o, int wide, void *p, DWORD n)         /* DIDEVICEOBJECTINSTANCEA / W of n bytes */
{
    DIDEVICEOBJECTINSTANCEA a; DIDEVICEOBJECTINSTANCEW *w;
    memset(&a, 0, sizeof a); a.guidType = *oguid(d, o); a.dwOfs = ofs0(d, o); if (d->fmt && d->ofs[o] >= 0) a.dwOfs = d->ofs[o]; a.dwType = otype(d, o); if (d->joy) a.dwFlags = DIDOI_POLLED | (o < JAX ? DIDOI_ASPECTPOSITION : 0); else if (d->mouse && o < MOUSE_BTN) a.dwFlags = DIDOI_ASPECTPOSITION; oname(d, o, a.tszName);
    if (!wide) { memcpy(p, &a, n); *(DWORD *)p = n; return; }
    w = (DIDEVICEOBJECTINSTANCEW *)p; memset(w, 0, n); memcpy(w, &a, offsetof(DIDEVICEOBJECTINSTANCEA, tszName)); w->dwSize = n; w_of(a.tszName, w->tszName, MAX_PATH);
}
static HRESULT WINAPI v_EnumObjects(FACE *me, LPDIENUMDEVICEOBJECTSCALLBACKA cb, void *c, DWORD fl)
{
    DID *d = DEV(me); int o, old = d->di->ver < 0x0500; union { DIDEVICEOBJECTINSTANCEA a; DIDEVICEOBJECTINSTANCEW w; } u;
    if (!cb || (fl & ~(DWORD)(0xFFFF | DIDFT_FFACTUATOR | DIDFT_FFEFFECTTRIGGER | DIDFT_OUTPUT | DIDFT_VENDORDEFINED | DIDFT_ALIAS | DIDFT_OPTIONAL))) return DIERR_INVALIDPARAM;
    for (o = 0; o < nobj(d); o++) {
        if (!there(d, o) || ((fl & 0xFF) && !(fl & 0xFF & otype(d, o))) || (fl & (DIDFT_FFACTUATOR | DIDFT_FFEFFECTTRIGGER | DIDFT_OUTPUT | DIDFT_VENDORDEFINED))) continue;
        odesc(d, o, me->w, &u, me->w ? (old ? sizeof(DIDEVICEOBJECTINSTANCE_DX3W) : sizeof u.w) : (old ? sizeof(DIDEVICEOBJECTINSTANCE_DX3A) : sizeof u.a));
        if (cb(&u.a, c) == DIENUM_STOP) break;
    }
    return DI_OK;
}
static int obj(DID *d, DWORD o, DWORD how)                           /* -1: none; -2: the device */
{
    int k;
    if (how == DIPH_DEVICE) return o ? -1 : -2;
    for (k = 0; k < nobj(d); k++) if (there(d, k) && (how == DIPH_BYOFFSET ? (d->fmt ? d->ofs[k] >= 0 && (DWORD)d->ofs[k] == o : ofs0(d, k) == o) : how == DIPH_BYID && o == otype(d, k))) return k;
    return -1;
}
#define PROP(g) ((DWORD)(ULONG)(g))                                 /* (small numbers in place of a GUID's address) */
static int phead(const DIPROPHEADER *h, DWORD n) { return h && h->dwHeaderSize == sizeof *h && h->dwSize == n; }
static HRESULT WINAPI v_GetProperty(FACE *me, const GUID *g, DIPROPHEADER *h)
{
    DID *d = DEV(me); DIPROPDWORD *v = (DIPROPDWORD *)h; int o; char s[MAX_PATH];
    if (!h || h->dwHeaderSize != sizeof *h) return DIERR_INVALIDPARAM;
    if (PROP(g) > 0xFFFF) return DIERR_UNSUPPORTED;
    if (h->dwHow == DIPH_BYOFFSET && !d->fmt) return DIERR_OBJECTNOTFOUND;
    if (h->dwHow == DIPH_BYUSAGE) return DIERR_UNSUPPORTED;
    o = obj(d, h->dwObj, h->dwHow); if (o == -1) return h->dwHow == DIPH_DEVICE ? DIERR_INVALIDPARAM : DIERR_OBJECTNOTFOUND;
    if (d->joy && PROP(g) != 1 && PROP(g) != 7 && PROP(g) != 22 && PROP(g) != 25) {
        JOY *j = d->joy; int k = o;
        if (PROP(g) >= 3 && PROP(g) <= 6 && k < 0) return DIERR_UNSUPPORTED;       /* of one object only */
        switch (PROP(g)) {
        case 2: if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM; v->dwData = DIPROPAXISMODE_ABS; return DI_OK;
        case 3: if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM; if (k >= JAX) return DIERR_UNSUPPORTED; v->dwData = 1; return DI_OK;
        case 4:
            if (!phead(h, sizeof(DIPROPRANGE))) return DIERR_INVALIDPARAM;
            if (k >= JAX && k != JPOV) return DIERR_UNSUPPORTED;
            ((DIPROPRANGE *)h)->lMin = k == JPOV ? 0 : j->rlo[k]; ((DIPROPRANGE *)h)->lMax = k == JPOV ? (j->hat > 1 ? 35900 : 27000) : j->rhi[k]; return DI_OK;
        case 5: case 6: if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM; if (k >= JAX) return DIERR_UNSUPPORTED; v->dwData = PROP(g) == 5 ? j->dead[k] : j->sat[k]; return DI_OK;
        case 13: case 14: if (!phead(h, sizeof(DIPROPSTRING))) return DIERR_INVALIDPARAM; w_of(j->name, ((DIPROPSTRING *)h)->wsz, MAX_PATH); return DI_OK;
        case 15: if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM; v->dwData = (DWORD)j->id; return DI_OK;                              /* DIPROP_JOYSTICKID */
        case 24: if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM; v->dwData = j->ids; return DI_OK;                                    /* DIPROP_VIDPID */
        }
        return DIERR_UNSUPPORTED;
    }
    switch (PROP(g)) {
    case 1: if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM; v->dwData = d->qn; return DI_OK;                                      /* DIPROP_BUFFERSIZE */
    case 2: if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM; if (!d->mouse) return DIERR_UNSUPPORTED; v->dwData = d->absax ? DIPROPAXISMODE_ABS : DIPROPAXISMODE_REL; return DI_OK;
    case 3: if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM; if (!d->mouse || o < 0 || o > 2) return DIERR_UNSUPPORTED; v->dwData = o == 2 ? 120 : 1; return DI_OK;     /* DIPROP_GRANULARITY */
    case 4: if (!phead(h, sizeof(DIPROPRANGE))) return DIERR_INVALIDPARAM; if (!d->mouse || o < 0 || o > 2) return DIERR_UNSUPPORTED; ((DIPROPRANGE *)h)->lMin = DIPROPRANGE_NOMIN; ((DIPROPRANGE *)h)->lMax = DIPROPRANGE_NOMAX; return DI_OK;
    case 7: if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM; v->dwData = d->gain; return DI_OK;                                    /* DIPROP_FFGAIN: every device has the number */
    case 11: if (!phead(h, sizeof(DIPROPCAL))) return DIERR_INVALIDPARAM; return DIERR_UNSUPPORTED;                                   /* DIPROP_CALIBRATION */
    case 20: if (d->mouse) return DIERR_UNSUPPORTED; if (!phead(h, sizeof(DIPROPSTRING)) || o < 0) return DIERR_INVALIDPARAM; oname(d, o, s); w_of(s, ((DIPROPSTRING *)h)->wsz, MAX_PATH); return DI_OK;        /* DIPROP_KEYNAME */
    case 22: if (!phead(h, sizeof(DIPROPPOINTER)) || o < 0) return DIERR_INVALIDPARAM; if (!d->di->v8) return DIERR_UNSUPPORTED; ((DIPROPPOINTER *)h)->uData = d->app[o]; return DI_OK;                         /* DIPROP_APPDATA */
    case 25: if (!d->di->v8) return DIERR_UNSUPPORTED; if (!phead(h, sizeof(DIPROPSTRING))) return DIERR_INVALIDPARAM; ((DIPROPSTRING *)h)->wsz[0] = 0; return DI_NOEFFECT;     /* DIPROP_USERNAME: nobody's */
    case 23: if (d->mouse) return DIERR_UNSUPPORTED; if (!phead(h, sizeof *v) || o < 0) return DIERR_INVALIDPARAM; v->dwData = o & 0x80 ? ((DWORD)(o & 0x7F) << 8) | 0xE0 : (DWORD)o; return DI_OK;            /* DIPROP_SCANCODE */
    }
    return DIERR_UNSUPPORTED;
}
static HRESULT WINAPI v_SetProperty(FACE *me, const GUID *g, const DIPROPHEADER *h)
{
    DID *d = DEV(me); const DIPROPDWORD *v = (const DIPROPDWORD *)h; DWORD n;
    if (!h || h->dwHeaderSize != sizeof *h) return DIERR_INVALIDPARAM;
    if (PROP(g) == 7) { if (!phead(h, sizeof *v) || v->dwData > 10000) return DIERR_INVALIDPARAM; d->gain = v->dwData; return DI_OK; }
    if (PROP(g) == 22) {
        int o;
        if (!d->di->v8) return DIERR_UNSUPPORTED;
        if (!phead(h, sizeof(DIPROPPOINTER)) || h->dwHow == DIPH_DEVICE) return DIERR_INVALIDPARAM;
        if (h->dwHow == DIPH_BYUSAGE) return DIERR_UNSUPPORTED;
        o = obj(d, h->dwObj, h->dwHow); if (o < 0) return DIERR_OBJECTNOTFOUND;
        in(); if (d->acq) return out(DIERR_ACQUIRED);
        d->app[o] = (DWORD)((const DIPROPPOINTER *)h)->uData; return out(DI_OK);
    }
    if (d->joy && PROP(g) >= 4 && PROP(g) <= 6) {                      /* range, dead zone, saturation: of one axis, or of all */
        JOY *j = d->joy; int o, k; LONG lo = 0, hi = 0;
        if (!phead(h, PROP(g) == 4 ? sizeof(DIPROPRANGE) : sizeof *v)) return DIERR_INVALIDPARAM;
        if (PROP(g) == 4) { lo = ((const DIPROPRANGE *)h)->lMin; hi = ((const DIPROPRANGE *)h)->lMax; if (lo > hi) return DIERR_INVALIDPARAM; } else if (v->dwData > 10000) return DIERR_INVALIDPARAM;
        if (h->dwHow == DIPH_BYUSAGE) return DIERR_UNSUPPORTED;
        o = obj(d, h->dwObj, h->dwHow); if (o == -1) return h->dwHow == DIPH_DEVICE ? DIERR_INVALIDPARAM : DIERR_OBJECTNOTFOUND;
        if (o >= JAX) return DIERR_UNSUPPORTED;
        in();
        for (k = 0; k < JAX; k++) if (o == -2 || k == o) { if (PROP(g) == 4) { j->rlo[k] = lo; j->rhi[k] = hi; } else if (PROP(g) == 5) j->dead[k] = v->dwData; else j->sat[k] = v->dwData; }
        joy_look(d, 1); return out(DI_OK);
    }
    if (PROP(g) != 1 && PROP(g) != 2) return PROP(g) == 3 || PROP(g) == 4 ? DIERR_READONLY : DIERR_UNSUPPORTED;
    if (!phead(h, sizeof *v)) return DIERR_INVALIDPARAM;
    if (h->dwHow != DIPH_DEVICE || h->dwObj) return PROP(g) == 1 ? DIERR_INVALIDPARAM : DIERR_UNSUPPORTED;
    in();
    if (d->acq) return out(DIERR_ACQUIRED);
    if (PROP(g) == 2) { if (d->joy) return out(v->dwData == DIPROPAXISMODE_ABS ? DI_OK : DIERR_UNSUPPORTED); if (!d->mouse) return out(DIERR_UNSUPPORTED); d->absax = v->dwData == DIPROPAXISMODE_ABS; return out(DI_OK); }
    n = v->dwData > 1024 ? 1024 : v->dwData; rx_free(d->q); d->q = NULL; d->qn = d->qc = d->qat = 0; d->over = 0;
    if (n) { d->q = (DIDEVICEOBJECTDATA *)rx_alloc(n * sizeof *d->q); if (!d->q) return out(DIERR_OUTOFMEMORY); d->qn = n; }
    return out(DI_OK);
}
static HRESULT WINAPI v_Acquire(FACE *me)
{
    DID *d = DEV(me);
    if (!d->fmt) return DIERR_INVALIDPARAM;
    in();
    if (d->acq) return out(DI_NOEFFECT);
    if ((d->coop & DISCL_FOREGROUND) && GetForegroundWindow() != toplevel(d->w)) return out(DIERR_OTHERAPPHASPRIO);
    memset(d->ax, 0, sizeof d->ax); memset(d->sum, 0, sizeof d->sum); memset(d->tap, 0, sizeof d->tap); d->lost = 0; d->acq = 1; d->scan = GetTickCount();      /* (the buffer keeps what is in it) */
    if (d->joy && !joy_look(d, 1)) { d->acq = d->lost = 0; return out(DIERR_UNPLUGGED); }
    d->tid = d->w && !d->joy ? GetWindowThreadProcessId(d->w, NULL) : 0;
    if (d->tid) d->hk = SetWindowsHookExA(d->mouse ? WH_MOUSE : WH_KEYBOARD, d->mouse ? ms_hook : kb_hook, rx_inst, d->tid);
    if (d->mouse) { if (d->coop & DISCL_EXCLUSIVE) { RECT r; ShowCursor(FALSE); d->hidden = 1; GetCursorPos(&d->home); GetClipCursor(&d->clip); cage(d, &r); ClipCursor(&r); } GetCursorPos(&d->at); mouse_look(d, 1); }
    else if (!d->joy) keys_ask(d, 1);
    if (d->mouse && d->tid && wheel()) d->hw = SetWindowsHookExA(WH_GETMESSAGE, wh_hook, rx_inst, d->tid);
    if (d->ev && !g_thr) { DWORD id; g_thr = CreateThread(NULL, 0, watcher, NULL, 0, &id); }
    return out(DI_OK);
}
static HRESULT WINAPI v_Unacquire(FACE *me) { DID *d = DEV(me); in(); d->lost = 0; if (!d->acq) return out(DI_NOEFFECT); let_go(d); return out(DI_OK); }
/* (last: when the program looked before.  A press since then counts however long ago it was - at a picture every five seconds, seen on NT 3.1,
 * hardly any would be younger than a second -, unless the program did not look for ten seconds: it was loading something.) */
static BYTE shown(DID *d, int o, DWORD now, DWORD last)
{
    if (d->tap[o]) {
        if (!d->seen[o] && ((LONG)(now - d->tap[o]) < 1000 || (now - last < 10000 && (LONG)(d->tap[o] - last) >= 0))) d->seen[o] = now | 1;
        if (d->seen[o] && (LONG)(now - d->seen[o]) < 50) return 0x80;
        d->tap[o] = 0;
    }
    return d->down[o];
}
static HRESULT WINAPI v_GetDeviceState(FACE *me, DWORD n, void *p)
{
    DID *d = DEV(me); HRESULT h; int o; DWORD now = GetTickCount(), last;
    if (!p) return DIERR_INVALIDPARAM;
    in();
    if ((h = look(d)) != DI_OK) return out(h);
    last = d->looked; d->looked = now;
    if (n != d->size) return out(DIERR_INVALIDPARAM);
    memset(p, 0, n);
    for (o = 0; o < nobj(d); o++) if (d->ofs[o] >= 0) {
        if (d->joy && (o < JAX || o == JPOV)) *(LONG *)((BYTE *)p + d->ofs[o]) = o < JAX ? d->joy->v[o] : (LONG)d->joy->pov;
        else if (d->mouse && o < MOUSE_BTN) { *(LONG *)((BYTE *)p + d->ofs[o]) = d->absax ? d->sum[o] : d->ax[o]; d->ax[o] = 0; } else {
            ((BYTE *)p)[d->ofs[o]] = shown(d, o, now, last);
        }
    }
    for (o = 0; o < d->npov; o++) *(DWORD *)((BYTE *)p + d->pov[o]) = 0xFFFFFFFFUL;      /* a hat the device does not have: centred */
    return out(DI_OK);
}
static HRESULT WINAPI v_GetDeviceData(FACE *me, DWORD cb, DIDEVICEOBJECTDATA *r, DWORD *n, DWORD fl)
{
    DID *d = DEV(me); DWORD k, m; HRESULT h;
    if (!n || (cb != sizeof(DIDEVICEOBJECTDATA_DX3) && cb != sizeof(DIDEVICEOBJECTDATA)) || (d->di->v8 && cb == sizeof(DIDEVICEOBJECTDATA_DX3))) return DIERR_INVALIDPARAM;
    in();
    if (!d->qn) return out(DIERR_NOTBUFFERED);
    h = look(d); if (h != DI_OK && (d->di->v8 || h != DIERR_NOTACQUIRED || !d->qc)) return out(h);      /* (up to version 7 the rest can still be fetched) */
    m = *n < d->qc ? *n : d->qc; memset(d->tap, 0, sizeof d->tap);           /* who reads the events misses no key */
    if (r) for (k = 0; k < m; k++) memcpy((BYTE *)r + k * cb, &d->q[(d->qat + k) % d->qn], cb);
    *n = m; h = d->over && d->di->v8 ? DI_BUFFEROVERFLOW : DI_OK;
    if (!(fl & DIGDD_PEEK)) { d->qat = (d->qat + m) % d->qn; d->qc -= m; d->over = 0; }
    return out(h);
}
static HRESULT WINAPI v_SetDataFormat(FACE *me, const DIDATAFORMAT *f)
{
    DID *d = DEV(me); DWORD i; int o, any, np = 0; int of[NOBJ]; DWORD pov[8]; const DIOBJECTDATAFORMAT *e;
    if (!f || f->dwSize != sizeof *f || f->dwObjSize != sizeof *e || !f->rgodf) return DIERR_INVALIDPARAM;
    in();
    if (d->acq) return out(DIERR_ACQUIRED);
    for (o = 0; o < NOBJ; o++) of[o] = -1;
    for (i = 0, e = f->rgodf; i < f->dwNumObjs; i++, e++) {
        int first = 0, last = nobj(d) - 1;
        any = DIDFT_GETINSTANCE(e->dwType) == 0xFFFF; if (!any) first = last = DIDFT_GETINSTANCE(e->dwType);
        for (o = first; o <= last && o < nobj(d); o++) if (of[o] < 0 && there(d, o) && (e->dwType & 0xFF & otype(d, o)) && (!e->pguid || eq(e->pguid, oguid(d, o)))) break;
        if (o <= last && o < nobj(d)) {
            if (e->dwOfs + (AXIS(d, o) || (d->joy && o == JPOV) ? 4 : 1) > f->dwDataSize) return out(DIERR_INVALIDPARAM);
            of[o] = (int)e->dwOfs;
        } else if (!(e->dwType & DIDFT_OPTIONAL)) return out(DIERR_INVALIDPARAM);
        else if ((e->dwType & DIDFT_POV) && np < 8 && e->dwOfs + 4 <= f->dwDataSize) pov[np++] = e->dwOfs;
    }
    for (o = 0; o < NOBJ; o++) d->app[o] = 0xFFFFFFFFUL;
    memcpy(d->pov, pov, sizeof pov); d->npov = np; memcpy(d->ofs, of, sizeof of); d->size = f->dwDataSize; d->fmt = 1; if (d->mouse) d->absax = (f->dwFlags & DIDF_ABSAXIS) != 0;
    return out(DI_OK);
}
static HRESULT WINAPI v_SetEventNotification(FACE *me, HANDLE e) { DID *d = DEV(me); in(); if (d->acq) return out(DIERR_ACQUIRED); d->ev = e; return out(DI_OK); }
static HRESULT WINAPI v_SetCooperativeLevel(FACE *me, HWND w, DWORD fl)
{
    DID *d = DEV(me); DWORD pid = 0, a = fl & (DISCL_EXCLUSIVE | DISCL_NONEXCLUSIVE), b = fl & (DISCL_FOREGROUND | DISCL_BACKGROUND);
    if (!a || !b || a == (DISCL_EXCLUSIVE | DISCL_NONEXCLUSIVE) || b == (DISCL_FOREGROUND | DISCL_BACKGROUND)) return DIERR_INVALIDPARAM;
    if (!w && (a != DISCL_NONEXCLUSIVE || b != DISCL_BACKGROUND)) return E_HANDLE;
    if (w) { if (!IsWindow(w) || (GetWindowLongA(w, GWL_STYLE) & WS_CHILD)) return E_HANDLE; GetWindowThreadProcessId(w, &pid); if (pid != GetCurrentProcessId()) return E_HANDLE; }
    if (a == DISCL_EXCLUSIVE && b == DISCL_BACKGROUND) return DIERR_UNSUPPORTED;
    in(); if (d->acq) return out(DIERR_ACQUIRED);
    d->w = w; d->coop = fl; return out(DI_OK);
}
static HRESULT WINAPI v_GetObjectInfo(FACE *me, void *p, DWORD o, DWORD how)
{
    DID *d = DEV(me); DWORD n; int k;
    if (!p) return DIERR_INVALIDPARAM;
    n = *(DWORD *)p; if (me->w ? n != sizeof(DIDEVICEOBJECTINSTANCEW) && n != sizeof(DIDEVICEOBJECTINSTANCE_DX3W) : n != sizeof(DIDEVICEOBJECTINSTANCEA) && n != sizeof(DIDEVICEOBJECTINSTANCE_DX3A)) return DIERR_INVALIDPARAM;
    if (how == DIPH_BYUSAGE) return DIERR_UNSUPPORTED;
    k = obj(d, o, how); if (k < 0) return k == -2 ? DIERR_INVALIDPARAM : DIERR_OBJECTNOTFOUND;
    odesc(d, k, me->w, p, n); return DI_OK;
}
static void ddesc(int mouse, const JOY *j, int v8, int wide, void *p, DWORD n)     /* DIDEVICEINSTANCEA / W of n bytes */
{
    DIDEVICEINSTANCEA a; DIDEVICEINSTANCEW *w;
    memset(&a, 0, sizeof a); a.guidInstance = a.guidProduct = mouse ? GUID_SysMouse : GUID_SysKeyboard; a.dwDevType = devtype(NULL, mouse, v8); lstrcpyA(a.tszInstanceName, mouse ? "Mouse" : "Keyboard"); lstrcpyA(a.tszProductName, a.tszInstanceName);
    if (j) {
        static const GUID pv = { 0, 0, 0, { 0, 0, 'P', 'I', 'D', 'V', 'I', 'D' } };
        a.guidInstance = joyguid(j->id); a.guidProduct = pv; a.guidProduct.Data1 = j->ids; a.dwDevType = devtype(NULL, 2, v8); lstrcpyA(a.tszInstanceName, j->name); lstrcpyA(a.tszProductName, j->name);
    }
    if (!wide) { memcpy(p, &a, n); *(DWORD *)p = n; return; }
    w = (DIDEVICEINSTANCEW *)p; memset(w, 0, n); w->dwSize = n; w->guidInstance = a.guidInstance; w->guidProduct = a.guidProduct; w->dwDevType = a.dwDevType; w_of(a.tszInstanceName, w->tszInstanceName, MAX_PATH); w_of(a.tszProductName, w->tszProductName, MAX_PATH);
}
static HRESULT WINAPI v_GetDeviceInfo(FACE *me, void *p)
{
    DWORD n; DID *d = DEV(me);
    if (!p) return DIERR_INVALIDPARAM;
    n = *(DWORD *)p; if (me->w ? n != sizeof(DIDEVICEINSTANCEW) && n != sizeof(DIDEVICEINSTANCE_DX3W) : n != sizeof(DIDEVICEINSTANCEA) && n != sizeof(DIDEVICEINSTANCE_DX3A)) return DIERR_INVALIDPARAM;
    ddesc(d->mouse, d->joy, d->di->v8, me->w, p, n); return DI_OK;
}
static HRESULT panel(HWND w, DWORD fl) { if (w && !IsWindow(w)) return E_HANDLE; if (fl) return DIERR_INVALIDPARAM; return WinExec("CONTROL.EXE", SW_SHOW) > 31 ? DI_OK : DIERR_GENERIC; }
static HRESULT WINAPI v_RunControlPanel(FACE *me, HWND w, DWORD fl) { (void)me; return panel(w, fl); }
static HRESULT WINAPI v_Initialize(FACE *me, HINSTANCE i, DWORD v, const GUID *g) { DID *d = DEV(me); (void)i; (void)v; return !g ? E_POINTER : isdev(g) == (d->joy ? 2 : d->mouse) ? DI_OK : DIERR_DEVICENOTREG; }
static HRESULT WINAPI v_CreateEffect(FACE *me, const GUID *g, void *e, void **o, void *u) { (void)me; (void)g; (void)e; (void)u; if (o) *o = NULL; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI v_EnumEffects(FACE *me, void *cb, void *c, DWORD t) { (void)me; (void)c; (void)t; return cb ? DI_OK : DIERR_INVALIDPARAM; }       /* (there are none) */
static HRESULT WINAPI v_No2(FACE *me, void *a, void *b) { (void)me; (void)a; (void)b; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI v_No1(FACE *me, void *a) { (void)me; (void)a; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI v_EnumCreatedEffects(FACE *me, void *cb, void *c, DWORD fl) { (void)me; (void)c; return cb && !fl ? DI_OK : DIERR_INVALIDPARAM; }
static HRESULT WINAPI v_Poll(FACE *me) { DID *d = DEV(me); HRESULT h; in(); h = look(d); return out(h == DI_OK && !d->joy ? DI_NOEFFECT : h); }   /* DI_NOEFFECT: needs no polling */
static HRESULT WINAPI v_No4(FACE *me, void *a, void *b, void *c, void *e) { (void)me; (void)a; (void)b; (void)c; (void)e; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI v_No3(FACE *me, void *a, void *b, void *c) { (void)me; (void)a; (void)b; (void)c; return DIERR_UNSUPPORTED; }
#define V(f) ((const void *)(f))
static const void *const v_vt[] = { V(v_QI), V(v_AddRef), V(v_Release), V(v_GetCapabilities), V(v_EnumObjects), V(v_GetProperty), V(v_SetProperty), V(v_Acquire), V(v_Unacquire), V(v_GetDeviceState), V(v_GetDeviceData), V(v_SetDataFormat), V(v_SetEventNotification),
    V(v_SetCooperativeLevel), V(v_GetObjectInfo), V(v_GetDeviceInfo), V(v_RunControlPanel), V(v_Initialize), V(v_CreateEffect), V(v_EnumEffects), V(v_No2) /* GetEffectInfo */, V(v_No1) /* GetForceFeedbackState */, V(v_No1) /* SendForceFeedbackCommand */,
    V(v_EnumCreatedEffects), V(v_No1) /* Escape */, V(v_Poll), V(v_No4) /* SendDeviceData */, V(v_No4) /* EnumEffectsInFile */, V(v_No4) /* WriteEffectToFile */, V(v_No3) /* BuildActionMap */, V(v_No3) /* SetActionMap */, V(v_No1) /* GetImageInfo */ };

/* ---- the DirectInput object -------------------------------------------------------- */
#define DIN(f) ((DIO *)((FACE *)(f))->o)
static HRESULT device(FACE *me, const GUID *g, void **o, void *u, int wide)
{
    DID *d; DIO *di = DIN(me); JOY *j = NULL; int m, k;
    if (!o) return E_POINTER;
    *o = NULL; if (!g) return E_POINTER;
    if (!di->ver) return DIERR_NOTINITIALIZED;
    m = isdev(g);
    if (u) return DIERR_NOAGGREGATION;
    if (m < 0) { rx_once("DirectInput: a device that is not there"); return DIERR_DEVICENOTREG; }
    if (m == 2 && (j = joy_new(joyid(g))) == NULL) return DIERR_DEVICENOTREG;
    d = (DID *)rx_alloc(sizeof *d); if (!d) { rx_free(j); return DIERR_OUTOFMEMORY; }
    for (k = 0; k < 2; k++) { d->f[k].vt = v_vt; d->f[k].o = d; d->f[k].w = k; }
    for (k = 0; k < NOBJ; k++) { d->ofs[k] = -1; d->app[k] = 0xFFFFFFFFUL; }
    d->ref = 1; d->mouse = m == 1; d->joy = j; d->di = di; d->coop = DISCL_NONEXCLUSIVE | DISCL_BACKGROUND; d->gain = 10000; d->absax = m != 0; rexl_add(&di->held, 1);
    in(); d->next = g_devs; g_devs = d; out(0);
    rx_log("DirectInput %lX: %s", di->ver, (LPSTR)(j ? j->name : m ? "mouse" : "keyboard"));
    *o = &d->f[wide]; return DI_OK;
}
static HRESULT WINAPI n_QI(FACE *me, const GUID *g, void **o)
{
    static const GUID *const a[] = { &IID_IDirectInputA, &IID_IDirectInput2A, &IID_IDirectInput7A, &IID_IDirectInput8A }, *const w[] = { &IID_IDirectInputW, &IID_IDirectInput2W, &IID_IDirectInput7W, &IID_IDirectInput8W };
    DIO *di = DIN(me); int k, wide = -1;
    if (!o || !g) return E_POINTER;
    *o = NULL;
    if (eq(g, &IID_IUnknown)) wide = 1;
    for (k = 0; k < 4; k++) if ((k == 3) == di->v8) { if (eq(g, a[k])) wide = 0; if (eq(g, w[k])) wide = 1; }
    if (wide < 0) { rx_log("DirectInput has no interface {%08lX-%04X-%04X-...}", g->Data1, g->Data2, g->Data3); return E_NOINTERFACE; }
    rexl_add(&di->ref, 1); *o = &di->f[wide]; return DI_OK;
}
static ULONG WINAPI n_AddRef(FACE *me) { return (ULONG)rexl_add(&DIN(me)->ref, 1); }
static ULONG WINAPI n_Release(FACE *me) { return (ULONG)di_let(DIN(me), &DIN(me)->ref); }
static HRESULT WINAPI n_CreateDevice(FACE *me, const GUID *g, void **o, void *u) { return device(me, g, o, u, me->w); }
static HRESULT WINAPI n_CreateDeviceEx(FACE *me, const GUID *g, const GUID *i, void **o, void *u)
{
    void *d; HRESULT h = device(me, g, o, u, me->w);
    if (h != DI_OK) return h;
    d = *o; h = v_QI((FACE *)d, i, o); v_Release((FACE *)d); return h;
}
static HRESULT WINAPI n_EnumDevices(FACE *me, DWORD type, LPDIENUMDEVICESCALLBACKA cb, void *c, DWORD fl)
{
    DIO *di = DIN(me); int m, old = di->ver < 0x0500; union { DIDEVICEINSTANCEA a; DIDEVICEINSTANCEW w; } u; DWORD t = type & 0xFF;
    if (!cb || (di->v8 ? type > 4 && (type < 0x11 || type > 0x1C) : type > 4)) return DIERR_INVALIDPARAM;
    if (!di->ver) return DIERR_NOTINITIALIZED;
    if (fl & DIEDFL_FORCEFEEDBACK) return DI_OK;
    for (m = 0; m < 2; m++) {
        int want = !t || (di->v8 ? t == DI8DEVCLASS_DEVICE - 1 || t == (DWORD)(m ? DI8DEVCLASS_POINTER : DI8DEVCLASS_KEYBOARD) || t == (DWORD)(m ? DI8DEVTYPE_MOUSE : DI8DEVTYPE_KEYBOARD) : t == (DWORD)(m ? 2 : 3));
        if (!want) continue;
        ddesc(m, NULL, di->v8, me->w, &u, me->w ? (old ? sizeof(DIDEVICEINSTANCE_DX3W) : sizeof u.w) : (old ? sizeof(DIDEVICEINSTANCE_DX3A) : sizeof u.a));
        if (cb(&u.a, c) == DIENUM_STOP) return DI_OK;
    }
    if (!t || t == 4 || t == DI8DEVTYPE_JOYSTICK || t == 1) for (m = 0; m < (int)joyGetNumDevs() && m < 32; m++) {      /* (class 1 of version 8, type 1 before: everything else) */
        JOY *j;
        if (t == 1 || (t == DI8DEVTYPE_JOYSTICK && !di->v8)) break;
        if ((j = joy_new(m)) == NULL) continue;
        ddesc(0, j, di->v8, me->w, &u, me->w ? (old ? sizeof(DIDEVICEINSTANCE_DX3W) : sizeof u.w) : (old ? sizeof(DIDEVICEINSTANCE_DX3A) : sizeof u.a)); rx_free(j);
        if (cb(&u.a, c) == DIENUM_STOP) break;
    }
    return DI_OK;
}
static HRESULT WINAPI n_GetDeviceStatus(FACE *me, const GUID *g) { return !g ? E_POINTER : !DIN(me)->ver ? DIERR_NOTINITIALIZED : isdev(g) >= 0 ? DI_OK : DIERR_DEVICENOTREG; }
static HRESULT WINAPI n_RunControlPanel(FACE *me, HWND w, DWORD fl) { return !w && !fl && !DIN(me)->ver ? DIERR_NOTINITIALIZED : panel(w, fl); }
static HRESULT version(int v8, DWORD v)                             /* only the versions that were released (order and codes as Windows answers) */
{
    static const WORD ok[] = { 0x0300, 0x0500, 0x050A, 0x05B2, 0x0602, 0x061A, 0x0700 }; int k;
    if (!v) return DIERR_NOTINITIALIZED;
    if (v > (v8 ? 0x0800UL : 0x0700UL)) return DIERR_OLDDIRECTINPUTVERSION;
    if (v8) return v == 0x0800 ? DI_OK : DIERR_BETADIRECTINPUTVERSION;
    for (k = 0; k < sizeof ok / sizeof ok[0]; k++) if (ok[k] == v) return DI_OK;
    return DIERR_BETADIRECTINPUTVERSION;
}
static HRESULT WINAPI n_Initialize(FACE *me, HINSTANCE i, DWORD v) { DIO *di = DIN(me); HRESULT h; if (!i) return DIERR_INVALIDPARAM; h = version(di->v8, v); if (h != DI_OK) return h; di->ver = v; return DI_OK; }
static HRESULT WINAPI n_FindDevice(FACE *me, const GUID *g, void *n, GUID *o) { (void)me; (void)g; (void)n; (void)o; return DIERR_DEVICENOTREG; }
static HRESULT WINAPI n_No5(FACE *me, void *a, void *b, void *c, void *e, DWORD f) { (void)me; (void)a; (void)b; (void)c; (void)e; (void)f; return DIERR_UNSUPPORTED; }
static const void *const n_vt[] = { V(n_QI), V(n_AddRef), V(n_Release), V(n_CreateDevice), V(n_EnumDevices), V(n_GetDeviceStatus), V(n_RunControlPanel), V(n_Initialize), V(n_FindDevice), V(n_CreateDeviceEx) };
const RXTAB rx_tabs_di[] = { RXTAB_OF(n_vt, "IDirectInput7A"), RXTAB_OF(v_vt, "IDirectInputDevice8A"), { NULL, 0, NULL } };
static const void *const n_vt8[] = { V(n_QI), V(n_AddRef), V(n_Release), V(n_CreateDevice), V(n_EnumDevices), V(n_GetDeviceStatus), V(n_RunControlPanel), V(n_Initialize), V(n_FindDevice), V(n_No5) /* EnumDevicesBySemantics */, V(v_No4) /* ConfigureDevices */ };

static HRESULT make(int v8, DWORD v, int wide, const GUID *i, void **o)
{
    DIO *di; int k; HRESULT h;
    *o = NULL; di = (DIO *)rx_alloc(sizeof *di); if (!di) return DIERR_OUTOFMEMORY;
    for (k = 0; k < 2; k++) { di->f[k].vt = v8 ? n_vt8 : n_vt; di->f[k].o = di; di->f[k].w = k; }
    di->ref = 1; di->v8 = v8; di->ver = v;
    if (!i) { *o = &di->f[wide]; return DI_OK; }
    h = n_QI(&di->f[0], i, o); di_let(di, &di->ref); return h;
}
static int known(const GUID *g, int v8)
{
    static const GUID *const id[] = { &IID_IDirectInputA, &IID_IDirectInputW, &IID_IDirectInput2A, &IID_IDirectInput2W, &IID_IDirectInput7A, &IID_IDirectInput7W, &IID_IDirectInput8A, &IID_IDirectInput8W }; int k;
    for (k = v8 ? 6 : 0; k < (v8 ? 8 : 6); k++) if (eq(g, id[k])) return 1;
    return v8 && eq(g, &IID_IUnknown);
}
static HRESULT entry(int v8, HINSTANCE i, DWORD v, int wide, const GUID *id, void **o, void *u)
{
    HRESULT h;
    if (id && !v8 && !known(id, 0)) return DIERR_NOINTERFACE;
    if (!o) return E_POINTER;
    *o = NULL;
    if (id && v8 && !known(id, 1)) return DIERR_NOINTERFACE;
    if (u) return DIERR_NOAGGREGATION;
    if (!i && (v8 || v != 0x0300)) return DIERR_INVALIDPARAM;
    h = version(v8, v);
    return h != DI_OK ? h : make(v8, v, wide, id, o);
}
HRESULT WINAPI rxe_DirectInputCreateA(HINSTANCE i, DWORD v, void **o, void *u) { return entry(0, i, v, 0, NULL, o, u); }
HRESULT WINAPI rxe_DirectInputCreateW(HINSTANCE i, DWORD v, void **o, void *u) { return entry(0, i, v, 1, NULL, o, u); }
HRESULT WINAPI rxe_DirectInputCreateEx(HINSTANCE i, DWORD v, const GUID *id, void **o, void *u) { return entry(0, i, v, 0, id, o, u); }
HRESULT WINAPI rxe_DirectInput8Create(HINSTANCE i, DWORD v, const GUID *id, void **o, void *u) { return entry(1, i, v, 0, id, o, u); }
HRESULT rx_dinput_com(int v8, const GUID *id, void **o) { return make(v8, 0, 0, id, o); }           /* CoCreateInstance; Initialize names the version */
