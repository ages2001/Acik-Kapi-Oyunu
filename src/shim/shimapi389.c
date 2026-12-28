/*
 * shimapi389.c - RetroExtender shim, batch 389: a cabinet without a folder
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * FDICopy(hfdi, cabinet, path, ...) hands name and path to the program's own
 * open function.  Windows Installer 5 reads cabinets out of the package and
 * gives no path (NULL); the CABINET.DLL of Windows 2000 takes the length of
 * it without a look and faults (measured: Java 8's set-up, CABINET+1DF5).
 * An empty text says the same to all of them.
 * At the end that CABINET.DLL asks for more cabinets (fdintENUMERATE), which
 * Wine's, the one Windows Installer 5 was written with, never does: it calls
 * the notice unexpected and answers -1, "stop", and all files were unpacked
 * for nothing.  -1 to this one means 0, "go on": there is nothing left to stop.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
typedef struct { LONG cb; char *s1, *s2, *s3; void *pv; } FN389;            /* the head of FDINOTIFICATION */
typedef INT_PTR (__cdecl *NT389)(int, FN389 *);
typedef struct { NT389 note; void *user; } RX389;
typedef BOOL (__cdecl *FC389)(void *, char *, char *, int, void *, void *, void *);
static INT_PTR __cdecl note389(int what, FN389 *f)
{
    RX389 *x = (RX389 *)f->pv; INT_PTR r;
    f->pv = x->user; r = x->note(what, f); f->pv = x;
    return what == 5 && r == -1 ? 0 : r;
}
REXAPI BOOL __cdecl rexd_FDICopy(void *h, char *cab, char *path, int fl, void *note, void *dec, void *user)
{
    static char none[4]; HMODULE m = GetModuleHandleA("CABINET.DLL"); FC389 f; RX389 x;
    if (!m) m = LoadLibraryA("CABINET.DLL");
    f = m ? (FC389)GetProcAddress(m, "FDICopy") : NULL;
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (!cab || !path) none[0] = 0;
    if (!note || dec) return f(h, cab ? cab : none, path ? path : none, fl, note, dec, user);     /* (a decrypting function gets USER too) */
    x.note = (NT389)note; x.user = user;
    return f(h, cab ? cab : none, path ? path : none, fl, (void *)note389, NULL, &x);
}
