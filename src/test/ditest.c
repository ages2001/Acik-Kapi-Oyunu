/*
 * ditest.c - DITEST.EXE: DirectInput from any DLL, keyboard and mouse
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   DITEST OUTDIR [DLL [part...]]      DLL: REXDX.DLL (default), DINPUT.DLL
 *
 * Every part lasts until Escape has been let go - seen through DirectInput
 * itself - or a minute.  OUTDIR\DI.TXT gets a line for every event: part,
 * device, name of the object, value, ms since the event before.
 *   1 DirectInput 5, buffered, the program looks at its messages
 *   2 the same, but it does not (the window seems to hang meanwhile)
 *   3 the mouse with exclusive access
 *   4 waiting for the event of SetEventNotification
 *   5 DirectInput 8, only GetDeviceState
 *   6 what the ways to ask for input cost (OUTDIR\DISPEED.TXT)
 *   7 a joystick, the way RenderWare 3 games use it (DirectInput 8), then the
 *     same through DirectInput 5: nobody has to move anything, see below
 *   8 the same with what Windows NT 3.x knows of a joystick
 * 7 and 8 only when they are asked for.
 */
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dinput.h>
#include <stddef.h>
#include <mmsystem.h>

static FILE *f; static HWND g_w; static HMODULE g_m; static char g_line[8][80]; static int g_part, g_n; static DWORD g_last;
static const GUID i_di8 = { 0xBF798030, 0x483A, 0x4DA2, { 0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00 } }, g_kb = { 0x6F1D2B61, 0xD5A0, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0 } }, g_ms = { 0x6F1D2B60, 0xD5A0, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0 } };
/* the data formats of DirectX's DINPUT.LIB, which Open Watcom does not have */
static DIOBJECTDATAFORMAT g_kf[256], g_mf[7]; static DIDATAFORMAT g_kfmt, g_mfmt;
static void formats(void)
{
    static const GUID *const ax[3] = { &GUID_XAxis, &GUID_YAxis, &GUID_ZAxis }; int i;
    for (i = 0; i < 256; i++) { g_kf[i].pguid = &GUID_Key; g_kf[i].dwOfs = i; g_kf[i].dwType = 0x80000000UL | DIDFT_BUTTON | DIDFT_MAKEINSTANCE(i); }
    for (i = 0; i < 7; i++) { g_mf[i].pguid = i < 3 ? ax[i] : NULL; g_mf[i].dwOfs = i < 3 ? i * 4 : 9 + i; g_mf[i].dwType = (i == 2 || i > 4 ? 0x80000000UL : 0) | (i < 3 ? DIDFT_AXIS : DIDFT_BUTTON) | DIDFT_ANYINSTANCE; }
    g_kfmt.dwSize = g_mfmt.dwSize = sizeof(DIDATAFORMAT); g_kfmt.dwObjSize = g_mfmt.dwObjSize = sizeof(DIOBJECTDATAFORMAT); g_kfmt.dwFlags = g_mfmt.dwFlags = DIDF_RELAXIS;
    g_kfmt.dwDataSize = 256; g_kfmt.dwNumObjs = 256; g_kfmt.rgodf = g_kf; g_mfmt.dwDataSize = sizeof(DIMOUSESTATE); g_mfmt.dwNumObjs = 7; g_mfmt.rgodf = g_mf;
}
static void show(const char *t)
{
    memmove(g_line[0], g_line[1], sizeof g_line - sizeof g_line[0]); { int k = lstrlenA(t); if (k > 79) k = 79; memcpy(g_line[7], t, k); g_line[7][k] = 0; } InvalidateRect(g_w, NULL, TRUE); UpdateWindow(g_w);
}
static void say(const char *t, unsigned long h) { char b[200]; fprintf(f, "%d %-50s %08lX\n", g_part, t, h); fflush(f); wsprintfA(b, "%d %s %08lX", g_part, t, h); show(b); }
static void pump(void) { MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } }
static LRESULT CALLBACK wproc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_PAINT) { PAINTSTRUCT p; HDC dc = BeginPaint(w, &p); int i; for (i = 0; i < 8; i++) TextOutA(dc, 6, 6 + i * 18, g_line[i], lstrlenA(g_line[i])); EndPaint(w, &p); return 0; }
    return DefWindowProcA(w, m, a, b);
}
static double now(void) { LARGE_INTEGER a, b; QueryPerformanceFrequency(&a); QueryPerformanceCounter(&b); return a.QuadPart ? (double)b.QuadPart * 1000.0 / (double)a.QuadPart : (double)GetTickCount(); }

static LPDIRECTINPUTDEVICE8A open_dev(void *di, const GUID *g, DWORD coop, DWORD buf, HANDLE ev)
{
    LPDIRECTINPUTDEVICE8A d = NULL; HRESULT h; DIPROPDWORD p; const char *n = g == &g_kb ? "keyboard" : "mouse"; char t[80];
    h = ((LPDIRECTINPUT8A)di)->lpVtbl->CreateDevice((LPDIRECTINPUT8A)di, g, &d, NULL); if (h || !d) { say("CreateDevice", h); return NULL; }
    h = d->lpVtbl->SetDataFormat(d, g == &g_kb ? &g_kfmt : &g_mfmt); if (h) say("SetDataFormat", h);
    h = d->lpVtbl->SetCooperativeLevel(d, g_w, coop); wsprintfA(t, "SetCooperativeLevel(%s, %lX)", n, coop); say(t, h);
    memset(&p, 0, sizeof p); p.diph.dwSize = sizeof p; p.diph.dwHeaderSize = sizeof p.diph; p.diph.dwHow = DIPH_DEVICE; p.dwData = buf;
    if (buf) { h = d->lpVtbl->SetProperty(d, DIPROP_BUFFERSIZE, &p.diph); if (h) say("SetProperty(BUFFERSIZE)", h); }
    if (ev) { h = d->lpVtbl->SetEventNotification(d, ev); if (h) say("SetEventNotification", h); }
    h = d->lpVtbl->Acquire(d); wsprintfA(t, "Acquire(%s)", n); say(t, h);
    return d;
}
static int g_esc;
static void event(LPDIRECTINPUTDEVICE8A d, const char *dev, const DIDEVICEOBJECTDATA *e)
{
    DIDEVICEOBJECTINSTANCEA o; char b[200]; HRESULT h;
    memset(&o, 0, sizeof o); o.dwSize = sizeof(DIDEVICEOBJECTINSTANCE_DX3A); h = d->lpVtbl->GetObjectInfo(d, &o, e->dwOfs, DIPH_BYOFFSET);
    fprintf(f, "%d %-5s %-16s ofs %-3lu %5ld  +%lu ms\n", g_part, dev, h ? "?" : o.tszName, e->dwOfs, (long)(dev[0] == 'k' ? e->dwData & 0x80 : e->dwOfs < 12 ? (long)e->dwData : (long)(e->dwData & 0x80)), g_last ? e->dwTimeStamp - g_last : 0); fflush(f); g_last = e->dwTimeStamp; g_n++;
    wsprintfA(b, "%s %s %ld", dev, h ? "?" : o.tszName, (long)e->dwData); show(b);
    if (dev[0] == 'k' && e->dwOfs == DIK_ESCAPE) { if (e->dwData & 0x80) g_esc = 1; else if (g_esc == 1) g_esc = 2; }
}
static void drain(LPDIRECTINPUTDEVICE8A d, const char *dev, DWORD cb)
{
    BYTE r[16 * sizeof(DIDEVICEOBJECTDATA)]; DWORD n = 16, i; HRESULT h;
    if (!d) return;
    h = d->lpVtbl->GetDeviceData(d, cb, (LPDIDEVICEOBJECTDATA)r, &n, 0);
    if (h == DIERR_INPUTLOST || h == DIERR_NOTACQUIRED) { if (d->lpVtbl->Acquire(d) == DI_OK) say("lost, acquired again", h); return; }
    if (FAILED(h)) { say("GetDeviceData", h); return; }
    for (i = 0; i < n; i++) event(d, dev, (const DIDEVICEOBJECTDATA *)(r + i * cb));
}
static void part(int n, void *di)
{
    HANDLE ev = n == 4 ? CreateEventA(NULL, FALSE, FALSE, NULL) : NULL; DWORD end = GetTickCount() + 60000, cb = n == 5 ? sizeof(DIDEVICEOBJECTDATA) : sizeof(DIDEVICEOBJECTDATA_DX3); LPDIRECTINPUTDEVICE8A k, m; POINT p; char b[120]; LONG sx = 0, sy = 0;
    g_part = n; g_esc = 0; g_last = 0; g_n = 0; wsprintfA(b, "part %d: type, move, then Escape", n); say(b, 0);
    k = open_dev(di, &g_kb, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND, n == 5 ? 0 : 64, ev); m = open_dev(di, &g_ms, (n == 3 ? DISCL_EXCLUSIVE : DISCL_NONEXCLUSIVE) | DISCL_FOREGROUND, n == 5 ? 0 : 64, ev);
    if (n == 5) {
        BYTE was[256], is[256]; DIMOUSESTATE ms; int i; memset(was, 0, sizeof was);
        while (g_esc < 2 && GetTickCount() < end) {
            pump(); Sleep(10);
            if (k && k->lpVtbl->GetDeviceState(k, 256, is) == DI_OK) for (i = 0; i < 256; i++) if (is[i] != was[i]) { DIDEVICEOBJECTDATA e; e.dwOfs = i; e.dwData = is[i]; e.dwTimeStamp = GetTickCount(); event(k, "key", &e); was[i] = is[i]; }
            if (m && m->lpVtbl->GetDeviceState(m, sizeof ms, &ms) == DI_OK && (ms.lX || ms.lY || ms.rgbButtons[0])) { sx += ms.lX; sy += ms.lY; }
        }
        wsprintfA(b, "mouse moved %ld, %ld in all", sx, sy); say(b, 0);
    } else while (g_esc < 2 && GetTickCount() < end) {
        if (n == 4) WaitForSingleObject(ev, 5000); else { if (n != 2) pump(); Sleep(10); }
        drain(k, "key", cb); drain(m, "mouse", cb);
    }
    GetCursorPos(&p); wsprintfA(b, "%d events, the pointer is at %ld,%ld", g_n, p.x, p.y); say(b, g_esc);
    if (k) { k->lpVtbl->Unacquire(k); say("Release(keyboard)", k->lpVtbl->Release(k)); }
    if (m) { m->lpVtbl->Unacquire(m); say("Release(mouse)", m->lpVtbl->Release(m)); }
    if (ev) CloseHandle(ev);
    pump();
}
#define COST(what, n, call) { double t = now(); int i_; for (i_ = 0; i_ < n; i_++) { call; } t = now() - t; fprintf(s, "%-40s %8.1f microseconds\n", what, t * 1000.0 / n); }
static void speed(void *di, const char *dir)
{
    char b[MAX_PATH]; FILE *s; BYTE ks[256]; POINT p; DIMOUSESTATE ms; LPDIRECTINPUTDEVICE8A k, m;
    g_part = 6; sprintf(b, "%s\\DISPEED.TXT", dir); s = fopen(b, "w"); if (!s) return;
    k = open_dev(di, &g_kb, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND, 0, NULL); m = open_dev(di, &g_ms, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND, 0, NULL); pump();
    COST("GetAsyncKeyState", 300, GetAsyncKeyState('A')) COST("GetKeyboardState", 300, GetKeyboardState(ks)) COST("GetCursorPos", 300, GetCursorPos(&p)) COST("GetForegroundWindow", 300, GetForegroundWindow()) COST("GetQueueStatus", 300, GetQueueStatus(QS_KEY)) COST("GetTickCount", 3000, GetTickCount())
    if (k) COST("GetDeviceState(keyboard)", 100, k->lpVtbl->GetDeviceState(k, 256, ks))
    if (m) COST("GetDeviceState(mouse)", 100, m->lpVtbl->GetDeviceState(m, sizeof ms, &ms))
    if (k) { k->lpVtbl->Unacquire(k); k->lpVtbl->Release(k); } if (m) { m->lpVtbl->Unacquire(m); m->lpVtbl->Release(m); }
    fclose(s); say("speed measured", 0);
}
/* ---- 7, 8: a joystick that is not there ---------------------------------------
 * The import table of the DirectX DLL gets this program's joyGet... functions
 * (in this process only), so what the stick says is known, and every line can
 * hold what has to come out.  8: no joyGetPosEx, three axes, four buttons, and
 * only the first 72 bytes of JOYCAPS filled, the rest rubbish - as measured in
 * WINMM of Windows NT 3.1 and 3.51. */
static JOYINFOEX g_j; static int g_gone, g_old, g_bad, g_objs; static GUID g_stick; static DWORD g_stype; static char g_sname[MAX_PATH];
static UINT WINAPI j_num(void) { return 2; }
static MMRESULT WINAPI j_caps(UINT id, JOYCAPSA *c, UINT cb)
{
    JOYCAPSA a;
    if (id) return JOYERR_PARMS;
    memset(&a, 0, sizeof a); a.wMid = 0x0428; a.wPid = 0x4001; lstrcpyA(a.szPname, "Test stick"); a.wXmax = a.wYmax = a.wZmax = a.wRmax = a.wUmax = a.wVmax = 65535;
    a.wNumButtons = g_old ? 4 : 10; a.wPeriodMin = 10; a.wPeriodMax = 1000; a.wMaxAxes = a.wNumAxes = 6; a.wMaxButtons = 32;
    a.wCaps = JOYCAPS_HASZ | JOYCAPS_HASR | JOYCAPS_HASU | JOYCAPS_HASV | JOYCAPS_HASPOV | JOYCAPS_POV4DIR;
    if (g_old) memset((BYTE *)&a + offsetof(JOYCAPSA, wRmin), 0xA5, sizeof a - offsetof(JOYCAPSA, wRmin));
    memcpy(c, &a, cb < sizeof a ? cb : sizeof a); return JOYERR_NOERROR;
}
static MMRESULT WINAPI j_posx(UINT id, JOYINFOEX *p) { DWORD k = p->dwFlags; if (id) return JOYERR_PARMS; if (g_gone) return JOYERR_UNPLUGGED; *p = g_j; p->dwSize = sizeof *p; p->dwFlags = k; return JOYERR_NOERROR; }
static MMRESULT WINAPI j_pos(UINT id, JOYINFO *p) { if (id) return JOYERR_PARMS; if (g_gone) return JOYERR_UNPLUGGED; p->wXpos = g_j.dwXpos; p->wYpos = g_j.dwYpos; p->wZpos = g_j.dwZpos; p->wButtons = g_j.dwButtons; return JOYERR_NOERROR; }
static FARPROC WINAPI j_proc(HMODULE m, LPCSTR n) { return HIWORD((DWORD)n) && !lstrcmpA(n, "joyGetPosEx") ? g_old ? NULL : (FARPROC)j_posx : GetProcAddress(m, n); }
static int put(const char *name, void *fn)                           /* into the import table of g_m */
{
    BYTE *b = (BYTE *)g_m; IMAGE_NT_HEADERS *n = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + n->OptionalHeader.DataDirectory[1].VirtualAddress); int k = 0;
    for (; d->Name; d++) {
        ULONG_PTR *o = (ULONG_PTR *)(b + (d->Characteristics ? d->Characteristics : (DWORD)d->FirstThunk)), *a = (ULONG_PTR *)(b + (DWORD)d->FirstThunk); DWORD old;
        for (; *o; o++, a++) if ((LONG_PTR)*o > 0 && !lstrcmpA((char *)b + *o + 2, name)) { VirtualProtect(a, sizeof *a, PAGE_READWRITE, &old); *a = (ULONG_PTR)fn; k++; }
    }
    return k;
}
static void is(const char *what, long want, long got) { int bad = want != got; g_bad += bad; fprintf(f, "%d %-50s %8ld %8ld%s\n", g_part, what, want, got, bad ? "  WRONG" : ""); fflush(f); }
static BOOL CALLBACK j_dev(const DIDEVICEINSTANCEA *i, void *x) { (*(int *)x)++; g_stick = i->guidInstance; g_stype = i->dwDevType; strncpy(g_sname, i->tszProductName, sizeof g_sname - 1); return DIENUM_CONTINUE; }
static BOOL CALLBACK j_obj(const DIDEVICEOBJECTINSTANCEA *o, void *x)
{
    DIPROPRANGE r;
    fprintf(f, "%d   object %-14s ofs %3lu type %08lX flags %lX\n", g_part, o->tszName, o->dwOfs, o->dwType, o->dwFlags); g_objs++;
    if (!(o->dwType & DIDFT_AXIS)) return DIENUM_CONTINUE;
    r.diph.dwSize = sizeof r; r.diph.dwHeaderSize = sizeof r.diph; r.diph.dwHow = DIPH_BYID; r.diph.dwObj = o->dwType; r.lMin = -1000; r.lMax = 1000;
    is("range of an axis", DI_OK, ((LPDIRECTINPUTDEVICE8A)x)->lpVtbl->SetProperty((LPDIRECTINPUTDEVICE8A)x, DIPROP_RANGE, &r.diph)); return DIENUM_CONTINUE;
}
/* DINPUT.LIB's c_dfDIJoystick2 (164 objects), or c_dfDIJoystick, its first 44 */
static DIOBJECTDATAFORMAT g_jf[164]; static DIDATAFORMAT g_jfmt;
static void jformat(int v2)
{
    static const GUID *const ax[8] = { &GUID_XAxis, &GUID_YAxis, &GUID_ZAxis, &GUID_RxAxis, &GUID_RyAxis, &GUID_RzAxis, &GUID_Slider, &GUID_Slider }; static const DWORD fl[4] = { DIDOI_ASPECTPOSITION, DIDOI_ASPECTVELOCITY, DIDOI_ASPECTACCEL, DIDOI_ASPECTFORCE }; int i, k, n = 0;
#define OBJ(g, o, t, a) (g_jf[n].pguid = (g), g_jf[n].dwOfs = (DWORD)(o), g_jf[n].dwType = 0x80000000UL | (t) | DIDFT_ANYINSTANCE, g_jf[n++].dwFlags = (a))
    for (i = 0; i < 8; i++) OBJ(ax[i], i * 4, DIDFT_AXIS, fl[0]);
    for (i = 0; i < 4; i++) OBJ(&GUID_POV, 32 + i * 4, DIDFT_POV, 0);
    for (i = 0; i < (v2 ? 128 : 32); i++) OBJ(NULL, 48 + i, DIDFT_BUTTON, 0);
    if (v2) for (k = 1; k < 4; k++) for (i = 0; i < 8; i++) OBJ(ax[i], i < 6 ? 176 + (k - 1) * 32 + i * 4 : 24 + (i - 6) * 4, DIDFT_AXIS, fl[k]);
    g_jfmt.dwSize = sizeof g_jfmt; g_jfmt.dwObjSize = sizeof g_jf[0]; g_jfmt.dwFlags = DIDF_ABSAXIS; g_jfmt.dwDataSize = v2 ? sizeof(DIJOYSTATE2) : sizeof(DIJOYSTATE); g_jfmt.dwNumObjs = n; g_jfmt.rgodf = g_jf;
}
static void stick(void *di, int v8)
{
    /* x y z r u v, hat, buttons | what has to come: lX lY lZ lRz slider slider, hat, first and tenth button, 1st to 4th together */
    static const struct { long in[8], out[10]; const char *t; } P[] = {
        { { 32767, 32767, 32767, 32767, 32767, 32767, 0xFFFF, 0 }, { 0, 0, 0, 0, 0, 0, -1, 0, 0, 0 }, "in the middle" },
        { { 0, 65535, 0, 65535, 0, 65535, 0, 1 }, { -1000, 1000, -1000, 1000, -1000, 1000, 0, 128, 0, 1 }, "at its ends" },
        { { 16384, 49151, 8192, 57343, 32000, 33000, 9000, 0x20A }, { -500, 500, -750, 750, -23, 7, 9000, 0, 128, 10 }, "between" } };
    LPDIRECTINPUT8A i = (LPDIRECTINPUT8A)di; LPDIRECTINPUTDEVICE8A d = NULL; DIDEVCAPS c; DIJOYSTATE2 s; DIPROPDWORD p; DIPROPRANGE r; DIDEVICEOBJECTDATA e[8]; HANDLE ev; HRESULT h; int n = 0, k, q; DWORD m; char b[80]; UINT cb = v8 ? sizeof(DIJOYSTATE2) : sizeof(DIJOYSTATE), ce = v8 ? sizeof(DIDEVICEOBJECTDATA) : sizeof(DIDEVICEOBJECTDATA_DX3);
    fprintf(f, "%d ---- DirectInput %d ----  what, expected, got\n", g_part, v8 ? 8 : 5);
    memset(&g_j, 0, sizeof g_j); g_j.dwXpos = g_j.dwYpos = g_j.dwZpos = g_j.dwRpos = g_j.dwUpos = g_j.dwVpos = 32767; g_j.dwPOV = 0xFFFF; g_gone = 0; g_objs = 0;
    is("EnumDevices", DI_OK, i->lpVtbl->EnumDevices(i, v8 ? DI8DEVCLASS_GAMECTRL : 4 /* DIDEVTYPE_JOYSTICK */, j_dev, &n, DIEDFL_ATTACHEDONLY)); is("one stick", 1, n); if (!n) return;
    fprintf(f, "%d   %s, type %lX\n", g_part, g_sname, g_stype); is("it is a joystick", v8 ? DI8DEVTYPE_JOYSTICK : 4, (long)(g_stype & 0xFF));
    is("CreateDevice", DI_OK, i->lpVtbl->CreateDevice(i, &g_stick, &d, NULL)); if (!d) return;
    memset(&c, 0, sizeof c); c.dwSize = sizeof c; is("GetCapabilities", DI_OK, d->lpVtbl->GetCapabilities(d, &c)); is("axes", g_old ? 3 : 6, (long)c.dwAxes); is("buttons", g_old ? 4 : 10, (long)c.dwButtons); is("hats", g_old ? 0 : 1, (long)c.dwPOVs);
    jformat(v8); is("SetDataFormat", DI_OK, d->lpVtbl->SetDataFormat(d, &g_jfmt)); is("SetCooperativeLevel", DI_OK, d->lpVtbl->SetCooperativeLevel(d, g_w, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND));
    is("EnumObjects", DI_OK, d->lpVtbl->EnumObjects(d, j_obj, d, DIDFT_ALL)); is("objects", g_old ? 7 : 17, g_objs);
    is("Poll before Acquire", DIERR_NOTACQUIRED, d->lpVtbl->Poll(d)); is("Acquire", DI_OK, d->lpVtbl->Acquire(d));
    for (k = 0; k < 3; k++) {
        long v[10]; static const char *const nm[10] = { "X", "Y", "Z", "Rz", "slider 1", "slider 2", "hat", "button 1", "button 10", "buttons 1-4" };
        g_j.dwXpos = P[k].in[0]; g_j.dwYpos = P[k].in[1]; g_j.dwZpos = P[k].in[2]; g_j.dwRpos = P[k].in[3]; g_j.dwUpos = P[k].in[4]; g_j.dwVpos = P[k].in[5]; g_j.dwPOV = P[k].in[6]; g_j.dwButtons = P[k].in[7]; Sleep(20);
        memset(&s, 0xEE, sizeof s); h = d->lpVtbl->Poll(d); is("Poll", DI_OK, h); is("GetDeviceState", DI_OK, d->lpVtbl->GetDeviceState(d, cb, &s));
        v[0] = s.lX; v[1] = s.lY; v[2] = s.lZ; v[3] = s.lRz; v[4] = s.rglSlider[0]; v[5] = s.rglSlider[1]; v[6] = (long)s.rgdwPOV[0]; v[7] = s.rgbButtons[0]; v[8] = s.rgbButtons[9]; for (v[9] = q = 0; q < 4; q++) if (s.rgbButtons[q] == 0x80) v[9] |= 1 << q;
        for (q = 0; q < 10; q++) { long w = P[k].out[q]; if (g_old) { if (q > 2 && q < 6) w = 0; else if (q == 6) w = -1; else if (q == 8) w = 0; } wsprintfA(b, "%s: %s", P[k].t, nm[q]); is(b, w, v[q]); }
        is("no second hat, no rotation about X and Y", -1, s.rgdwPOV[1] == 0xFFFFFFFFUL && !s.lRx && !s.lRy ? -1 : 0);
    }
    /* a dead zone of 20 %, all the way at 80 % */
    memset(&p, 0, sizeof p); p.diph.dwSize = sizeof p; p.diph.dwHeaderSize = sizeof p.diph; p.diph.dwHow = DIPH_BYOFFSET; p.diph.dwObj = DIJOFS_X;
    p.dwData = 2000; is("dead zone 20 %", DI_OK, d->lpVtbl->SetProperty(d, DIPROP_DEADZONE, &p.diph)); p.dwData = 8000; is("saturation 80 %", DI_OK, d->lpVtbl->SetProperty(d, DIPROP_SATURATION, &p.diph)); p.dwData = 1; is("dead zone asked for", DI_OK, d->lpVtbl->GetProperty(d, DIPROP_DEADZONE, &p.diph)); is("dead zone", 2000, (long)p.dwData);
    p.dwData = 10001; is("dead zone above 100 %", DIERR_INVALIDPARAM, d->lpVtbl->SetProperty(d, DIPROP_DEADZONE, &p.diph)); p.diph.dwHow = DIPH_DEVICE; p.diph.dwObj = 0; is("dead zone of the whole device", DIERR_UNSUPPORTED, d->lpVtbl->GetProperty(d, DIPROP_DEADZONE, &p.diph));
    r.diph = p.diph; r.diph.dwSize = sizeof r; r.diph.dwHow = DIPH_BYOFFSET; r.diph.dwObj = DIJOFS_X; r.lMin = r.lMax = 7; is("range asked for", DI_OK, d->lpVtbl->GetProperty(d, DIPROP_RANGE, &r.diph)); is("range: least", -1000, r.lMin); is("range: most", 1000, r.lMax);
    { static const long X[7][2] = { { 32767, 0 }, { 36044, 0 }, { 39321, 0 }, { 49151, 500 }, { 58981, 1000 }, { 65535, 1000 }, { 16383, -500 } }; for (k = 0; k < 7; k++) { g_j.dwXpos = X[k][0]; Sleep(20); d->lpVtbl->Poll(d); s.lX = 77; d->lpVtbl->GetDeviceState(d, cb, &s); wsprintfA(b, "X at %ld", X[k][0]); is(b, X[k][1], s.lX); } }
    /* the buffer, and the event */
    p.dwData = 4; is("SetProperty(BUFFERSIZE) while acquired", DIERR_ACQUIRED, d->lpVtbl->SetProperty(d, DIPROP_BUFFERSIZE, &p.diph)); d->lpVtbl->Unacquire(d); is("SetProperty(BUFFERSIZE)", DI_OK, d->lpVtbl->SetProperty(d, DIPROP_BUFFERSIZE, &p.diph));
    ev = CreateEventA(NULL, FALSE, FALSE, NULL); h = d->lpVtbl->SetEventNotification(d, ev); is("SetEventNotification", 0, FAILED(h)); g_j.dwXpos = 32767; g_j.dwYpos = 32767; g_j.dwButtons = 0; is("Acquire", DI_OK, d->lpVtbl->Acquire(d)); Sleep(20); d->lpVtbl->Poll(d); is("event: nothing happened", WAIT_TIMEOUT, (long)WaitForSingleObject(ev, 0));
    g_j.dwYpos = 65535; g_j.dwButtons = 2; Sleep(20); is("Poll", DI_OK, d->lpVtbl->Poll(d)); is("event: something happened", WAIT_OBJECT_0, (long)WaitForSingleObject(ev, 0));
    m = 8; is("GetDeviceData", DI_OK, d->lpVtbl->GetDeviceData(d, ce, e, &m, 0)); is("what happened", 2, (long)m);
    { DIDEVICEOBJECTDATA *a = e, *z = (DIDEVICEOBJECTDATA *)((BYTE *)e + ce); if (m == 2) { is("Y moved", DIJOFS_Y, (long)a->dwOfs); is("to", 1000, (long)a->dwData); is("button 2", DIJOFS_BUTTON1, (long)z->dwOfs); is("pressed", 128, (long)z->dwData); is("one look, one number", 1, (long)(z->dwSequence - a->dwSequence) < 2); } }
    for (k = 0; k < 5; k++) { g_j.dwButtons ^= 1; Sleep(20); d->lpVtbl->Poll(d); }
    m = 8; is("GetDeviceData after 5 changes, room for 4", v8 ? DI_BUFFEROVERFLOW : DI_OK, d->lpVtbl->GetDeviceData(d, ce, e, &m, 0));
    /* pulled out */
    g_gone = 1; Sleep(20); is("pulled out: Poll", DIERR_INPUTLOST, d->lpVtbl->Poll(d)); is("GetDeviceState", DIERR_INPUTLOST, d->lpVtbl->GetDeviceState(d, cb, &s)); m = 8; is("GetDeviceData", DIERR_INPUTLOST, d->lpVtbl->GetDeviceData(d, ce, e, &m, 0)); is("Acquire", DIERR_UNPLUGGED, d->lpVtbl->Acquire(d)); is("GetDeviceState after that", DIERR_NOTACQUIRED, d->lpVtbl->GetDeviceState(d, cb, &s)); is("Unacquire", DI_NOEFFECT, d->lpVtbl->Unacquire(d));
    g_gone = 0; Sleep(20); is("back: Acquire", DI_OK, d->lpVtbl->Acquire(d)); is("GetDeviceState", DI_OK, d->lpVtbl->GetDeviceState(d, cb, &s)); is("Y", 1000, s.lY);
    d->lpVtbl->Unacquire(d); d->lpVtbl->SetEventNotification(d, NULL); CloseHandle(ev); is("references", 0, (long)d->lpVtbl->Release(d));
}
int main(int argc, char **argv)
{
    char dir[MAX_PATH] = ".", dll[MAX_PATH] = "REXDX.DLL", b[MAX_PATH + 40]; HINSTANCE i = GetModuleHandleA(NULL); int want[9], n = 0, k, w8; WNDCLASSA c; void *di = NULL, *di8 = NULL; HRESULT h;
    HRESULT (WINAPI *p5)(HINSTANCE, DWORD, void **, void *), (WINAPI *p8)(HINSTANCE, DWORD, const GUID *, void **, void *);
    memset(want, 0, sizeof want); if (argc > 1) lstrcpyA(dir, argv[1]); if (argc > 2) lstrcpyA(dll, argv[2]);
    for (k = 3; k < argc; k++) { int v = atoi(argv[k]); if (v > 0 && v < 9) { want[v] = 1; n++; } }
    formats();
    if (!n) for (k = 1; k < 7; k++) want[k] = 1;
    sprintf(b, "%s\\DI.TXT", dir); f = fopen(b, "w"); if (!f) return 1;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wproc; c.hInstance = i; c.lpszClassName = "DITEST"; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); RegisterClassA(&c);
    g_w = CreateWindowA("DITEST", "DirectInput test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 460, 200, NULL, NULL, i, NULL); SetForegroundWindow(g_w); pump();
    g_m = LoadLibraryA(dll); if (!g_m) { say("LoadLibrary", GetLastError()); return 2; }
    p5 = (void *)GetProcAddress(g_m, "DirectInputCreateA"); p8 = (void *)GetProcAddress(g_m, "DirectInput8Create"); w8 = want[5] || want[7] || want[8];
    if (want[7] && !(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) == 3) want[8] = 1;          /* (Windows NT 3.x has no more than that) */
    if (want[7] || want[8]) { g_old = want[8]; g_part = want[8] ? 8 : 7; k = put("joyGetNumDevs", (void *)j_num) + put("joyGetDevCapsA", (void *)j_caps) + put("joyGetPos", (void *)j_pos) + put("GetProcAddress", (void *)j_proc); if (k != 4) { say("the DLL does not ask WINMM for joysticks", k); return 3; } }
    if (p5) { h = p5(i, 0x0500, &di, NULL); say("DirectInputCreateA(0500)", h); } else say("no DirectInputCreateA", 0);
    if (p8 && w8) { h = p8(i, 0x0800, &i_di8, &di8, NULL); say("DirectInput8Create", h); }
    for (k = 1; k < 5; k++) if (want[k] && di) part(k, di);
    if (want[5] && di8) part(5, di8);
    if (want[6] && di) speed(di, dir);
    if (want[7] || want[8]) { g_part = want[8] ? 8 : 7; if (di8) stick(di8, 1); if (di) stick(di, 0); fprintf(f, "%d wrong\n", g_bad); }
    g_part = 0; if (di) say("Release(DirectInput)", ((LPDIRECTINPUT8A)di)->lpVtbl->Release((LPDIRECTINPUT8A)di)); if (di8) say("Release(DirectInput8)", ((LPDIRECTINPUT8A)di8)->lpVtbl->Release((LPDIRECTINPUT8A)di8));
    fprintf(f, "end\n"); fclose(f);
    return 0;
}
