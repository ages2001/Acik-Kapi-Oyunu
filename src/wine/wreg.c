/*
 * wreg.c - COM registration of the DLLs tools/mkwine.sh builds
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001.  This program is free software; you can
 * redistribute it and/or modify it under the terms of the GNU General Public
 * License version 2 as published by the Free Software Foundation.
 *
 * Wine's DllRegisterServer hands the scripts in the DLL's resources to ATL's
 * registrar (ATL100.DLL).  Here REXLDR's own reader of them (rexcom.c) does
 * it: nothing more to load, on every Windows.
 */
#include "../loader/rexcom.c"

extern IMAGE_DOS_HEADER __ImageBase;
extern int rn_dbg_level;
int rn_dbg_printf(int cls, const char *chan, const char *func, const char *fmt, ...);

void rexsys_trace(const char *what, const char *detail, DWORD a, DWORD b)
{
    if (rn_dbg_level >= 1) rn_dbg_printf(0, "ole", what, "%s a=%08lx b=%08lx", detail, a, b);
}
static HRESULT scripts(int del)
{
    char me[MAX_PATH]; DWORD n = GetModuleFileNameA((HMODULE)&__ImageBase, me, sizeof me);
    if (!n || n >= sizeof me) return E_FAIL;
    return rexcom_register(me, me, del) > 0 || del ? S_OK : (HRESULT)0x80040201L;      /* SELFREG_E_CLASS */
}
HRESULT __cdecl __wine_register_resources(void) { return scripts(0); }
HRESULT __cdecl __wine_unregister_resources(void) { return scripts(1); }
