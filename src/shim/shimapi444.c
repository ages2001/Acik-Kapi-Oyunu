/*
 * shimapi444.c - RetroExtender shim, batch 444: messages by way of the
 *                system's error box
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A program (or the protector it is packed with) that wants to say something
 * before USER32 is ready calls NtRaiseHardError with the status "service
 * notification" and gives it a text, a title and MessageBox's flags.  Windows
 * NT 3.5 and later show that; NT 3.1 does not know the status and shows
 * "Unknown Hard Error" with Abort, Retry and Ignore.  There the text is shown
 * by MessageBox.  Any other status is the system's own business.
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

typedef struct { USHORT n, max; WCHAR *s; } US444;
typedef LONG (NTAPI *P444)(LONG, ULONG, ULONG, const ULONG_PTR *, ULONG, ULONG *);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static void text444(const US444 *u, WCHAR *o, int cap) { int n = u && u->s ? u->n / 2 : 0; if (n > cap - 1) n = cap - 1; if (n) memcpy(o, u->s, (size_t)n * 2); o[n] = 0; }
REXAPI LONG NTAPI rex_NtRaiseHardError(LONG st, ULONG n, ULONG mask, const ULONG_PTR *p, ULONG opt, ULONG *resp)
{
    static const ULONG back[12] = { 0, 6 /* IDOK: ResponseOk */, 3, 2, 7, 5, 8, 4, 0, 0, 0, 0 };      /* MessageBox's answers as the system's */
    P444 f = (P444)rexl_proc("NTDLL.DLL", "NtRaiseHardError"); DWORD v = GetVersion();
    if ((st & 0x4FFFFFFFL) == 0x40000018L && n >= 3 && p && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50) {
        WCHAR *t = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 4096 * 2), c[260]; char a[80]; int r;
        if (!t) return (LONG)0xC0000017L;
        text444((const US444 *)p[0], t, 4096); text444((const US444 *)p[1], c, 260);
        if (!WideCharToMultiByte(CP_ACP, 0, t, 70, a, 72, NULL, NULL)) a[0] = 0;
        a[71] = 0; rexsh_trace("NtRaiseHardError: a message", a, (DWORD)p[2], mask);
        r = MessageBoxW(NULL, t, c, (UINT)p[2] & 0xFF | MB_SETFOREGROUND); HeapFree(GetProcessHeap(), 0, t);
        if (resp) *resp = r > 0 && r < 12 ? back[r] : 0;
        return 0;
    }
    return f ? f(st, n, mask, p, opt, resp) : (LONG)0xC0000002L;
}
