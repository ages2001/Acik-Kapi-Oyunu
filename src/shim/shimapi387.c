/*
 * shimapi387.c - RetroExtender shim, batch 387: the folders of 32-bit programs
 *                on a 32-bit system (Windows 2000, XP)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CSIDL_SYSTEMX86, CSIDL_PROGRAM_FILESX86 and CSIDL_PROGRAM_FILES_COMMONX86
 * name the folders of 32-bit programs on a 64-bit Windows.  From Windows Vista
 * on a 32-bit one gives its only ones for them; before, the call fails
 * (measured on 2000: Java 8's set-up ended without a word).  When the
 * system says no, the folder without "X86" is asked for.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
HRESULT WINAPI rex_SHGetFolderPathW(HWND, int, HANDLE, DWORD, LPWSTR); HRESULT WINAPI rex_SHGetFolderPathA(HWND, int, HANDLE, DWORD, LPSTR);       /* the systems without them */
BOOL WINAPI rex_SHGetSpecialFolderPathW(HWND, LPWSTR, int, BOOL); BOOL WINAPI rex_SHGetSpecialFolderPathA(HWND, LPSTR, int, BOOL);

static int only387(int id)                      /* the one that is meant on this system, or -1 */
{
#ifndef _WIN64
    int f = id & ~0xFF;
    switch (id & 0xFF) { case 0x29: return f | 0x25; case 0x2A: return f | 0x26; case 0x2C: return f | 0x2B; }
#endif
    (void)id;
    return -1;
}
static int major387(void) { DWORD v = GetVersion(); return v & 0x80000000UL ? 0 : LOBYTE(LOWORD(v)); }
static FARPROC sys387(const char *n)
{
    HMODULE m = GetModuleHandleA("SHELL32.DLL"); FARPROC f;
    if (!m) m = LoadLibraryA("SHELL32.DLL");
    f = m ? GetProcAddress(m, n) : NULL;
    if (!f && n[2] == 'G' && n[5] == 'F') { m = LoadLibraryA("SHFOLDER.DLL"); f = m ? GetProcAddress(m, n) : NULL; }      /* SHGetFolderPath */
    return f;
}
REXAPI HRESULT WINAPI rexd_SHGetFolderPathW(HWND h, int id, HANDLE tok, DWORD fl, LPWSTR out)
{
    typedef HRESULT (WINAPI *P)(HWND, int, HANDLE, DWORD, LPWSTR); P f = major387() >= 5 ? (P)sys387("SHGetFolderPathW") : NULL; HRESULT r; int o;
    if (!f) return rex_SHGetFolderPathW(h, id, tok, fl, out);
    r = f(h, id, tok, fl, out);
    return FAILED(r) && (o = only387(id)) != -1 ? f(h, o, tok, fl, out) : r;
}
REXAPI HRESULT WINAPI rexd_SHGetFolderPathA(HWND h, int id, HANDLE tok, DWORD fl, LPSTR out)
{
    typedef HRESULT (WINAPI *P)(HWND, int, HANDLE, DWORD, LPSTR); P f = major387() >= 5 ? (P)sys387("SHGetFolderPathA") : NULL; HRESULT r; int o;
    if (!f) return rex_SHGetFolderPathA(h, id, tok, fl, out);
    r = f(h, id, tok, fl, out);
    return FAILED(r) && (o = only387(id)) != -1 ? f(h, o, tok, fl, out) : r;
}
REXAPI BOOL WINAPI rexd_SHGetSpecialFolderPathW(HWND h, LPWSTR out, int id, BOOL make)
{
    typedef BOOL (WINAPI *P)(HWND, LPWSTR, int, BOOL); P f = major387() >= 5 ? (P)sys387("SHGetSpecialFolderPathW") : NULL; int o;
    if (!f) return rex_SHGetSpecialFolderPathW(h, out, id, make);
    return f(h, out, id, make) || ((o = only387(id)) != -1 && f(h, out, o, make));
}
REXAPI BOOL WINAPI rexd_SHGetSpecialFolderPathA(HWND h, LPSTR out, int id, BOOL make)
{
    typedef BOOL (WINAPI *P)(HWND, LPSTR, int, BOOL); P f = major387() >= 5 ? (P)sys387("SHGetSpecialFolderPathA") : NULL; int o;
    if (!f) return rex_SHGetSpecialFolderPathA(h, out, id, make);
    return f(h, out, id, make) || ((o = only387(id)) != -1 && f(h, out, o, make));
}
