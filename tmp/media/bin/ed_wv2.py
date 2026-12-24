f = "/tmp/media/wv/b/async_reader.c"
s = open(f).read()
def sub(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:140])
    s = s.replace(a, b)
def func(head, new):
    global s
    assert s.count(head) == 1, (s.count(head), head)
    i = s.index(head); j = s.index("\n}\n", i) + 3; s = s[:i] + new + s[j:]

sub('''struct sample
{
    INSSBuffer *buffer;
    QWORD pts, duration;
    DWORD flags, output;
    WORD stream;
};
''', '''struct sample
{
    struct list entry;
    INSSBuffer *buffer;
    QWORD pts, duration;
    DWORD flags, output, size;
    WORD stream;
    BOOL compressed;
};
''')
sub('''    /* RetroExtender */
    bool started, paused;
''', '''    /* RetroExtender: a thread of its own reads and decodes, some samples ahead of the one that delivers them */
    HANDLE input_thread;
    CONDITION_VARIABLE input_cv;
    struct list samples;
    DWORD sample_count, sample_bytes;
    bool fetch, fetching;               /* it is to go on; it is about it */
    DWORD generation;                   /* what was begun for an earlier one is thrown away */
    HRESULT fetch_hr;                   /* why it does not go on */

    bool time_pending;                  /* the program told a time and was not yet told that it is reached */
    bool ended;                         /* all samples were delivered */
    BOOL just_in_time, single_buffer, dedicated[8];

    bool started, paused;
''')
# waiting for a sample's time; the program's own clock
func("static bool async_reader_wait_pts(struct async_reader *reader, QWORD pts)\n", '''/* The program's own clock: every time it told is answered once, when all samples up to it have been delivered. */
static bool async_reader_answer_time(struct async_reader *reader)
{
    IWMReaderCallbackAdvanced *callback_advanced = reader->callback_advanced;
    QWORD user_time = reader->user_time;

    if (!reader->user_clock || !reader->time_pending || !callback_advanced)
        return false;

    reader->time_pending = false;
    LeaveCriticalSection(&reader->callback_cs);
    IWMReaderCallbackAdvanced_OnTime(callback_advanced, user_time, reader->context);
    EnterCriticalSection(&reader->callback_cs);
    return true;
}

static bool async_reader_wait_pts(struct async_reader *reader, QWORD pts)
{
    DWORD timeout;

    TRACE("reader %p, pts %I64d.\\n", reader, pts);

    while (reader->running && list_empty(&reader->async_ops))
    {
        if (reader->paused && !reader->user_clock)
        {
            SleepConditionVariableCS(&reader->callback_cv, &reader->callback_cs, INFINITE);
            continue;
        }
        if (!(timeout = async_reader_get_wait_timeout(reader, pts)))
            return true;
        if (async_reader_answer_time(reader))
            continue;
        SleepConditionVariableCS(&reader->callback_cv, &reader->callback_cs, timeout);
    }

    return false;
}
''')
func("static void async_reader_deliver_sample(struct async_reader *reader, struct sample *sample)\n", '''static void async_reader_deliver_sample(struct async_reader *reader, struct sample *sample)
{
    IWMReaderCallbackAdvanced *callback_advanced = reader->callback_advanced;
    IWMReaderCallback *callback = reader->callback;
    HRESULT hr;

    TRACE("reader %p, output %lu, stream %u, pts %s, duration %s, flags %#lx, buffer %p.\\n",
            reader, sample->output, sample->stream, debugstr_time(sample->pts),
            debugstr_time(sample->duration), sample->flags, sample->buffer);

    LeaveCriticalSection(&reader->callback_cs);
    if (sample->compressed && callback_advanced)
        hr = IWMReaderCallbackAdvanced_OnStreamSample(callback_advanced, sample->stream,
                sample->pts, sample->duration, sample->flags, sample->buffer, reader->context);
    else
        hr = IWMReaderCallback_OnSample(callback, sample->output, sample->pts, sample->duration,
                sample->flags, sample->buffer, reader->context);

    TRACE("Callback returned %#lx.\\n", hr);

    INSSBuffer_Release(sample->buffer);
    free(sample);
    EnterCriticalSection(&reader->callback_cs);
}

/* callback_cs is held.  What was read ahead goes, and the input thread stands still. */
static void async_reader_flush(struct async_reader *reader)
{
    struct sample *sample, *next;
    struct list samples;

    reader->fetch = false;
    ++reader->generation;
    list_init(&samples);
    list_move_tail(&samples, &reader->samples);
    reader->sample_count = reader->sample_bytes = 0;

    LeaveCriticalSection(&reader->callback_cs);
    LIST_FOR_EACH_ENTRY_SAFE(sample, next, &samples, struct sample, entry)
    {
        INSSBuffer_Release(sample->buffer);
        free(sample);
    }
    EnterCriticalSection(&reader->callback_cs);

    while (reader->fetching)
        SleepConditionVariableCS(&reader->callback_cv, &reader->callback_cs, INFINITE);
}

static DWORD WINAPI async_reader_input_thread(void *arg)
{
    struct async_reader *reader = arg;
    DWORD generation, size;
    struct sample *sample;
    HRESULT hr;
    BYTE *data;

    EnterCriticalSection(&reader->callback_cs);

    while (reader->running)
    {
        if (!reader->fetch || (reader->just_in_time && reader->sample_count)
                || (reader->sample_count >= 2 && (reader->sample_count >= 48 || reader->sample_bytes >= 2 * 1024 * 1024)))
        {
            SleepConditionVariableCS(&reader->input_cv, &reader->callback_cs, INFINITE);
            continue;
        }

        generation = reader->generation;
        reader->fetching = true;
        LeaveCriticalSection(&reader->callback_cs);

        hr = E_OUTOFMEMORY;
        if ((sample = calloc(1, sizeof(*sample))))
            hr = IWMSyncReader2_GetNextSample(reader->reader, 0, &sample->buffer, &sample->pts,
                    &sample->duration, &sample->flags, &sample->output, &sample->stream);
        if (hr == S_OK)
        {
            if (FAILED(IWMSyncReader2_GetReadStreamSamples(reader->reader, sample->stream, &sample->compressed)))
                sample->compressed = FALSE;
            if (SUCCEEDED(INSSBuffer_GetBufferAndLength(sample->buffer, &data, &size)))
                sample->size = size;
        }

        EnterCriticalSection(&reader->callback_cs);
        if (hr != S_OK)
        {
            free(sample);
            if (generation == reader->generation)
            {
                reader->fetch = false;
                reader->fetch_hr = hr;
            }
        }
        else if (generation != reader->generation)
        {
            LeaveCriticalSection(&reader->callback_cs);
            INSSBuffer_Release(sample->buffer);
            free(sample);
            EnterCriticalSection(&reader->callback_cs);
        }
        else
        {
            list_add_tail(&reader->samples, &sample->entry);
            ++reader->sample_count;
            reader->sample_bytes += sample->size;
        }
        reader->fetching = false;
        WakeConditionVariable(&reader->callback_cv);
    }

    LeaveCriticalSection(&reader->callback_cs);
    return 0;
}
''')
func("static void callback_thread_run(struct async_reader *reader)\n", '''static void callback_thread_run(struct async_reader *reader)
{
    IWMReaderCallback *callback = reader->callback;
    static const DWORD zero;
    struct sample *sample;
    struct list *entry;
    HRESULT hr = S_OK;

    while (reader->running && list_empty(&reader->async_ops))
    {
        if ((entry = list_head(&reader->samples)))
        {
            sample = LIST_ENTRY(entry, struct sample, entry);
            if (!async_reader_wait_pts(reader, sample->pts))
                break;
            list_remove(&sample->entry);
            --reader->sample_count;
            reader->sample_bytes -= sample->size;
            WakeConditionVariable(&reader->input_cv);
            async_reader_deliver_sample(reader, sample);
        }
        else if (!reader->fetch && !reader->fetching)
        {
            hr = reader->fetch_hr;
            break;
        }
        else
            SleepConditionVariableCS(&reader->callback_cv, &reader->callback_cs, INFINITE);
    }

    if (hr == NS_E_NO_MORE_SAMPLES)
    {
        LeaveCriticalSection(&reader->callback_cs);

        IWMReaderCallback_OnStatus(callback, WMT_END_OF_STREAMING, S_OK,
                WMT_TYPE_DWORD, (BYTE *)&zero, reader->context);
        IWMReaderCallback_OnStatus(callback, WMT_EOF, S_OK,
                WMT_TYPE_DWORD, (BYTE *)&zero, reader->context);

        EnterCriticalSection(&reader->callback_cs);
        reader->ended = true;

        TRACE("Reached end of stream; exiting.\\n");
    }
    else if (hr != S_OK)
    {
        ERR("Failed to get sample, hr %#lx.\\n", hr);
    }
}
''')
sub('''                    reader->context = op->u.start.context;
                    if (SUCCEEDED(hr))
                        hr = IWMSyncReader2_SetRange(reader->reader, op->u.start.start, op->u.start.duration);
''', '''                    reader->context = op->u.start.context;
                    if (SUCCEEDED(hr))
                    {
                        async_reader_flush(reader);
                        reader->ended = false;
                        hr = IWMSyncReader2_SetRange(reader->reader, op->u.start.start, op->u.start.duration);
                    }
''')
sub('''                        reader->started = true;
                        reader->paused = false;
                    }
''', '''                        reader->started = true;
                        reader->paused = false;
                        reader->fetch = true;
                        reader->fetch_hr = S_OK;
                        WakeConditionVariable(&reader->input_cv);
                    }
''')
sub('''                    reader->started = reader->paused = false;
                    LeaveCriticalSection(&reader->callback_cs);
''', '''                    async_reader_flush(reader);
                    reader->started = reader->paused = reader->ended = false;
                    LeaveCriticalSection(&reader->callback_cs);
''')
sub('''        if (reader->running && list_empty(&reader->async_ops))
            SleepConditionVariableCS(&reader->callback_cv, &reader->callback_cs, INFINITE);
    }

    LeaveCriticalSection(&reader->callback_cs);
''', '''        if (reader->ended && list_empty(&reader->async_ops) && async_reader_answer_time(reader))
            continue;
        if (reader->running && list_empty(&reader->async_ops))
            SleepConditionVariableCS(&reader->callback_cv, &reader->callback_cs, INFINITE);
    }

    LeaveCriticalSection(&reader->callback_cs);
''')
sub('''        CloseHandle(reader->callback_thread);
        reader->callback_thread = NULL;
    }

''', '''        CloseHandle(reader->callback_thread);
        reader->callback_thread = NULL;
    }

    /* (running is false now) */
    if (reader->input_thread)
    {
        EnterCriticalSection(&reader->callback_cs);
        reader->running = false;
        LeaveCriticalSection(&reader->callback_cs);
        WakeConditionVariable(&reader->input_cv);
        WaitForSingleObject(reader->input_thread, INFINITE);
        CloseHandle(reader->input_thread);
        reader->input_thread = NULL;
    }
    EnterCriticalSection(&reader->callback_cs);
    async_reader_flush(reader);
    reader->started = reader->paused = reader->ended = reader->time_pending = false;
    LeaveCriticalSection(&reader->callback_cs);

''')
sub('''    reader->running = true;
    if (!(reader->callback_thread = CreateThread(NULL, 0, async_reader_callback_thread, reader, 0, NULL)))
        goto error;
''', '''    reader->running = true;
    hr = E_OUTOFMEMORY;
    if (!(reader->input_thread = CreateThread(NULL, 0, async_reader_input_thread, reader, 0, NULL)))
        goto error;
    if (!(reader->callback_thread = CreateThread(NULL, 0, async_reader_callback_thread, reader, 0, NULL)))
        goto error;
''')
sub('''    reader->user_time = time;

    LeaveCriticalSection''', '''    /* (a whole number of milliseconds) */
    reader->user_time = time < ~(QWORD)0 - 9999 ? (time + 9999) / 10000 * 10000 : time;
    reader->time_pending = true;

    LeaveCriticalSection''')
# an allocator cannot be changed while the reader runs
for kind, arg, fn in (("Output", "output", "SetAllocateForOutput"), ("Stream", "stream_number", "SetAllocateForStream")):
    sub("    return IWMSyncReader2_%s(reader->reader, %s, allocate ? reader->allocator : NULL);\n" % (fn, arg),
        "    if (reader->started)\n        return E_UNEXPECTED;\n    return IWMSyncReader2_%s(reader->reader, %s, allocate ? reader->allocator : NULL);\n" % (fn, arg))
# the settings that are this reader's own
sub('''    TRACE("reader %p, output_num %lu, name %s, type %p, value %p, length %p.\\n",
            reader, output_num, debugstr_w(name), type, value, length);

    return IWMSyncReader2_GetOutputSetting(''', '''    TRACE("reader %p, output_num %lu, name %s, type %p, value %p, length %p.\\n",
            reader, output_num, debugstr_w(name), type, value, length);

    if (reader->callback_thread && name && (!wcsicmp(name, L"JustInTimeDecode") || !wcsicmp(name, L"SingleOutputBuffer")))
    {
        if (!type || !length)
            return E_INVALIDARG;
        if (value && *length < sizeof(BOOL))
            return ASF_E_BUFFERTOOSMALL;
        if (value)
            *(BOOL *)value = !wcsicmp(name, L"JustInTimeDecode") ? reader->just_in_time : reader->single_buffer;
        *length = sizeof(BOOL);
        *type = WMT_TYPE_BOOL;
        return S_OK;
    }
    if (reader->callback_thread && name && !wcsicmp(name, L"DedicatedDeliveryThread"))
        return E_INVALIDARG;                    /* (write only) */

    return IWMSyncReader2_GetOutputSetting(''')
sub('''    TRACE("reader %p, output_num %lu, name %s, type %#x, value %p, length %u.\\n",
            reader, output_num, debugstr_w(name), type, value, length);

    return IWMSyncReader2_SetOutputSetting(''', '''    TRACE("reader %p, output_num %lu, name %s, type %#x, value %p, length %u.\\n",
            reader, output_num, debugstr_w(name), type, value, length);

    if (reader->callback_thread && name && (!wcsicmp(name, L"JustInTimeDecode")
            || !wcsicmp(name, L"SingleOutputBuffer") || !wcsicmp(name, L"DedicatedDeliveryThread")))
    {
        if (type != WMT_TYPE_BOOL || !value || length != sizeof(BOOL))
            return E_INVALIDARG;
        if (!wcsicmp(name, L"JustInTimeDecode"))
            reader->just_in_time = *(const BOOL *)value;
        else if (!wcsicmp(name, L"SingleOutputBuffer"))
            reader->single_buffer = *(const BOOL *)value;           /* (every sample has a buffer of its own here) */
        else if (output_num < ARRAY_SIZE(reader->dedicated) && (reader->dedicated[output_num] = *(const BOOL *)value))
            FIXME("Output %lu gets no thread of its own: one delivers all.\\n", output_num);
        return S_OK;
    }

    return IWMSyncReader2_SetOutputSetting(''')
func("static HRESULT WINAPI readclock_GetTime(IWMReaderStreamClock *iface, QWORD *now)\n", '''static HRESULT WINAPI readclock_GetTime(IWMReaderStreamClock *iface, QWORD *now)
{
    struct async_reader *reader = impl_from_IWMReaderStreamClock(iface);
    HRESULT hr = S_OK;

    TRACE("reader %p, now %p.\\n", reader, now);

    if (!now)
        return E_INVALIDARG;

    EnterCriticalSection(&reader->callback_cs);
    if (!reader->started)
        hr = E_UNEXPECTED;
    else if (reader->user_clock)
        *now = reader->user_time;
    else
        *now = ((reader->paused ? reader->pause_start : get_current_time(reader)) - reader->clock_start) * reader->rate;
    LeaveCriticalSection(&reader->callback_cs);
    return hr;
}
''')
sub('''    list_init(&object->async_ops);
''', '''    list_init(&object->async_ops);
    list_init(&object->samples);
    object->rate = 1.0f;
''')
sub("    InitializeCriticalSectionEx(&object->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);\n    InitializeCriticalSectionEx(&object->callback_cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);\n",
    "    InitializeCriticalSection(&object->cs);\n    InitializeCriticalSection(&object->callback_cs);\n")
open(f, "w").write(s)
