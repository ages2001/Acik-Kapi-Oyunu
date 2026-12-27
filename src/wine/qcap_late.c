/*
 * qcap_late.c - Video for Windows, looked for when QCAP.DLL compresses
 *               pictures; no filter for capture devices
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's capture filter works with the Linux system below it (v4l.c,
 * vfwcapture.c are left out: qcap.skip).  Windows NT 3.x has no AVICAP32.DLL,
 * and DEVENUM.DLL lists no capture devices there.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <vfw.h>
#include <vfwmsgs.h>

static FARPROC late(const char *name)
{
    static HMODULE m;
    if (!m) m = LoadLibraryA("msvfw32.dll");
    return m ? GetProcAddress(m, name) : NULL;
}
#define CALL(name, type, args, none) static type f; if (!f) f = (type)late(name); return f ? f args : none;
typedef HIC (VFWAPI *P_OPEN)(DWORD, DWORD, UINT);
typedef LRESULT (VFWAPI *P_CLOSE)(HIC);
typedef LRESULT (VFWAPI *P_GETINFO)(HIC, ICINFO *, DWORD);
typedef LRESULT (VFWAPI *P_SEND)(HIC, UINT, DWORD_PTR, DWORD_PTR);
HIC VFWAPI ICOpen(DWORD type, DWORD handler, UINT mode) { CALL("ICOpen", P_OPEN, (type, handler, mode), NULL) }
LRESULT VFWAPI ICClose(HIC h) { CALL("ICClose", P_CLOSE, (h), ICERR_BADHANDLE) }
LRESULT VFWAPI ICGetInfo(HIC h, ICINFO *i, DWORD n) { CALL("ICGetInfo", P_GETINFO, (h, i, n), 0) }
LRESULT VFWAPI ICSendMessage(HIC h, UINT msg, DWORD_PTR a, DWORD_PTR b) { CALL("ICSendMessage", P_SEND, (h, msg, a, b), ICERR_BADHANDLE) }
DWORD VFWAPIV ICCompress(HIC h, DWORD flags, LPBITMAPINFOHEADER out, LPVOID data, LPBITMAPINFOHEADER in, LPVOID bits, LPDWORD id, LPDWORD oflags,
                         LONG frame, DWORD size, DWORD quality, LPBITMAPINFOHEADER prev, LPVOID prevbits)
{
    ICCOMPRESS c = {flags, out, data, in, bits, id, oflags, frame, size, quality, prev, prevbits};
    return (DWORD)ICSendMessage(h, ICM_COMPRESS, (DWORD_PTR)&c, sizeof c);
}

HRESULT vfw_capture_create(IUnknown *outer, IUnknown **out) { if (out) *out = NULL; return VFW_E_NO_CAPTURE_HARDWARE; }
