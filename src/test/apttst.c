/* apttst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Which COM apartment is a thread in?  Asked the way programs do that look
 * into the thread block themselves (TEB+F80h, flags at +0Ch: 80h single,
 * 140h multithreaded; Chrome's base::win::GetComApartmentTypeForThread) and
 * with CoGetApartmentType.  Functions through GetProcAddress, as with a delay
 * load.  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
extern DWORD teb(void);
#pragma aux teb = "mov eax,fs:[18h]" value [eax] modify exact [eax];
typedef HRESULT (WINAPI *INIX)(LPVOID, DWORD); typedef HRESULT (WINAPI *INI)(LPVOID); typedef void (WINAPI *UNI)(void); typedef HRESULT (WINAPI *TYP)(int *, int *);
typedef HRESULT (WINAPI *ROI)(int); static ROI ri; static UNI ru; static INIX ix; static INI oi; static UNI un, ou; static TYP ty; static int bad;
static void say(const char *what, HRESULT hr, int want)      /* want: 0 none, 1 STA, 2 MTA */
{
    DWORD *t = *(DWORD **)(teb() + 0xF80), f = t ? t[3] : 0; int has = !t ? 0 : f & 0x80 ? 1 : (f & 0x140) == 0x140 ? 2 : 0, k = -9, q = 0; HRESULT h = ty ? ty(&k, &q) : -1;
    int api = h < 0 ? 0 : k == 1 ? 2 : 1, ok = has == want && api == want;
    if (!ok) bad++;
    printf("%-34s %08lx  thread block %d (flags %03lx)  CoGetApartmentType %d (%08lx)  %s\n", what, hr, has, f, api, h, ok ? "right" : "WRONG"); fflush(stdout);
}
static DWORD WINAPI th(LPVOID x)
{
    HRESULT h;
    say("new thread", 0, 0);
    if ((int)x == 1) { h = ix(NULL, 0); say("CoInitializeEx(MULTITHREADED)", h, 2); h = ix(NULL, 2); say("the other kind: refused", h, 2); h = ix(NULL, 0); say("once more", h, 2); un(); say("CoUninitialize", 0, 2); un(); say("CoUninitialize, the last", 0, 0); }
    else if (!x) { h = ix(NULL, 6); say("CoInitializeEx(APARTMENT, no DDE)", h, 1); un(); say("CoUninitialize", 0, 0); if (oi && ou) { h = oi(NULL); say("OleInitialize", h, 1); ou(); say("OleUninitialize", 0, 0); } }
    if ((int)x == 2 && ri && ru) { h = ri(1); say("RoInitialize(MULTITHREADED)", h, 2); ru(); say("RoUninitialize", 0, 0); }
    return 0;
}
/* a thread sits in the multithreaded apartment: one without any of its own belongs to it ("implicit": type 1, qualifier 1) as
 * long as that lasts - also when the holder ends without CoUninitialize */
static HANDLE rdy, stop;
static DWORD WINAPI holder(LPVOID x) { HRESULT h = ix(NULL, 0); SetEvent(rdy); WaitForSingleObject(stop, 20000); if (SUCCEEDED(h) && !x) un(); return 0; }
static DWORD WINAPI asks(LPVOID x)
{
    int k = -9, q = -9, ok; HRESULT h = ty(&k, &q); ok = x ? h == 0 && k == 1 && q == 1 : h < 0;
    if (!ok) bad++;
    printf("%-34s %08lx type %d qualifier %d  %s\n", x ? "no COM here, but in the process" : "nobody has COM any more", h, k, q, ok ? "right" : "WRONG"); fflush(stdout); return 0;
}
static void in_thread(LPTHREAD_START_ROUTINE f, int x) { DWORD id; HANDLE t = CreateThread(NULL, 0, f, (LPVOID)x, 0, &id); WaitForSingleObject(t, 20000); CloseHandle(t); }
static void implicit(int how)
{
    DWORD id; HANDLE t; rdy = CreateEventA(NULL, FALSE, FALSE, NULL); stop = CreateEventA(NULL, FALSE, FALSE, NULL);
    t = CreateThread(NULL, 0, holder, (LPVOID)how, 0, &id); WaitForSingleObject(rdy, 20000);
    in_thread(asks, 1); SetEvent(stop); WaitForSingleObject(t, 20000); CloseHandle(t); in_thread(asks, 0);
}
int main(void)
{
    HMODULE m = LoadLibraryA("OLE32.DLL"); DWORD id; HANDLE t; int i;
    if (!m) { printf("no OLE32: %lu\n", GetLastError()); return 1; }
    ix = (INIX)GetProcAddress(m, "CoInitializeEx"); oi = (INI)GetProcAddress(m, "OleInitialize"); un = (UNI)GetProcAddress(m, "CoUninitialize"); ou = (UNI)GetProcAddress(m, "OleUninitialize"); ty = (TYP)GetProcAddress(m, "CoGetApartmentType");
    if (!ix || !un) { printf("no CoInitializeEx\n"); return 1; }
    { HMODULE w = LoadLibraryA("COMBASE.DLL"); ri = w ? (ROI)GetProcAddress(w, "RoInitialize") : NULL; ru = w ? (UNI)GetProcAddress(w, "RoUninitialize") : NULL; if (!ri) printf("(no RoInitialize)\n"); }
    for (i = 0; i < 3; i++) { t = CreateThread(NULL, 0, th, (LPVOID)i, 0, &id); WaitForSingleObject(t, 20000); CloseHandle(t); }
    if (ty) { implicit(0); implicit(1); }
    printf("%d wrong\n", bad); return bad;
}
