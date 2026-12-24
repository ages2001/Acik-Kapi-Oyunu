/*
 * Direct Sound Audio Renderer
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
#include "windef.h"
#include "winbase.h"
#include "dshow.h"
#include "evcode.h"
#include "strmif.h"
#include "dsound.h"
#include "amaudio.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(quartz);

struct dsound_render
{
    struct strmbase_filter filter;
    struct strmbase_passthrough passthrough;
    IAMDirectSound IAMDirectSound_iface;
    IBasicAudio IBasicAudio_iface;
    IQualityControl IQualityControl_iface;
    IUnknown *system_clock;

    struct strmbase_sink sink;

    HANDLE render_thread;
    CRITICAL_SECTION render_cs;
    CONDITION_VARIABLE render_cv;
    IMediaSample **queued_samples;
    size_t queued_sample_count, queued_samples_capacity;
    bool render_thread_shutdown;

    /* Signaled when the filter has completed a state change. The filter waits
     * for this event in IBaseFilter::GetState(). */
    HANDLE state_event;
    /* Signaled when a flush or state change occurs, i.e. anything that needs
     * to immediately unblock the streaming thread. */
    HANDLE flush_event;
    REFERENCE_TIME stream_start;
    BOOL eos, eos_complete_pending, eos_completed;
    BOOL rendering;                         /* the render thread has a sample in its hands */

    IDirectSound8 *dsound;
    LPDIRECTSOUNDBUFFER dsbuffer;
    DWORD buf_size;
    LONGLONG played, written, play_from;    /* bytes: the play cursor; behind the last sample, or -1; where it started */
    LONGLONG map_pos;                       /* this byte ... */
    REFERENCE_TIME map_time;                /* ... belongs to this time of the stream */
    REFERENCE_TIME paused_at;               /* the stream's time while it is not running */
    BOOL mapped, playing, play_pending, own_clock, fresh;
    DWORD last_ticks, pending_since, underruns;

    LONG volume;
    LONG pan;
};

static struct dsound_render *impl_from_strmbase_pin(struct strmbase_pin *iface)
{
    return CONTAINING_RECORD(iface, struct dsound_render, sink.pin);
}

static struct dsound_render *impl_from_strmbase_filter(struct strmbase_filter *iface)
{
    return CONTAINING_RECORD(iface, struct dsound_render, filter);
}

static struct dsound_render *impl_from_IBasicAudio(IBasicAudio *iface)
{
    return CONTAINING_RECORD(iface, struct dsound_render, IBasicAudio_iface);
}

static struct dsound_render *impl_from_IAMDirectSound(IAMDirectSound *iface)
{
    return CONTAINING_RECORD(iface, struct dsound_render, IAMDirectSound_iface);
}

/* ---- the sound buffer ----
 *
 * RetroExtender: places in the buffer are counted in bytes since the renderer
 * was connected (64 bits), so "behind" and "ahead" need no guessing when the
 * buffer wraps.  The buffer is filled while the graph is paused: a slow
 * machine has a second of sound in it when the film starts (Wine began to
 * write when the cursor was moving already, and lost the first second to
 * gaps - measured on Windows NT 3.1).  While sound is playing the graph's
 * clock follows it: sound cards do not run exactly at the system's time, and
 * after a gap the pictures have to wait. */

static REFERENCE_TIME time_from_bytes(struct dsound_render *filter, LONGLONG bytes)
{
    const WAVEFORMATEX *wfx = (WAVEFORMATEX *)filter->sink.pin.mt.pbFormat;
    return bytes * 10000000 / wfx->nAvgBytesPerSec;
}

static LONGLONG bytes_from_time(struct dsound_render *filter, REFERENCE_TIME time)
{
    const WAVEFORMATEX *wfx = (WAVEFORMATEX *)filter->sink.pin.mt.pbFormat;
    LONGLONG ret = time * wfx->nAvgBytesPerSec / 10000000;
    return ret - ret % wfx->nBlockAlign;
}

static void clear_buffer(struct dsound_render *filter, DWORD pos, DWORD size)
{
    const WAVEFORMATEX *wfx = (WAVEFORMATEX *)filter->sink.pin.mt.pbFormat;
    void *buf1, *buf2;
    DWORD size1, size2;

    if (!size || FAILED(IDirectSoundBuffer_Lock(filter->dsbuffer, pos, size, &buf1, &size1, &buf2, &size2, 0)))
        return;
    memset(buf1, wfx->wBitsPerSample == 8 ? 0x80 : 0, size1);
    if (buf2)
        memset(buf2, wfx->wBitsPerSample == 8 ? 0x80 : 0, size2);
    IDirectSoundBuffer_Unlock(filter->dsbuffer, buf1, size1, buf2, size2);
}

/* the stream begins, or goes on from another place: nothing is written yet */
static void reset_buffer(struct dsound_render *filter)
{
    if (filter->dsbuffer)
    {
        clear_buffer(filter, 0, filter->buf_size);
        filter->written = -1;
        filter->mapped = FALSE;
    }
    filter->paused_at = 0;
    filter->fresh = TRUE;
}

/* the time of the stream now; FALSE: no clock */
static BOOL get_stream_time(struct dsound_render *filter, REFERENCE_TIME *time)
{
    if (filter->filter.state != State_Running || filter->play_pending)
    {
        *time = filter->paused_at;
        return TRUE;
    }
    if (!filter->filter.clock)
        return FALSE;
    IReferenceClock_GetTime(filter->filter.clock, time);
    *time -= filter->stream_start;
    return TRUE;
}

/* where the play cursor is; what it has passed becomes silence */
static void update_positions(struct dsound_render *filter, LONGLONG *min_write)
{
    DWORD playpos, writepos, adv, ticks = timeGetTime();
    LONGLONG expect;

    IDirectSoundBuffer_GetCurrentPosition(filter->dsbuffer, &playpos, &writepos);
    adv = (playpos + filter->buf_size - (DWORD)(filter->played % filter->buf_size)) % filter->buf_size;
    /* nobody looked for so long that the cursor has gone round? */
    expect = bytes_from_time(filter, (REFERENCE_TIME)(ticks - filter->last_ticks) * 10000);
    filter->last_ticks = ticks;
    clear_buffer(filter, (DWORD)(filter->played % filter->buf_size), adv);
    filter->played += adv;
    if (filter->playing && expect > (LONGLONG)adv + filter->buf_size / 2)
    {
        clear_buffer(filter, 0, filter->buf_size);
        filter->played += (expect - adv + filter->buf_size / 2) / filter->buf_size * filter->buf_size;
    }
    *min_write = filter->played;
    if (filter->playing)
        *min_write += (writepos + filter->buf_size - playpos) % filter->buf_size;
}

/* the clock of the graph is ours: it goes with the sound */
static void follow_sound(struct dsound_render *filter)
{
    if (!filter->mapped || !filter->playing || !filter->own_clock)
        return;
    system_clock_follow(filter->system_clock, filter->stream_start + filter->map_time
            + time_from_bytes(filter, filter->played - filter->map_pos), filter->fresh);
    if (filter->played - filter->play_from > filter->buf_size / 8)      /* (the first blocks of the device are on their way) */
        filter->fresh = FALSE;
}

/* the cursor starts when the stream's time comes to where it stood */
static void check_play(struct dsound_render *filter)
{
    REFERENCE_TIME now;

    if (!filter->play_pending)
        return;
    EnterCriticalSection(&filter->render_cs);
    if (filter->play_pending && filter->filter.clock)
    {
        IReferenceClock_GetTime(filter->filter.clock, &now);
        if (now - filter->stream_start < filter->paused_at - 20000)
        {
            LeaveCriticalSection(&filter->render_cs);
            return;
        }
        /* a quarter of a second of sound first: a slow machine needs it, and
         * the pictures wait as well when the clock is ours */
        if (!filter->pending_since)
            filter->pending_since = timeGetTime() | 1;
        if (!filter->eos && filter->written - filter->played < filter->buf_size / 4
                && timeGetTime() - filter->pending_since < 300)
        {
            if (filter->own_clock)
                system_clock_follow(filter->system_clock, filter->stream_start + filter->paused_at, TRUE);
            LeaveCriticalSection(&filter->render_cs);
            return;
        }
    }
    if (filter->play_pending)
    {
        filter->play_pending = FALSE;
        filter->playing = TRUE;
        filter->play_from = filter->played;
        filter->last_ticks = timeGetTime();
        IDirectSoundBuffer_Play(filter->dsbuffer, 0, 0, DSBPLAY_LOOPING);
    }
    LeaveCriticalSection(&filter->render_cs);
}

/* where the next sample goes, and how much room there is; time: its start, or -1 */
static LONGLONG get_write_pos(struct dsound_render *filter, REFERENCE_TIME time, DWORD *room)
{
    REFERENCE_TIME max_lag = 50 * 10000, now, delta;
    LONGLONG min_write, pos;

    update_positions(filter, &min_write);
    if (filter->written >= 0 && filter->written < min_write)
    {
        filter->written = -1;
        filter->underruns++;
    }
    pos = filter->written;
    if (pos < 0)
    {
        pos = min_write;
        max_lag = 0;
    }

    if (time >= 0 && get_stream_time(filter, &now))
    {
        /* If the stream time of a sample is in the past (i.e. the sample is
         * late), or earlier than the last sample's end time, or there is a gap
         * between the last sample's end time and this sample less than a
         * certain threshold, native simply treats the two as continuous,
         * ignoring this sample's play time and rendering the whole sample even
         * if it's late. */
        delta = time - (now + time_from_bytes(filter, pos - filter->played));
        if (delta > max_lag)
        {
            TRACE("Sample starts %s after the last one.\n", debugstr_time(delta));
            pos += bytes_from_time(filter, delta);
        }
    }
    *room = pos - filter->played < filter->buf_size ? filter->buf_size - (DWORD)(pos - filter->played) : 0;
    return pos;
}

static HRESULT send_sample_data(struct dsound_render *filter,
        REFERENCE_TIME time, BOOL discontinuity, const BYTE *data, DWORD size)
{
    REFERENCE_TIME start = discontinuity ? time : -1;
    HRESULT hr;

    while (size && filter->filter.state != State_Stopped)
    {
        DWORD room, size1, size2;
        BYTE *buf1, *buf2;
        LONGLONG pos;

        check_play(filter);
        pos = get_write_pos(filter, start, &room);
        follow_sound(filter);
        if (!room)
        {
            if (!WaitForSingleObject(filter->flush_event, 10))
            {
                TRACE("Flush signaled; discarding sample.\n");
                return VFW_E_WRONG_STATE;
            }
            continue;
        }

        if (FAILED(hr = IDirectSoundBuffer_Lock(filter->dsbuffer, (DWORD)(pos % filter->buf_size), min(room, size),
                (void **)&buf1, &size1, (void **)&buf2, &size2, 0)))
        {
            ERR("Failed to lock sound buffer, hr %#lx.\n", hr);
            break;
        }
        memcpy(buf1, data, size1);
        if (size2)
            memcpy(buf2, data + size1, size2);
        data += size1 + size2;
        IDirectSoundBuffer_Unlock(filter->dsbuffer, buf1, size1, buf2, size2);

        if (time >= 0)
        {
            filter->map_pos = pos;
            filter->map_time = time;
            filter->mapped = TRUE;
            time = -1;
        }
        start = -1;
        filter->written = pos + size1 + size2;
        size -= size1 + size2;
    }
    return S_OK;
}

static HRESULT configure_buffer(struct dsound_render *filter, IMediaSample *pSample)
{
    HRESULT hr;
    AM_MEDIA_TYPE *amt;

    if (IMediaSample_GetMediaType(pSample, &amt) == S_OK)
    {
        AM_MEDIA_TYPE *orig = &filter->sink.pin.mt;
        WAVEFORMATEX *origfmt = (WAVEFORMATEX *)orig->pbFormat;
        WAVEFORMATEX *newfmt = (WAVEFORMATEX *)amt->pbFormat;

        TRACE("Format change.\n");
        strmbase_dump_media_type(amt);

        if (origfmt->wFormatTag == newfmt->wFormatTag &&
            origfmt->nChannels == newfmt->nChannels &&
            origfmt->nBlockAlign == newfmt->nBlockAlign &&
            origfmt->wBitsPerSample == newfmt->wBitsPerSample &&
            origfmt->cbSize ==  newfmt->cbSize)
        {
            if (origfmt->nSamplesPerSec != newfmt->nSamplesPerSec)
            {
                hr = IDirectSoundBuffer_SetFrequency(filter->dsbuffer,
                                                     newfmt->nSamplesPerSec);
                if (FAILED(hr))
                    return VFW_E_TYPE_NOT_ACCEPTED;
                FreeMediaType(orig);
                CopyMediaType(orig, amt);
                IMediaSample_SetMediaType(pSample, NULL);
            }
        }
        else
            return VFW_E_TYPE_NOT_ACCEPTED;
    }
    return S_OK;
}

static HRESULT render_sample(struct dsound_render *filter, IMediaSample *pSample)
{
    REFERENCE_TIME start = -1, stop = -1;
    LPBYTE pbSrcStream = NULL;
    LONG cbSrcStream = 0;
    HRESULT hr;

    hr = IMediaSample_GetPointer(pSample, &pbSrcStream);
    if (FAILED(hr))
    {
        ERR("Failed to get buffer pointer, hr %#lx.\n", hr);
        return hr;
    }

    if (FAILED(hr = IMediaSample_GetTime(pSample, &start, &stop)))
        start = stop = -1;

    cbSrcStream = IMediaSample_GetActualDataLength(pSample);
    return send_sample_data(filter, start, IMediaSample_IsDiscontinuity(pSample) == S_OK, pbSrcStream, cbSrcStream);
}

static void complete_eos(struct dsound_render *filter)
{
    IFilterGraph *graph = filter->filter.graph;
    IMediaEventSink *event_sink;

    if (filter->filter.state == State_Running && graph
            && SUCCEEDED(IFilterGraph_QueryInterface(graph,
            &IID_IMediaEventSink, (void **)&event_sink)))
    {
        IMediaEventSink_Notify(event_sink, EC_COMPLETE, S_OK,
                (LONG_PTR)&filter->filter.IBaseFilter_iface);
        IMediaEventSink_Release(event_sink);
    }
    SetEvent(filter->state_event);
}

static DWORD WINAPI render_thread_run(void *arg)
{
    struct dsound_render *filter = arg;
    LONGLONG min_write;

    TRACE("Render thread started.\n");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

    EnterCriticalSection(&filter->render_cs);

    while (!filter->render_thread_shutdown)
    {
        IMediaSample *sample;

        if (filter->eos && (filter->filter.state == State_Stopped || !filter->queued_sample_count))
        {
            /* The end is reached when the last of it has been heard. */
            LeaveCriticalSection(&filter->render_cs);
            while (filter->filter.state != State_Stopped && filter->written >= 0)
            {
                check_play(filter);
                update_positions(filter, &min_write);
                follow_sound(filter);
                if (filter->played >= filter->written || !WaitForSingleObject(filter->flush_event, 10))
                    break;
            }
            filter->written = -1;
            while (filter->filter.state == State_Paused && WaitForSingleObject(filter->flush_event, 10))
                ;
            EnterCriticalSection(&filter->render_cs);
            if (WaitForSingleObject(filter->flush_event, 0) && filter->eos_complete_pending)
            {
                filter->eos_complete_pending = FALSE;
                filter->eos_completed = TRUE;
                LeaveCriticalSection(&filter->render_cs);
                complete_eos(filter);
            }
            else
            {
                filter->eos_completed = TRUE;
                LeaveCriticalSection(&filter->render_cs);
            }
            TRACE("Render thread exiting on EOS.\n");
            return 0;
        }

        if (!filter->queued_sample_count)
        {
            /* (what has been heard becomes silence also while nothing comes) */
            if (!SleepConditionVariableCS(&filter->render_cv, &filter->render_cs,
                    filter->play_pending ? 10 : filter->filter.state == State_Stopped ? INFINITE : 100) && !filter->queued_sample_count
                    && !filter->render_thread_shutdown && !filter->eos)
            {
                LeaveCriticalSection(&filter->render_cs);
                check_play(filter);
                if (filter->playing)
                    update_positions(filter, &min_write);
                EnterCriticalSection(&filter->render_cs);
            }
            continue;
        }

        sample = filter->queued_samples[0];
        if (--filter->queued_sample_count)
            memmove(filter->queued_samples, filter->queued_samples + 1,
                    filter->queued_sample_count * sizeof(*filter->queued_samples));
        filter->rendering = TRUE;

        LeaveCriticalSection(&filter->render_cs);

        render_sample(filter, sample);
        IMediaSample_Release(sample);

        EnterCriticalSection(&filter->render_cs);
        filter->rendering = FALSE;
    }

    LeaveCriticalSection(&filter->render_cs);
    TRACE("Render thread exiting.\n");
    return 0;
}

static HRESULT WINAPI dsound_render_sink_Receive(struct strmbase_sink *iface, IMediaSample *sample)
{
    struct dsound_render *filter = impl_from_strmbase_pin(&iface->pin);
    HRESULT hr;

    TRACE("filter %p, sample %p.\n", filter, sample);

    if (filter->eos || filter->sink.flushing)
        return S_FALSE;

    if (filter->filter.state == State_Stopped)
        return VFW_E_WRONG_STATE;

    if (FAILED(hr = configure_buffer(filter, sample)))
        return hr;

    if (filter->filter.state == State_Paused)
        SetEvent(filter->state_event);

    EnterCriticalSection(&filter->render_cs);

    if (!array_reserve((void **)&filter->queued_samples, &filter->queued_samples_capacity,
            filter->queued_sample_count + 1, sizeof(*filter->queued_samples)))
    {
        LeaveCriticalSection(&filter->render_cs);
        return E_OUTOFMEMORY;
    }

    filter->queued_samples[filter->queued_sample_count++] = sample;
    IMediaSample_AddRef(sample);

    LeaveCriticalSection(&filter->render_cs);
    WakeConditionVariable(&filter->render_cv);
    return S_OK;
}

static HRESULT dsound_render_sink_query_interface(struct strmbase_pin *iface, REFIID iid, void **out)
{
    struct dsound_render *filter = impl_from_strmbase_pin(iface);

    if (IsEqualGUID(iid, &IID_IMemInputPin))
        *out = &filter->sink.IMemInputPin_iface;
    else
        return E_NOINTERFACE;

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static HRESULT dsound_render_sink_query_accept(struct strmbase_pin *iface, const AM_MEDIA_TYPE * pmt)
{
    struct dsound_render *filter = impl_from_strmbase_pin(iface);
    const WAVEFORMATEX *format = (const WAVEFORMATEX *)pmt->pbFormat;
    IDirectSoundBuffer *buffer;
    DSBUFFERDESC desc;

    if (!IsEqualIID(&pmt->majortype, &MEDIATYPE_Audio))
        return S_FALSE;

    /* RetroExtender: as Windows, only what DirectSound plays - decoders with
     * several output types go by this answer */
    if (IsEqualGUID(&pmt->formattype, &FORMAT_WaveFormatEx) && pmt->cbFormat >= sizeof(PCMWAVEFORMAT) && format && filter->dsound)
    {
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY | DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2;
        desc.dwBufferBytes = max(format->nAvgBytesPerSec / 10, 64);
        if (format->nBlockAlign)
            desc.dwBufferBytes -= desc.dwBufferBytes % format->nBlockAlign;
        desc.lpwfxFormat = (WAVEFORMATEX *)format;
        if (FAILED(IDirectSound8_CreateSoundBuffer(filter->dsound, &desc, &buffer, NULL)))
            return S_FALSE;
        IDirectSoundBuffer_Release(buffer);
    }

    return S_OK;
}

static HRESULT dsound_render_sink_connect(struct strmbase_sink *iface, IPin *peer, const AM_MEDIA_TYPE *mt)
{
    struct dsound_render *filter = impl_from_strmbase_pin(&iface->pin);
    const WAVEFORMATEX *format = (WAVEFORMATEX *)mt->pbFormat;
    HRESULT hr = S_OK;
    DSBUFFERDESC buf_desc;

    filter->buf_size = format->nAvgBytesPerSec;

    memset(&buf_desc,0,sizeof(DSBUFFERDESC));
    buf_desc.dwSize = sizeof(DSBUFFERDESC);
    buf_desc.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN |
                       DSBCAPS_CTRLFREQUENCY | DSBCAPS_GLOBALFOCUS |
                       DSBCAPS_GETCURRENTPOSITION2;
    buf_desc.dwBufferBytes = filter->buf_size;
    buf_desc.lpwfxFormat = (WAVEFORMATEX *)format;
    hr = IDirectSound8_CreateSoundBuffer(filter->dsound, &buf_desc, &filter->dsbuffer, NULL);
    filter->played = 0;
    filter->written = -1;
    filter->playing = filter->play_pending = FALSE;
    if (FAILED(hr))
        ERR("Failed to create sound buffer, hr %#lx.\n", hr);

    if (SUCCEEDED(hr))
    {
        hr = IDirectSoundBuffer_SetVolume(filter->dsbuffer, filter->volume);
        if (FAILED(hr))
            ERR("Failed to set volume to %ld, hr %#lx.\n", filter->volume, hr);

        hr = IDirectSoundBuffer_SetPan(filter->dsbuffer, filter->pan);
        if (FAILED(hr))
            ERR("Failed to set pan to %ld, hr %#lx.\n", filter->pan, hr);
        hr = S_OK;
    }

    if (FAILED(hr) && hr != VFW_E_ALREADY_CONNECTED)
    {
        if (filter->dsbuffer)
            IDirectSoundBuffer_Release(filter->dsbuffer);
        filter->dsbuffer = NULL;
    }

    return hr;
}

static void dsound_render_sink_disconnect(struct strmbase_sink *iface)
{
    struct dsound_render *filter = impl_from_strmbase_pin(&iface->pin);

    TRACE("filter %p.\n", filter);

    if (filter->dsbuffer)
        IDirectSoundBuffer_Release(filter->dsbuffer);
    filter->dsbuffer = NULL;
}

static HRESULT dsound_render_sink_eos(struct strmbase_sink *iface)
{
    struct dsound_render *filter = impl_from_strmbase_pin(&iface->pin);
    BOOL complete_pending;

    EnterCriticalSection(&filter->render_cs);
    filter->eos = TRUE;
    filter->eos_completed = FALSE;
    filter->eos_complete_pending = complete_pending = (filter->filter.state == State_Running);
    LeaveCriticalSection(&filter->render_cs);
    WakeConditionVariable(&filter->render_cv);
    if (!complete_pending)
        SetEvent(filter->state_event);
    return S_OK;
}

static HRESULT dsound_render_sink_begin_flush(struct strmbase_sink *iface)
{
    struct dsound_render *filter = impl_from_strmbase_pin(&iface->pin);

    SetEvent(filter->flush_event);
    return S_OK;
}

static HRESULT dsound_render_sink_end_flush(struct strmbase_sink *iface)
{
    struct dsound_render *filter = impl_from_strmbase_pin(&iface->pin);

    EnterCriticalSection(&filter->filter.stream_cs);
    filter->eos_complete_pending = FALSE;
    if (filter->eos && filter->filter.state != State_Stopped)
    {
        WaitForSingleObject(filter->render_thread, INFINITE);
        CloseHandle(filter->render_thread);

        if (!(filter->render_thread = CreateThread(NULL, 0, render_thread_run, filter, 0, NULL)))
        {
            LeaveCriticalSection(&filter->filter.stream_cs);
            return HRESULT_FROM_WIN32(GetLastError());
        }
        filter->eos = FALSE;
    }

    /* nothing from before the flush is written any more */
    EnterCriticalSection(&filter->render_cs);
    for (unsigned int i = 0; i < filter->queued_sample_count; ++i)
        IMediaSample_Release(filter->queued_samples[i]);
    filter->queued_sample_count = 0;
    while (filter->rendering)
    {
        LeaveCriticalSection(&filter->render_cs);
        Sleep(1);
        EnterCriticalSection(&filter->render_cs);
    }
    reset_buffer(filter);
    LeaveCriticalSection(&filter->render_cs);
    system_clock_release(filter->system_clock);

    ResetEvent(filter->flush_event);

    LeaveCriticalSection(&filter->filter.stream_cs);
    return S_OK;
}

static const struct strmbase_sink_ops sink_ops =
{
    .base.pin_query_interface = dsound_render_sink_query_interface,
    .base.pin_query_accept = dsound_render_sink_query_accept,
    .pfnReceive = dsound_render_sink_Receive,
    .sink_connect = dsound_render_sink_connect,
    .sink_disconnect = dsound_render_sink_disconnect,
    .sink_eos = dsound_render_sink_eos,
    .sink_begin_flush = dsound_render_sink_begin_flush,
    .sink_end_flush = dsound_render_sink_end_flush,
};

static void dsound_render_destroy(struct strmbase_filter *iface)
{
    struct dsound_render *filter = impl_from_strmbase_filter(iface);

    if (filter->dsbuffer)
        IDirectSoundBuffer_Release(filter->dsbuffer);
    filter->dsbuffer = NULL;
    if (filter->dsound)
        IDirectSound8_Release(filter->dsound);
    filter->dsound = NULL;

    IUnknown_Release(filter->system_clock);

    if (filter->sink.pin.peer)
        IPin_Disconnect(filter->sink.pin.peer);
    IPin_Disconnect(&filter->sink.pin.IPin_iface);
    strmbase_sink_cleanup(&filter->sink);

    CloseHandle(filter->state_event);
    CloseHandle(filter->flush_event);

    DeleteCriticalSection(&filter->render_cs);

    strmbase_passthrough_cleanup(&filter->passthrough);
    strmbase_filter_cleanup(&filter->filter);
    free(filter);
}

static struct strmbase_pin *dsound_render_get_pin(struct strmbase_filter *iface, unsigned int index)
{
    struct dsound_render *filter = impl_from_strmbase_filter(iface);

    if (index == 0)
        return &filter->sink.pin;
    return NULL;
}

static HRESULT dsound_render_query_interface(struct strmbase_filter *iface, REFIID iid, void **out)
{
    struct dsound_render *filter = impl_from_strmbase_filter(iface);

    if (IsEqualGUID(iid, &IID_IAMDirectSound))
        *out = &filter->IAMDirectSound_iface;
    else if (IsEqualGUID(iid, &IID_IBasicAudio))
        *out = &filter->IBasicAudio_iface;
    else if (IsEqualGUID(iid, &IID_IMediaPosition))
        *out = &filter->passthrough.IMediaPosition_iface;
    else if (IsEqualGUID(iid, &IID_IMediaSeeking))
        *out = &filter->passthrough.IMediaSeeking_iface;
    else if (IsEqualGUID(iid, &IID_IQualityControl))
        *out = &filter->IQualityControl_iface;
    else if (IsEqualGUID(iid, &IID_IReferenceClock))
        return IUnknown_QueryInterface(filter->system_clock, iid, out);
    else
        return E_NOINTERFACE;

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static HRESULT dsound_render_init_stream(struct strmbase_filter *iface)
{
    struct dsound_render *filter = impl_from_strmbase_filter(iface);

    filter->eos = filter->eos_completed = filter->eos_complete_pending = FALSE;
    ResetEvent(filter->flush_event);

    if (!filter->sink.pin.peer)
        return S_OK;

    ResetEvent(filter->state_event);
    reset_buffer(filter);

    filter->render_thread_shutdown = false;
    if (!(filter->render_thread = CreateThread(NULL, 0, render_thread_run, filter, 0, NULL)))
        return HRESULT_FROM_WIN32(GetLastError());

    return S_FALSE;
}

static HRESULT dsound_render_start_stream(struct strmbase_filter *iface, REFERENCE_TIME start)
{
    struct dsound_render *filter = impl_from_strmbase_filter(iface);
    IFilterGraph *graph = filter->filter.graph;
    IMediaEventSink *event_sink;

    BOOL completed;

    filter->stream_start = start;

    SetEvent(filter->state_event);

    EnterCriticalSection(&filter->render_cs);
    /* a short sound is in the buffer already, but not heard yet */
    completed = !filter->sink.pin.peer || (filter->eos && (filter->eos_completed
            || (!filter->queued_sample_count && !filter->rendering && filter->written < 0)));      /* (nothing to be heard) */
    if (filter->eos && !completed)
        filter->eos_complete_pending = TRUE;
    if (filter->sink.pin.peer)
    {
        IUnknown *clock, *own;

        filter->own_clock = FALSE;
        if (filter->filter.clock && SUCCEEDED(IReferenceClock_QueryInterface(filter->filter.clock, &IID_IUnknown, (void **)&clock)))
        {
            if (SUCCEEDED(IBaseFilter_QueryInterface(&filter->filter.IBaseFilter_iface, &IID_IUnknown, (void **)&own)))
            {
                filter->own_clock = clock == own;
                IUnknown_Release(own);
            }
            IUnknown_Release(clock);
        }
        filter->fresh = TRUE;
        filter->pending_since = 0;
        filter->play_pending = TRUE;
    }
    LeaveCriticalSection(&filter->render_cs);
    WakeConditionVariable(&filter->render_cv);

    if (completed && graph
            && SUCCEEDED(IFilterGraph_QueryInterface(graph,
            &IID_IMediaEventSink, (void **)&event_sink)))
    {
        IMediaEventSink_Notify(event_sink, EC_COMPLETE, S_OK,
                (LONG_PTR)&filter->filter.IBaseFilter_iface);
        IMediaEventSink_Release(event_sink);
    }

    return S_OK;
}

static HRESULT dsound_render_stop_stream(struct strmbase_filter *iface)
{
    struct dsound_render *filter = impl_from_strmbase_filter(iface);

    if (filter->sink.pin.peer)
    {
        REFERENCE_TIME now;

        /* (what is in the buffer goes on from here) */
        if (get_stream_time(filter, &now))
            filter->paused_at = max(now, 0);
        EnterCriticalSection(&filter->render_cs);
        filter->playing = filter->play_pending = FALSE;
        IDirectSoundBuffer_Stop(filter->dsbuffer);
        LeaveCriticalSection(&filter->render_cs);
        system_clock_release(filter->system_clock);
        if (filter->underruns)
        {
            WARN("%lu gaps in the sound.\n", filter->underruns);
            filter->underruns = 0;
        }
    }
    return S_OK;
}

static HRESULT dsound_render_cleanup_stream(struct strmbase_filter *iface)
{
    struct dsound_render *filter = impl_from_strmbase_filter(iface);

    SetEvent(filter->state_event);
    SetEvent(filter->flush_event);

    if (filter->render_thread)
    {
        EnterCriticalSection(&filter->render_cs);
        filter->render_thread_shutdown = true;
        LeaveCriticalSection(&filter->render_cs);
        WakeConditionVariable(&filter->render_cv);
        WaitForSingleObject(filter->render_thread, INFINITE);
        CloseHandle(filter->render_thread);
        filter->render_thread = NULL;

        for (unsigned int i = 0; i < filter->queued_sample_count; ++i)
            IMediaSample_Release(filter->queued_samples[i]);
        filter->queued_sample_count = 0;
    }

    return S_OK;
}

static HRESULT dsound_render_wait_state(struct strmbase_filter *iface, DWORD timeout)
{
    struct dsound_render *filter = impl_from_strmbase_filter(iface);

    if (WaitForSingleObject(filter->state_event, timeout) == WAIT_TIMEOUT)
        return VFW_S_STATE_INTERMEDIATE;
    return S_OK;
}

static const struct strmbase_filter_ops filter_ops =
{
    .filter_destroy = dsound_render_destroy,
    .filter_get_pin = dsound_render_get_pin,
    .filter_query_interface = dsound_render_query_interface,
    .filter_init_stream = dsound_render_init_stream,
    .filter_start_stream = dsound_render_start_stream,
    .filter_stop_stream = dsound_render_stop_stream,
    .filter_cleanup_stream = dsound_render_cleanup_stream,
    .filter_wait_state = dsound_render_wait_state,
};

static HRESULT WINAPI basic_audio_QueryInterface(IBasicAudio *iface, REFIID riid, void **out)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);
    return IUnknown_QueryInterface(filter->filter.outer_unk, riid, out);
}

static ULONG WINAPI basic_audio_AddRef(IBasicAudio *iface)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);
    return IUnknown_AddRef(filter->filter.outer_unk);
}

static ULONG WINAPI basic_audio_Release(IBasicAudio *iface)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);
    return IUnknown_Release(filter->filter.outer_unk);
}

static HRESULT WINAPI basic_audio_GetTypeInfoCount(IBasicAudio *iface, UINT *count)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);

    TRACE("filter %p, count %p.\n", filter, count);

    *count = 1;
    return S_OK;
}

static HRESULT WINAPI basic_audio_GetTypeInfo(IBasicAudio *iface, UINT index,
        LCID lcid, ITypeInfo **typeinfo)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);

    TRACE("filter %p, index %u, lcid %lu, typeinfo %p.\n", filter, index, lcid, typeinfo);

    return strmbase_get_typeinfo(IBasicAudio_tid, typeinfo);
}

static HRESULT WINAPI basic_audio_GetIDsOfNames(IBasicAudio *iface, REFIID iid,
        LPOLESTR *names, UINT count, LCID lcid, DISPID *ids)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);
    ITypeInfo *typeinfo;
    HRESULT hr;

    TRACE("filter %p, iid %s, names %p, count %u, lcid %lu, ids %p.\n",
            filter, debugstr_guid(iid), names, count, lcid, ids);

    if (SUCCEEDED(hr = strmbase_get_typeinfo(IBasicAudio_tid, &typeinfo)))
    {
        hr = ITypeInfo_GetIDsOfNames(typeinfo, names, count, ids);
        ITypeInfo_Release(typeinfo);
    }
    return hr;
}

static HRESULT WINAPI basic_audio_Invoke(IBasicAudio *iface, DISPID id, REFIID iid, LCID lcid,
        WORD flags, DISPPARAMS *params, VARIANT *result, EXCEPINFO *excepinfo, UINT *error_arg)
{
    ITypeInfo *typeinfo;
    HRESULT hr;

    TRACE("filter %p, id %ld, iid %s, lcid %lu, flags %u, params %p, result %p, excepinfo %p, error_arg %p.\n",
          iface, id, debugstr_guid(iid), lcid, flags, params, result, excepinfo, error_arg);

    if (SUCCEEDED(hr = strmbase_get_typeinfo(IBasicAudio_tid, &typeinfo)))
    {
        hr = ITypeInfo_Invoke(typeinfo, iface, id, flags, params, result, excepinfo, error_arg);
        ITypeInfo_Release(typeinfo);
    }
    return hr;
}

static HRESULT WINAPI basic_audio_put_Volume(IBasicAudio *iface, LONG volume)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);

    TRACE("filter %p, volume %ld.\n", filter, volume);

    if (volume > DSBVOLUME_MAX || volume < DSBVOLUME_MIN)
        return E_INVALIDARG;

    if (filter->dsbuffer && FAILED(IDirectSoundBuffer_SetVolume(filter->dsbuffer, volume)))
        return E_FAIL;

    filter->volume = volume;
    return S_OK;
}

static HRESULT WINAPI basic_audio_get_Volume(IBasicAudio *iface, LONG *volume)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);

    TRACE("filter %p, volume %p.\n", filter, volume);

    if (!volume)
        return E_POINTER;

    *volume = filter->volume;
    return S_OK;
}

static HRESULT WINAPI basic_audio_put_Balance(IBasicAudio *iface, LONG balance)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);

    TRACE("filter %p, balance %ld.\n", filter, balance);

    if (balance < DSBPAN_LEFT || balance > DSBPAN_RIGHT)
        return E_INVALIDARG;

    if (filter->dsbuffer && FAILED(IDirectSoundBuffer_SetPan(filter->dsbuffer, balance)))
        return E_FAIL;

    filter->pan = balance;
    return S_OK;
}

static HRESULT WINAPI basic_audio_get_Balance(IBasicAudio *iface, LONG *balance)
{
    struct dsound_render *filter = impl_from_IBasicAudio(iface);

    TRACE("filter %p, balance %p.\n", filter, balance);

    if (!balance)
        return E_POINTER;

    *balance = filter->pan;
    return S_OK;
}

static const IBasicAudioVtbl basic_audio_vtbl =
{
    basic_audio_QueryInterface,
    basic_audio_AddRef,
    basic_audio_Release,
    basic_audio_GetTypeInfoCount,
    basic_audio_GetTypeInfo,
    basic_audio_GetIDsOfNames,
    basic_audio_Invoke,
    basic_audio_put_Volume,
    basic_audio_get_Volume,
    basic_audio_put_Balance,
    basic_audio_get_Balance,
};

static HRESULT WINAPI direct_sound_QueryInterface(IAMDirectSound *iface, REFIID riid, void **out)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);
    return IUnknown_QueryInterface(filter->filter.outer_unk, riid, out);
}

static ULONG WINAPI direct_sound_AddRef(IAMDirectSound *iface)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);
    return IUnknown_AddRef(filter->filter.outer_unk);
}

static ULONG WINAPI direct_sound_Release(IAMDirectSound *iface)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);
    return IUnknown_Release(filter->filter.outer_unk);
}

static HRESULT WINAPI direct_sound_GetDirectSoundInterface(IAMDirectSound *iface,  IDirectSound **ds)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);

    FIXME("(%p/%p)->(%p): stub\n", filter, iface, ds);

    return E_NOTIMPL;
}

static HRESULT WINAPI direct_sound_GetPrimaryBufferInterface(IAMDirectSound *iface, IDirectSoundBuffer **buf)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);

    FIXME("(%p/%p)->(%p): stub\n", filter, iface, buf);

    return E_NOTIMPL;
}

static HRESULT WINAPI direct_sound_GetSecondaryBufferInterface(IAMDirectSound *iface, IDirectSoundBuffer **buf)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);

    FIXME("(%p/%p)->(%p): stub\n", filter, iface, buf);

    return E_NOTIMPL;
}

static HRESULT WINAPI direct_sound_ReleaseDirectSoundInterface(IAMDirectSound *iface, IDirectSound *ds)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);

    FIXME("(%p/%p)->(%p): stub\n", filter, iface, ds);

    return E_NOTIMPL;
}

static HRESULT WINAPI direct_sound_ReleasePrimaryBufferInterface(IAMDirectSound *iface, IDirectSoundBuffer *buf)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);

    FIXME("(%p/%p)->(%p): stub\n", filter, iface, buf);

    return E_NOTIMPL;
}

static HRESULT WINAPI direct_sound_ReleaseSecondaryBufferInterface(IAMDirectSound *iface, IDirectSoundBuffer *buf)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);

    FIXME("(%p/%p)->(%p): stub\n", filter, iface, buf);

    return E_NOTIMPL;
}

static HRESULT WINAPI direct_sound_SetFocusWindow(IAMDirectSound *iface, HWND hwnd, BOOL bgaudible)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);

    FIXME("(%p/%p)->(%p,%d): stub\n", filter, iface, hwnd, bgaudible);

    return E_NOTIMPL;
}

static HRESULT WINAPI direct_sound_GetFocusWindow(IAMDirectSound *iface, HWND *hwnd, BOOL *bgaudible)
{
    struct dsound_render *filter = impl_from_IAMDirectSound(iface);

    FIXME("(%p/%p)->(%p,%p): stub\n", filter, iface, hwnd, bgaudible);

    return E_NOTIMPL;
}

static const IAMDirectSoundVtbl direct_sound_vtbl =
{
    direct_sound_QueryInterface,
    direct_sound_AddRef,
    direct_sound_Release,
    direct_sound_GetDirectSoundInterface,
    direct_sound_GetPrimaryBufferInterface,
    direct_sound_GetSecondaryBufferInterface,
    direct_sound_ReleaseDirectSoundInterface,
    direct_sound_ReleasePrimaryBufferInterface,
    direct_sound_ReleaseSecondaryBufferInterface,
    direct_sound_SetFocusWindow,
    direct_sound_GetFocusWindow,
};

static struct dsound_render *impl_from_IQualityControl(IQualityControl *iface)
{
    return CONTAINING_RECORD(iface, struct dsound_render, IQualityControl_iface);
}

static HRESULT WINAPI quality_control_QueryInterface(IQualityControl *iface,
        REFIID iid, void **out)
{
    struct dsound_render *filter = impl_from_IQualityControl(iface);
    return IUnknown_QueryInterface(filter->filter.outer_unk, iid, out);
}

static ULONG WINAPI quality_control_AddRef(IQualityControl *iface)
{
    struct dsound_render *filter = impl_from_IQualityControl(iface);
    return IUnknown_AddRef(filter->filter.outer_unk);
}

static ULONG WINAPI quality_control_Release(IQualityControl *iface)
{
    struct dsound_render *filter = impl_from_IQualityControl(iface);
    return IUnknown_Release(filter->filter.outer_unk);
}

static HRESULT WINAPI quality_control_Notify(IQualityControl *iface,
        IBaseFilter *sender, Quality q)
{
    struct dsound_render *filter = impl_from_IQualityControl(iface);

    FIXME("filter %p, sender %p, type %#x, proportion %ld, late %s, timestamp %s, stub!\n",
            filter, sender, q.Type, q.Proportion, debugstr_time(q.Late), debugstr_time(q.TimeStamp));

    return E_NOTIMPL;
}

static HRESULT WINAPI quality_control_SetSink(IQualityControl *iface, IQualityControl *sink)
{
    struct dsound_render *filter = impl_from_IQualityControl(iface);

    FIXME("filter %p, sink %p, stub!\n", filter, sink);

    return E_NOTIMPL;
}

static const IQualityControlVtbl quality_control_vtbl =
{
    quality_control_QueryInterface,
    quality_control_AddRef,
    quality_control_Release,
    quality_control_Notify,
    quality_control_SetSink,
};

HRESULT dsound_render_create(IUnknown *outer, IUnknown **out)
{
    static const DSBUFFERDESC buffer_desc =
    {
        .dwSize = sizeof(DSBUFFERDESC),
        .dwFlags = DSBCAPS_PRIMARYBUFFER,
    };

    struct dsound_render *object;
    IDirectSoundBuffer *buffer;
    HRESULT hr;

    TRACE("outer %p, out %p.\n", outer, out);

    if (!(object = calloc(1, sizeof(*object))))
        return E_OUTOFMEMORY;

    strmbase_filter_init(&object->filter, outer, &CLSID_DSoundRender, &filter_ops);

    if (FAILED(hr = system_clock_create(&object->filter.IUnknown_inner, &object->system_clock)))
    {
        strmbase_filter_cleanup(&object->filter);
        free(object);
        return hr;
    }

    if (FAILED(hr = DirectSoundCreate8(NULL, &object->dsound, NULL)))
    {
        IUnknown_Release(object->system_clock);
        strmbase_filter_cleanup(&object->filter);
        free(object);
        return hr == DSERR_NODRIVER ? VFW_E_NO_AUDIO_HARDWARE : hr;
    }

    if (FAILED(hr = IDirectSound8_SetCooperativeLevel(object->dsound,
            GetDesktopWindow(), DSSCL_PRIORITY)))
    {
        IDirectSound8_Release(object->dsound);
        IUnknown_Release(object->system_clock);
        strmbase_filter_cleanup(&object->filter);
        free(object);
        return hr;
    }

    if (SUCCEEDED(hr = IDirectSound8_CreateSoundBuffer(object->dsound,
            &buffer_desc, &buffer, NULL)))
    {
        IDirectSoundBuffer_Play(buffer, 0, 0, DSBPLAY_LOOPING);
        IDirectSoundBuffer_Release(buffer);
    }

    strmbase_passthrough_init(&object->passthrough, (IUnknown *)&object->filter.IBaseFilter_iface);
    ISeekingPassThru_Init(&object->passthrough.ISeekingPassThru_iface, TRUE, &object->sink.pin.IPin_iface);

    strmbase_sink_init(&object->sink, &object->filter, L"Audio Input pin (rendered)", &sink_ops, NULL);

    object->state_event = CreateEventW(NULL, TRUE, TRUE, NULL);
    object->flush_event = CreateEventW(NULL, TRUE, TRUE, NULL);

    object->IBasicAudio_iface.lpVtbl = &basic_audio_vtbl;
    object->IAMDirectSound_iface.lpVtbl = &direct_sound_vtbl;
    object->IQualityControl_iface.lpVtbl = &quality_control_vtbl;

    InitializeCriticalSectionEx(&object->render_cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);
    InitializeConditionVariable(&object->render_cv);

    TRACE("Created DirectSound renderer %p.\n", object);
    *out = &object->filter.IUnknown_inner;

    return S_OK;
}
