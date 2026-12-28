/*
 * shimapi389.c - RetroExtender shim, batch 389: a cabinet without a folder
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * FDICopy(hfdi, cabinet, path, ...) hands name and path to the program's own
 * open function.  Windows Installer 5 reads cabinets out of the package and
 * gives no path (NULL); the CABINET.DLL of Windows 2000 takes the length of
 * it without a look and faults (measured: Java 8's set-up, CABINET+1DF5).
 * An empty text says the same to all of them.  The rest is the system's.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
typedef BOOL (__cdecl *FC389)(void *, char *, char *, int, void *, void *, void *);
REXAPI BOOL __cdecl rexd_FDICopy(void *h, char *cab, char *path, int fl, void *note, void *dec, void *user)
{
    static char none[4]; HMODULE m = GetModuleHandleA("CABINET.DLL"); FC389 f;
    if (!m) m = LoadLibraryA("CABINET.DLL");
    f = m ? (FC389)GetProcAddress(m, "FDICopy") : NULL;
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (!cab || !path) none[0] = 0;
    return f(h, cab ? cab : none, path ? path : none, fl, note, dec, user);
}
