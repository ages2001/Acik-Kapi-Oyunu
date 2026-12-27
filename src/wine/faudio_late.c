/*
 * faudio_late.c - what FAudio (XAUDIO2, XACTENGINE, XAPOFX) takes from Media
 *                 Foundation, found when a WMA sound is played
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Only the decoder of WMA sounds needs these; it makes the decoder object
 * first (CoCreateInstance) and gives up when there is none, so that a system
 * without Media Foundation never comes here.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>

static FARPROC mf(const char *n)
{
    static HMODULE m;
    if (!m) m = LoadLibraryA("mfplat.dll");
    return m ? GetProcAddress(m, n) : NULL;
}
#define GONE HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND)
HRESULT WINAPI MFCreateSample(void **o) { HRESULT (WINAPI *f)(void **) = (void *)mf("MFCreateSample"); *o = NULL; return f ? f(o) : GONE; }
HRESULT WINAPI MFCreateMemoryBuffer(DWORD n, void **o) { HRESULT (WINAPI *f)(DWORD, void **) = (void *)mf("MFCreateMemoryBuffer"); *o = NULL; return f ? f(n, o) : GONE; }
HRESULT WINAPI MFCreateMediaType(void **o) { HRESULT (WINAPI *f)(void **) = (void *)mf("MFCreateMediaType"); *o = NULL; return f ? f(o) : GONE; }
HRESULT WINAPI MFCreateAttributes(void **o, UINT32 n) { HRESULT (WINAPI *f)(void **, UINT32) = (void *)mf("MFCreateAttributes"); *o = NULL; return f ? f(o, n) : GONE; }
HRESULT WINAPI MFStartup(ULONG v, DWORD fl) { HRESULT (WINAPI *f)(ULONG, DWORD) = (void *)mf("MFStartup"); return f ? f(v, fl) : GONE; }
HRESULT WINAPI MFShutdown(void) { HRESULT (WINAPI *f)(void) = (void *)mf("MFShutdown"); return f ? f() : GONE; }
HRESULT WINAPI MFCreateSourceReaderFromURL(const WCHAR *u, void *a, void **o)
{
    HMODULE m = LoadLibraryA("mfreadwrite.dll"); HRESULT (WINAPI *f)(const WCHAR *, void *, void **) = m ? (void *)GetProcAddress(m, "MFCreateSourceReaderFromURL") : NULL;
    *o = NULL; return f ? f(u, a, o) : GONE;
}
