/*
 * shimapi471.c - REXSHIM batch 471: the protected storage (PSTOREC.DLL) where there is none
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2.
 *
 * Internet Explorer 4 brought a store for passwords, reached through
 * PSTOREC.DLL's PStoreCreateInstance.  Windows NT 3.x, 95 and NT 4.0 without
 * that browser do not have it.  Browsers that take over Internet Explorer's
 * passwords load the DLL and call what GetProcAddress gave them without a look
 * at it: Chrome 0.2's first start ended with a call to address 0 ("Saved
 * passwords", seen on NT 3.51).
 *
 * There is no store here, so there is nothing to read and nowhere to write:
 * no object, and E_NOTIMPL.  Callers go on without passwords.  A system that
 * has the DLL uses its own.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static HRESULT none471(const char *fn, void **out)
{
    rexsh_trace("no protected storage on this system", fn, 0, 0);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    return E_NOTIMPL;
}

/* IPStore **, PST_PROVIDERID *, reserved, flags */
REXAPI HRESULT WINAPI rex_PStoreCreateInstance(void **out, void *provider, void *reserved, DWORD flags)
{
    (void)provider; (void)reserved; (void)flags;
    return none471("PStoreCreateInstance", out);
}

/* flags, IEnumPStoreProviders ** */
REXAPI HRESULT WINAPI rex_PStoreEnumProviders(DWORD flags, void **out)
{
    (void)flags;
    return none471("PStoreEnumProviders", out);
}
