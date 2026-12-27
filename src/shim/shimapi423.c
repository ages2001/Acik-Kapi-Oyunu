/*
 * shimapi423.c - RetroExtender shim, batch 423: small functions of Windows 10 that packaged programs import
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  GetIntegratedDisplaySize (Windows 10): the diagonal of a
 *             built-in screen in inches.  Windows Calculator (2016) imports
 *             it and did not load.  Whether a screen is built in is nothing an
 *             older Windows knows: there is none, as on a desktop computer.
 */
#include <windows.h>
#include "rex.h"

HRESULT WINAPI rex_GetIntegratedDisplaySize(double *inches)
{
    if (!inches) return E_INVALIDARG;
    *inches = 0; return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}
