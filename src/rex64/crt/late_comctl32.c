/* RetroExtender - REX64: COMCTL32.DLL for x64: names Wine's source takes from KERNELBASE and its library of ids
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <stdarg.h>
#define COBJMACROS
#include <initguid.h>
#include <windef.h>
#include <winbase.h>
#include <objbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <commctrl.h>
#include <commoncontrols.h>
int WINAPI StrCmpIW(const WCHAR *a, const WCHAR *b) { return lstrcmpiW(a, b); }
