/*
 * devenum_late.c - Video for Windows and DirectSound, looked for when
 *                  DEVENUM.DLL lists the codecs and devices
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.x has no AVICAP32.DLL and not every system has a MSVFW32.DLL
 * or DSOUND.DLL: then there are none of those devices and codecs to list.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <vfw.h>
#include <dsound.h>

static FARPROC late(HMODULE *m, const char *dll, const char *name)
{
    if (!*m) *m = LoadLibraryA(dll);
    return *m ? GetProcAddress(*m, name) : NULL;
}
static HMODULE vfw, cap, snd;
#define CALL(m, dll, name, type, args, none) static type f; if (!f) f = (type)late(&m, dll, name); return f ? f args : none;
typedef HIC (VFWAPI *P_OPEN)(DWORD, DWORD, UINT);
typedef LRESULT (VFWAPI *P_CLOSE)(HIC);
typedef LRESULT (VFWAPI *P_GETINFO)(HIC, ICINFO *, DWORD);
typedef BOOL (VFWAPI *P_INFO)(DWORD, DWORD, ICINFO *);
typedef BOOL (VFWAPI *P_CAP)(WORD, LPWSTR, INT, LPWSTR, INT);
HIC VFWAPI ICOpen(DWORD type, DWORD handler, UINT mode) { CALL(vfw, "msvfw32.dll", "ICOpen", P_OPEN, (type, handler, mode), NULL) }
LRESULT VFWAPI ICClose(HIC h) { CALL(vfw, "msvfw32.dll", "ICClose", P_CLOSE, (h), ICERR_BADHANDLE) }
LRESULT VFWAPI ICGetInfo(HIC h, ICINFO *i, DWORD n) { CALL(vfw, "msvfw32.dll", "ICGetInfo", P_GETINFO, (h, i, n), 0) }
BOOL VFWAPI ICInfo(DWORD type, DWORD handler, ICINFO *i) { CALL(vfw, "msvfw32.dll", "ICInfo", P_INFO, (type, handler, i), FALSE) }
BOOL VFWAPI capGetDriverDescriptionW(WORD i, LPWSTR name, INT cn, LPWSTR ver, INT cv) { CALL(cap, "avicap32.dll", "capGetDriverDescriptionW", P_CAP, (i, name, cn, ver, cv), FALSE) }
typedef HRESULT (WINAPI *P_ENUM)(LPDSENUMCALLBACKW, void *);
HRESULT WINAPI DirectSoundEnumerateW(LPDSENUMCALLBACKW cb, void *ctx) { CALL(snd, "dsound.dll", "DirectSoundEnumerateW", P_ENUM, (cb, ctx), DSERR_NODRIVER) }
