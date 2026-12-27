/*
 * shimapi89.c - RetroExtender shim, batch 89: rebar band structures of
 *               Windows Vista for the older common controls
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REBARBANDINFO grew to 100 bytes with Windows Vista (rcChevronLocation,
 * uChevronState).  The rebar of COMCTL32 5.x / 6.0 takes a band only when
 * cbSize is a size it knows (80 bytes, or the 4.0 size): a program built
 * for Vista and later added no band, its toolbar never showed (Notepad++
 * 8.9 on NT 3.51 with COMCTL32 5.81).  The band messages are sent with a
 * copy of the structure at 80 bytes; RB_GETBANDINFO copies the answer
 * back.  Called from SendMessageA / W (shimapi22.c).
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define RX_RBBI_V6 80
#define RX_RBBI_VISTA 100

static int newsize89(void)
{
    static int r = -1;
    if (r < 0) {
        typedef struct { DWORD cb, maj, min, build, plat; } DVI;
        typedef HRESULT (CALLBACK *P)(DVI *);
        HMODULE m = GetModuleHandleA("COMCTL32.DLL"); P f; DVI v;
        r = 0;
        f = m ? (P)GetProcAddress(m, "DllGetVersion") : NULL;
        memset(&v, 0, sizeof v); v.cb = sizeof v;
        if (f && f(&v) == S_OK) r = v.maj > 6 || (v.maj == 6 && v.min >= 10);
        else if (!f) r = -1;                          /* no COMCTL32 loaded yet: ask again later */
    }
    return r > 0;
}
static int isrebar89(HWND h)
{
    char c[32];
    return GetClassNameA(h, c, sizeof c) && !lstrcmpiA(c, "ReBarWindow32");
}

/* the band messages: RB_INSERTBANDA/W, RB_SETBANDINFOA/W, RB_GETBANDINFOA/W */
int rexsh_rebar(HWND h, UINT m, WPARAM w, LPARAM l, int wide, LRESULT *out)
{
    BYTE copy[RX_RBBI_VISTA]; const BYTE *in = (const BYTE *)l; int get;
    if (m != WM_USER + 1 && m != WM_USER + 10 && m != WM_USER + 6 && m != WM_USER + 11 && m != WM_USER + 28 && m != WM_USER + 29) return 0;
    /* the class first: WM_USER + n is a message of every class, lParam no pointer at all for most */
    if (!in || ((ULONG_PTR)in >> 16) == 0 || !isrebar89(h) || newsize89()) return 0;
    if (IsBadReadPtr(in, RX_RBBI_VISTA) || *(const UINT *)in != RX_RBBI_VISTA) return 0;
    get = (m == WM_USER + 28 || m == WM_USER + 29);
    memcpy(copy, in, RX_RBBI_VISTA);
    *(UINT *)copy = RX_RBBI_V6;
    *out = wide ? SendMessageW(h, m, w, (LPARAM)copy) : SendMessageA(h, m, w, (LPARAM)copy);
    if (get) { memcpy((BYTE *)l + 4, copy + 4, RX_RBBI_V6 - 4); }
    return 1;
}
