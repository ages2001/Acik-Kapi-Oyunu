/*
 * shimapi120.c - REXSHIM batch 120: DirectX entry points -> REXDX.DLL
 * by the Retro Driver Consortium (initial development: ages2001)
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
#include <string.h>
#include "rex.h"
#include "shimhost.h"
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
FWD(DirectSoundFullDuplexCreate, (const GUID *a, const GUID *b, void *c, void *e, HWND w, DWORD l, void **f, void **g, void **h, void *u), (a, b, c, e, w, l, f, g, h, u), if (f) *f = NULL; if (g) *g = NULL; NUL(h), RX_DSERR_NODRIVER)
/* GetDeviceID (DirectX 8; GoldWave 5.70 on Windows 2000): the devices are those of whoever creates them - playing (DirectSoundCreate8)
 * REXDX, recording the system's DSOUND.DLL where it has recording: its first device with a number of its own */
typedef struct { GUID g; int have; } CAP120;
static BOOL CALLBACK cap120(GUID *g, LPCSTR a, LPCSTR m, void *x) { CAP120 *c = (CAP120 *)x; (void)a; (void)m; if (!g) return TRUE; c->g = *g; c->have = 1; return FALSE; }
REXAPI HRESULT WINAPI rex_GetDeviceID(const GUID *s, GUID *d)
{
    typedef HRESULT (WINAPI *P)(const GUID *, GUID *); typedef HRESULT (WINAPI *PE)(void *, void *);
    static const BYTE rest[8] = { 0xAA, 0xF1, 0x4D, 0xDA, 0x8F, 0x2B, 0x5C, 0x03 };        /* {DEF0000n-9C6D-47ED-AAF1-4DDA8F2B5C03}: 0 play, 1 record, 2 and 3 the same for speech */
    P f; PE e; HMODULE m; CAP120 c;
    if (!s || !d) return (HRESULT)0x80070057L;
    if ((s->Data1 == 0xDEF00001UL || s->Data1 == 0xDEF00003UL) && s->Data2 == 0x9C6D && s->Data3 == 0x47ED && !memcmp(s->Data4, rest, 8)) {
        c.have = 0;
        if ((m = GetModuleHandleA("DSOUND.DLL")) != NULL && (e = (PE)GetProcAddress(m, "DirectSoundCaptureEnumerateA")) != NULL) e(cap120, &c);
        if (!c.have) return RX_DSERR_NODRIVER;
        *d = c.g; return S_OK;
    }
    f = (P)dx("GetDeviceID");
    return f ? f(s, d) : RX_DSERR_NODRIVER;
}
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
#define RX_DPERR_NOSP ((HRESULT)0x88770410L)          /* DPERR_NOSERVICEPROVIDER */
FWD(DirectPlayCreate, (const GUID *g, void **o, void *u), (g, o, u), NUL(o), RX_DPERR_NOSP)
FWD(DirectPlayEnumerateA, (void *cb, void *c), (cb, c), (void)0, RX_DPERR_NOSP)
FWD(DirectPlayEnumerateW, (void *cb, void *c), (cb, c), (void)0, RX_DPERR_NOSP)
FWD(DirectPlayLobbyCreateA, (const GUID *g, void **o, void *u, void *d, DWORD n), (g, o, u, d, n), NUL(o), RX_DPERR_NOSP)
FWD(DirectPlayLobbyCreateW, (const GUID *g, void **o, void *u, void *d, DWORD n), (g, o, u, d, n), NUL(o), RX_DPERR_NOSP)
REXAPI void *WINAPI rex_Direct3DCreate9(UINT sdk) { typedef void *(WINAPI *P)(UINT); P f = (P)dx("Direct3DCreate9"); return f ? f(sdk) : NULL; }
REXAPI void *WINAPI rex_Direct3DShaderValidatorCreate9(void) { typedef void *(WINAPI *P)(void); P f = (P)dx("Direct3DShaderValidatorCreate9"); return f ? f() : NULL; }
REXAPI void *WINAPI rex_Direct3DCreate8(UINT sdk) { typedef void *(WINAPI *P)(UINT); P f = (P)dx("Direct3DCreate8"); return f ? f(sdk) : NULL; }

/* The DirectX classes, which have no entry in the registry: their class
 * objects (shimapi280.c), and CoCreateInstance (shimapi16.c asks here before
 * it says that there is no such class) */
HRESULT rexsh_dx_class(const GUID *clsid, const GUID *iid, void **out)
{
    static const DWORD id[19] = { 0xD7B70EE0UL, 0x3C305196UL, 0x593817A0UL, 0x47D4D946UL, 0x3901CC3FUL, 0x25E609E0UL, 0x25E609E4UL,      /* DirectDraw, 7, clipper; DirectSound, 8; DirectInput, 8 */
                                  0xD1EB6D20UL, 0x2FE8F810UL, 0x636B9F10UL,                     /* DirectPlay, its lobby; DirectMusic */
                                  0xEF985E71UL, 0xDAFD8210UL, 0xEFE6629CUL, 0xEFCA3D92UL, 0xEF3E932CUL, 0xEF114C90UL, 0xEF011F79UL, 0x120CED89UL, 0x87FC0268UL };      /* DirectSound's nine effects */
    typedef HRESULT (WINAPI *P)(const GUID *, const GUID *, void **); P f; int k;
    for (k = 0; k < 19 && id[k] != clsid->Data1; k++) {}
    if (k == 19 || (f = (P)dx("DllGetClassObject")) == NULL || f(clsid, iid, out) < 0) { *out = NULL; return (HRESULT)0x80040154L; }      /* REGDB_E_CLASSNOTREG */
    return S_OK;
}
HRESULT rexsh_dx_create(const GUID *clsid, const GUID *iid, void **out)
{
    static const GUID fac = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    void *c = NULL; HRESULT h = rexsh_dx_class(clsid, &fac, &c);
    if (h < 0) return h;
    h = ((HRESULT (WINAPI *)(void *, void *, const GUID *, void **))(*(void ***)c)[3])(c, NULL, iid, out);
    ((ULONG (WINAPI *)(void *))(*(void ***)c)[2])(c);
    return h;
}
