/*
 * ditest.c - DITEST.EXE: DirectInput from any DLL, keyboard and mouse
 * by ages2001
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
 */
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dinput.h>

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
int main(int argc, char **argv)
{
    char dir[MAX_PATH] = ".", dll[MAX_PATH] = "REXDX.DLL", b[MAX_PATH + 40]; HINSTANCE i = GetModuleHandleA(NULL); int want[8], n = 0, k, w8; WNDCLASSA c; void *di = NULL, *di8 = NULL; HRESULT h;
    HRESULT (WINAPI *p5)(HINSTANCE, DWORD, void **, void *), (WINAPI *p8)(HINSTANCE, DWORD, const GUID *, void **, void *);
    memset(want, 0, sizeof want); if (argc > 1) lstrcpyA(dir, argv[1]); if (argc > 2) lstrcpyA(dll, argv[2]);
    for (k = 3; k < argc; k++) { int v = atoi(argv[k]); if (v > 0 && v < 7) { want[v] = 1; n++; } }
    formats();
    if (!n) for (k = 1; k < 7; k++) want[k] = 1;
    sprintf(b, "%s\\DI.TXT", dir); f = fopen(b, "w"); if (!f) return 1;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wproc; c.hInstance = i; c.lpszClassName = "DITEST"; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); RegisterClassA(&c);
    g_w = CreateWindowA("DITEST", "DirectInput test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 460, 200, NULL, NULL, i, NULL); SetForegroundWindow(g_w); pump();
    g_m = LoadLibraryA(dll); if (!g_m) { say("LoadLibrary", GetLastError()); return 2; }
    p5 = (void *)GetProcAddress(g_m, "DirectInputCreateA"); p8 = (void *)GetProcAddress(g_m, "DirectInput8Create"); w8 = want[5];
    if (p5) { h = p5(i, 0x0500, &di, NULL); say("DirectInputCreateA(0500)", h); } else say("no DirectInputCreateA", 0);
    if (p8 && w8) { h = p8(i, 0x0800, &i_di8, &di8, NULL); say("DirectInput8Create", h); }
    for (k = 1; k < 5; k++) if (want[k] && di) part(k, di);
    if (want[5] && di8) part(5, di8);
    if (want[6] && di) speed(di, dir);
    g_part = 0; if (di) say("Release(DirectInput)", ((LPDIRECTINPUT8A)di)->lpVtbl->Release((LPDIRECTINPUT8A)di)); if (di8) say("Release(DirectInput8)", ((LPDIRECTINPUT8A)di8)->lpVtbl->Release((LPDIRECTINPUT8A)di8));
    fprintf(f, "end\n"); fclose(f);
    return 0;
}
