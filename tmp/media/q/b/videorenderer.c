/*
 * Video Renderer (Fullscreen and Windowed using Direct Draw)
 *
 * Copyright 2004 Christian Costa
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include "quartz_private.h"

#include "uuids.h"
#include "vfwmsgs.h"
#include "amvideo.h"
#include "windef.h"
#include "winbase.h"
#include "dshow.h"
#include "evcode.h"
#include "strmif.h"
#include "ddraw.h"
#include "dvdmedia.h"

#include <assert.h>
#include <math.h>
#include "amvideo.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(quartz);

struct video_renderer
{
    struct strmbase_renderer renderer;
    struct video_window window;

    IOverlay IOverlay_iface;
    IQualProp IQualProp_iface;          /* RetroExtender */
    struct
    {
        int drawn, dropped;
        DWORD t0, last;                 /* when the first and the last one was drawn, ms */
        REFERENCE_TIME start, frame;    /* of the last sample; how long one lasts */
        double sync, sync2, gap, gap2;  /* sums for the averages, ms */
    } qual;

    LONG VideoWidth;
    LONG VideoHeight;
    LONG FullScreenMode;

    DWORD saved_style;
    RECT saved_rect;
};

static inline struct video_renderer *impl_from_video_window(struct video_window *iface)
{
    return CONTAINING_RECORD(iface, struct video_renderer, window);
}

static inline struct video_renderer *impl_from_strmbase_renderer(struct strmbase_renderer *iface)
{
    return CONTAINING_RECORD(iface, struct video_renderer, renderer);
}

static inline struct video_renderer *impl_from_IVideoWindow(IVideoWindow *iface)
{
    return CONTAINING_RECORD(iface, struct video_renderer, window.IVideoWindow_iface);
}

static const BITMAPINFOHEADER *get_bitmap_header(const AM_MEDIA_TYPE *mt)
{
    if (IsEqualGUID(&mt->formattype, &FORMAT_VideoInfo))
        return &((VIDEOINFOHEADER *)mt->pbFormat)->bmiHeader;
    else
        return &((VIDEOINFOHEADER2 *)mt->pbFormat)->bmiHeader;
}

static void VideoRenderer_AutoShowWindow(struct video_renderer *This)
{
    if (This->window.AutoShow)
        ShowWindow(This->window.hwnd, SW_SHOW);
}

/* RetroExtender: for IQualProp.  Pictures are left out in the decoder already
 * (it hears from the renderer how late it is): the gaps show them. */
static void count_picture(struct video_renderer *filter, IMediaSample *sample)
{
    REFERENCE_TIME start, stop, now; DWORD t = GetTickCount(); double d;

    if (FAILED(IMediaSample_GetTime(sample, &start, &stop)))
        return;
    if (filter->qual.drawn)
    {
        if (filter->qual.frame > 0 && start - filter->qual.start > filter->qual.frame * 3 / 2)
            filter->qual.dropped += (int)((start - filter->qual.start + filter->qual.frame / 2) / filter->qual.frame) - 1;
        d = t - filter->qual.last; filter->qual.gap += d; filter->qual.gap2 += d * d;
    }
    else
        filter->qual.t0 = t;
    if (stop > start)
        filter->qual.frame = stop - start;
    if (filter->renderer.filter.state == State_Running && filter->renderer.filter.clock
            && SUCCEEDED(IReferenceClock_GetTime(filter->renderer.filter.clock, &now)))
    {
        d = (double)(now - filter->renderer.stream_start - start) / 10000.0;
        filter->qual.sync += d; filter->qual.sync2 += d * d;
    }
    filter->qual.start = start; filter->qual.last = t; filter->qual.drawn++;
}

static HRESULT video_renderer_render(struct strmbase_renderer *iface, IMediaSample *pSample)
{
    struct video_renderer *filter = impl_from_strmbase_renderer(iface);
    RECT src = filter->window.src, dst = filter->window.dst;
    LPBYTE pbSrcStream = NULL;
    HRESULT hr;
    HDC dc;

    TRACE("filter %p, sample %p.\n", filter, pSample);
    count_picture(filter, pSample);

    hr = IMediaSample_GetPointer(pSample, &pbSrcStream);
    if (FAILED(hr))
    {
        ERR("Failed to get buffer pointer, hr %#lx.\n", hr);
        return hr;
    }

    /* RetroExtender: colours mixed where the display has 16 or 256, only what
     * has changed (quartz_screen.c) */
    if (rxq_show(filter->window.hwnd, get_bitmap_header(&filter->renderer.sink.pin.mt), pbSrcStream, &src, &dst))
        return S_OK;

    dc = GetDC(filter->window.hwnd);
    StretchDIBits(dc, dst.left, dst.top, dst.right - dst.left, dst.bottom - dst.top,
            src.left, src.top, src.right - src.left, src.bottom - src.top, pbSrcStream,
            (BITMAPINFO *)get_bitmap_header(&filter->renderer.sink.pin.mt), DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(filter->window.hwnd, dc);

    return S_OK;
}

static HRESULT video_renderer_query_accept(struct strmbase_renderer *iface, const AM_MEDIA_TYPE *mt)
{
    if (!IsEqualGUID(&mt->majortype, &MEDIATYPE_Video))
        return S_FALSE;

    if (!IsEqualGUID(&mt->subtype, &MEDIASUBTYPE_RGB32)
            && !IsEqualGUID(&mt->subtype, &MEDIASUBTYPE_RGB24)
            && !IsEqualGUID(&mt->subtype, &MEDIASUBTYPE_RGB565)
            && !IsEqualGUID(&mt->subtype, &MEDIASUBTYPE_RGB8))
        return S_FALSE;

    if (!IsEqualGUID(&mt->formattype, &FORMAT_VideoInfo)
            && !IsEqualGUID(&mt->formattype, &FORMAT_VideoInfo2))
        return S_FALSE;

    return S_OK;
}

static void video_renderer_destroy(struct strmbase_renderer *iface)
{
    struct video_renderer *filter = impl_from_strmbase_renderer(iface);
    HWND hwnd = filter->window.hwnd;

    video_window_cleanup(&filter->window);
    rxq_forget(hwnd);
    strmbase_renderer_cleanup(&filter->renderer);
    free(filter);
}

static HRESULT video_renderer_query_interface(struct strmbase_renderer *iface, REFIID iid, void **out)
{
    struct video_renderer *filter = impl_from_strmbase_renderer(iface);

    if (IsEqualGUID(iid, &IID_IBasicVideo))
        *out = &filter->window.IBasicVideo_iface;
    else if (IsEqualGUID(iid, &IID_IVideoWindow))
        *out = &filter->window.IVideoWindow_iface;
    else if (IsEqualGUID(iid, &IID_IQualProp))
        *out = &filter->IQualProp_iface;
    else
        return E_NOINTERFACE;

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static HRESULT video_renderer_pin_query_interface(struct strmbase_renderer *iface, REFIID iid, void **out)
{
    struct video_renderer *filter = impl_from_strmbase_renderer(iface);

    if (IsEqualGUID(iid, &IID_IOverlay))
        *out = &filter->IOverlay_iface;
    else
        return E_NOINTERFACE;

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static void video_renderer_stop_stream(struct strmbase_renderer *iface)
{
    struct video_renderer *This = impl_from_strmbase_renderer(iface);

    TRACE("(%p)->()\n", This);

    /* RetroExtender: the last picture stays, as on Windows */
}

static void video_renderer_init_stream(struct strmbase_renderer *iface)
{
    struct video_renderer *filter = impl_from_strmbase_renderer(iface);

    memset(&filter->qual, 0, sizeof(filter->qual));
    VideoRenderer_AutoShowWindow(filter);
}

static HRESULT video_renderer_connect(struct strmbase_renderer *iface, const AM_MEDIA_TYPE *mt)
{
    struct video_renderer *filter = impl_from_strmbase_renderer(iface);
    const BITMAPINFOHEADER *bitmap_header = get_bitmap_header(mt);
    HWND window = filter->window.hwnd;
    RECT rect;

    filter->VideoWidth = bitmap_header->biWidth;
    filter->VideoHeight = abs(bitmap_header->biHeight);
    SetRect(&rect, 0, 0, filter->VideoWidth, filter->VideoHeight);
    filter->window.src = rect;

    AdjustWindowRectEx(&rect, GetWindowLongW(window, GWL_STYLE), FALSE,
            GetWindowLongW(window, GWL_EXSTYLE));
    SetWindowPos(window, NULL, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    GetClientRect(window, &filter->window.dst);

    return S_OK;
}

static void video_renderer_get_default_rect(struct video_window *iface, RECT *rect)
{
    struct video_renderer *filter = impl_from_video_window(iface);

    SetRect(rect, 0, 0, filter->VideoWidth, filter->VideoHeight);
}

static const struct strmbase_renderer_ops renderer_ops =
{
    .renderer_query_accept = video_renderer_query_accept,
    .renderer_render = video_renderer_render,
    .renderer_init_stream = video_renderer_init_stream,
    .renderer_stop_stream = video_renderer_stop_stream,
    .renderer_destroy = video_renderer_destroy,
    .renderer_query_interface = video_renderer_query_interface,
    .renderer_pin_query_interface = video_renderer_pin_query_interface,
    .renderer_connect = video_renderer_connect,
};

static HRESULT video_renderer_get_current_image(struct video_window *iface, LONG *size, LONG *image)
{
    struct video_renderer *filter = impl_from_video_window(iface);
    const BITMAPINFOHEADER *bih;
    size_t image_size, stride;
    BYTE *sample_data;

    EnterCriticalSection(&filter->renderer.filter.stream_cs);

    bih = get_bitmap_header(&filter->renderer.sink.pin.mt);
    /* RetroExtender: rows of four bytes, and pictures from the top down */
    stride = ((bih->biWidth * bih->biBitCount + 31) & ~31) / 8;
    image_size = stride * abs(bih->biHeight);

    if (!image)
    {
        LeaveCriticalSection(&filter->renderer.filter.stream_cs);
        *size = sizeof(BITMAPINFOHEADER) + image_size;
        return S_OK;
    }

    if (filter->renderer.filter.state != State_Paused)
    {
        LeaveCriticalSection(&filter->renderer.filter.stream_cs);
        return VFW_E_NOT_PAUSED;
    }

    if (!filter->renderer.current_sample)
    {
        LeaveCriticalSection(&filter->renderer.filter.stream_cs);
        return E_UNEXPECTED;
    }

    if (*size < sizeof(BITMAPINFOHEADER) + image_size)
    {
        LeaveCriticalSection(&filter->renderer.filter.stream_cs);
        return E_OUTOFMEMORY;
    }

    memcpy(image, bih, sizeof(BITMAPINFOHEADER));
    IMediaSample_GetPointer(filter->renderer.current_sample, &sample_data);
    if (bih->biHeight < 0)
    {
        ((BITMAPINFOHEADER *)image)->biHeight = -bih->biHeight;
        for (LONG i = 0; i < -bih->biHeight; ++i)
            memcpy((char *)image + sizeof(BITMAPINFOHEADER) + i * stride, sample_data + image_size - (i + 1) * stride, stride);
    }
    else
        memcpy((char *)image + sizeof(BITMAPINFOHEADER), sample_data, image_size);

    LeaveCriticalSection(&filter->renderer.filter.stream_cs);
    return S_OK;
}

/* RetroExtender: for WM_PAINT */
static BOOL video_renderer_repaint(struct video_window *iface)
{
    struct video_renderer *filter = impl_from_video_window(iface);

    return filter->renderer.sink.pin.peer && rxq_repaint(iface->hwnd);
}

/* RetroExtender: when the last picture was to be seen, ms after the start of the stream, plus 1; 0: none yet */
static DWORD video_renderer_last_picture(struct video_window *iface)
{
    struct video_renderer *filter = impl_from_video_window(iface);

    return filter->qual.drawn && filter->qual.start >= 0 ? (DWORD)(filter->qual.start / 10000) + 1 : 0;
}

static const struct video_window_ops window_ops =
{
    .last_picture = video_renderer_last_picture,
    .get_default_rect = video_renderer_get_default_rect,
    .get_current_image = video_renderer_get_current_image,
    .repaint = video_renderer_repaint,
};

static HRESULT WINAPI VideoWindow_get_FullScreenMode(IVideoWindow *iface,
                                                     LONG *FullScreenMode)
{
    struct video_renderer *This = impl_from_IVideoWindow(iface);

    TRACE("window %p, fullscreen %p.\n", This, FullScreenMode);

    if (!FullScreenMode)
        return E_POINTER;

    *FullScreenMode = This->FullScreenMode;

    return S_OK;
}

static HRESULT WINAPI VideoWindow_put_FullScreenMode(IVideoWindow *iface, LONG fullscreen)
{
    struct video_renderer *filter = impl_from_IVideoWindow(iface);
    HWND window = filter->window.hwnd;

    TRACE("filter %p, fullscreen %ld.\n", filter, fullscreen);

    if (fullscreen == filter->FullScreenMode)
        return S_FALSE;

    if (fullscreen)
    {
        filter->saved_style = GetWindowLongW(window, GWL_STYLE);
        GetWindowRect(window, &filter->saved_rect);
        if (filter->window.hwndOwner)
            MapWindowPoints(NULL, filter->window.hwndOwner, (POINT *)&filter->saved_rect, 2);
        ShowWindow(window, SW_HIDE);
        SetParent(window, NULL);
        SetWindowLongW(window, GWL_STYLE, WS_POPUP);
        SetWindowPos(window, HWND_TOP, 0, 0,
                GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), SWP_SHOWWINDOW);
        GetWindowRect(window, &filter->window.dst);
        /* RetroExtender: the picture keeps its proportions */
        if (filter->VideoWidth > 0 && filter->VideoHeight > 0)
        {
            LONG w = filter->window.dst.right, h = filter->window.dst.bottom;
            LONG fit = MulDiv(w, filter->VideoHeight, filter->VideoWidth);

            if (fit <= h)
                SetRect(&filter->window.dst, 0, (h - fit) / 2, w, (h - fit) / 2 + fit);
            else
            {
                fit = MulDiv(h, filter->VideoWidth, filter->VideoHeight);
                SetRect(&filter->window.dst, (w - fit) / 2, 0, (w - fit) / 2 + fit, h);
            }
            filter->window.default_dst = FALSE;
        }
        InvalidateRect(window, NULL, FALSE);
    }
    else
    {
        ShowWindow(window, SW_HIDE);
        SetParent(window, filter->window.hwndOwner);
        SetWindowLongW(window, GWL_STYLE, filter->saved_style);
        GetClientRect(window, &filter->window.dst);
        /* RetroExtender: back to where the window was */
        filter->window.default_dst = TRUE;
        SetWindowPos(window, 0, filter->saved_rect.left, filter->saved_rect.top, filter->saved_rect.right - filter->saved_rect.left,
                filter->saved_rect.bottom - filter->saved_rect.top, SWP_NOZORDER | SWP_SHOWWINDOW | SWP_FRAMECHANGED);
        GetClientRect(window, &filter->window.dst);
    }
    filter->FullScreenMode = fullscreen;

    return S_OK;
}

static const IVideoWindowVtbl IVideoWindow_VTable =
{
    BaseControlWindowImpl_QueryInterface,
    BaseControlWindowImpl_AddRef,
    BaseControlWindowImpl_Release,
    BaseControlWindowImpl_GetTypeInfoCount,
    BaseControlWindowImpl_GetTypeInfo,
    BaseControlWindowImpl_GetIDsOfNames,
    BaseControlWindowImpl_Invoke,
    BaseControlWindowImpl_put_Caption,
    BaseControlWindowImpl_get_Caption,
    BaseControlWindowImpl_put_WindowStyle,
    BaseControlWindowImpl_get_WindowStyle,
    BaseControlWindowImpl_put_WindowStyleEx,
    BaseControlWindowImpl_get_WindowStyleEx,
    BaseControlWindowImpl_put_AutoShow,
    BaseControlWindowImpl_get_AutoShow,
    BaseControlWindowImpl_put_WindowState,
    BaseControlWindowImpl_get_WindowState,
    BaseControlWindowImpl_put_BackgroundPalette,
    BaseControlWindowImpl_get_BackgroundPalette,
    BaseControlWindowImpl_put_Visible,
    BaseControlWindowImpl_get_Visible,
    BaseControlWindowImpl_put_Left,
    BaseControlWindowImpl_get_Left,
    BaseControlWindowImpl_put_Width,
    BaseControlWindowImpl_get_Width,
    BaseControlWindowImpl_put_Top,
    BaseControlWindowImpl_get_Top,
    BaseControlWindowImpl_put_Height,
    BaseControlWindowImpl_get_Height,
    BaseControlWindowImpl_put_Owner,
    BaseControlWindowImpl_get_Owner,
    BaseControlWindowImpl_put_MessageDrain,
    BaseControlWindowImpl_get_MessageDrain,
    BaseControlWindowImpl_get_BorderColor,
    BaseControlWindowImpl_put_BorderColor,
    VideoWindow_get_FullScreenMode,
    VideoWindow_put_FullScreenMode,
    BaseControlWindowImpl_SetWindowForeground,
    BaseControlWindowImpl_NotifyOwnerMessage,
    BaseControlWindowImpl_SetWindowPosition,
    BaseControlWindowImpl_GetWindowPosition,
    BaseControlWindowImpl_GetMinIdealImageSize,
    BaseControlWindowImpl_GetMaxIdealImageSize,
    BaseControlWindowImpl_GetRestorePosition,
    BaseControlWindowImpl_HideCursor,
    BaseControlWindowImpl_IsCursorHidden
};

static inline struct video_renderer *impl_from_IOverlay(IOverlay *iface)
{
    return CONTAINING_RECORD(iface, struct video_renderer, IOverlay_iface);
}

static HRESULT WINAPI overlay_QueryInterface(IOverlay *iface, REFIID iid, void **out)
{
    struct video_renderer *filter = impl_from_IOverlay(iface);
    return IPin_QueryInterface(&filter->renderer.sink.pin.IPin_iface, iid, out);
}

static ULONG WINAPI overlay_AddRef(IOverlay *iface)
{
    struct video_renderer *filter = impl_from_IOverlay(iface);
    return IPin_AddRef(&filter->renderer.sink.pin.IPin_iface);
}

static ULONG WINAPI overlay_Release(IOverlay *iface)
{
    struct video_renderer *filter = impl_from_IOverlay(iface);
    return IPin_Release(&filter->renderer.sink.pin.IPin_iface);
}

static HRESULT WINAPI overlay_GetPalette(IOverlay *iface, DWORD *count, PALETTEENTRY **palette)
{
    FIXME("iface %p, count %p, palette %p, stub!\n", iface, count, palette);
    return E_NOTIMPL;
}

static HRESULT WINAPI overlay_SetPalette(IOverlay *iface, DWORD count, PALETTEENTRY *palette)
{
    FIXME("iface %p, count %lu, palette %p, stub!\n", iface, count, palette);
    return E_NOTIMPL;
}

static HRESULT WINAPI overlay_GetDefaultColorKey(IOverlay *iface, COLORKEY *key)
{
    FIXME("iface %p, key %p, stub!\n", iface, key);
    return E_NOTIMPL;
}

static HRESULT WINAPI overlay_GetColorKey(IOverlay *iface, COLORKEY *key)
{
    FIXME("iface %p, key %p, stub!\n", iface, key);
    return E_NOTIMPL;
}

static HRESULT WINAPI overlay_SetColorKey(IOverlay *iface, COLORKEY *key)
{
    FIXME("iface %p, key %p, stub!\n", iface, key);
    return E_NOTIMPL;
}

static HRESULT WINAPI overlay_GetWindowHandle(IOverlay *iface, HWND *window)
{
    struct video_renderer *filter = impl_from_IOverlay(iface);

    TRACE("filter %p, window %p.\n", filter, window);

    *window = filter->window.hwnd;
    return S_OK;
}

static HRESULT WINAPI overlay_GetClipList(IOverlay *iface, RECT *source, RECT *dest, RGNDATA **region)
{
    FIXME("iface %p, source %p, dest %p, region %p, stub!\n", iface, source, dest, region);
    return E_NOTIMPL;
}

static HRESULT WINAPI overlay_GetVideoPosition(IOverlay *iface, RECT *source, RECT *dest)
{
    FIXME("iface %p, source %p, dest %p, stub!\n", iface, source, dest);
    return E_NOTIMPL;
}

static HRESULT WINAPI overlay_Advise(IOverlay *iface, IOverlayNotify *sink, DWORD flags)
{
    FIXME("iface %p, sink %p, flags %#lx, stub!\n", iface, sink, flags);
    return E_NOTIMPL;
}

static HRESULT WINAPI overlay_Unadvise(IOverlay *iface)
{
    FIXME("iface %p, stub!\n", iface);
    return E_NOTIMPL;
}

static const IOverlayVtbl overlay_vtbl =
{
    overlay_QueryInterface,
    overlay_AddRef,
    overlay_Release,
    overlay_GetPalette,
    overlay_SetPalette,
    overlay_GetDefaultColorKey,
    overlay_GetColorKey,
    overlay_SetColorKey,
    overlay_GetWindowHandle,
    overlay_GetClipList,
    overlay_GetVideoPosition,
    overlay_Advise,
    overlay_Unadvise,
};

/* ---- RetroExtender: IQualProp ---- */
static inline struct video_renderer *impl_from_IQualProp(IQualProp *iface)
{
    return CONTAINING_RECORD(iface, struct video_renderer, IQualProp_iface);
}

static HRESULT WINAPI qual_prop_QueryInterface(IQualProp *iface, REFIID iid, void **out)
{
    return IUnknown_QueryInterface(impl_from_IQualProp(iface)->renderer.filter.outer_unk, iid, out);
}

static ULONG WINAPI qual_prop_AddRef(IQualProp *iface)
{
    return IUnknown_AddRef(impl_from_IQualProp(iface)->renderer.filter.outer_unk);
}

static ULONG WINAPI qual_prop_Release(IQualProp *iface)
{
    return IUnknown_Release(impl_from_IQualProp(iface)->renderer.filter.outer_unk);
}

static int deviation(double sum, double squares, int n)
{
    double v = n > 1 ? (squares - sum * sum / n) / (n - 1) : 0.0;
    return v > 0.0 ? (int)(sqrt(v) + 0.5) : 0;
}

static HRESULT WINAPI qual_prop_get_FramesDroppedInRenderer(IQualProp *iface, int *count)
{
    if (!count) return E_POINTER;
    *count = impl_from_IQualProp(iface)->qual.dropped;
    return S_OK;
}

static HRESULT WINAPI qual_prop_get_FramesDrawn(IQualProp *iface, int *count)
{
    if (!count) return E_POINTER;
    *count = impl_from_IQualProp(iface)->qual.drawn;
    return S_OK;
}

static HRESULT WINAPI qual_prop_get_AvgFrameRate(IQualProp *iface, int *rate)          /* in 100 seconds */
{
    const struct video_renderer *filter = impl_from_IQualProp(iface);
    DWORD t = filter->qual.last - filter->qual.t0;

    if (!rate) return E_POINTER;
    *rate = filter->qual.drawn > 1 && t ? (int)((filter->qual.drawn - 1) * 100000.0 / t) : 0;
    return S_OK;
}

static HRESULT WINAPI qual_prop_get_Jitter(IQualProp *iface, int *jitter)
{
    const struct video_renderer *filter = impl_from_IQualProp(iface);

    if (!jitter) return E_POINTER;
    *jitter = deviation(filter->qual.gap, filter->qual.gap2, filter->qual.drawn - 1);
    return S_OK;
}

static HRESULT WINAPI qual_prop_get_AvgSyncOffset(IQualProp *iface, int *offset)
{
    const struct video_renderer *filter = impl_from_IQualProp(iface);

    if (!offset) return E_POINTER;
    *offset = filter->qual.drawn ? (int)(filter->qual.sync / filter->qual.drawn) : 0;
    return S_OK;
}

static HRESULT WINAPI qual_prop_get_DevSyncOffset(IQualProp *iface, int *deviation_ms)
{
    const struct video_renderer *filter = impl_from_IQualProp(iface);

    if (!deviation_ms) return E_POINTER;
    *deviation_ms = deviation(filter->qual.sync, filter->qual.sync2, filter->qual.drawn);
    return S_OK;
}

static const IQualPropVtbl qual_prop_vtbl =
{
    qual_prop_QueryInterface,
    qual_prop_AddRef,
    qual_prop_Release,
    qual_prop_get_FramesDroppedInRenderer,
    qual_prop_get_FramesDrawn,
    qual_prop_get_AvgFrameRate,
    qual_prop_get_Jitter,
    qual_prop_get_AvgSyncOffset,
    qual_prop_get_DevSyncOffset,
};

HRESULT video_renderer_create(IUnknown *outer, IUnknown **out)
{
    struct video_renderer *object;
    HRESULT hr;

    if (!(object = calloc(1, sizeof(*object))))
        return E_OUTOFMEMORY;

    strmbase_renderer_init(&object->renderer, outer, &CLSID_VideoRenderer, L"In", &renderer_ops);
    wcscpy(object->renderer.sink.pin.name, L"Input");

    object->IOverlay_iface.lpVtbl = &overlay_vtbl;
    object->IQualProp_iface.lpVtbl = &qual_prop_vtbl;

    video_window_init(&object->window, &IVideoWindow_VTable,
            &object->renderer.filter, &object->renderer.sink.pin, &window_ops);

    if (FAILED(hr = video_window_create_window(&object->window)))
    {
        video_window_cleanup(&object->window);
        strmbase_renderer_cleanup(&object->renderer);
        free(object);
        return hr;
    }

    TRACE("Created video renderer %p.\n", object);
    *out = &object->renderer.filter.IUnknown_inner;
    return S_OK;
}

HRESULT video_renderer_default_create(IUnknown *outer, IUnknown **out)
{
    /* RetroExtender: the video mixing renderer needs a display driver with
     * DirectDraw; systems with one have a DirectShow of their own */
    return video_renderer_create(outer, out);
}
