/*
 * DirectShow MCI Driver
 *
 * Copyright 2009 Christian Costa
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
/* RetroExtender (ages2001, 2026): the rest of the digital-video commands -
 * positions in pictures, seeking to a position, a stop that keeps the place,
 * "wait", full screen, each side's volume, on and off, speed, step, cue,
 * load, signal, info, put and where with all their windows, status of all of
 * them; a device without a file; the window lives through "close" of its
 * parent; messages are answered while the driver waits for its own thread. */

#include <stdarg.h>
#include <stdbool.h>
#include <math.h>
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "wingdi.h"
#include "mmddk.h"
#include "wine/debug.h"
#include "mciqtz_private.h"
#include "digitalv.h"
#include "mciavi.h"
#include "wownt32.h"

WINE_DEFAULT_DEBUG_CHANNEL(mciqtz);

static const WCHAR mciqtz_class[] = L"MCIQTZ_Window";
#define WM_QTZ_DRAW   (WM_USER + WM_PAINT)              /* to DirectShow's window: its last picture into a DC (quartz.patch) */
#define WM_QTZ_LAST   (WM_USER + WM_TIMER)              /* ... when it was to be seen, ms after the start of the stream, plus 1 */
#define WM_QTZ_WINDOW (WM_USER + 1)                     /* to ours: full screen has ended */

static HINSTANCE MCIQTZ_hInstance = 0;

/***********************************************************************
 *              DllMain (MCIQTZ.0)
 */
BOOL WINAPI DllMain(HINSTANCE hInstDLL, DWORD fdwReason, LPVOID fImpLoad)
{
    switch (fdwReason) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hInstDLL);
        MCIQTZ_hInstance = hInstDLL;
        break;
    }
    return TRUE;
}

/**************************************************************************
 *                              MCIQTZ_mciGetOpenDev            [internal]
 */
static WINE_MCIQTZ* MCIQTZ_mciGetOpenDev(UINT wDevID)
{
    WINE_MCIQTZ* wma = (WINE_MCIQTZ*)mciGetDriverData(wDevID);

    if (!wma) {
        WARN("Invalid wDevID=%u\n", wDevID);
        return NULL;
    }
    return wma;
}

/* ---- waiting ----
 * The film's own window belongs to a thread of DirectShow and its parent to
 * the program's: a thread that waits without answering messages can stop both. */
static DWORD wait_for(HANDLE h, DWORD ms)
{
    DWORD t0 = GetTickCount(), left = ms, r, t; MSG msg;

    for (;;)
    {
        r = MsgWaitForMultipleObjects(1, &h, FALSE, left, QS_SENDMESSAGE);
        if (r != WAIT_OBJECT_0 + 1)
            return r;
        PeekMessageA(&msg, NULL, 0, 0, PM_NOREMOVE);
        if (ms == INFINITE)
            continue;
        t = GetTickCount() - t0;
        if (t >= ms)
            return WaitForSingleObject(h, 0);
        left = ms - t;
    }
}

static void lock(WINE_MCIQTZ *wma) { wait_for(wma->lock, INFINITE); }
static void unlock(WINE_MCIQTZ *wma) { ReleaseMutex(wma->lock); }

/* ---- time ---- */
static REFERENCE_TIME to_time(const WINE_MCIQTZ *wma, DWORD v)
{
    return (REFERENCE_TIME)v * (wma->time_format == MCI_FORMAT_FRAMES ? wma->frame : 10000);
}

static DWORD from_time(const WINE_MCIQTZ *wma, REFERENCE_TIME t)
{
    if (t < 0)
        t = 0;
    /* (the length of one picture is rounded to 100 ns: a hundredth of a picture is no picture) */
    if (wma->time_format == MCI_FORMAT_FRAMES)
        return wma->frame ? (DWORD)((t + wma->frame / 100 + 1) / wma->frame) : 0;
    return (DWORD)(t / 10000);
}

static REFERENCE_TIME position(WINE_MCIQTZ *wma)
{
    REFERENCE_TIME t = wma->pos;

    if (wma->mode != MCI_MODE_STOP && FAILED(IMediaSeeking_GetCurrentPosition(wma->seek, &t)))
        t = wma->pos;
    if (t > wma->length)
        t = wma->length;
    return t < 0 ? 0 : t;
}

/* ---- sound ---- */
static LONG decibel(DWORD v)            /* 0 - 1000 -> hundredths of a decibel */
{
    return v ? (LONG)(2000.0 * (log10(v) - 3.0)) : -10000;
}

static HRESULT set_sound(WINE_MCIQTZ *wma)
{
    LONG l, r; HRESULT hr;

    if (!wma->opened)
        return S_OK;
    l = decibel(wma->sound_off || wma->side_off[0] ? 0 : wma->volume[0]);
    r = decibel(wma->sound_off || wma->side_off[1] ? 0 : wma->volume[1]);
    hr = IBasicAudio_put_Volume(wma->audio, max(l, r));
    if (hr == E_NOTIMPL || hr == E_NOINTERFACE)
        return S_FALSE;                 /* a film without sound */
    if (SUCCEEDED(hr))
        IBasicAudio_put_Balance(wma->audio, r - l);
    return hr;
}

/* ---- notifications ----
 *
 * Notifications in MCI work like a 1-element queue.
 * Each new notification request supersedes the previous one.
 */
static void MCIQTZ_mciNotify(DWORD_PTR hWndCallBack, WINE_MCIQTZ* wma, UINT wStatus)
{
    MCIDEVICEID wDevID = wma->notify_devid;
    HANDLE old = InterlockedExchangePointer(&wma->callback, NULL);
    if (old) mciDriverNotify(old, wDevID, MCI_NOTIFY_SUPERSEDED);
    mciDriverNotify((HWND)hWndCallBack, wDevID, wStatus);
}

static void tell(WINE_MCIQTZ *wma, UINT status)
{
    HANDLE old = InterlockedExchangePointer(&wma->callback, NULL);
    if (old) mciDriverNotify(old, wma->notify_devid, status);
}

/* ---- the windows ---- */
static void place_video(WINE_MCIQTZ *wma, LONG x, LONG y, LONG w, LONG h)
{
    SetRect(&wma->dest, x, y, x + w, y + h);
    if (wma->opened && wma->width)
        IVideoWindow_SetWindowPosition(wma->vidwin, x, y, w, h);
}

static void full_screen(WINE_MCIQTZ *wma, BOOL on)
{
    if (wma->fullscreen == on || !wma->opened || !wma->width)
        return;
    if (SUCCEEDED(IVideoWindow_put_FullScreenMode(wma->vidwin, on ? OATRUE : OAFALSE)))
        wma->fullscreen = on;
    else if (!on)
        wma->fullscreen = FALSE;
}

/* the graph stops where it is; whoever waits for the end of the film hears how it ended */
static void halt(WINE_MCIQTZ *wma, UINT how)
{
    HANDLE thread = wma->thread;

    if (thread)
    {
        SetEvent(wma->stop_event);
        wait_for(thread, INFINITE);
        CloseHandle(thread);
        wma->thread = NULL;
        ResetEvent(wma->stop_event);
    }
    lock(wma);
    if (wma->opened && wma->mode != MCI_MODE_STOP)
    {
        /* (paused first: the place does not move any more) */
        if (wma->mode == MCI_MODE_PLAY)
            IMediaControl_Pause(wma->pmctrl);
        wma->pos = position(wma);
        IMediaControl_Stop(wma->pmctrl);
        wma->mode = MCI_MODE_STOP;
    }
    unlock(wma);
    full_screen(wma, FALSE);
    if (how)
        tell(wma, how);
}

/* pictures the renderer has left out since the graph began to run */
static int left_out(WINE_MCIQTZ *wma)
{
    IQualProp *prop; IEnumFilters *en; IBaseFilter *f; int n = 0, k;

    if (FAILED(IGraphBuilder_EnumFilters(wma->pgraph, &en)))
        return 0;
    while (IEnumFilters_Next(en, 1, &f, NULL) == S_OK)
    {
        if (SUCCEEDED(IBaseFilter_QueryInterface(f, &IID_IQualProp, (void **)&prop)))
        {
            if (SUCCEEDED(IQualProp_get_FramesDroppedInRenderer(prop, &k)))
                n += k;
            IQualProp_Release(prop);
        }
        IBaseFilter_Release(f);
    }
    IEnumFilters_Release(en);
    return n;
}

/* the picture of the place into the window, although nothing plays */
static BOOL show_frame(WINE_MCIQTZ *wma)
{
    REFERENCE_TIME at, end; LONG state = State_Stopped; HRESULT hr;

    if (!wma->opened || !wma->width || wma->mode != MCI_MODE_STOP)
        return FALSE;
    at = wma->pos; end = wma->length;
    if (at + wma->frame > end)
        at = end - wma->frame;
    if (at < 0)
        at = 0;
    IMediaSeeking_SetPositions(wma->seek, &at, AM_SEEKING_AbsolutePositioning, &end, AM_SEEKING_AbsolutePositioning);
    hr = IMediaControl_Pause(wma->pmctrl);
    if (SUCCEEDED(hr))
        hr = IMediaControl_GetState(wma->pmctrl, 5000, &state);
    IMediaControl_Stop(wma->pmctrl);
    TRACE("%s ms, hr %#lx\n", wine_dbgstr_longlong(at / 10000), hr);
    return wma->shown = SUCCEEDED(hr);
}

static void show_if_seen(WINE_MCIQTZ *wma)
{
    if (!wma->shown && wma->parent && IsWindowVisible(wma->parent))
        show_frame(wma);
}

static LRESULT CALLBACK MCIQTZ_WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    WINE_MCIQTZ *wma = (WINE_MCIQTZ *)GetWindowLongW(hwnd, 0);
    RECT rc;

    if (wma && wma->window == hwnd)
    {
        switch (msg)
        {
        case WM_SIZE:
            if (wparam != SIZE_MINIMIZED && wma->parent == hwnd)
            {
                GetClientRect(hwnd, &rc);
                place_video(wma, 0, 0, rc.right, rc.bottom);
            }
            break;
        case WM_SHOWWINDOW:
            if (wparam && wma->parent == hwnd && !wma->shown && wma->mode == MCI_MODE_STOP)
                PostMessageW(hwnd, WM_QTZ_WINDOW, 1, 0);
            break;
        case WM_CLOSE:                  /* the user has enough of it; the program closes the device */
            halt(wma, MCI_NOTIFY_ABORTED);
            ShowWindow(hwnd, SW_HIDE);
            return 0;
        case WM_KEYDOWN:
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
            if (wma->fullscreen && (msg != WM_KEYDOWN || wparam == VK_ESCAPE || wparam == VK_SPACE || wparam == VK_RETURN))
            {
                halt(wma, MCI_NOTIFY_ABORTED);
                return 0;
            }
            break;
        case WM_QTZ_WINDOW:
            if (wparam)
                show_if_seen(wma);
            else if (wma->mode == MCI_MODE_STOP)
                full_screen(wma, FALSE);
            return 0;
        case WM_DESTROY:                /* with its parent, before "close" */
            if (wma->opened && wma->width && wma->parent == hwnd)
            {
                IVideoWindow_put_Visible(wma->vidwin, OAFALSE);
                IVideoWindow_put_MessageDrain(wma->vidwin, 0);
                IVideoWindow_put_Owner(wma->vidwin, 0);
            }
            if (wma->parent == hwnd)
                wma->parent = NULL;
            wma->window = NULL;
            break;
        }
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

static void unregister_class(void)
{
    UnregisterClassW(mciqtz_class, MCIQTZ_hInstance);
}

static bool register_class(void)
{
    WNDCLASSW class = {0};

    class.lpfnWndProc = MCIQTZ_WindowProc;
    class.cbWndExtra = sizeof(WINE_MCIQTZ *);
    class.hInstance = MCIQTZ_hInstance;
    class.hCursor = LoadCursorW(0, (const WCHAR *)IDC_ARROW);
    class.hbrBackground = GetStockObject(BLACK_BRUSH);
    class.lpszClassName = mciqtz_class;

    return RegisterClassW(&class) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

static void window_size(LONG *width, LONG *height)
{
    RECT rc;

    /* Native always assumes an overlapped window
     * when calculating default video window size. */
    SetRect(&rc, 0, 0, *width, *height);
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    *width = max(rc.right - rc.left, GetSystemMetrics(SM_CXMIN));
    *height = rc.bottom - rc.top;
}

static const WCHAR *base_name(const WCHAR *file)
{
    const WCHAR *p, *n = file;

    for (p = file; p && *p; p++)
        if ((*p == '\\' || *p == '/' || *p == ':') && p[1])
            n = p + 1;
    return n;
}

static bool create_window(WINE_MCIQTZ *wma, DWORD flags, const MCI_DGV_OPEN_PARMSW *params)
{
    DWORD style = (WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN) & ~WS_MAXIMIZEBOX;
    LONG width = wma->width, height = wma->height;
    HWND parent = NULL;
    RECT rc;

    if (!wma->width)
        return true; /* audio file */

    if (flags & MCI_DGV_OPEN_PARENT)
        parent = params->hWndParent;
    if (flags & MCI_DGV_OPEN_WS)
        style = params->dwStyle;
    if ((style & WS_CHILD) && !parent)
        style = (style & ~WS_CHILD) | WS_POPUP;

    if (!wma->window)
    {
        window_size(&width, &height);
        wma->window = CreateWindowW(mciqtz_class, base_name(params->lpstrElementName), style,
                CW_USEDEFAULT, CW_USEDEFAULT, width, height, parent, NULL, MCIQTZ_hInstance, NULL);

        TRACE("device %#x, flags %#lx, style %#lx, parent %p, dimensions %ldx%ld, created window %p.\n",
                wma->wDevID, flags, style, parent, width, height, wma->window);

        if (!wma->window)
        {
            ERR("Failed to create window, error %lu.\n", GetLastError());
            return false;
        }
        SetWindowLongW(wma->window, 0, (LONG_PTR)wma);
    }
    if (!wma->parent)
        wma->parent = wma->window;

    IVideoWindow_put_AutoShow(wma->vidwin, OAFALSE);
    IVideoWindow_put_MessageDrain(wma->vidwin, (OAHWND)wma->parent);
    IVideoWindow_put_Owner(wma->vidwin, (OAHWND)wma->parent);
    IVideoWindow_put_WindowStyle(wma->vidwin, WS_CHILD); /* reset window style */

    if (wma->parent != wma->window || (style & (WS_POPUP | WS_CHILD)))
        SetRect(&rc, 0, 0, wma->width, wma->height);
    else
        GetClientRect(wma->window, &rc);

    place_video(wma, 0, 0, rc.right, rc.bottom);
    if (!wma->video_off)
        IVideoWindow_put_Visible(wma->vidwin, OATRUE);

    return true;
}

/* ---- the file ---- */
static void close_file(WINE_MCIQTZ *wma)
{
    if (wma->pgraph)
    {
        if (wma->opened)
            halt(wma, MCI_NOTIFY_ABORTED);
        if (wma->vidwin && wma->width)
        {
            IVideoWindow_put_Visible(wma->vidwin, OAFALSE);
            IVideoWindow_put_MessageDrain(wma->vidwin, (OAHWND)NULL);
            IVideoWindow_put_Owner(wma->vidwin, (OAHWND)NULL);
        }
    }
    wma->opened = FALSE;
    if (wma->audio)
        IBasicAudio_Release(wma->audio);
    wma->audio = NULL;
    if (wma->vidbasic)
        IBasicVideo_Release(wma->vidbasic);
    wma->vidbasic = NULL;
    if (wma->seek)
        IMediaSeeking_Release(wma->seek);
    wma->seek = NULL;
    if (wma->vidwin)
        IVideoWindow_Release(wma->vidwin);
    wma->vidwin = NULL;
    if (wma->mevent)
        IMediaEvent_Release(wma->mevent);
    wma->mevent = NULL;
    if (wma->pmctrl)
        IMediaControl_Release(wma->pmctrl);
    wma->pmctrl = NULL;
    if (wma->pgraph)
        IGraphBuilder_Release(wma->pgraph);
    wma->pgraph = NULL;
    HeapFree(GetProcessHeap(), 0, wma->file);
    wma->file = NULL;
    wma->width = wma->height = 0;
    wma->frame = wma->length = wma->pos = 0;
    wma->shown = FALSE;

    if (wma->uninit)
        CoUninitialize();
    wma->uninit = FALSE;
}

static DWORD open_file(WINE_MCIQTZ *wma, const WCHAR *name, DWORD flags, const MCI_DGV_OPEN_PARMSW *params)
{
    static const struct { const GUID *iid; size_t at; } want[] =
    {
        {&IID_IMediaControl, FIELD_OFFSET(WINE_MCIQTZ, pmctrl)}, {&IID_IMediaSeeking, FIELD_OFFSET(WINE_MCIQTZ, seek)},
        {&IID_IMediaEvent, FIELD_OFFSET(WINE_MCIQTZ, mevent)}, {&IID_IVideoWindow, FIELD_OFFSET(WINE_MCIQTZ, vidwin)},
        {&IID_IBasicVideo, FIELD_OFFSET(WINE_MCIQTZ, vidbasic)}, {&IID_IBasicAudio, FIELD_OFFSET(WINE_MCIQTZ, audio)},
    };
    WCHAR full[MAX_PATH], *part; const WCHAR *p; HRESULT hr; REFTIME one = 0; unsigned i; DWORD err = MCIERR_INTERNAL;

    /* "http://..." is the source filter's business, a file has to be there */
    for (p = name; *p && *p != ':'; p++) ;
    if (*p != ':' || p == name + 1)
    {
        if (!GetFullPathNameW(name, MAX_PATH, full, &part))
            return MCIERR_FILE_NOT_FOUND;
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES)
        {
            WCHAR found[MAX_PATH];
            if (!SearchPathW(NULL, name, NULL, MAX_PATH, found, &part))
                return MCIERR_FILE_NOT_FOUND;
            lstrcpyW(full, found);
        }
        name = full;
    }

    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    wma->uninit = SUCCEEDED(hr);

    hr = CoCreateInstance(&CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER, &IID_IGraphBuilder, (LPVOID*)&wma->pgraph);
    if (FAILED(hr)) {
        TRACE("Cannot create filtergraph (hr = %lx)\n", hr);
        err = MCIERR_DRIVER_INTERNAL;
        goto err;
    }
    for (i = 0; i < ARRAY_SIZE(want); ++i)
    {
        hr = IGraphBuilder_QueryInterface(wma->pgraph, want[i].iid, (void **)((char *)wma + want[i].at));
        if (FAILED(hr)) {
            TRACE("Cannot get interface %u (hr = %lx)\n", i, hr);
            goto err;
        }
    }

    TRACE("Open file %s\n", debugstr_w(name));
    hr = IGraphBuilder_RenderFile(wma->pgraph, name, NULL);
    if (FAILED(hr)) {
        TRACE("Cannot render file (hr = %lx)\n", hr);
        err = hr == VFW_E_NO_AUDIO_HARDWARE ? MCIERR_WAVE_OUTPUTSUNSUITABLE : MCIERR_INVALID_FILE;
        goto err;
    }
    if (!(wma->file = HeapAlloc(GetProcessHeap(), 0, (lstrlenW(name) + 1) * sizeof(WCHAR))))
    {
        err = MCIERR_OUT_OF_MEMORY;
        goto err;
    }
    lstrcpyW(wma->file, name);

    if (FAILED(IBasicVideo_GetVideoSize(wma->vidbasic, &wma->width, &wma->height)))
        wma->width = wma->height = 0;
    else
    {
        if (SUCCEEDED(IBasicVideo_get_AvgTimePerFrame(wma->vidbasic, &one)) && one > 0.0)
            wma->frame = (REFERENCE_TIME)(one * 10000000.0 + 0.5);
        if (!wma->frame)
            wma->frame = 333667;
    }
    if (FAILED(IMediaSeeking_GetDuration(wma->seek, &wma->length)))
        wma->length = 0;
    if (wma->time_format == MCI_FORMAT_FRAMES && !wma->width)
        wma->time_format = MCI_FORMAT_MILLISECONDS;

    wma->opened = TRUE;
    if (!create_window(wma, flags, params))
        goto err;
    set_sound(wma);
    if (wma->speed != 1000)
        IMediaSeeking_SetRate(wma->seek, wma->speed / 1000.0);
    TRACE("%ldx%ld, %s ms, a picture %s\n", wma->width, wma->height, wine_dbgstr_longlong(wma->length / 10000), wine_dbgstr_longlong(wma->frame));
    return 0;

err:
    close_file(wma);
    return err;
}

/**************************************************************************
 *                              MCIQTZ_drvOpen                  [internal]
 */
static DWORD MCIQTZ_drvOpen(LPCWSTR str, LPMCI_OPEN_DRIVER_PARMSW modp)
{
    WINE_MCIQTZ* wma;

    TRACE("(%s, %p)\n", debugstr_w(str), modp);

    /* session instance */
    if (!modp)
        return 0xFFFFFFFF;

    if (!register_class())
        return 0;

    wma = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WINE_MCIQTZ));
    if (!wma)
        return 0;

    wma->stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    wma->lock = CreateMutexW(NULL, FALSE, NULL);
    modp->wType = MCI_DEVTYPE_DIGITAL_VIDEO;
    wma->wDevID = modp->wDeviceID;
    if (!str || !str[0])                /* (what stands behind the driver's name in the registry) */
        str = modp->lpstrParams;
    while (str && *str == ' ')
        str++;
    wma->avi = str && (str[0] | 0x20) == 'a';
    wma->time_format = wma->avi ? MCI_FORMAT_FRAMES : MCI_FORMAT_MILLISECONDS;
    wma->mode = MCI_MODE_STOP;
    wma->volume[0] = wma->volume[1] = wma->speed = 1000;
    modp->wCustomCommandTable = wma->command_table = mciLoadCommandResource(MCIQTZ_hInstance, L"MCIAVI", 0);
    mciSetDriverData(wma->wDevID, (DWORD_PTR)wma);

    return modp->wDeviceID;
}

/***************************************************************************
 *                              MCIQTZ_mciClose                 [internal]
 */
static DWORD MCIQTZ_mciClose(UINT wDevID, DWORD dwFlags, LPMCI_GENERIC_PARMS lpParms)
{
    WINE_MCIQTZ* wma;
    HWND own;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;

    close_file(wma);
    if ((own = wma->window))
    {
        wma->window = wma->parent = NULL;
        DestroyWindow(own);
    }
    tell(wma, MCI_NOTIFY_ABORTED);
    if (lpParms && (dwFlags & MCI_NOTIFY))
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/**************************************************************************
 *                              MCIQTZ_drvClose         [internal]
 */
static DWORD MCIQTZ_drvClose(DWORD dwDevID)
{
    WINE_MCIQTZ* wma;

    TRACE("(%04lx)\n", dwDevID);

    if (dwDevID == 0xFFFFFFFF)
        return 1;

    wma = MCIQTZ_mciGetOpenDev(dwDevID);

    if (wma) {
        /* finish all outstanding things */
        MCIQTZ_mciClose(dwDevID, MCI_WAIT, NULL);

        unregister_class();
        mciFreeCommandResource(wma->command_table);
        mciSetDriverData(dwDevID, 0);
        CloseHandle(wma->stop_event);
        CloseHandle(wma->lock);
        HeapFree(GetProcessHeap(), 0, wma);
        return 1;
    }

    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciOpen                  [internal]
 */
static DWORD MCIQTZ_mciOpen(UINT wDevID, DWORD dwFlags,
                            LPMCI_DGV_OPEN_PARMSW lpOpenParms)
{
    WINE_MCIQTZ* wma;
    DWORD err;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpOpenParms);

    if(!lpOpenParms)
        return MCIERR_NULL_PARAMETER_BLOCK;

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    wma->notify_devid = lpOpenParms->wDeviceID;

    if ((dwFlags & MCI_OPEN_ELEMENT) && !(dwFlags & MCI_OPEN_ELEMENT_ID))
    {
        if (!lpOpenParms->lpstrElementName || !lpOpenParms->lpstrElementName[0])
            return MCIERR_UNSUPPORTED_FUNCTION;         /* "new" */
        err = open_file(wma, lpOpenParms->lpstrElementName, dwFlags, lpOpenParms);
        if (err)
            return err;
    }
    else if (dwFlags & MCI_OPEN_ELEMENT_ID)
        return MCIERR_UNSUPPORTED_FUNCTION;

    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpOpenParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return 0;
}

/* DirectShow's window in ours */
static BOOL CALLBACK is_video(HWND hwnd, LPARAM lparam)
{
    char name[32];

    if (!GetClassNameA(hwnd, name, sizeof(name)) || lstrcmpA(name, "VideoRenderer"))
        return TRUE;
    *(HWND *)lparam = hwnd;
    return FALSE;
}
static HWND video_window(WINE_MCIQTZ *wma)
{
    HWND w = NULL;
    if (wma->parent)
        EnumChildWindows(wma->parent, is_video, (LPARAM)&w);
    return w;
}

/* ---- playing ---- */
static void drain_events(WINE_MCIQTZ *wma)
{
    LONG code; LONG_PTR p1, p2;

    while (IMediaEvent_GetEvent(wma->mevent, &code, &p1, &p2, 0) == S_OK)
        IMediaEvent_FreeEventParams(wma->mevent, code, p1, p2);
}

/* (in the thread) the film has ended by itself */
static void finish(WINE_MCIQTZ *wma, REFERENCE_TIME pos)
{
    /* played to a place in the film: on a slow machine its picture may be one of those left out */
    HWND w = wma->width && pos < wma->length ? video_window(wma) : NULL;
    DWORD last = w ? SendMessageW(w, WM_QTZ_LAST, 0, 0) : 0;
    BOOL missed = w && wma->segment + ((REFERENCE_TIME)last + 1) * 10000 + wma->frame < pos;

    wma->pos = pos;
    IMediaControl_Stop(wma->pmctrl);
    wma->mode = MCI_MODE_STOP;
    if (missed)
        show_frame(wma);
    /* the display is the program's thread's to give back */
    if (wma->fullscreen && wma->window)
        PostMessageW(wma->window, WM_QTZ_WINDOW, 0, 0);
}

static void signals(WINE_MCIQTZ *wma)
{
    REFERENCE_TIME now; int i;

    if (wma->mode != MCI_MODE_PLAY)
        return;
    now = position(wma);
    for (i = 0; i < MCIQTZ_SIGNALS; ++i)
    {
        REFERENCE_TIME every = to_time(wma, wma->sig[i].every);
        if (!wma->sig[i].on || now < wma->sig[i].next)
            continue;
        TRACE("%d to %p at %s ms\n", i, wma->sig[i].wnd, wine_dbgstr_longlong(now / 10000));
        PostMessageW(wma->sig[i].wnd, MM_MCISIGNAL, wma->notify_devid,
                wma->sig[i].position ? from_time(wma, wma->sig[i].next) : wma->sig[i].user);
        if (every > 0)
            do wma->sig[i].next += every; while (wma->sig[i].next <= now);
        else
            wma->sig[i].next = (REFERENCE_TIME)1 << 62;
    }
}

/* where each signal comes next, from a new place on */
static void aim_signals(WINE_MCIQTZ *wma, REFERENCE_TIME from)
{
    int i;

    for (i = 0; i < MCIQTZ_SIGNALS; ++i)
    {
        REFERENCE_TIME at = to_time(wma, wma->sig[i].at), every = to_time(wma, wma->sig[i].every);
        if (every > 0)
        {
            at %= every;
            if (at < from)
                at += (from - at + every - 1) / every * every;
        }
        else if (at < from)
            at = (REFERENCE_TIME)1 << 62;
        wma->sig[i].next = at;
    }
}

/***************************************************************************
 *                              MCIQTZ_notifyThread             [internal]
 */
static DWORD CALLBACK MCIQTZ_notifyThread(LPVOID parm)
{
    WINE_MCIQTZ* wma = (WINE_MCIQTZ *)parm;
    HANDLE handle[2];
    UINT how = 0;

    handle[0] = wma->stop_event;
    IMediaEvent_GetEventHandle(wma->mevent, (OAEVENT *)&handle[1]);

    while (!how)
    {
        DWORD r; int i;
        BOOL any = FALSE, complete = FALSE;
        LONG code; LONG_PTR p1, p2;

        for (i = 0; i < MCIQTZ_SIGNALS; ++i)
            any |= wma->sig[i].on;
        r = WaitForMultipleObjects(2, handle, FALSE, any ? 10 : 1000);
        if (r == WAIT_OBJECT_0)
            break;                      /* halt() does the rest */
        if (r == WAIT_FAILED)
        {
            ERR("cannot wait, error %lu\n", GetLastError());
            break;
        }
        WaitForSingleObject(wma->lock, INFINITE);
        if (r == WAIT_OBJECT_0 + 1)
            while (IMediaEvent_GetEvent(wma->mevent, &code, &p1, &p2, 0) == S_OK)
            {
                TRACE("got event_code = 0x%02lx\n", code);
                IMediaEvent_FreeEventParams(wma->mevent, code, p1, p2);
                if (code == EC_COMPLETE)
                    complete = TRUE;
                else if (code == EC_USERABORT)
                    how = MCI_NOTIFY_ABORTED;
                else if (code == EC_ERRORABORT || code == EC_STREAM_ERROR_STOPPED)
                    how = MCI_NOTIFY_FAILURE;
            }
        if (any)
            signals(wma);
        if (wma->mode == MCI_MODE_PLAY && complete && !how)
        {
            if ((wma->mci_flags & MCI_DGV_PLAY_REPEAT) && wma->seek_start < wma->seek_stop)
            {
                TRACE("repeat media as requested\n");
                IMediaControl_Pause(wma->pmctrl);
                IMediaSeeking_SetPositions(wma->seek, &wma->seek_start, AM_SEEKING_AbsolutePositioning,
                                           &wma->seek_stop, AM_SEEKING_AbsolutePositioning);
                wma->segment = wma->seek_start;
                aim_signals(wma, wma->seek_start);
                IMediaControl_Run(wma->pmctrl);
            }
            else
                how = MCI_NOTIFY_SUCCESSFUL;
        }
        if (how)
            finish(wma, how == MCI_NOTIFY_SUCCESSFUL ? wma->seek_stop : position(wma));
        ReleaseMutex(wma->lock);
    }
    if (how)
        tell(wma, how);
    return 0;
}

static BOOL still_playing(WINE_MCIQTZ *wma)
{
    return wma->thread && WaitForSingleObject(wma->thread, 0) == WAIT_TIMEOUT && wma->mode != MCI_MODE_STOP;
}

/* the graph runs from "from" (-1: from where it is) to "to", and the thread looks after it */
static DWORD run(WINE_MCIQTZ *wma, REFERENCE_TIME from, REFERENCE_TIME to)
{
    HRESULT hr; DWORD id, err = 0;

    if (wma->thread && !still_playing(wma))     /* (it has ended by itself) */
        halt(wma, 0);
    lock(wma);
    if (from >= 0 || wma->mode == MCI_MODE_STOP)
    {
        if (from < 0)
            from = wma->pos;
        if (wma->mode == MCI_MODE_PLAY)
            IMediaControl_Pause(wma->pmctrl);
        drain_events(wma);
        hr = IMediaSeeking_SetPositions(wma->seek, &from, AM_SEEKING_AbsolutePositioning, &to, AM_SEEKING_AbsolutePositioning);
        wma->segment = from;
        aim_signals(wma, from);
    }
    else
    {
        hr = IMediaSeeking_SetPositions(wma->seek, NULL, AM_SEEKING_NoPositioning, &to, AM_SEEKING_AbsolutePositioning);
        from = position(wma);
    }
    if (FAILED(hr))
        WARN("cannot set the positions, hr %#lx\n", hr);
    wma->seek_stop = to;
    hr = IMediaControl_Run(wma->pmctrl);
    if (FAILED(hr)) {
        TRACE("Cannot run filtergraph (hr = %lx)\n", hr);
        IMediaControl_Stop(wma->pmctrl);
        wma->pos = from;
        wma->mode = MCI_MODE_STOP;
        err = MCIERR_INTERNAL;
    }
    else
    {
        wma->mode = MCI_MODE_PLAY;
        wma->shown = TRUE;
        if (!wma->thread)
        {
            ResetEvent(wma->stop_event);
            wma->thread = CreateThread(NULL, 0, MCIQTZ_notifyThread, wma, 0, &id);
            if (!wma->thread) {
                TRACE("Can't create thread\n");
                IMediaControl_Stop(wma->pmctrl);
                wma->mode = MCI_MODE_STOP;
                err = MCIERR_OUT_OF_MEMORY;
            }
        }
    }
    unlock(wma);
    return err;
}

/***************************************************************************
 *                              MCIQTZ_mciStop                  [internal]
 */
static DWORD MCIQTZ_mciStop(UINT wDevID, DWORD dwFlags, LPMCI_GENERIC_PARMS lpParms)
{
    WINE_MCIQTZ* wma;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (dwFlags & MCI_TEST)
        return 0;

    if (wma->opened)
        halt(wma, MCI_NOTIFY_ABORTED);
    if (lpParms && (dwFlags & MCI_NOTIFY))
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciPlay                  [internal]
 */
static DWORD MCIQTZ_mciPlay(UINT wDevID, DWORD dwFlags, LPMCI_PLAY_PARMS lpParms)
{
    WINE_MCIQTZ* wma;
    REFERENCE_TIME from, to;
    BOOL full;
    DWORD err;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if (!lpParms && (dwFlags & (MCI_FROM | MCI_TO | MCI_NOTIFY)))
        return MCIERR_NULL_PARAMETER_BLOCK;

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!wma->opened)
        return MCIERR_DEVICE_NOT_READY;
    if (dwFlags & MCI_DGV_PLAY_REVERSE)
        return MCIERR_UNSUPPORTED_FUNCTION;

    from = (dwFlags & MCI_FROM) ? to_time(wma, lpParms->dwFrom) : -1;
    to = (dwFlags & MCI_TO) ? to_time(wma, lpParms->dwTo) : wma->length;
    /* (the length in ms is a little shorter than the film) */
    if (dwFlags & MCI_TO && to + 10000 > wma->length && to < wma->length)
        to = wma->length;
    if (from > wma->length || to > wma->length)
    {
        if (wma->avi)
            return MCIERR_OUTOFRANGE;
        from = min(from, wma->length);
        to = wma->length;
    }
    if (to < (from >= 0 ? from : position(wma)))
        return MCIERR_OUTOFRANGE;
    if (dwFlags & MCI_TEST)
        return 0;

    if (dwFlags & MCI_NOTIFY)
    {
        HANDLE old = InterlockedExchangePointer(&wma->callback, (HANDLE)lpParms->dwCallback);
        if (old)
            mciDriverNotify(old, wma->notify_devid, MCI_NOTIFY_ABORTED);
    }
    else if (dwFlags & (MCI_FROM | MCI_TO))
        tell(wma, MCI_NOTIFY_ABORTED);

    wma->mci_flags = dwFlags;
    wma->seek_start = from >= 0 ? from : 0;     /* (where a repeated film begins again) */

    if (wma->parent)
    {
        full = (dwFlags & (MCI_MCIAVI_PLAY_FULLSCREEN | MCI_MCIAVI_PLAY_FULLBY2)) != 0;
        if (!full)
            ShowWindow(wma->parent, SW_SHOW);
        if (full || (dwFlags & MCI_MCIAVI_PLAY_WINDOW) || wma->mode == MCI_MODE_STOP)
            full_screen(wma, full);
    }

    if (to <= (from >= 0 ? from : position(wma)))       /* at the end already */
    {
        halt(wma, 0);
        wma->pos = to;
        tell(wma, MCI_NOTIFY_SUCCESSFUL);
        return 0;
    }
    if ((err = run(wma, from, to)))
    {
        full_screen(wma, FALSE);
        InterlockedExchangePointer(&wma->callback, NULL);
        return err;
    }

    if (dwFlags & MCI_WAIT)
    {
        while (still_playing(wma))
        {
            MSG msg;
            wait_for(wma->thread, 20);
            /* its own window goes on living; the rest of the program waits */
            while (wma->window && PeekMessageW(&msg, wma->window, 0, 0, PM_REMOVE))
                DispatchMessageW(&msg);
            if (mciDriverYield(wDevID))
            {
                TRACE("the user has pressed the break key\n");
                halt(wma, MCI_NOTIFY_ABORTED);
                break;
            }
        }
        full_screen(wma, FALSE);
    }
    return 0;
}

/* to a place and stay there */
static void go_to(WINE_MCIQTZ *wma, REFERENCE_TIME pos)
{
    halt(wma, MCI_NOTIFY_ABORTED);
    if (pos != wma->pos || !wma->shown)
    {
        wma->pos = pos;
        wma->shown = FALSE;
        show_if_seen(wma);
    }
}

/***************************************************************************
 *                              MCIQTZ_mciSeek                  [internal]
 */
static DWORD MCIQTZ_mciSeek(UINT wDevID, DWORD dwFlags, LPMCI_SEEK_PARMS lpParms)
{
    WINE_MCIQTZ* wma;
    REFERENCE_TIME newpos;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if (!lpParms && (dwFlags & (MCI_TO | MCI_NOTIFY)))
        return MCIERR_NULL_PARAMETER_BLOCK;

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!wma->opened)
        return MCIERR_DEVICE_NOT_READY;

    if (dwFlags & MCI_SEEK_TO_START) {
        newpos = 0;
    } else if (dwFlags & MCI_SEEK_TO_END) {
        newpos = wma->length;
    } else if (dwFlags & MCI_TO) {
        newpos = to_time(wma, lpParms->dwTo);
        if (newpos > wma->length)
        {
            if (from_time(wma, newpos) > from_time(wma, wma->length))
                return MCIERR_OUTOFRANGE;
            newpos = wma->length;
        }
    } else {
        WARN("dwFlag doesn't tell where to seek to...\n");
        return MCIERR_MISSING_PARAMETER;
    }
    if (dwFlags & MCI_TEST)
        return 0;

    go_to(wma, newpos);

    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciStep                  [internal]
 */
static DWORD MCIQTZ_mciStep(UINT wDevID, DWORD dwFlags, LPMCI_DGV_STEP_PARMS lpParms)
{
    WINE_MCIQTZ *wma = MCIQTZ_mciGetOpenDev(wDevID);
    REFERENCE_TIME pos, by;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!lpParms && (dwFlags & (MCI_DGV_STEP_FRAMES | MCI_NOTIFY)))
        return MCIERR_NULL_PARAMETER_BLOCK;
    if (!wma->opened)
        return MCIERR_DEVICE_NOT_READY;
    if (!wma->width)
        return MCIERR_UNSUPPORTED_FUNCTION;

    by = wma->frame * ((dwFlags & MCI_DGV_STEP_FRAMES) ? (LONG)lpParms->dwFrames : 1);
    if (dwFlags & MCI_DGV_STEP_REVERSE)
        by = -by;
    if (dwFlags & MCI_TEST)
        return 0;
    halt(wma, MCI_NOTIFY_ABORTED);
    /* (whole pictures: the place a film was stopped at lies somewhere in one) */
    pos = (wma->pos + wma->frame / 100 + 1) / wma->frame * wma->frame + by;
    if (pos < 0 || pos > wma->length)
        return MCIERR_OUTOFRANGE;
    go_to(wma, pos);
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/* the graph is ready to go on at once */
static DWORD hold(WINE_MCIQTZ *wma, REFERENCE_TIME pos)
{
    HRESULT hr; LONG state; REFERENCE_TIME end = wma->length;

    lock(wma);
    if (wma->mode == MCI_MODE_STOP)
    {
        drain_events(wma);
        IMediaSeeking_SetPositions(wma->seek, &pos, AM_SEEKING_AbsolutePositioning, &end, AM_SEEKING_AbsolutePositioning);
        wma->segment = pos;
    }
    hr = IMediaControl_Pause(wma->pmctrl);
    if (SUCCEEDED(hr))
    {
        wma->mode = MCI_MODE_PAUSE;
        IMediaControl_GetState(wma->pmctrl, 5000, &state);
        wma->shown = TRUE;
    }
    else
        TRACE("Cannot pause filtergraph (hr = %lx)\n", hr);
    unlock(wma);
    return FAILED(hr) ? MCIERR_INTERNAL : 0;
}

/***************************************************************************
 *                              MCIQTZ_mciCue                   [internal]
 */
static DWORD MCIQTZ_mciCue(UINT wDevID, DWORD dwFlags, LPMCI_DGV_CUE_PARMS lpParms)
{
    WINE_MCIQTZ *wma = MCIQTZ_mciGetOpenDev(wDevID);
    REFERENCE_TIME pos;
    DWORD err;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!lpParms && (dwFlags & (MCI_TO | MCI_NOTIFY)))
        return MCIERR_NULL_PARAMETER_BLOCK;
    if (!wma->opened)
        return MCIERR_DEVICE_NOT_READY;
    if (dwFlags & MCI_DGV_CUE_INPUT)
        return MCIERR_UNSUPPORTED_FUNCTION;
    pos = (dwFlags & MCI_TO) ? to_time(wma, lpParms->dwTo) : position(wma);
    if (pos > wma->length)
        return MCIERR_OUTOFRANGE;
    if (dwFlags & MCI_TEST)
        return 0;
    if (wma->parent && !(dwFlags & MCI_DGV_CUE_NOSHOW))
        ShowWindow(wma->parent, SW_SHOW);
    halt(wma, MCI_NOTIFY_ABORTED);
    wma->pos = pos;
    if ((err = hold(wma, pos)))
        return err;
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciPause                 [internal]
 */
static DWORD MCIQTZ_mciPause(UINT wDevID, DWORD dwFlags, LPMCI_GENERIC_PARMS lpParms)
{
    WINE_MCIQTZ* wma;
    DWORD err;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!wma->opened)
        return MCIERR_DEVICE_NOT_READY;
    if (dwFlags & MCI_TEST)
        return 0;

    if (wma->thread && !still_playing(wma))
        halt(wma, 0);
    if ((err = hold(wma, wma->pos)))
        return err;
    if (lpParms && (dwFlags & MCI_NOTIFY))
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciResume                 [internal]
 */
static DWORD MCIQTZ_mciResume(UINT wDevID, DWORD dwFlags, LPMCI_GENERIC_PARMS lpParms)
{
    WINE_MCIQTZ* wma;
    DWORD err;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!wma->opened)
        return MCIERR_DEVICE_NOT_READY;
    if (wma->mode == MCI_MODE_STOP)
        return MCIERR_NONAPPLICABLE_FUNCTION;
    if (dwFlags & MCI_TEST)
        return 0;

    if (wma->mode == MCI_MODE_PAUSE)
    {
        if (wma->thread)
        {
            lock(wma);
            if (SUCCEEDED(IMediaControl_Run(wma->pmctrl)))
                wma->mode = MCI_MODE_PLAY;
            unlock(wma);
            err = wma->mode == MCI_MODE_PLAY ? 0 : MCIERR_INTERNAL;
        }
        else                            /* cued */
        {
            wma->mci_flags = 0;
            wma->seek_start = 0;
            err = run(wma, -1, wma->length);
        }
        if (err)
            return err;
    }
    if (lpParms && (dwFlags & MCI_NOTIFY))
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciLoad                  [internal]
 */
static DWORD MCIQTZ_mciLoad(UINT wDevID, DWORD dwFlags, LPMCI_LOAD_PARMSW lpParms)
{
    WINE_MCIQTZ *wma = MCIQTZ_mciGetOpenDev(wDevID);
    MCI_DGV_OPEN_PARMSW open = {0};
    DWORD err;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;
    if (!(dwFlags & MCI_LOAD_FILE) || !lpParms->lpfilename || !lpParms->lpfilename[0])
        return MCIERR_FILENAME_REQUIRED;
    if (dwFlags & MCI_TEST)
        return 0;
    close_file(wma);
    open.lpstrElementName = (WCHAR *)lpParms->lpfilename;
    if ((err = open_file(wma, lpParms->lpfilename, 0, &open)))
        return err;
    if (wma->window)
        SetWindowTextW(wma->window, base_name(wma->file));
    show_if_seen(wma);
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciGetDevCaps            [internal]
 */
static DWORD MCIQTZ_mciGetDevCaps(UINT wDevID, DWORD dwFlags, LPMCI_GETDEVCAPS_PARMS lpParms)
{
    WINE_MCIQTZ* wma;
    BOOL yes = FALSE;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if(!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;

    if (!(dwFlags & MCI_GETDEVCAPS_ITEM))
        return MCIERR_MISSING_PARAMETER;

    switch (lpParms->dwItem) {
        case MCI_GETDEVCAPS_HAS_AUDIO:
        case MCI_GETDEVCAPS_HAS_VIDEO:
        case MCI_GETDEVCAPS_USES_FILES:
        case MCI_GETDEVCAPS_COMPOUND_DEVICE:
        case MCI_GETDEVCAPS_CAN_PLAY:
        case MCI_DGV_GETDEVCAPS_CAN_STRETCH:
        case MCI_DGV_GETDEVCAPS_CAN_STR_IN:
        case MCI_DGV_GETDEVCAPS_CAN_TEST:
            yes = TRUE;
            break;
        case MCI_GETDEVCAPS_CAN_RECORD:
        case MCI_GETDEVCAPS_CAN_EJECT:
        case MCI_GETDEVCAPS_CAN_SAVE:
        case MCI_DGV_GETDEVCAPS_CAN_REVERSE:
        case MCI_DGV_GETDEVCAPS_CAN_LOCK:
        case MCI_DGV_GETDEVCAPS_CAN_FREEZE:
        case MCI_DGV_GETDEVCAPS_HAS_STILL:
        case MCI_DGV_GETDEVCAPS_PALETTES:       /* (the picture is mixed from the display's own colours) */
            break;
        case MCI_GETDEVCAPS_DEVICE_TYPE:
            lpParms->dwReturn = MAKEMCIRESOURCE(MCI_DEVTYPE_DIGITAL_VIDEO, MCI_DEVTYPE_DIGITAL_VIDEO);
            return MCI_RESOURCE_RETURNED;
        case MCI_DGV_GETDEVCAPS_MAX_WINDOWS:
            lpParms->dwReturn = 1;
            return 0;
        case MCI_DGV_GETDEVCAPS_MAXIMUM_RATE:
        case MCI_DGV_GETDEVCAPS_MINIMUM_RATE:
            lpParms->dwReturn = 1000;
            return 0;
        default:
            WARN("Unknown capability %08lx\n", lpParms->dwItem);
            return MCIERR_UNSUPPORTED_FUNCTION;
    }
    lpParms->dwReturn = yes ? MAKEMCIRESOURCE(TRUE, MCI_TRUE) : MAKEMCIRESOURCE(FALSE, MCI_FALSE);
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return MCI_RESOURCE_RETURNED;
}

/* on or off, for all or for one side */
static DWORD sound_switch(WINE_MCIQTZ *wma, DWORD side, BOOL on)
{
    switch (side)
    {
    case MCI_SET_AUDIO_ALL:   case 0x4001: wma->sound_off = !on; if (on) wma->side_off[0] = wma->side_off[1] = FALSE; break;
    case MCI_SET_AUDIO_LEFT:  case 0x4002: wma->side_off[0] = !on; break;
    case MCI_SET_AUDIO_RIGHT: case 0x4003: wma->side_off[1] = !on; break;
    default: return MCIERR_OUTOFRANGE;
    }
    return FAILED(set_sound(wma)) ? MCIERR_INTERNAL : 0;
}

static void video_switch(WINE_MCIQTZ *wma, BOOL on)
{
    wma->video_off = !on;
    if (wma->opened && wma->width)
        IVideoWindow_put_Visible(wma->vidwin, on ? OATRUE : OAFALSE);
}

/***************************************************************************
 *                              MCIQTZ_mciSet                   [internal]
 */
static DWORD MCIQTZ_mciSet(UINT wDevID, DWORD dwFlags, LPMCI_DGV_SET_PARMS lpParms)
{
    WINE_MCIQTZ* wma;
    BOOL on = (dwFlags & MCI_SET_ON) != 0;
    DWORD err = 0;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if(!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;

    if (dwFlags & (MCI_SET_DOOR_OPEN | MCI_SET_DOOR_CLOSED | MCI_DGV_SET_FILEFORMAT | MCI_DGV_SET_STILL))
        return MCIERR_UNSUPPORTED_FUNCTION;
    if ((dwFlags & (MCI_SET_AUDIO | MCI_SET_VIDEO | MCI_DGV_SET_SEEK_EXACTLY)) && on == ((dwFlags & MCI_SET_OFF) != 0))
        return on ? MCIERR_FLAGS_NOT_COMPATIBLE : MCIERR_MISSING_PARAMETER;
    if (!(dwFlags & (MCI_SET_TIME_FORMAT | MCI_SET_AUDIO | MCI_SET_VIDEO | MCI_DGV_SET_SEEK_EXACTLY | MCI_DGV_SET_SPEED)))
        return MCIERR_MISSING_PARAMETER;

    if (dwFlags & MCI_SET_TIME_FORMAT) {
        switch (lpParms->dwTimeFormat) {
            case MCI_FORMAT_MILLISECONDS:
                break;
            case MCI_FORMAT_FRAMES:
                if (!wma->opened || wma->width)
                    break;
                /* (sound has no pictures) fall through */
            default:
                WARN("Bad time format %lu\n", lpParms->dwTimeFormat);
                return MCIERR_BAD_TIME_FORMAT;
        }
        if (!(dwFlags & MCI_TEST))
            wma->time_format = lpParms->dwTimeFormat;
    }
    if (dwFlags & MCI_DGV_SET_SPEED)
    {
        HRESULT hr;

        if (!wma->opened)
            return MCIERR_DEVICE_NOT_READY;
        hr = IMediaSeeking_SetRate(wma->seek, lpParms->dwSpeed / 1000.0);
        if (FAILED(hr) || !lpParms->dwSpeed)
        {
            TRACE("speed %lu: hr %#lx\n", lpParms->dwSpeed, hr);
            return MCIERR_UNSUPPORTED_FUNCTION;
        }
        if (dwFlags & MCI_TEST)
            IMediaSeeking_SetRate(wma->seek, wma->speed / 1000.0);
        else
            wma->speed = lpParms->dwSpeed;
    }
    if (dwFlags & MCI_TEST)
        return 0;
    if (dwFlags & MCI_SET_AUDIO)
        err = sound_switch(wma, lpParms->dwAudio, on);
    if (dwFlags & MCI_SET_VIDEO)
        video_switch(wma, on);
    if (dwFlags & MCI_DGV_SET_SEEK_EXACTLY)
        wma->exact = on;                /* (DirectShow's seeking always is) */
    if (!err && (dwFlags & MCI_NOTIFY))
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return err;
}

/***************************************************************************
 *                              MCIQTZ_mciStatus                [internal]
 */
static DWORD MCIQTZ_mciStatus(UINT wDevID, DWORD dwFlags, LPMCI_DGV_STATUS_PARMSW lpParms)
{
    WINE_MCIQTZ* wma;
    DWORD ret = 0;
    int num = -1, res = 0, sw = -1;     /* a number; a name of WINMM's; on or off */

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if(!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;

    if (!(dwFlags & MCI_STATUS_ITEM)) {
        WARN("No status item specified\n");
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    TRACE("item %#lx, track %lu\n", lpParms->dwItem, (dwFlags & MCI_TRACK) ? lpParms->dwTrack : 0);
    if ((dwFlags & MCI_TRACK) && lpParms->dwTrack != 1)
        return MCIERR_OUTOFRANGE;
    if (wma->thread && !still_playing(wma))
        full_screen(wma, FALSE);

    switch (lpParms->dwItem) {
        case MCI_STATUS_LENGTH:
            num = from_time(wma, wma->length);
            break;
        case MCI_STATUS_POSITION:
            num = (dwFlags & (MCI_STATUS_START | MCI_TRACK)) ? 0 : from_time(wma, position(wma));
            break;
        case MCI_STATUS_NUMBER_OF_TRACKS:
        case MCI_STATUS_CURRENT_TRACK:
        case MCI_DGV_STATUS_AUDIO_STREAM:
        case MCI_DGV_STATUS_VIDEO_STREAM:
            num = 1;
            break;
        case MCI_STATUS_MODE:
        case MCI_DGV_STATUS_PAUSE_MODE:
            res = !wma->opened ? MCI_MODE_NOT_READY : wma->mode;
            break;
        case MCI_STATUS_MEDIA_PRESENT:
        case MCI_STATUS_READY:
            res = wma->opened ? MCI_TRUE : MCI_FALSE;
            break;
        case MCI_STATUS_TIME_FORMAT:
            lpParms->dwReturn = MAKEMCIRESOURCE(wma->time_format, MCI_FORMAT_RETURN_BASE + wma->time_format);
            ret = MCI_RESOURCE_RETURNED;
            break;
        case MCI_DGV_STATUS_HWND:
            if (!wma->parent)
                return MCIERR_NO_WINDOW;
            lpParms->dwReturn = (DWORD_PTR)wma->parent;
            break;
        case MCI_DGV_STATUS_HPAL:
            lpParms->dwReturn = 0;      /* (none of its own) */
            break;
        case MCI_DGV_STATUS_WINDOW_VISIBLE:
            res = wma->parent && IsWindowVisible(wma->parent) ? MCI_TRUE : MCI_FALSE;
            break;
        case MCI_DGV_STATUS_WINDOW_MINIMIZED:
            res = wma->parent && IsIconic(wma->parent) ? MCI_TRUE : MCI_FALSE;
            break;
        case MCI_DGV_STATUS_WINDOW_MAXIMIZED:
            res = wma->parent && IsZoomed(wma->parent) ? MCI_TRUE : MCI_FALSE;
            break;
        case MCI_DGV_STATUS_AUDIO:
            sw = !wma->sound_off && !((dwFlags & MCI_DGV_STATUS_LEFT) && wma->side_off[0]) && !((dwFlags & MCI_DGV_STATUS_RIGHT) && wma->side_off[1]);
            break;
        case MCI_DGV_STATUS_VIDEO:
            sw = !wma->video_off;
            break;
        case MCI_DGV_STATUS_SEEK_EXACTLY:
            sw = 1;
            break;
        case MCI_DGV_STATUS_VOLUME:
            num = (dwFlags & MCI_DGV_STATUS_LEFT) ? wma->volume[0] : (dwFlags & MCI_DGV_STATUS_RIGHT) ? wma->volume[1] :
                (dwFlags & MCI_DGV_STATUS_NOMINAL) ? 1000 : (wma->volume[0] + wma->volume[1]) / 2;
            break;
        case MCI_DGV_STATUS_SPEED:
            num = (dwFlags & MCI_DGV_STATUS_NOMINAL) ? 1000 : wma->speed;
            break;
        case MCI_AVI_STATUS_LAST_PLAY_SPEED:
            num = wma->speed;
            break;
        case MCI_DGV_STATUS_FRAME_RATE: /* pictures in 1000 seconds */
            if (!wma->width)
                return MCIERR_UNSUPPORTED_FUNCTION;
            num = (int)(10000000000.0 / wma->frame + 0.5);
            break;
        case MCI_DGV_STATUS_BITSPERPEL:
        {
            BITMAPINFOHEADER *bi; LONG size = 0;
            if (!wma->width)
                return MCIERR_UNSUPPORTED_FUNCTION;
            num = 24;
            if (wma->mode == MCI_MODE_PAUSE && SUCCEEDED(IBasicVideo_GetCurrentImage(wma->vidbasic, &size, NULL)) &&
                (bi = HeapAlloc(GetProcessHeap(), 0, size)))
            {
                if (SUCCEEDED(IBasicVideo_GetCurrentImage(wma->vidbasic, &size, (LONG *)bi)))
                    num = bi->biBitCount;
                HeapFree(GetProcessHeap(), 0, bi);
            }
            break;
        }
        case MCI_AVI_STATUS_FRAMES_SKIPPED:
            num = wma->opened ? left_out(wma) : 0;
            break;
        case MCI_AVI_STATUS_AUDIO_BREAKS:
        case MCI_DGV_STATUS_UNSAVED:
            num = 0;
            break;
        case MCI_DGV_STATUS_FORWARD:
            res = MCI_TRUE;
            break;
        case MCI_DGV_STATUS_FILE_MODE:
            lpParms->dwReturn = MAKEMCIRESOURCE(MCI_DGV_FILE_MODE_IDLE, MCI_DGV_FILE_MODE_IDLE_S);
            ret = MCI_RESOURCE_RETURNED | MCI_RESOURCE_DRIVER;
            break;
        case MCI_DGV_STATUS_FILE_COMPLETION:
            num = 100;
            break;
        case MCI_DGV_STATUS_MONITOR:
            lpParms->dwReturn = MAKEMCIRESOURCE(MCI_DGV_MONITOR_FILE, MCI_DGV_FILE_S);
            ret = MCI_RESOURCE_RETURNED | MCI_RESOURCE_DRIVER;
            break;
        default:
            TRACE("not for this device: item %#lx\n", lpParms->dwItem);
            return MCIERR_UNSUPPORTED_FUNCTION;
    }
    if (num >= 0)
        lpParms->dwReturn = num;
    else if (res)
    {
        lpParms->dwReturn = res == MCI_TRUE || res == MCI_FALSE ? MAKEMCIRESOURCE(res == MCI_TRUE, res) : MAKEMCIRESOURCE(res, res);
        ret = MCI_RESOURCE_RETURNED;
    }
    else if (sw >= 0)
    {
        lpParms->dwReturn = sw ? MAKEMCIRESOURCE(MCI_ON, MCI_ON_S) : MAKEMCIRESOURCE(MCI_OFF, MCI_OFF_S);
        ret = MCI_RESOURCE_RETURNED | MCI_RESOURCE_DRIVER;
    }

    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return ret;
}

/***************************************************************************
 *                              MCIQTZ_mciInfo                  [internal]
 */
static DWORD MCIQTZ_mciInfo(UINT wDevID, DWORD dwFlags, LPMCI_DGV_INFO_PARMSW lpParms)
{
    WINE_MCIQTZ *wma = MCIQTZ_mciGetOpenDev(wDevID);
    const WCHAR *s; WCHAR buf[MAX_PATH]; DWORD n;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if (!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;

    if (dwFlags & MCI_INFO_PRODUCT)
        s = wma->avi ? L"Video for Windows" : L"DirectShow";
    else if (dwFlags & MCI_INFO_VERSION)
        s = L"1.1";
    else if (dwFlags & MCI_INFO_FILE)
    {
        if (!wma->file)
            return MCIERR_FILENAME_REQUIRED;
        s = wma->file;
    }
    else if (dwFlags & MCI_DGV_INFO_TEXT)
    {
        if (!wma->parent)
            return MCIERR_NO_WINDOW;
        buf[0] = 0;
        GetWindowTextW(wma->parent, buf, MAX_PATH);
        s = buf;
    }
    else if (dwFlags & MCI_DGV_INFO_USAGE)
        s = L"";
    else
        return (dwFlags & MCI_DGV_INFO_ITEM) ? MCIERR_UNSUPPORTED_FUNCTION : MCIERR_MISSING_PARAMETER;
    if (dwFlags & MCI_TEST)
        return 0;
    if (!lpParms->lpstrReturn || !lpParms->dwRetSize)
        return MCIERR_PARAM_OVERFLOW;
    n = lstrlenW(s) + 1;
    if (n > lpParms->dwRetSize)
    {
        memcpy(lpParms->lpstrReturn, s, (lpParms->dwRetSize - 1) * sizeof(WCHAR));
        lpParms->lpstrReturn[lpParms->dwRetSize - 1] = 0;
        return MCIERR_PARAM_OVERFLOW;
    }
    lstrcpyW(lpParms->lpstrReturn, s);
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciWhere                 [internal]
 *
 * MCI's rectangles: left, top, width, height.
 */
static DWORD MCIQTZ_mciWhere(UINT wDevID, DWORD dwFlags, LPMCI_DGV_RECT_PARMS lpParms)
{
    WINE_MCIQTZ* wma;
    RECT rc;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if(!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!wma->opened || !wma->width || !wma->parent)
        return MCIERR_NO_WINDOW;

    if (dwFlags & MCI_DGV_WHERE_SOURCE) {
        SetRect(&rc, 0, 0, wma->width, wma->height);
        if (!(dwFlags & MCI_DGV_WHERE_MAX))
            IBasicVideo_GetSourcePosition(wma->vidbasic, &rc.left, &rc.top, &rc.right, &rc.bottom);
    } else if (dwFlags & MCI_DGV_WHERE_DESTINATION) {
        if (dwFlags & MCI_DGV_WHERE_MAX)
            GetClientRect(wma->parent, &rc);
        else
            rc = wma->dest;
        rc.right -= rc.left;
        rc.bottom -= rc.top;
    } else if (dwFlags & MCI_DGV_WHERE_WINDOW) {
        GetWindowRect(dwFlags & MCI_DGV_WHERE_MAX ? GetDesktopWindow() : wma->parent, &rc);
        rc.right -= rc.left;
        rc.bottom -= rc.top;
    } else if (dwFlags & (MCI_DGV_WHERE_FRAME | MCI_DGV_WHERE_VIDEO))
        return MCIERR_UNSUPPORTED_FUNCTION;
    else
        return MCIERR_MISSING_PARAMETER;
    TRACE("%s\n", wine_dbgstr_rect(&rc));
    lpParms->rc = rc;
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciWindow                [internal]
 */
static DWORD MCIQTZ_mciWindow(UINT wDevID, DWORD dwFlags, LPMCI_DGV_WINDOW_PARMSW lpParms)
{
    WINE_MCIQTZ *wma = MCIQTZ_mciGetOpenDev(wDevID);

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if(!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;

    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (dwFlags & MCI_TEST)
        return 0;

    if (dwFlags & MCI_DGV_WINDOW_HWND) {
        HWND hwnd, old = wma->parent;
        if (lpParms->hWnd && !IsWindow(lpParms->hWnd))
            return MCIERR_NO_WINDOW;
        if (!wma->opened || !wma->width)
            return MCIERR_INTERNAL;
        hwnd = lpParms->hWnd ? lpParms->hWnd : wma->window;
        TRACE("Setting parent window to %p.\n", hwnd);
        if (!hwnd)
            return MCIERR_NO_WINDOW;
        if (old != hwnd)
        {
            full_screen(wma, FALSE);
            wma->parent = hwnd;
            IVideoWindow_put_MessageDrain(wma->vidwin, (OAHWND)hwnd);
            IVideoWindow_put_Owner(wma->vidwin, (OAHWND)hwnd);
            place_video(wma, 0, 0, wma->width, wma->height);
            if (!wma->video_off)
                IVideoWindow_put_Visible(wma->vidwin, OATRUE);

            if (old && old == wma->window)
                ShowWindow(wma->window, SW_HIDE);
            else if (hwnd == wma->window)
                ShowWindow(wma->window, SW_SHOW);
            show_if_seen(wma);
        }
    }
    if (dwFlags & MCI_DGV_WINDOW_STATE) {
        if (!wma->parent)
            return MCIERR_NO_WINDOW;
        TRACE("Setting nCmdShow to %d\n", lpParms->nCmdShow);
        ShowWindow(wma->parent, lpParms->nCmdShow);
        show_if_seen(wma);
    }
    if (dwFlags & MCI_DGV_WINDOW_TEXT) {
        if (!wma->parent)
            return MCIERR_NO_WINDOW;
        TRACE("Setting caption to %s\n", debugstr_w(lpParms->lpstrText));
        SetWindowTextW(wma->parent, lpParms->lpstrText);
    }
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciPut                   [internal]
 *
 * MCI's rectangles: left, top, width, height.
 */
static DWORD MCIQTZ_mciPut(UINT wDevID, DWORD dwFlags, MCI_DGV_RECT_PARMS *lpParms)
{
    WINE_MCIQTZ *wma = MCIQTZ_mciGetOpenDev(wDevID);
    BOOL given = (dwFlags & MCI_DGV_RECT) != 0;
    RECT rc = {0, 0, 0, 0};
    HRESULT hr;

    TRACE("(%04x, %08lX, %p)\n", wDevID, dwFlags, lpParms);

    if(!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;

    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!wma->opened || !wma->width || !wma->parent)
        return MCIERR_NO_WINDOW;
    if (given)
    {
        rc = lpParms->rc;
        TRACE("%s\n", wine_dbgstr_rect(&rc));
        if (rc.right < 0 || rc.bottom < 0)
            return MCIERR_OUTOFRANGE;
    }
    if (dwFlags & (MCI_DGV_PUT_FRAME | MCI_DGV_PUT_VIDEO))
        return MCIERR_UNSUPPORTED_FUNCTION;
    if (!(dwFlags & (MCI_DGV_PUT_SOURCE | MCI_DGV_PUT_DESTINATION | MCI_DGV_PUT_WINDOW)))
        return MCIERR_MISSING_PARAMETER;
    if (dwFlags & MCI_TEST)
        return 0;

    if (dwFlags & MCI_DGV_PUT_WINDOW)
    {
        UINT how = SWP_NOZORDER | SWP_NOACTIVATE;
        if (!given)                     /* the size of the picture, at the same place */
        {
            SetRect(&rc, 0, 0, wma->width, wma->height);
            dwFlags |= MCI_DGV_PUT_CLIENT;
            how |= SWP_NOMOVE;
        }
        if (dwFlags & MCI_DGV_PUT_CLIENT)
        {
            RECT w;
            SetRect(&w, rc.left, rc.top, rc.left + rc.right, rc.top + rc.bottom);
            AdjustWindowRectEx(&w, GetWindowLongW(wma->parent, GWL_STYLE), GetMenu(wma->parent) != NULL &&
                    !(GetWindowLongW(wma->parent, GWL_STYLE) & WS_CHILD), GetWindowLongW(wma->parent, GWL_EXSTYLE));
            SetRect(&rc, w.left, w.top, w.right - w.left, w.bottom - w.top);
        }
        SetWindowPos(wma->parent, NULL, rc.left, rc.top, rc.right, rc.bottom, how);
    }
    else if (dwFlags & MCI_DGV_PUT_DESTINATION)
    {
        if (!given)
            GetClientRect(wma->parent, &rc);
        place_video(wma, rc.left, rc.top, rc.right, rc.bottom);
    }
    else
    {
        if (!given)
            hr = IBasicVideo_SetDefaultSourcePosition(wma->vidbasic);
        else
            hr = IBasicVideo_SetSourcePosition(wma->vidbasic, rc.left, rc.top, rc.right, rc.bottom);
        if (FAILED(hr))
        {
            WARN("no such part of the picture, hr %#lx\n", hr);
            return MCIERR_OUTOFRANGE;
        }
        if (wma->mode == MCI_MODE_STOP)
            wma->shown = FALSE;
    }
    show_if_seen(wma);
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return 0;
}

/******************************************************************************
 *              MCIAVI_mciUpdate            [internal]
 */
static DWORD MCIQTZ_mciUpdate(UINT wDevID, DWORD dwFlags, LPMCI_DGV_UPDATE_PARMS lpParms)
{
    WINE_MCIQTZ *wma;
    HWND w;
    RECT d;
    DWORD ret = 0;
    int save;

    TRACE("%04x, %08lx, %p\n", wDevID, dwFlags, lpParms);

    if(!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!wma->opened || !wma->width)
        return MCIERR_NO_WINDOW;
    if (dwFlags & MCI_TEST)
        return 0;

    w = video_window(wma);
    if (!wma->shown)
        show_frame(wma);
    if (dwFlags & MCI_DGV_UPDATE_HDC)
    {
        d = wma->dest;
        save = SaveDC(lpParms->hDC);
        if (dwFlags & MCI_DGV_RECT)
            IntersectClipRect(lpParms->hDC, lpParms->rc.left, lpParms->rc.top, lpParms->rc.left + lpParms->rc.right, lpParms->rc.top + lpParms->rc.bottom);
        if (!w || !SendMessageW(w, WM_QTZ_DRAW, (WPARAM)lpParms->hDC, (LPARAM)&d))
        {
            WARN("no picture\n");
            ret = MCIERR_INTERNAL;
        }
        RestoreDC(lpParms->hDC, save);
    }
    else if (w)
    {
        InvalidateRect(w, NULL, FALSE);
        UpdateWindow(w);
    }
    if (!ret && (dwFlags & MCI_NOTIFY))
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return ret;
}

/***************************************************************************
 *                              MCIQTZ_mciRealize               [internal]
 */
static DWORD MCIQTZ_mciRealize(UINT wDevID, DWORD dwFlags, LPMCI_GENERIC_PARMS lpParms)
{
    WINE_MCIQTZ *wma = MCIQTZ_mciGetOpenDev(wDevID);
    HWND w;

    TRACE("%04x, %08lx, %p\n", wDevID, dwFlags, lpParms);

    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!wma->opened || !wma->width)
        return MCIERR_NO_WINDOW;
    if (dwFlags & MCI_TEST)
        return 0;
    if ((w = video_window(wma)))        /* (drawn again with the palette as it is now) */
        InvalidateRect(w, NULL, FALSE);
    if (lpParms && (dwFlags & MCI_NOTIFY))
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciSetAudio              [internal]
 */
static DWORD MCIQTZ_mciSetAudio(UINT wDevID, DWORD dwFlags, LPMCI_DGV_SETAUDIO_PARMSW lpParms)
{
    WINE_MCIQTZ *wma;
    DWORD ret = 0, side = (dwFlags & MCI_DGV_SETAUDIO_LEFT) ? MCI_SET_AUDIO_LEFT : (dwFlags & MCI_DGV_SETAUDIO_RIGHT) ? MCI_SET_AUDIO_RIGHT : MCI_SET_AUDIO_ALL;

    TRACE("(%04x, %08lx, %p)\n", wDevID, dwFlags, lpParms);

    if(!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;

    wma = MCIQTZ_mciGetOpenDev(wDevID);
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;

    if (dwFlags & (MCI_DGV_SETAUDIO_ALG | MCI_DGV_SETAUDIO_QUALITY | MCI_DGV_SETAUDIO_RECORD | MCI_DGV_SETAUDIO_INPUT | MCI_DGV_SETAUDIO_CLOCKTIME))
        return MCIERR_UNSUPPORTED_FUNCTION;
    if (dwFlags & MCI_DGV_SETAUDIO_ITEM) {
        TRACE("item %#lx, value %lu\n", lpParms->dwItem, lpParms->dwValue);
        switch (lpParms->dwItem) {
        case MCI_DGV_SETAUDIO_VOLUME:
            if (!(dwFlags & MCI_DGV_SETAUDIO_VALUE))
                return MCIERR_MISSING_PARAMETER;
            if (lpParms->dwValue > 1000)
                return MCIERR_OUTOFRANGE;
            if (dwFlags & MCI_TEST)
                break;
            if (side != MCI_SET_AUDIO_RIGHT)
                wma->volume[0] = lpParms->dwValue;
            if (side != MCI_SET_AUDIO_LEFT)
                wma->volume[1] = lpParms->dwValue;
            if (FAILED(set_sound(wma)))
                ret = MCIERR_INTERNAL;
            break;
        case MCI_DGV_SETAUDIO_STREAM:
            if (!(dwFlags & MCI_DGV_SETAUDIO_VALUE))
                return MCIERR_MISSING_PARAMETER;
            if (lpParms->dwValue != 1)
                return MCIERR_OUTOFRANGE;
            break;
        default:
            TRACE("not for this device: item %08lx\n", lpParms->dwItem);
            return MCIERR_UNSUPPORTED_FUNCTION;
        }
    } else if (!(dwFlags & (MCI_SET_ON | MCI_SET_OFF)))
        return MCIERR_MISSING_PARAMETER;
    if (dwFlags & (MCI_SET_ON | MCI_SET_OFF))
    {
        if ((dwFlags & (MCI_SET_ON | MCI_SET_OFF)) == (MCI_SET_ON | MCI_SET_OFF))
            return MCIERR_FLAGS_NOT_COMPATIBLE;
        if (!(dwFlags & MCI_TEST))
            ret = sound_switch(wma, side, (dwFlags & MCI_SET_ON) != 0);
    }
    if (!ret && (dwFlags & MCI_NOTIFY))
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);

    return ret;
}

/***************************************************************************
 *                              MCIQTZ_mciSetVideo              [internal]
 */
static DWORD MCIQTZ_mciSetVideo(UINT wDevID, DWORD dwFlags, LPMCI_DGV_SETVIDEO_PARMSW lpParms)
{
    WINE_MCIQTZ *wma = MCIQTZ_mciGetOpenDev(wDevID);

    TRACE("(%04x, %08lx, %p)\n", wDevID, dwFlags, lpParms);

    if (!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;

    if (dwFlags & MCI_DGV_SETVIDEO_ITEM)
    {
        if (lpParms->dwItem != MCI_DGV_SETVIDEO_STREAM)
            return MCIERR_UNSUPPORTED_FUNCTION;
        if (!(dwFlags & MCI_DGV_SETVIDEO_VALUE))
            return MCIERR_MISSING_PARAMETER;
        if (lpParms->dwValue != 1)
            return MCIERR_OUTOFRANGE;
    }
    else if (!(dwFlags & (MCI_SET_ON | MCI_SET_OFF)))
        return MCIERR_UNSUPPORTED_FUNCTION;
    if ((dwFlags & (MCI_SET_ON | MCI_SET_OFF)) && !(dwFlags & MCI_TEST))
        video_switch(wma, (dwFlags & MCI_SET_ON) != 0);
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/***************************************************************************
 *                              MCIQTZ_mciSignal                [internal]
 *
 * MM_MCISIGNAL to a window at a place of the film, or every so often.
 */
static DWORD MCIQTZ_mciSignal(UINT wDevID, DWORD dwFlags, LPMCI_DGV_SIGNAL_PARMS lpParms)
{
    WINE_MCIQTZ *wma = MCIQTZ_mciGetOpenDev(wDevID);
    DWORD user; int i, k = -1;

    TRACE("(%04x, %08lx, %p)\n", wDevID, dwFlags, lpParms);

    if (!lpParms)
        return MCIERR_NULL_PARAMETER_BLOCK;
    if (!wma)
        return MCIERR_INVALID_DEVICE_ID;
    if (!wma->opened)
        return MCIERR_DEVICE_NOT_READY;
    if ((dwFlags & MCI_DGV_SIGNAL_EVERY) && !lpParms->dwPeriod)
        return MCIERR_OUTOFRANGE;
    if ((dwFlags & MCI_DGV_SIGNAL_AT) && to_time(wma, lpParms->dwPosition) > wma->length)
        return MCIERR_OUTOFRANGE;
    /* (a command string has a window only with "notify") */
    if (!(dwFlags & MCI_DGV_SIGNAL_CANCEL) && !IsWindow((HWND)lpParms->dwCallback))
        return MCIERR_NO_WINDOW;
    if (dwFlags & MCI_TEST)
        return 0;

    user = (dwFlags & MCI_DGV_SIGNAL_USERVAL) ? lpParms->dwUserParm : 0;
    lock(wma);
    for (i = 0; i < MCIQTZ_SIGNALS && k < 0; ++i)       /* the one of this value, else a free one */
        if (wma->sig[i].on && wma->sig[i].user == user)
            k = i;
    if (dwFlags & MCI_DGV_SIGNAL_CANCEL)
    {
        if (k >= 0)
            wma->sig[k].on = FALSE;
        unlock(wma);
        return k >= 0 ? 0 : MCIERR_OUTOFRANGE;
    }
    for (i = 0; i < MCIQTZ_SIGNALS && k < 0; ++i)
        if (!wma->sig[i].on)
            k = i;
    if (k >= 0)
    {
        wma->sig[k].wnd = (HWND)lpParms->dwCallback;
        wma->sig[k].at = (dwFlags & MCI_DGV_SIGNAL_AT) ? lpParms->dwPosition : from_time(wma, position(wma));
        wma->sig[k].every = (dwFlags & MCI_DGV_SIGNAL_EVERY) ? lpParms->dwPeriod : 0;
        wma->sig[k].user = user;
        wma->sig[k].position = (dwFlags & MCI_DGV_SIGNAL_POSITION) != 0;
        wma->sig[k].on = TRUE;
        aim_signals(wma, position(wma));
    }
    unlock(wma);
    if (k < 0)
        return MCIERR_OUT_OF_MEMORY;
    if (dwFlags & MCI_NOTIFY)
        MCIQTZ_mciNotify(lpParms->dwCallback, wma, MCI_NOTIFY_SUCCESSFUL);
    return 0;
}

/*======================================================================*
 *                          MCI QTZ entry points                        *
 *======================================================================*/

/**************************************************************************
 *                              DriverProc (MCIQTZ.@)
 */
LRESULT CALLBACK MCIQTZ_DriverProc(DWORD_PTR dwDevID, HDRVR hDriv, UINT wMsg,
                                   LPARAM dwParam1, LPARAM dwParam2)
{
    TRACE("(%08IX, %p, %08X, %08IX, %08IX)\n",
          dwDevID, hDriv, wMsg, dwParam1, dwParam2);

    switch (wMsg) {
        case DRV_LOAD:                  return 1;
        case DRV_FREE:                  return 1;
        case DRV_OPEN:                  return MCIQTZ_drvOpen((LPCWSTR)dwParam1, (LPMCI_OPEN_DRIVER_PARMSW)dwParam2);
        case DRV_CLOSE:                 return MCIQTZ_drvClose(dwDevID);
        case DRV_ENABLE:                return 1;
        case DRV_DISABLE:               return 1;
        case DRV_QUERYCONFIGURE:        return 0;       /* (there is nothing to set) */
        case DRV_CONFIGURE:             return DRVCNF_CANCEL;
        case DRV_INSTALL:               return DRVCNF_RESTART;
        case DRV_REMOVE:                return DRVCNF_RESTART;
    }

    /* session instance */
    if (dwDevID == 0xFFFFFFFF)
        return 1;

    switch (wMsg) {
        case MCI_OPEN_DRIVER:   return MCIQTZ_mciOpen      (dwDevID, dwParam1, (LPMCI_DGV_OPEN_PARMSW)     dwParam2);
        case MCI_CLOSE_DRIVER:  return MCIQTZ_mciClose     (dwDevID, dwParam1, (LPMCI_GENERIC_PARMS)       dwParam2);
        case MCI_PLAY:          return MCIQTZ_mciPlay      (dwDevID, dwParam1, (LPMCI_PLAY_PARMS)          dwParam2);
        case MCI_SEEK:          return MCIQTZ_mciSeek      (dwDevID, dwParam1, (LPMCI_SEEK_PARMS)          dwParam2);
        case MCI_STOP:          return MCIQTZ_mciStop      (dwDevID, dwParam1, (LPMCI_GENERIC_PARMS)       dwParam2);
        case MCI_PAUSE:         return MCIQTZ_mciPause     (dwDevID, dwParam1, (LPMCI_GENERIC_PARMS)       dwParam2);
        case MCI_RESUME:        return MCIQTZ_mciResume    (dwDevID, dwParam1, (LPMCI_GENERIC_PARMS)       dwParam2);
        case MCI_GETDEVCAPS:    return MCIQTZ_mciGetDevCaps(dwDevID, dwParam1, (LPMCI_GETDEVCAPS_PARMS)    dwParam2);
        case MCI_SET:           return MCIQTZ_mciSet       (dwDevID, dwParam1, (LPMCI_DGV_SET_PARMS)       dwParam2);
        case MCI_STATUS:        return MCIQTZ_mciStatus    (dwDevID, dwParam1, (LPMCI_DGV_STATUS_PARMSW)   dwParam2);
        case MCI_WHERE:         return MCIQTZ_mciWhere     (dwDevID, dwParam1, (LPMCI_DGV_RECT_PARMS)      dwParam2);
        case MCI_INFO:          return MCIQTZ_mciInfo      (dwDevID, dwParam1, (LPMCI_DGV_INFO_PARMSW)     dwParam2);
        case MCI_LOAD:          return MCIQTZ_mciLoad      (dwDevID, dwParam1, (LPMCI_LOAD_PARMSW)         dwParam2);
        case MCI_CUE:           return MCIQTZ_mciCue       (dwDevID, dwParam1, (LPMCI_DGV_CUE_PARMS)       dwParam2);
        case MCI_STEP:          return MCIQTZ_mciStep      (dwDevID, dwParam1, (LPMCI_DGV_STEP_PARMS)      dwParam2);
        case MCI_REALIZE:       return MCIQTZ_mciRealize   (dwDevID, dwParam1, (LPMCI_GENERIC_PARMS)       dwParam2);
        /* Digital Video specific */
        case MCI_SETAUDIO:      return MCIQTZ_mciSetAudio  (dwDevID, dwParam1, (LPMCI_DGV_SETAUDIO_PARMSW) dwParam2);
        case MCI_SETVIDEO:      return MCIQTZ_mciSetVideo  (dwDevID, dwParam1, (LPMCI_DGV_SETVIDEO_PARMSW) dwParam2);
        case MCI_SIGNAL:        return MCIQTZ_mciSignal    (dwDevID, dwParam1, (LPMCI_DGV_SIGNAL_PARMS)    dwParam2);
        case MCI_UPDATE:        return MCIQTZ_mciUpdate    (dwDevID, dwParam1, (LPMCI_DGV_UPDATE_PARMS)    dwParam2);
        case MCI_WINDOW:        return MCIQTZ_mciWindow    (dwDevID, dwParam1, (LPMCI_DGV_WINDOW_PARMSW)   dwParam2);
        case MCI_PUT:           return MCIQTZ_mciPut       (dwDevID, dwParam1, (MCI_DGV_RECT_PARMS *)      dwParam2);
        case MCI_RECORD:
        case MCI_SAVE:
        case MCI_FREEZE:
        case MCI_UNFREEZE:
        case MCI_COPY:
        case MCI_CUT:
        case MCI_DELETE:
        case MCI_PASTE:
        case MCI_CAPTURE:
        case MCI_MONITOR:
        case MCI_RESERVE:
        case MCI_QUALITY:
        case MCI_LIST:
        case MCI_UNDO:
        case MCI_CONFIGURE:
        case MCI_RESTORE:
        case MCI_SPIN:
        case MCI_ESCAPE:
            TRACE("Unsupported command [%08X]\n", wMsg);
            return MCIERR_UNSUPPORTED_FUNCTION;
        case MCI_OPEN:
        case MCI_CLOSE:
            FIXME("Shouldn't receive a MCI_OPEN or CLOSE message\n");
            break;
        default:
            if (wMsg >= DRV_MCI_FIRST && wMsg <= DRV_MCI_LAST)
                break;
            TRACE("Sending msg [%08X] to default driver proc\n", wMsg);
            return DefDriverProc(dwDevID, hDriv, wMsg, dwParam1, dwParam2);
    }

    return MCIERR_UNRECOGNIZED_COMMAND;
}
