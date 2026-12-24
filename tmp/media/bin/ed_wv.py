f = "/tmp/media/wv/b/async_reader.c"
s = open(f).read()
def sub(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:140])
    s = s.replace(a, b)
def stub(head, new):                            # the whole function that begins with head
    global s
    i = s.index(head); j = s.index("\n}\n", i) + 3
    assert "E_NOTIMPL" in s[i:j], head
    s = s[:i] + new + s[j:]

sub('''    bool user_clock;
    QWORD user_time;
};
''', '''    bool user_clock;
    QWORD user_time;

    /* RetroExtender */
    bool started, paused;
    REFERENCE_TIME pause_start;
    float rate;
    bool manual_selection, selection_callbacks;
    WMT_PLAY_MODE play_mode;
};
''')
sub('''        QWORD duration;
        void *context;
    } start;
''', '''        QWORD duration;
        void *context;
        float rate;
    } start;
''')
sub('''        current_time = get_current_time(reader) - reader->clock_start;
        timeout = (pts - current_time) / 10000;
''', '''        current_time = (get_current_time(reader) - reader->clock_start) * reader->rate;
        timeout = (pts - current_time) / 10000 / reader->rate;
''')
sub('''    while (reader->running && list_empty(&reader->async_ops))
    {
        if (!(timeout = async_reader_get_wait_timeout(reader, pts)))
            return true;
''', '''    while (reader->running && list_empty(&reader->async_ops))
    {
        if (reader->paused && !reader->user_clock)
        {
            SleepConditionVariableCS(&reader->callback_cv, &reader->callback_cs, INFINITE);
            continue;
        }
        if (!(timeout = async_reader_get_wait_timeout(reader, pts)))
            return true;
''')
sub('''                    if (SUCCEEDED(hr))
                        reader->clock_start = get_current_time(reader);
''', '''                    if (SUCCEEDED(hr))
                    {
                        reader->rate = op->u.start.rate > 0.0f ? op->u.start.rate : 1.0f;
                        /* (the times of the samples begin at the start, not at 0) */
                        reader->clock_start = get_current_time(reader) - (REFERENCE_TIME)(op->u.start.start / reader->rate);
                        reader->started = true;
                        reader->paused = false;
                    }
''')
sub('''                case ASYNC_OP_STOP:
                    LeaveCriticalSection(&reader->callback_cs);
''', '''                case ASYNC_OP_STOP:
                    reader->started = reader->paused = false;
                    LeaveCriticalSection(&reader->callback_cs);
''')
sub("    union async_op_data data = {.start = {.start = start, .duration = duration, .context = context}};\n", "    union async_op_data data = {.start = {.start = start, .duration = duration, .context = context, .rate = rate}};\n")
sub('''    if (rate != 1.0f)
        FIXME("Ignoring rate %.8e.\\n", rate);

''', "")
stub("static HRESULT WINAPI WMReader_Pause(IWMReader *iface)", '''static HRESULT WINAPI WMReader_Pause(IWMReader *iface)
{
    struct async_reader *reader = impl_from_IWMReader(iface);
    HRESULT hr = S_OK;

    TRACE("reader %p.\\n", reader);

    EnterCriticalSection(&reader->callback_cs);
    if (!reader->callback_thread || !reader->started)
        hr = NS_E_INVALID_REQUEST;
    else if (!reader->paused)
    {
        reader->paused = true;
        reader->pause_start = get_current_time(reader);
    }
    LeaveCriticalSection(&reader->callback_cs);
    WakeConditionVariable(&reader->callback_cv);
    return hr;
}
''')
stub("static HRESULT WINAPI WMReader_Resume(IWMReader *iface)", '''static HRESULT WINAPI WMReader_Resume(IWMReader *iface)
{
    struct async_reader *reader = impl_from_IWMReader(iface);
    HRESULT hr = S_OK;

    TRACE("reader %p.\\n", reader);

    EnterCriticalSection(&reader->callback_cs);
    if (!reader->paused)
        hr = NS_E_INVALID_REQUEST;
    else
    {
        reader->paused = false;
        reader->clock_start += get_current_time(reader) - reader->pause_start;
    }
    LeaveCriticalSection(&reader->callback_cs);
    WakeConditionVariable(&reader->callback_cv);
    return hr;
}
''')
def getter(name, args, var, field, ptr):
    stub("static HRESULT WINAPI %s(IWMReaderAdvanced6 *iface, %s)" % (name, args), '''static HRESULT WINAPI %s(IWMReaderAdvanced6 *iface, %s)
{
    struct async_reader *reader = impl_from_IWMReaderAdvanced6(iface);

    TRACE("reader %%p, %s %%p.\\n", reader, %s);

    if (!%s)
        return E_INVALIDARG;
    *%s = reader->%s;
    return S_OK;
}
''' % (name, args, var, var, var, var, field))
def setter(name, args, var, field):
    stub("static HRESULT WINAPI %s(IWMReaderAdvanced6 *iface, %s)" % (name, args), '''static HRESULT WINAPI %s(IWMReaderAdvanced6 *iface, %s)
{
    struct async_reader *reader = impl_from_IWMReaderAdvanced6(iface);

    TRACE("reader %%p, %s %%d.\\n", reader, %s);

    reader->%s = %s;
    return S_OK;
}
''' % (name, args, var, var, field, var))
getter("WMReaderAdvanced_GetUserProvidedClock", "BOOL *user_clock", "user_clock", "user_clock", 1)
setter("WMReaderAdvanced_SetManualStreamSelection", "BOOL selection", "selection", "manual_selection")
getter("WMReaderAdvanced_GetManualStreamSelection", "BOOL *selection", "selection", "manual_selection", 1)
setter("WMReaderAdvanced_SetReceiveSelectionCallbacks", "BOOL get_callbacks", "get_callbacks", "selection_callbacks")
getter("WMReaderAdvanced_GetReceiveSelectionCallbacks", "BOOL *get_callbacks", "get_callbacks", "selection_callbacks", 1)
stub('''static HRESULT WINAPI WMReaderAdvanced_GetReceiveStreamSamples(IWMReaderAdvanced6 *iface, WORD stream_num,
        BOOL *receive_stream_samples)''', '''static HRESULT WINAPI WMReaderAdvanced_GetReceiveStreamSamples(IWMReaderAdvanced6 *iface, WORD stream_num,
        BOOL *receive_stream_samples)
{
    struct async_reader *reader = impl_from_IWMReaderAdvanced6(iface);

    TRACE("reader %p, stream_num %u, receive_stream_samples %p.\\n", reader, stream_num, receive_stream_samples);

    return IWMSyncReader2_GetReadStreamSamples(reader->reader, stream_num, receive_stream_samples);
}
''')
stub("static HRESULT WINAPI WMReaderAdvanced_GetMaxOutputSampleSize(IWMReaderAdvanced6 *iface, DWORD output, DWORD *max)", '''static HRESULT WINAPI WMReaderAdvanced_GetMaxOutputSampleSize(IWMReaderAdvanced6 *iface, DWORD output, DWORD *max)
{
    struct async_reader *reader = impl_from_IWMReaderAdvanced6(iface);

    TRACE("reader %p, output %lu, max %p.\\n", reader, output, max);

    return IWMSyncReader2_GetMaxOutputSampleSize(reader->reader, output, max);
}
''')
stub("static HRESULT WINAPI WMReaderAdvanced_GetStatistics(IWMReaderAdvanced6 *iface, WM_READER_STATISTICS *statistics)", '''static HRESULT WINAPI WMReaderAdvanced_GetStatistics(IWMReaderAdvanced6 *iface, WM_READER_STATISTICS *statistics)
{
    struct async_reader *reader = impl_from_IWMReaderAdvanced6(iface);
    WORD stream = 0, size = sizeof(DWORD);
    WMT_ATTR_DATATYPE type;
    IWMHeaderInfo *info;
    DWORD bitrate = 0;

    TRACE("reader %p, statistics %p.\\n", reader, statistics);

    if (!statistics || statistics->cbSize < sizeof(*statistics))
        return E_INVALIDARG;

    /* a file on a disk: nothing is lost on the way */
    if (SUCCEEDED(IUnknown_QueryInterface(reader->reader_inner, &IID_IWMHeaderInfo, (void **)&info)))
    {
        IWMHeaderInfo_GetAttributeByName(info, &stream, L"Bitrate", &type, (BYTE *)&bitrate, &size);
        IWMHeaderInfo_Release(info);
    }
    statistics->dwBandwidth = bitrate;
    statistics->cPacketsReceived = statistics->cPacketsRecovered = statistics->cPacketsLost = 0;
    statistics->wQuality = 100;
    return S_OK;
}
''')
setter("WMReaderAdvanced2_SetPlayMode", "WMT_PLAY_MODE mode", "mode", "play_mode")
getter("WMReaderAdvanced2_GetPlayMode", "WMT_PLAY_MODE *mode", "mode", "play_mode", 1)
stub("static HRESULT WINAPI WMReaderAdvanced2_GetBufferProgress(IWMReaderAdvanced6 *iface, DWORD *percent, QWORD *buffering)", '''static HRESULT WINAPI WMReaderAdvanced2_GetBufferProgress(IWMReaderAdvanced6 *iface, DWORD *percent, QWORD *buffering)
{
    struct async_reader *reader = impl_from_IWMReaderAdvanced6(iface);

    TRACE("reader %p, percent %p, buffering %p.\\n", reader, percent, buffering);

    /* a file on a disk is not buffered */
    if (percent)
        *percent = 100;
    if (buffering)
        *buffering = 0;
    return S_OK;
}
''')
stub('''static HRESULT WINAPI WMReaderAdvanced2_GetDownloadProgress(IWMReaderAdvanced6 *iface, DWORD *percent,
        QWORD *bytes_downloaded, QWORD *download)''', '''static HRESULT WINAPI WMReaderAdvanced2_GetDownloadProgress(IWMReaderAdvanced6 *iface, DWORD *percent,
        QWORD *bytes_downloaded, QWORD *download)
{
    struct async_reader *reader = impl_from_IWMReaderAdvanced6(iface);
    WORD stream = 0, length = sizeof(QWORD);
    WMT_ATTR_DATATYPE type;
    IWMHeaderInfo *info;
    QWORD size = 0;

    TRACE("reader %p, percent %p, bytes_downloaded %p, download %p.\\n", reader, percent, bytes_downloaded, download);

    /* a file on a disk is there */
    if (SUCCEEDED(IUnknown_QueryInterface(reader->reader_inner, &IID_IWMHeaderInfo, (void **)&info)))
    {
        IWMHeaderInfo_GetAttributeByName(info, &stream, L"FileSize", &type, (BYTE *)&size, &length);
        IWMHeaderInfo_Release(info);
    }
    if (percent)
        *percent = 100;
    if (bytes_downloaded)
        *bytes_downloaded = size;
    if (download)
        *download = 0;
    return S_OK;
}
''')
stub('''static HRESULT WINAPI WMReaderAdvanced2_GetOutputSetting(IWMReaderAdvanced6 *iface, DWORD output_num,
        const WCHAR *name, WMT_ATTR_DATATYPE *type, BYTE *value, WORD *length)''', '''static HRESULT WINAPI WMReaderAdvanced2_GetOutputSetting(IWMReaderAdvanced6 *iface, DWORD output_num,
        const WCHAR *name, WMT_ATTR_DATATYPE *type, BYTE *value, WORD *length)
{
    struct async_reader *reader = impl_from_IWMReaderAdvanced6(iface);

    TRACE("reader %p, output_num %lu, name %s, type %p, value %p, length %p.\\n",
            reader, output_num, debugstr_w(name), type, value, length);

    return IWMSyncReader2_GetOutputSetting(reader->reader, output_num, name, type, value, length);
}
''')
stub('''static HRESULT WINAPI WMReaderAdvanced2_SetOutputSetting(IWMReaderAdvanced6 *iface, DWORD output_num,
        const WCHAR *name, WMT_ATTR_DATATYPE type, const BYTE *value, WORD length)''', '''static HRESULT WINAPI WMReaderAdvanced2_SetOutputSetting(IWMReaderAdvanced6 *iface, DWORD output_num,
        const WCHAR *name, WMT_ATTR_DATATYPE type, const BYTE *value, WORD length)
{
    struct async_reader *reader = impl_from_IWMReaderAdvanced6(iface);

    TRACE("reader %p, output_num %lu, name %s, type %#x, value %p, length %u.\\n",
            reader, output_num, debugstr_w(name), type, value, length);

    return IWMSyncReader2_SetOutputSetting(reader->reader, output_num, name, type, value, length);
}
''')
open(f, "w").write(s)

f = "/tmp/media/wv/b/wmvcore_main.c"
s = open(f).read()
stub("HRESULT WINAPI WMCheckURLExtension(const WCHAR *url)", "") if 0 else None
i = s.index("HRESULT WINAPI WMCheckURLExtension(const WCHAR *url)"); j = s.index("\n}\n", i) + 3
s = s[:i] + '''/* RetroExtender: the kinds of files Microsoft's reader opens */
HRESULT WINAPI WMCheckURLExtension(const WCHAR *url)
{
    static const WCHAR *const known[] = {L"asf", L"wma", L"wmv", L"wm", L"mp3"};
    const WCHAR *end, *dot = NULL, *p;
    unsigned int i;

    TRACE("url %s.\\n", debugstr_w(url));

    if (!url)
        return E_INVALIDARG;

    for (end = url; *end && *end != '?' && *end != '#'; ++end)
        ;
    for (p = url; p < end; ++p)
    {
        if (*p == '.')
            dot = p + 1;
        else if (*p == '/' || *p == '\\\\')
            dot = NULL;
    }
    for (i = 0; dot && i < ARRAY_SIZE(known); ++i)
    {
        if (wcslen(known[i]) == end - dot && !wcsnicmp(known[i], dot, end - dot))
            return S_OK;
    }
    return NS_E_INVALID_NAME;
}
''' + s[j:]
i = s.index("HRESULT WINAPI WMIsContentProtected("); j = s.index("\n}\n", i) + 3
s = s[:i] + '''/* RetroExtender: a file of the Advanced Systems Format says in its header that it is encrypted;
 * others cannot be (S_FALSE) */
HRESULT WINAPI WMIsContentProtected(const WCHAR *filename, BOOL *protected)
{
    static const GUID header = {0x75b22630, 0x668e, 0x11cf, {0xa6, 0xd9, 0x00, 0xaa, 0x00, 0x62, 0xce, 0x6c}};
    static const GUID encryption = {0x2211b3fb, 0xbd23, 0x11d2, {0xb4, 0xb7, 0x00, 0xa0, 0xc9, 0x55, 0xfc, 0x6e}};
    static const GUID encryption_ex = {0x298ae614, 0x2622, 0x4c17, {0xb9, 0x35, 0xda, 0xe0, 0x7e, 0xe9, 0x28, 0x9c}};
    BYTE head[30], object[24];
    LARGE_INTEGER pos;
    HRESULT hr = S_FALSE;
    DWORD count, size;
    HANDLE file;

    TRACE("filename %s, protected %p.\\n", debugstr_w(filename), protected);

    if (!filename || !protected)
        return E_INVALIDARG;

    *protected = FALSE;

    if ((file = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL)) == INVALID_HANDLE_VALUE)
        return S_FALSE;
    if (ReadFile(file, head, sizeof(head), &size, NULL) && size == sizeof(head) && IsEqualGUID((const GUID *)head, &header))
    {
        hr = S_OK;
        pos.QuadPart = sizeof(head);
        for (count = *(UNALIGNED DWORD *)(head + 24); count; --count)
        {
            if (SetFilePointer(file, pos.LowPart, &pos.HighPart, FILE_BEGIN) == INVALID_SET_FILE_POINTER
                    || !ReadFile(file, object, sizeof(object), &size, NULL) || size != sizeof(object)
                    || *(UNALIGNED QWORD *)(object + 16) < sizeof(object))
                break;
            if (IsEqualGUID((const GUID *)object, &encryption) || IsEqualGUID((const GUID *)object, &encryption_ex))
            {
                *protected = TRUE;
                break;
            }
            pos.QuadPart += *(UNALIGNED QWORD *)(object + 16);
        }
    }
    CloseHandle(file);
    return hr;
}
''' + s[j:]
open(f, "w").write(s)
