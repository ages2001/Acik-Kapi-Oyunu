/*
 * shimapi405.c - RetroExtender shim, batch 405: the taskbar's object for
 *                systems whose taskbar has none, and for those without a
 *                taskbar
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CLSID_TaskbarList came with Internet Explorer 4 (ITaskbarList), its later
 * interfaces with Windows XP (2) and Windows 7 (3, 4).  Programs that were
 * told a later Windows make the object and stop when they get none: Eclipse
 * ("No more handles", its status line was not built).
 *
 * The object here takes what the system's own can do - the buttons of
 * windows - to that one, and says "not implemented" to the rest: there is no
 * progress in a taskbar button before Windows 7, and no taskbar at all in
 * Program Manager.  A program sees that in the answer.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

static const GUID C_TL = { 0x56FDF344UL, 0xFD6D, 0x11D0, { 0x95,0x8A,0,0x60,0x97,0xC9,0xA0,0x90 } },
    I_UNK = { 0, 0, 0, { 0xC0,0,0,0,0,0,0,0x46 } },
    I_TL1 = { 0x56FDF342UL, 0xFD6D, 0x11D0, { 0x95,0x8A,0,0x60,0x97,0xC9,0xA0,0x90 } },
    I_TL2 = { 0x602D4995UL, 0xB13A, 0x429B, { 0xA6,0x6E,0x19,0x35,0xE4,0x4F,0x43,0x17 } },
    I_TL3 = { 0xEA1AFB91UL, 0x9E28, 0x4B86, { 0x90,0xE9,0x9E,0x9F,0x8A,0x5E,0xEF,0xAF } },
    I_TL4 = { 0xC43DC798UL, 0x95D1, 0x4BEA, { 0x90,0x30,0xBB,0x99,0xE2,0x98,0x3A,0x1A } };
#define NOTIMPL405 ((HRESULT)0x80004001L)
#define NOIFACE405 ((HRESULT)0x80004002L)
#define NOCLASS405 ((HRESULT)0x80040154L)

typedef struct { const void *v; LONG ref; void *sys; } TL405;     /* sys: the system's ITaskbarList, or NULL */
static int eq405(const GUID *a, const GUID *b) { const DWORD *x = (const DWORD *)a, *y = (const DWORD *)b; return x[0] == y[0] && x[1] == y[1] && x[2] == y[2] && x[3] == y[3]; }
static HRESULT WINAPI tl_QI(TL405 *t, const GUID *i, void **o)
{
    if (!o) return (HRESULT)0x80004003L;
    *o = NULL;
    if (!i || !(eq405(i, &I_UNK) || eq405(i, &I_TL1) || eq405(i, &I_TL2) || eq405(i, &I_TL3) || eq405(i, &I_TL4))) return NOIFACE405;
    InterlockedIncrement(&t->ref); *o = t; return S_OK;
}
static ULONG WINAPI tl_AddRef(TL405 *t) { InterlockedIncrement(&t->ref); return (ULONG)t->ref; }
#define SYS405(n, ty) ((ty)(*(void ***)t->sys)[n])
static ULONG WINAPI tl_Release(TL405 *t)
{
    if (t->ref > 1) { InterlockedDecrement(&t->ref); return (ULONG)t->ref; }
    if (t->sys) SYS405(2, ULONG (WINAPI *)(void *))(t->sys);
    HeapFree(GetProcessHeap(), 0, t); return 0;
}
static HRESULT WINAPI tl_HrInit(TL405 *t) { return t->sys ? SYS405(3, HRESULT (WINAPI *)(void *))(t->sys) : S_OK; }
static HRESULT tab405(TL405 *t, int n, HWND w) { return t->sys ? SYS405(n, HRESULT (WINAPI *)(void *, HWND))(t->sys, w) : NOTIMPL405; }
static HRESULT WINAPI tl_AddTab(TL405 *t, HWND w) { return tab405(t, 4, w); }
static HRESULT WINAPI tl_DeleteTab(TL405 *t, HWND w) { return tab405(t, 5, w); }
static HRESULT WINAPI tl_ActivateTab(TL405 *t, HWND w) { return tab405(t, 6, w); }
static HRESULT WINAPI tl_SetActiveAlt(TL405 *t, HWND w) { return tab405(t, 7, w); }
static HRESULT WINAPI tl_1(TL405 *t, DWORD a) { (void)t; (void)a; return NOTIMPL405; }
static HRESULT WINAPI tl_2(TL405 *t, DWORD a, DWORD b) { (void)t; (void)a; (void)b; return NOTIMPL405; }
static HRESULT WINAPI tl_3(TL405 *t, DWORD a, DWORD b, DWORD c) { (void)t; (void)a; (void)b; (void)c; return NOTIMPL405; }
static HRESULT WINAPI tl_SetProgressValue(TL405 *t, HWND w, ULONGLONG a, ULONGLONG b) { (void)t; (void)w; (void)a; (void)b; return NOTIMPL405; }
static const void *const g_tl[] = {
    (void *)tl_QI, (void *)tl_AddRef, (void *)tl_Release, (void *)tl_HrInit, (void *)tl_AddTab, (void *)tl_DeleteTab, (void *)tl_ActivateTab, (void *)tl_SetActiveAlt,
    (void *)tl_2 /* MarkFullscreenWindow */, (void *)tl_SetProgressValue, (void *)tl_2 /* SetProgressState */, (void *)tl_2 /* RegisterTab */, (void *)tl_1 /* UnregisterTab */,
    (void *)tl_2 /* SetTabOrder */, (void *)tl_3 /* SetTabActive */, (void *)tl_3 /* ThumbBarAddButtons */, (void *)tl_3 /* ThumbBarUpdateButtons */, (void *)tl_2 /* ThumbBarSetImageList */,
    (void *)tl_3 /* SetOverlayIcon */, (void *)tl_2 /* SetThumbnailTooltip */, (void *)tl_2 /* SetThumbnailClip */, (void *)tl_2 /* SetTabProperties */ };
/* called when the system's own CoCreateInstance has said no (shimapi16.c) */
HRESULT rexsh_taskbar_create(const GUID *c, const GUID *i, void **out)
{
    typedef HRESULT (WINAPI *P)(const GUID *, void *, DWORD, const GUID *, void **);
    TL405 *t; HRESULT hr; HMODULE o; P f;
    if (!eq405(c, &C_TL)) return NOCLASS405;
    t = (TL405 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t); if (!t) return (HRESULT)0x8007000EL;
    t->v = g_tl; t->ref = 1; o = GetModuleHandleA("OLE32.DLL"); f = o ? (P)GetProcAddress(o, "CoCreateInstance") : NULL;
    if (f && f(&C_TL, NULL, 1 /* CLSCTX_INPROC_SERVER */, &I_TL1, &t->sys) < 0) t->sys = NULL;
    hr = tl_QI(t, i, out); tl_Release(t);
    return hr;
}
