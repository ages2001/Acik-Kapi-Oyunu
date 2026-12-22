/*
 * shimapi120.c - REXSHIM batch 120: DirectX entry points -> REXDX.DLL
 * by ages2001
 *
 * Bound only where the system's own DLL is absent or lacks the function
 * (Windows NT 3.x has no DirectX at all, NT 4.0 ends at DirectX 3, Windows 95
 * has none until it is installed).  RetroExtender's DirectX is a DLL of its
 * own (src/dx): it is loaded when a program really asks for DirectX - from
 * beside the program, or from RetroExtender's folder - and gets the call.
 * Without it (a package that leaves it out) the answer is that there is no
 * such device, and a program with a fallback takes it.
 *
 * LoadLibrary("d3d9.dll") and the like get REXDX.DLL itself (REXCORE,
 * include/rexdlls.h).
 */
#include <windows.h>
#include "rex.h"
#define REXAPI

static FARPROC dx(const char *fn)
{
    static HMODULE m; static int tried;
    if (!m && !tried) {
        m = LoadLibraryA("REXDX.DLL");
        if (!m) {
            char own[MAX_PATH]; int k = (int)GetEnvironmentVariableA("REX_LDR", own, MAX_PATH - 16);
            if (k > 0 && k < MAX_PATH - 16) {
                while (k > 0 && own[k - 1] != '\\') k--;
                lstrcpyA(own + k, "REXDX.DLL");
                if (k > 0 && GetFileAttributesA(own) != 0xFFFFFFFFUL) m = LoadLibraryA(own);
            }
        }
        tried = 1;
    }
    return m ? GetProcAddress(m, fn) : NULL;
}
#define RX_DSERR_NODRIVER ((HRESULT)0x88780078L)
#define RX_DDERR_NODD     ((HRESULT)0x887600DEL)     /* DDERR_NODIRECTDRAWSUPPORT */
#define RX_DIERR_NODEV    ((HRESULT)0x80040154L)     /* DIERR_DEVICENOTREG */
#define FWD(name, proto, args, out, none) \
    REXAPI HRESULT WINAPI rex_##name proto \
    { \
        typedef HRESULT (WINAPI *P) proto; P fn_ = (P)dx(#name); \
        if (fn_) return fn_ args; \
        out; \
        return none; \
    }
#define NUL(p) if (p) *(p) = NULL
FWD(DirectSoundCreate, (const GUID *g, void **o, void *u), (g, o, u), NUL(o), RX_DSERR_NODRIVER)
FWD(DirectSoundCreate8, (const GUID *g, void **o, void *u), (g, o, u), NUL(o), RX_DSERR_NODRIVER)
FWD(DirectSoundCaptureCreate, (const GUID *g, void **o, void *u), (g, o, u), NUL(o), RX_DSERR_NODRIVER)
FWD(DirectSoundCaptureCreate8, (const GUID *g, void **o, void *u), (g, o, u), NUL(o), RX_DSERR_NODRIVER)
FWD(DirectSoundEnumerateA, (void *cb, void *c), (cb, c), (void)0, RX_DSERR_NODRIVER)
FWD(DirectSoundEnumerateW, (void *cb, void *c), (cb, c), (void)0, RX_DSERR_NODRIVER)
FWD(DirectSoundCaptureEnumerateA, (void *cb, void *c), (cb, c), (void)0, RX_DSERR_NODRIVER)
FWD(DirectSoundCaptureEnumerateW, (void *cb, void *c), (cb, c), (void)0, RX_DSERR_NODRIVER)
FWD(DirectDrawCreate, (GUID *g, void **o, void *u), (g, o, u), NUL(o), RX_DDERR_NODD)
FWD(DirectDrawCreateEx, (GUID *g, void **o, const GUID *i, void *u), (g, o, i, u), NUL(o), RX_DDERR_NODD)
FWD(DirectDrawCreateClipper, (DWORD f, void **o, void *u), (f, o, u), NUL(o), RX_DDERR_NODD)
FWD(DirectDrawEnumerateA, (void *cb, void *c), (cb, c), (void)0, RX_DDERR_NODD)
FWD(DirectDrawEnumerateW, (void *cb, void *c), (cb, c), (void)0, RX_DDERR_NODD)
FWD(DirectDrawEnumerateExA, (void *cb, void *c, DWORD f), (cb, c, f), (void)0, RX_DDERR_NODD)
FWD(DirectDrawEnumerateExW, (void *cb, void *c, DWORD f), (cb, c, f), (void)0, RX_DDERR_NODD)
FWD(DirectInputCreateA, (HINSTANCE h, DWORD v, void **o, void *u), (h, v, o, u), NUL(o), RX_DIERR_NODEV)
FWD(DirectInputCreateW, (HINSTANCE h, DWORD v, void **o, void *u), (h, v, o, u), NUL(o), RX_DIERR_NODEV)
FWD(DirectInputCreateEx, (HINSTANCE h, DWORD v, const GUID *i, void **o, void *u), (h, v, i, o, u), NUL(o), RX_DIERR_NODEV)
FWD(DirectInput8Create, (HINSTANCE h, DWORD v, const GUID *i, void **o, void *u), (h, v, i, o, u), NUL(o), RX_DIERR_NODEV)
REXAPI void *WINAPI rex_Direct3DCreate9(UINT sdk) { typedef void *(WINAPI *P)(UINT); P f = (P)dx("Direct3DCreate9"); return f ? f(sdk) : NULL; }
REXAPI void *WINAPI rex_Direct3DCreate8(UINT sdk) { typedef void *(WINAPI *P)(UINT); P f = (P)dx("Direct3DCreate8"); return f ? f(sdk) : NULL; }
