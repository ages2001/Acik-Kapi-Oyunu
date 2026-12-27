/*
 * rexwide9.h - the *W functions REX's own DLLs call on Windows 95 / 98 / ME
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The systems based on DOS export most *W functions only as stubs that say
 * "not implemented".  A program gets REXUNI's in their place when REXLDR
 * prepares it; REXSHIM, REXCORE and REXDX are not prepared, and what they
 * called themselves ended in the stubs.  Measured on Windows 95 RTM: 7-Zip's
 * installer asks for its dialog with CreateDialogParamW, which is REXSHIM's
 * (it registers the common controls the template names first); REXSHIM handed
 * the call on to USER32, got NULL, and the installer ended without a word.
 *
 * rexw9_bind(self), called first thing in DllMain: on Windows 9x every *W
 * function the DLL imports and REXUNI has is REXUNI's from then on.  (The few
 * *W functions of 9x that really work are used by REXUNI itself.)  Nothing
 * happens on Windows NT.
 */
#ifndef REXWIDE9_H
#define REXWIDE9_H

#include <windows.h>

static int rexw9_bind(HINSTANCE self)
{
    BYTE *b = (BYTE *)self; IMAGE_NT_HEADERS *nt; IMAGE_IMPORT_DESCRIPTOR *d; HMODULE u; DWORD rva; int n = 0;
    if (!(GetVersion() & 0x80000000UL) || !b) return 0;
    u = GetModuleHandleA("REXUNI.DLL");
    if (!u) u = LoadLibraryA("REXUNI.DLL");
    if (!u) return 0;
    nt = (IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C));
    rva = nt->OptionalHeader.DataDirectory[1].VirtualAddress;
    if (!rva) return 0;
    for (d = (IMAGE_IMPORT_DESCRIPTOR *)(b + rva); d->Name; d++) {
        DWORD *oft = (DWORD *)(b + *(DWORD *)d), *ft = (DWORD *)(b + (DWORD)d->FirstThunk);      /* (the first field: names) */
        if (*(DWORD *)d == 0) continue;
        for (; *oft; oft++, ft++) {
            const char *fn; int L; FARPROC p; DWORD old;
            if (*oft & 0x80000000UL) continue;
            fn = (const char *)(b + *oft + 2); L = lstrlenA(fn);
            if (L < 2 || fn[L - 1] != 'W' || (p = GetProcAddress(u, fn)) == NULL || *ft == (DWORD)(ULONG_PTR)p) continue;
            if (IsBadWritePtr(ft, 4) && !VirtualProtect(ft, 4, PAGE_READWRITE, &old)) continue;
            *ft = (DWORD)(ULONG_PTR)p; n++;
        }
    }
    return n;
}
#endif
