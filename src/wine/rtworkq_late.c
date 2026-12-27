/*
 * rtworkq_late.c - functions of later Windows versions RTWORKQ.DLL asks for
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CoIncrementMTAUsage is Windows 8's: REXSHIM.DLL has it, and REXCORE's
 * GetProcAddress finds it there under OLE32's name (in Wine it is COMBASE's).
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <winerror.h>
#include <objbase.h>

static FARPROC com(const char *n)
{
    HMODULE m = LoadLibraryA("ole32.dll"); FARPROC p = m ? GetProcAddress(m, n) : NULL;
    if (!p && (m = LoadLibraryA("combase.dll")) != NULL) p = GetProcAddress(m, n);
    return p;
}
HRESULT WINAPI CoIncrementMTAUsage(CO_MTA_USAGE_COOKIE *cookie)
{
    static HRESULT (WINAPI *f)(CO_MTA_USAGE_COOKIE *);
    if (!f) f = (void *)com("CoIncrementMTAUsage");
    return f ? f(cookie) : E_NOTIMPL;
}
HRESULT WINAPI CoDecrementMTAUsage(CO_MTA_USAGE_COOKIE cookie)
{
    static HRESULT (WINAPI *f)(CO_MTA_USAGE_COOKIE);
    if (!f) f = (void *)com("CoDecrementMTAUsage");
    return f ? f(cookie) : E_NOTIMPL;
}
