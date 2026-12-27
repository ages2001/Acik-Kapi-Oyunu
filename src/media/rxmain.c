/*
 * rxmain.c - REXMEDIA.DLL: its classes and their registration
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001.  This program is free software; you can
 * redistribute it and/or modify it under the terms of the GNU General Public
 * License version 2 as published by the Free Software Foundation.
 *
 * The class ids {272BFBFB-...} and so on are the ones under which Wine's
 * QUARTZ.DLL asks for the filters behind the splitters and decoders of
 * DirectShow (parser.c, decoder.c).
 */
#define EXTERN_GUID DEFINE_GUID
#include "initguid.h"
#include "gst_private.h"
#include "rpcproxy.h"
#include "gst_guids.h"
#include "wmcodecdsp.h"
#include "mfapi.h"
#include "rxmedia.h"

WINE_DEFAULT_DEBUG_CHANNEL(quartz);

DEFINE_GUID(GUID_NULL, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
DEFINE_GUID(CLSID_rx_avi_splitter, 0x272bfbfb, 0x50d0, 0x4078, 0xb6, 0x00, 0x1e, 0x95, 0x9c, 0x30, 0x13, 0x37);
DEFINE_GUID(CLSID_rx_mpeg_audio_decoder, 0xc9f285f8, 0x4380, 0x4121, 0x97, 0x1f, 0x49, 0xa9, 0x53, 0x16, 0xc2, 0x7b);
DEFINE_GUID(CLSID_rx_mpeg_video_decoder, 0x5ed2e5f6, 0xbf3e, 0x4180, 0x83, 0xa4, 0x48, 0x47, 0xcc, 0x5b, 0x4e, 0xa3);
DEFINE_GUID(CLSID_rx_mp3_decoder, 0x84cd8e3e, 0xb221, 0x434a, 0x88, 0x82, 0x9d, 0x6c, 0x8d, 0xf4, 0x90, 0xe1);
DEFINE_GUID(CLSID_rx_mpeg1_splitter, 0xa8edbf98, 0x2442, 0x42c5, 0x85, 0xa1, 0xab, 0x05, 0xa5, 0x80, 0xdf, 0x53);
DEFINE_GUID(CLSID_rx_wave_parser, 0x3f839ec7, 0x5ea6, 0x49e1, 0x80, 0xc2, 0x1e, 0xa3, 0x00, 0xf8, 0xb0, 0xe0);

const GUID IID_RxWholeFrames = {0x3b1f6e52, 0x8c0d, 0x4d7a, {0x9e, 0x35, 0x52, 0x45, 0x58, 0x4d, 0x45, 0x44}};
static LONG g_objects;                                   /* (class factories only: filters keep the DLL by their own references) */

typedef struct { IClassFactory iface; HRESULT (*make)(IUnknown *outer, IUnknown **out); const GUID *id; } CF;
static HRESULT WINAPI cf_QueryInterface(IClassFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IClassFactory)) { *out = iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI cf_AddRef(IClassFactory *iface) { return 2; }
static ULONG WINAPI cf_Release(IClassFactory *iface) { return 1; }
static HRESULT WINAPI cf_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID iid, void **out)
{
    CF *f = CONTAINING_RECORD(iface, CF, iface); IUnknown *u; HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (outer && !IsEqualGUID(iid, &IID_IUnknown)) return E_NOINTERFACE;
    if (FAILED(hr = f->make(outer, &u))) return hr;
    InterlockedIncrement(&g_objects);
    hr = IUnknown_QueryInterface(u, iid, out);
    IUnknown_Release(u);
    return hr;
}
static HRESULT WINAPI cf_LockServer(IClassFactory *iface, BOOL lock) { return S_OK; }
static const IClassFactoryVtbl cf_vtbl = {cf_QueryInterface, cf_AddRef, cf_Release, cf_CreateInstance, cf_LockServer};
static CF g_cf[] =
{
    {{&cf_vtbl}, decodebin_parser_create, &CLSID_decodebin_parser}, {{&cf_vtbl}, avi_splitter_create, &CLSID_rx_avi_splitter},
    {{&cf_vtbl}, mpeg_splitter_create, &CLSID_rx_mpeg1_splitter}, {{&cf_vtbl}, wave_parser_create, &CLSID_rx_wave_parser},
    {{&cf_vtbl}, mpeg_audio_codec_create, &CLSID_rx_mpeg_audio_decoder}, {{&cf_vtbl}, mpeg_video_codec_create, &CLSID_rx_mpeg_video_decoder},
    {{&cf_vtbl}, mpeg_layer3_decoder_create, &CLSID_rx_mp3_decoder}, {{&cf_vtbl}, mpeg_layer3_decoder_create, &CLSID_mpeg_layer3_decoder},
};
HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **out)
{
    unsigned i;
    if (!out) return E_POINTER;
    *out = NULL;
    for (i = 0; i < ARRAY_SIZE(g_cf); i++) if (IsEqualGUID(clsid, g_cf[i].id)) return cf_QueryInterface(&g_cf[i].iface, iid, out);
    WARN("No class %s.\n", debugstr_guid(clsid));
    return CLASS_E_CLASSNOTAVAILABLE;
}
HRESULT WINAPI DllCanUnloadNow(void) { return g_objects ? S_FALSE : S_OK; }       /* (once used it stays) */

/* ---- registration: classes from the script in the resources, filters by the filter mapper ---- */
static const REGPINTYPES t_stream = {&MEDIATYPE_Stream, &GUID_NULL}, t_audio = {&MEDIATYPE_Audio, &GUID_NULL}, t_video = {&MEDIATYPE_Video, &GUID_NULL};
static const REGFILTERPINS2 p_any[] =
{
    {.nMediaTypes = 1, .lpMediaType = &t_stream},
    {.dwFlags = REG_PINFLAG_B_OUTPUT, .nMediaTypes = 1, .lpMediaType = &t_audio},
    {.dwFlags = REG_PINFLAG_B_OUTPUT, .nMediaTypes = 1, .lpMediaType = &t_video},
};
static const REGFILTER2 r_any = {.dwVersion = 2, .dwMerit = MERIT_NORMAL - 1, .cPins2 = ARRAY_SIZE(p_any), .rgPins2 = p_any};
static const GUID sub_mp3 = {WAVE_FORMAT_MPEGLAYER3, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
static const REGPINTYPES t_mp3 = {&MEDIATYPE_Audio, &sub_mp3}, t_pcm = {&MEDIATYPE_Audio, &MEDIASUBTYPE_PCM};
static const REGFILTERPINS2 p_mp3[] = {{.nMediaTypes = 1, .lpMediaType = &t_mp3}, {.dwFlags = REG_PINFLAG_B_OUTPUT, .nMediaTypes = 1, .lpMediaType = &t_pcm}};
static const REGFILTER2 r_mp3 = {.dwVersion = 2, .dwMerit = 0x00810000, .cPins2 = ARRAY_SIZE(p_mp3), .rgPins2 = p_mp3};
static const struct { const GUID *id; const WCHAR *name; const REGFILTER2 *reg; } g_filters[] =
{
    {&CLSID_decodebin_parser, L"Media Files (RetroExtender)", &r_any}, {&CLSID_mpeg_layer3_decoder, L"MPEG Layer-3 Decoder", &r_mp3},
};
HRESULT __cdecl __wine_register_resources(void);
HRESULT __cdecl __wine_unregister_resources(void);
static HRESULT filters(BOOL in)
{
    IFilterMapper2 *m; HRESULT hr = CoCreateInstance(&CLSID_FilterMapper2, NULL, CLSCTX_INPROC_SERVER, &IID_IFilterMapper2, (void **)&m); unsigned i;
    if (FAILED(hr)) return hr;
    for (i = 0; i < ARRAY_SIZE(g_filters) && SUCCEEDED(hr); i++)
        hr = in ? IFilterMapper2_RegisterFilter(m, g_filters[i].id, g_filters[i].name, NULL, NULL, NULL, g_filters[i].reg) : IFilterMapper2_UnregisterFilter(m, NULL, NULL, g_filters[i].id);
    IFilterMapper2_Release(m);
    return hr;
}
HRESULT WINAPI DllRegisterServer(void) { HRESULT hr = __wine_register_resources(); return FAILED(hr) ? hr : filters(TRUE); }
HRESULT WINAPI DllUnregisterServer(void) { filters(FALSE); return __wine_unregister_resources(); }

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, LPVOID r)
{
    if (why == DLL_PROCESS_ATTACH) { DisableThreadLibraryCalls(inst); rx_backend_init(); }
    return TRUE;
}

/* (Wine's sources of the filters grow their arrays with it) */
bool array_reserve(void **elements, size_t *capacity, size_t count, size_t size)
{
    size_t n = *capacity > 4 ? *capacity : 4; void *p;
    if (count <= *capacity) return true;
    if (count > ~(size_t)0 / size / 2) return false;
    while (n < count) n *= 2;
    if (!(p = realloc(*elements, n * size))) return false;
    *elements = p; *capacity = n;
    return true;
}
bool wg_video_format_is_rgb(enum wg_video_format f)
{
    return f == WG_VIDEO_FORMAT_BGRA || f == WG_VIDEO_FORMAT_BGRx || f == WG_VIDEO_FORMAT_BGR || f == WG_VIDEO_FORMAT_RGB15 || f == WG_VIDEO_FORMAT_RGB16 || f == WG_VIDEO_FORMAT_RGBA;
}
