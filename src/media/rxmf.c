/*
 * rxmf.c - REXMF.DLL: the transforms and media sources of Media Foundation
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001.  This program is free software; you can
 * redistribute it and/or modify it under the terms of the GNU General Public
 * License version 2 as published by the Free Software Foundation.
 *
 * MFPLAT.DLL and the others are frames without a codec: on Windows the decoders
 * lie in MSMPEG2VDEC.DLL, MSAUDDECMFT.DLL, WMADMOD.DLL, WMVDECOD.DLL, the
 * converters in RESAMPLEDMO.DLL, COLORCNV.DLL, MSVPROC.DLL and the file formats
 * in MFMP4SRCSNK.DLL, MFSRCSNK.DLL, MFASFSRCSNK.DLL.  This DLL has the classes
 * of all of them under Microsoft's class ids: Wine's transforms and media source
 * (dlls/winegstreamer of Wine 11.0) on REXMEDIA.DLL's codecs.  (MP3DMOD.DLL is
 * Wine's own, with its mpg123: tools/mkwine.sh.)
 *
 * From Wine (dlls/winegstreamer/main.c, LGPL 2.1 or later, Copyright 2010
 * Maarten Lankhorst for CodeWeavers, 2010 Aric Stewart, CodeWeavers, 2020
 * Zebediah Figura for CodeWeavers): the way from an IMFMediaType to struct
 * wg_media_type and back.
 */
#define EXTERN_GUID DEFINE_GUID
#include "initguid.h"
#include "gst_private.h"
#include "rpcproxy.h"
#include "gst_guids.h"
#include "wmcodecdsp.h"
#include "dmoreg.h"
#include "mfapi.h"
#include "mfidl.h"
#include "mferror.h"
#include "d3d9types.h"

WINE_DEFAULT_DEBUG_CHANNEL(mfplat);

DEFINE_GUID(GUID_NULL, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
DEFINE_GUID(MEDIASUBTYPE_VC1S,MAKEFOURCC('V','C','1','S'),0x0000,0x0010,0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71);
DEFINE_MEDIATYPE_GUID(rx_RAW_AAC, WAVE_FORMAT_RAW_AAC1);
DEFINE_GUID(rx_RGB32, D3DFMT_X8R8G8B8,0x524f,0x11ce,0x9f,0x53,0x00,0x20,0xaf,0x0b,0xa7,0x70);
DEFINE_GUID(rx_RGB24, D3DFMT_R8G8B8,0x524f,0x11ce,0x9f,0x53,0x00,0x20,0xaf,0x0b,0xa7,0x70);
DEFINE_GUID(rx_RGB565,D3DFMT_R5G6B5,0x524f,0x11ce,0x9f,0x53,0x00,0x20,0xaf,0x0b,0xa7,0x70);
DEFINE_GUID(rx_RGB555,D3DFMT_X1R5G5B5,0x524f,0x11ce,0x9f,0x53,0x00,0x20,0xaf,0x0b,0xa7,0x70);
DEFINE_GUID(rx_RGB8,  D3DFMT_P8,0x524f,0x11ce,0x9f,0x53,0x00,0x20,0xaf,0x0b,0xa7,0x70);
DEFINE_GUID(rx_mp4_handler, 0x271c3902,0x6095,0x4c45,0xa2,0x2f,0x20,0x09,0x18,0x16,0xee,0x9e);
DEFINE_GUID(rx_avi_handler, 0x7afa253e,0xf823,0x42f6,0xa5,0xd9,0x71,0x4b,0xde,0x46,0x74,0x12);
DEFINE_GUID(rx_wav_handler, 0x42c9b9f5,0x16fc,0x47ef,0xaf,0x22,0xda,0x05,0xf7,0xc8,0x42,0xe3);
DEFINE_GUID(rx_mp3_handler, 0xa82e50ba,0x8e92,0x41eb,0x9d,0xf2,0x43,0x3f,0x50,0xec,0x29,0x93);
DEFINE_GUID(rx_asf_handler, 0x41457294,0x644c,0x4298,0xa2,0x8a,0xbd,0x69,0xf2,0xc0,0xcf,0x3b);

/* REXMEDIA.DLL */
HRESULT rx_mf_create(const struct wg_media_type *in, const struct wg_media_type *out, const struct wg_transform_attrs *attrs, wg_transform_t *transform);
HRESULT rx_mf_output(wg_transform_t transform, struct wg_media_type *type);
HRESULT rx_mf_set_output(wg_transform_t transform, const struct wg_media_type *type);

/* ---- IMFMediaType <-> the backend's media type (Wine) ---- */
static HRESULT video_format_from_media_type(IMFMediaType *media_type, MFVIDEOFORMAT **format, UINT32 *format_size)
{
    GUID subtype;
    HRESULT hr;

    if (FAILED(hr = IMFMediaType_GetGUID(media_type, &MF_MT_SUBTYPE, &subtype)))
        return hr;
    if (FAILED(hr = MFCreateMFVideoFormatFromMFMediaType(media_type, format, format_size)))
        return hr;

    /* fixup MPEG video formats here, so we can consistently use MFVIDEOFORMAT internally */
    if (IsEqualGUID(&subtype, &MEDIASUBTYPE_MPEG1Payload)
            || IsEqualGUID(&subtype, &MEDIASUBTYPE_MPEG1Packet)
            || IsEqualGUID(&subtype, &MEDIASUBTYPE_MPEG2_VIDEO))
    {
        struct mpeg_video_format *mpeg;
        UINT32 mpeg_size, len;

        if (FAILED(IMFMediaType_GetBlobSize(media_type, &MF_MT_MPEG_SEQUENCE_HEADER, &len)))
            len = 0;
        mpeg_size = offsetof(struct mpeg_video_format, sequence_header[len]);

        if ((mpeg = CoTaskMemAlloc(mpeg_size)))
        {
            memset(mpeg, 0, mpeg_size);
            mpeg->hdr = **format;

            IMFMediaType_GetBlob(media_type, &MF_MT_MPEG_SEQUENCE_HEADER, mpeg->sequence_header, len, NULL);
            IMFMediaType_GetUINT32(media_type, &MF_MT_MPEG_START_TIME_CODE, (UINT32 *)&mpeg->start_time_code);
            IMFMediaType_GetUINT32(media_type, &MF_MT_MPEG2_PROFILE, &mpeg->profile);
            IMFMediaType_GetUINT32(media_type, &MF_MT_MPEG2_LEVEL, &mpeg->level);
            IMFMediaType_GetUINT32(media_type, &MF_MT_MPEG2_FLAGS, &mpeg->flags);

            CoTaskMemFree(*format);
            *format = &mpeg->hdr;
            *format_size = mpeg_size;
        }
    }

    return hr;
}

static HRESULT wg_media_type_from_mf(IMFMediaType *media_type, struct wg_media_type *wg_media_type)
{
    HRESULT hr;

    if (FAILED(hr = IMFMediaType_GetMajorType(media_type, &wg_media_type->major)))
        return hr;

    if (IsEqualGUID(&wg_media_type->major, &MFMediaType_Video))
        return video_format_from_media_type(media_type, &wg_media_type->u.video,
                &wg_media_type->format_size);
    if (IsEqualGUID(&wg_media_type->major, &MFMediaType_Audio))
        return MFCreateWaveFormatExFromMFMediaType(media_type, &wg_media_type->u.audio,
                &wg_media_type->format_size, 0);

    FIXME("Unsupported major type %s\n", debugstr_guid(&wg_media_type->major));
    return E_NOTIMPL;
}

static HRESULT wg_media_type_to_mf(const struct wg_media_type *type, IMFMediaType **media_type)
{
    if (IsEqualGUID(&type->major, &MFMediaType_Video))
        return MFCreateVideoMediaType(type->u.video, (IMFVideoMediaType **)media_type);
    if (IsEqualGUID(&type->major, &MFMediaType_Audio))
        return MFCreateAudioMediaType(type->u.audio, (IMFAudioMediaType **)media_type);
    return E_NOTIMPL;
}

HRESULT wg_transform_create_mf(IMFMediaType *input_type, IMFMediaType *output_type,
        const struct wg_transform_attrs *attrs, wg_transform_t *transform)
{
    struct wg_media_type in = {{0}}, out = {{0}};
    HRESULT hr;

    *transform = 0;
    if (SUCCEEDED(hr = wg_media_type_from_mf(input_type, &in)) && SUCCEEDED(hr = wg_media_type_from_mf(output_type, &out)))
        hr = rx_mf_create(&in, &out, attrs, transform);
    CoTaskMemFree(in.u.format);
    CoTaskMemFree(out.u.format);
    if (FAILED(hr)) WARN("No transform, hr %#lx.\n", hr);
    return hr;
}

HRESULT wg_transform_get_output_type(wg_transform_t transform, IMFMediaType **media_type)
{
    struct wg_media_type type = {{0}};
    HRESULT hr;

    if (SUCCEEDED(hr = rx_mf_output(transform, &type)))
        hr = wg_media_type_to_mf(&type, media_type);
    CoTaskMemFree(type.u.format);
    return hr;
}

HRESULT wg_transform_set_output_type(wg_transform_t transform, IMFMediaType *media_type)
{
    struct wg_media_type type = {{0}};
    HRESULT hr;

    if (SUCCEEDED(hr = wg_media_type_from_mf(media_type, &type)))
        hr = rx_mf_set_output(transform, &type);
    CoTaskMemFree(type.u.format);
    return hr;
}

/* (Wine's sources grow their arrays with it) */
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
unsigned int wg_format_get_stride(const struct wg_format *format)                /* bytes of a line (of the first plane) */
{
    unsigned int width = format->u.video.width;
    switch (format->u.video.format)
    {
    case WG_VIDEO_FORMAT_AYUV: case WG_VIDEO_FORMAT_BGRA: case WG_VIDEO_FORMAT_BGRx: case WG_VIDEO_FORMAT_RGBA: return width * 4;
    case WG_VIDEO_FORMAT_BGR: return (width * 3 + 3) & ~3;
    case WG_VIDEO_FORMAT_UYVY: case WG_VIDEO_FORMAT_YUY2: case WG_VIDEO_FORMAT_YVYU: case WG_VIDEO_FORMAT_RGB15: case WG_VIDEO_FORMAT_RGB16: return (width * 2 + 3) & ~3;
    case WG_VIDEO_FORMAT_I420: case WG_VIDEO_FORMAT_NV12: case WG_VIDEO_FORMAT_YV12: return (width + 3) & ~3;
    default: return 0;
    }
}

/* (MF.DLL's, for the H.264 decoder's surfaces of a graphics card: asked for when it is wanted) */
HRESULT WINAPI MFCreateSampleCopierMFT(IMFTransform **out)
{
    HMODULE m = LoadLibraryA("MF.DLL"); HRESULT (WINAPI *p)(IMFTransform **) = m ? (void *)GetProcAddress(m, "MFCreateSampleCopierMFT") : NULL;
    return p ? p(out) : HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
}
/* (only the encoder of Wine's asks this; there is none here) */
BOOL init_gstreamer(void) { return TRUE; }

/* ---- the classes ---- */
typedef struct { IClassFactory iface; HRESULT (*make)(REFIID iid, void **out); HRESULT (*agg)(IUnknown *outer, IUnknown **out); const GUID *id; const WCHAR *name; } CF;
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
    if (f->make) return outer ? CLASS_E_NOAGGREGATION : f->make(iid, out);
    if (outer && !IsEqualGUID(iid, &IID_IUnknown)) return E_NOINTERFACE;
    if (FAILED(hr = f->agg(outer, &u))) return hr;
    if (outer) { *out = u; return S_OK; }
    hr = IUnknown_QueryInterface(u, iid, out);
    IUnknown_Release(u);
    return hr;
}
static HRESULT WINAPI cf_LockServer(IClassFactory *iface, BOOL lock) { return S_OK; }
static const IClassFactoryVtbl cf_vtbl = {cf_QueryInterface, cf_AddRef, cf_Release, cf_CreateInstance, cf_LockServer};
static CF g_cf[] =
{
    {{&cf_vtbl}, h264_decoder_create, NULL, &CLSID_MSH264DecoderMFT, L"Microsoft H264 Video Decoder MFT"},
    {{&cf_vtbl}, aac_decoder_create, NULL, &CLSID_MSAACDecMFT, L"Microsoft AAC Audio Decoder MFT"},
    {{&cf_vtbl}, NULL, wma_decoder_create, &CLSID_WMADecMediaObject, L"WMAudio Decoder MFT"},
    {{&cf_vtbl}, NULL, wmv_decoder_create, &CLSID_WMVDecoderMFT, L"WMVideo Decoder MFT"},
    {{&cf_vtbl}, NULL, resampler_create, &CLSID_CResamplerMediaObject, L"Resampler MFT"},
    {{&cf_vtbl}, NULL, color_convert_create, &CLSID_CColorConvertDMO, L"Color Converter MFT"},
    {{&cf_vtbl}, video_processor_create, NULL, &CLSID_VideoProcessorMFT, L"Microsoft Video Processor MFT"},
    {{&cf_vtbl}, gstreamer_byte_stream_handler_create, NULL, &rx_mp4_handler, L"MPEG4 Byte Stream Handler"},
    {{&cf_vtbl}, gstreamer_byte_stream_handler_create, NULL, &rx_avi_handler, L"AVI Byte Stream Handler"},
    {{&cf_vtbl}, gstreamer_byte_stream_handler_create, NULL, &rx_wav_handler, L"WAV Byte Stream Handler"},
    {{&cf_vtbl}, gstreamer_byte_stream_handler_create, NULL, &rx_mp3_handler, L"MP3 Byte Stream Handler"},
    {{&cf_vtbl}, gstreamer_byte_stream_handler_create, NULL, &rx_asf_handler, L"ASF Byte Stream Handler"},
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
HRESULT WINAPI DllCanUnloadNow(void) { return S_FALSE; }                                   /* (once used it stays) */

/* ---- registration: what Windows' own DLLs write (Wine's DllRegisterServer of msmpeg2vdec, msauddecmft, ...) ---- */
#define V(x) {MFMediaType_Video, x}
#define A(x) {MFMediaType_Audio, x}
static HRESULT transforms(BOOL in)
{
    static const MFT_REGISTER_TYPE_INFO h264_in[] = {V(MFVideoFormat_H264), V(MFVideoFormat_H264_ES)},
        h264_out[] = {V(MFVideoFormat_NV12), V(MFVideoFormat_YV12), V(MFVideoFormat_IYUV), V(MFVideoFormat_I420), V(MFVideoFormat_YUY2)},
        aac_in[] = {A(MFAudioFormat_AAC), A(rx_RAW_AAC), A(MFAudioFormat_ADTS)}, float_pcm[] = {A(MFAudioFormat_Float), A(MFAudioFormat_PCM)},
        pcm_float[] = {A(MFAudioFormat_PCM), A(MFAudioFormat_Float)},
        wma_in[] = {A(MEDIASUBTYPE_MSAUDIO1), A(MFAudioFormat_WMAudioV8), A(MFAudioFormat_WMAudioV9), A(MFAudioFormat_WMAudio_Lossless)},
        wmv_in[] = {V(MFVideoFormat_WMV1), V(MFVideoFormat_WMV2), V(MFVideoFormat_WMV3), V(MEDIASUBTYPE_WMVP), V(MEDIASUBTYPE_WVP2), V(MEDIASUBTYPE_WMVR), V(MEDIASUBTYPE_WMVA), V(MFVideoFormat_WVC1), V(MEDIASUBTYPE_VC1S)},
        wmv_out[] = {V(MFVideoFormat_YV12), V(MFVideoFormat_YUY2), V(MFVideoFormat_UYVY), V(MFVideoFormat_YVYU), V(MFVideoFormat_NV11), V(MFVideoFormat_NV12), V(rx_RGB32), V(rx_RGB24), V(rx_RGB565), V(rx_RGB555), V(rx_RGB8)},
        cc[] = {V(MFVideoFormat_YV12), V(MFVideoFormat_YUY2), V(MFVideoFormat_UYVY), V(MFVideoFormat_AYUV), V(MFVideoFormat_NV12), V(rx_RGB32), V(rx_RGB565), V(MFVideoFormat_I420), V(MFVideoFormat_IYUV), V(MFVideoFormat_YVYU), V(rx_RGB24), V(rx_RGB555)},
        vp[] = {V(MFVideoFormat_IYUV), V(MFVideoFormat_YV12), V(MFVideoFormat_NV12), V(MFVideoFormat_YUY2), V(MFVideoFormat_ARGB32), V(MFVideoFormat_RGB32), V(MFVideoFormat_AYUV), V(MFVideoFormat_UYVY), V(MFVideoFormat_RGB24), V(MFVideoFormat_RGB555), V(MFVideoFormat_RGB565), V(MFVideoFormat_I420), V(MFVideoFormat_YVYU)};
    static const struct { unsigned cf; const GUID *cat; const MFT_REGISTER_TYPE_INFO *in; unsigned nin; const MFT_REGISTER_TYPE_INFO *out; unsigned nout; } t[] =
    {
        {0, &MFT_CATEGORY_VIDEO_DECODER, h264_in, ARRAY_SIZE(h264_in), h264_out, ARRAY_SIZE(h264_out)}, {1, &MFT_CATEGORY_AUDIO_DECODER, aac_in, ARRAY_SIZE(aac_in), float_pcm, 2},
        {2, &MFT_CATEGORY_AUDIO_DECODER, wma_in, ARRAY_SIZE(wma_in), pcm_float, 2},
        {3, &MFT_CATEGORY_VIDEO_DECODER, wmv_in, ARRAY_SIZE(wmv_in), wmv_out, ARRAY_SIZE(wmv_out)}, {4, &MFT_CATEGORY_AUDIO_EFFECT, pcm_float, 2, pcm_float, 2},
        {5, &MFT_CATEGORY_VIDEO_EFFECT, cc, ARRAY_SIZE(cc), cc, ARRAY_SIZE(cc)}, {6, &MFT_CATEGORY_VIDEO_PROCESSOR, vp, ARRAY_SIZE(vp), vp, ARRAY_SIZE(vp)},
    };
    HRESULT hr = S_OK, r; unsigned i;
    for (i = 0; i < ARRAY_SIZE(t); i++)
    {
        r = in ? MFTRegister(*g_cf[t[i].cf].id, *t[i].cat, (WCHAR *)g_cf[t[i].cf].name, MFT_ENUM_FLAG_SYNCMFT, t[i].nin, (MFT_REGISTER_TYPE_INFO *)t[i].in, t[i].nout, (MFT_REGISTER_TYPE_INFO *)t[i].out, NULL)
               : MFTUnregister(*g_cf[t[i].cf].id);
        if (FAILED(r)) hr = r;
    }
    return hr;
}
#undef V
#undef A
static void clsid_text(const GUID *g, WCHAR *s)
{
    wsprintfW(s, L"{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}
static BOOL value(HKEY root, const WCHAR *path, const WCHAR *name, const WCHAR *text)
{
    HKEY k; DWORD d; LONG r;
    if (RegCreateKeyExW(root, path, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &d)) return FALSE;
    r = RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)text, (lstrlenW(text) + 1) * sizeof(WCHAR));
    RegCloseKey(k);
    return !r;
}
static HRESULT classes(BOOL in)
{
    static const struct { const GUID *id; const WCHAR *name, *kinds; } h[] =
    {
        {&rx_mp4_handler, L"MPEG4 Byte Stream Handler", L".3g2\0.3gp\0.3gp2\0.3gpp\0.m4a\0.m4v\0.mov\0.mp4\0.mp4v\0.uvu\0audio/3gpp\0audio/3gpp2\0audio/mp4\0audio/MP4A-LATM\0audio/x-m4a\0video/3gpp\0video/3gpp2\0video/mp4\0video/vnd.dece.mp4\0video/x-m4v\0"},
        {&rx_avi_handler, L"AVI Byte Stream Handler", L".avi\0video/avi\0video/msvideo\0video/x-msvideo\0"},
        {&rx_wav_handler, L"WAV Byte Stream Handler", L".wav\0audio/wav\0audio/x-wav\0"},
        {&rx_mp3_handler, L"MP3 Byte Stream Handler", L".mp3\0audio/mp3\0audio/mpeg\0audio/x-mp3\0audio/x-mpeg\0"},
        {&rx_asf_handler, L"ASF Byte Stream Handler", L".asf\0.wm\0.wma\0.wmv\0audio/x-ms-wma\0video/x-ms-asf\0video/x-ms-wm\0video/x-ms-wmv\0"},
    };
    WCHAR file[MAX_PATH], id[40], path[160]; const WCHAR *k; unsigned i; HKEY key; BOOL ok = TRUE; MEMORY_BASIC_INFORMATION mi;
    VirtualQuery(classes, &mi, sizeof mi);
    if (!GetModuleFileNameW(mi.AllocationBase, file, MAX_PATH)) return E_FAIL;
    for (i = 0; i < ARRAY_SIZE(g_cf); i++)
    {
        clsid_text(g_cf[i].id, id); lstrcpyW(path, L"CLSID\\"); lstrcatW(path, id);
        if (in) ok &= value(HKEY_CLASSES_ROOT, path, NULL, g_cf[i].name);
        lstrcatW(path, L"\\InprocServer32");
        if (in) ok &= value(HKEY_CLASSES_ROOT, path, NULL, file) && value(HKEY_CLASSES_ROOT, path, L"ThreadingModel", L"Both");
        else { RegDeleteKeyW(HKEY_CLASSES_ROOT, path); path[lstrlenW(path) - 15] = 0; RegDeleteKeyW(HKEY_CLASSES_ROOT, path); }
    }
    for (i = 0; i < ARRAY_SIZE(h); i++) for (clsid_text(h[i].id, id), k = h[i].kinds; *k; k += lstrlenW(k) + 1)
    {
        lstrcpyW(path, L"Software\\Microsoft\\Windows Media Foundation\\ByteStreamHandlers\\"); lstrcatW(path, k);
        if (in) ok &= value(HKEY_LOCAL_MACHINE, path, id, h[i].name);
        else if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_READ | KEY_WRITE, &key)) { RegDeleteValueW(key, id); RegCloseKey(key); RegDeleteKeyW(HKEY_LOCAL_MACHINE, path); }
    }
    return ok ? S_OK : SELFREG_E_CLASS;
}
HRESULT WINAPI DllRegisterServer(void) { HRESULT hr = classes(TRUE), r = transforms(TRUE); return FAILED(hr) ? hr : r; }
HRESULT WINAPI DllUnregisterServer(void) { transforms(FALSE); classes(FALSE); return S_OK; }

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, LPVOID r) { if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(inst); return TRUE; }
