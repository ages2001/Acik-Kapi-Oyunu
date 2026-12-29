/*
 * RetroExtender - REX64: WINDOWSCODECS.DLL for x64 programs (Wine 11.0's, tools/mkwic64.sh): what is ours.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * The codecs are found by entries below HKEY_CLASSES_ROOT\CLSID, which a
 * set-up program makes.  Here nothing is installed for x64 programs, and the
 * classes root is the 32-bit programs' too: the list has a key of its own,
 * made at the first use.
 */
#define COBJMACROS
#include <stdarg.h>
#include "wicreg.h"
#include <objbase.h>
#define KEY L"Software\\RetroExtender\\REX64\\Codecs"
#define MADE 0x110001                                           /* Wine 11.0, first list */
HRESULT WINAPI DllRegisterServer(void);
static CRITICAL_SECTION cs; static HKEY root; static volatile LONG inited;
HKEY rex_classes(void)
{
    DWORD v = 0, n = sizeof v, t;
    if (InterlockedCompareExchange(&inited, 1, 0) == 0) { InitializeCriticalSection(&cs); inited = 2; } while (inited != 2) Sleep(0);
    EnterCriticalSection(&cs);
    if (!root)
    {
        if (RegCreateKeyExW(HKEY_CURRENT_USER, KEY, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &root, NULL) && RegOpenKeyExW(HKEY_CURRENT_USER, KEY, 0, KEY_READ, &root)) root = NULL;
        /* (DllRegisterServer comes back here and finds the key) */
        else if (RegQueryValueExW(root, L"Made", NULL, &t, (BYTE *)&v, &n) || v != MADE) { if (SUCCEEDED(DllRegisterServer())) { v = MADE; RegSetValueExW(root, L"Made", 0, REG_DWORD, (const BYTE *)&v, sizeof v); } }
    }
    LeaveCriticalSection(&cs); return root ? root : HKEY_CLASSES_ROOT;
}
/* (Wine's proxies for other processes: objects of x64 programs stay in theirs) */
HRESULT WINAPI WIC_DllGetClassObject(REFCLSID c, REFIID i, void **o) { if (o) *o = NULL; return CLASS_E_CLASSNOTAVAILABLE; }
HRESULT WINAPI WIC_DllRegisterServer(void) { return S_OK; }
HRESULT WINAPI WIC_DllUnregisterServer(void) { return S_OK; }
BOOL WINAPI WIC_DllMain(HINSTANCE h, DWORD why, void *r) { return TRUE; }
