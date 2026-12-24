f = "/home/claude/wt/media/build/mediasrc/build/wsrc/b/wm_reader.c"
s = open(f).read()
def sub(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:120])
    s = s.replace(a, b)
def func(head, new):
    global s
    i = s.index(head); j = s.index("\n}\n", i) + 3; s = s[:i] + new + s[j:]

sub('''    IWMReaderAllocatorEx *output_allocator;
    IWMReaderAllocatorEx *stream_allocator;
};
''', '''    IWMReaderAllocatorEx *output_allocator;
    IWMReaderAllocatorEx *stream_allocator;

    DWORD settings[16];         /* RetroExtender: the values of output_settings */
};
''')
func("static struct wm_stream *get_stream_by_output_number(struct wm_reader *reader, DWORD output)\n", '''static bool is_audio_stream(const struct wm_stream *stream)
{
    switch (stream->format.major_type)
    {
        case WG_MAJOR_TYPE_AUDIO:
        case WG_MAJOR_TYPE_AUDIO_MPEG1:
        case WG_MAJOR_TYPE_AUDIO_MPEG4:
        case WG_MAJOR_TYPE_AUDIO_WMA:
            return true;
        default:
            return false;
    }
}

/* RetroExtender: outputs are the sound streams first, then the others (Wine's tests show it on Windows:
 * a file whose stream 1 is video and 2 is audio has audio at output 0); in Wine 11.0 they have the order of the streams */
static struct wm_stream *get_stream_by_output_number(struct wm_reader *reader, DWORD output)
{
    DWORD n = output;
    WORD pass, i;

    for (pass = 0; pass < 2; ++pass)
        for (i = 0; i < reader->stream_count; ++i)
            if (is_audio_stream(&reader->streams[i]) == !pass && !n--)
                return &reader->streams[i];
    WARN("Invalid output number %lu.\\n", output);
    return NULL;
}

static DWORD get_output_number(const struct wm_stream *stream)
{
    const struct wm_reader *reader = stream->reader;
    const bool audio = is_audio_stream(stream);
    DWORD n = 0;
    WORD i;

    for (i = 0; i < reader->stream_count; ++i)
        if (is_audio_stream(&reader->streams[i]) == audio ? i < stream->index : !audio)
            ++n;
    return n;
}
''')
sub('''        return IWMReaderAllocatorEx_AllocateForOutputEx(stream->output_allocator, stream->index,
''', '''        return IWMReaderAllocatorEx_AllocateForOutputEx(stream->output_allocator, get_output_number(stream),
''')
sub('''        *output_number = stream_number - 1;
''', '''        *output_number = get_output_number(&reader->streams[stream_number - 1]);
''')
func('''static HRESULT WINAPI reader_GetOutputNumberForStream(''', '''static HRESULT WINAPI reader_GetOutputNumberForStream(IWMSyncReader2 *iface,
        WORD stream_number, DWORD *output)
{
    struct wm_reader *reader = impl_from_IWMSyncReader2(iface);
    struct wm_stream *stream;

    TRACE("reader %p, stream_number %u, output %p.\\n", reader, stream_number, output);

    EnterCriticalSection(&reader->cs);
    if ((stream = wm_reader_get_stream_by_stream_number(reader, stream_number)))
        *output = get_output_number(stream);
    LeaveCriticalSection(&reader->cs);
    return stream ? S_OK : E_INVALIDARG;
}
''')
func('''static HRESULT WINAPI reader_GetStreamNumberForOutput(''', '''static HRESULT WINAPI reader_GetStreamNumberForOutput(IWMSyncReader2 *iface,
        DWORD output, WORD *stream_number)
{
    struct wm_reader *reader = impl_from_IWMSyncReader2(iface);
    struct wm_stream *stream;

    TRACE("reader %p, output %lu, stream_number %p.\\n", reader, output, stream_number);

    EnterCriticalSection(&reader->cs);
    if ((stream = get_stream_by_output_number(reader, output)))
        *stream_number = stream->index + 1;
    LeaveCriticalSection(&reader->cs);
    return stream ? S_OK : E_INVALIDARG;
}
''')
func('''static HRESULT WINAPI reader_GetOutputSetting(''', '''/* RetroExtender: what Windows answers about the settings of an output (Wine's tests; Wine 11.0 has three of them, write only).
 * The first of each pair is for sound. */
static const struct output_setting
{
    const WCHAR *name;
    WMT_ATTR_DATATYPE type;
    HRESULT get[2], set[2];
    DWORD value;                /* unless it was set */
    bool ignored;               /* it has no effect here */
}
output_settings[] =
{
    {L"DeliverOnReceive",         WMT_TYPE_BOOL,  {S_OK, S_OK}, {S_OK, S_OK}, FALSE},
    {L"EarlyDataDelivery",        WMT_TYPE_DWORD, {S_OK, S_OK}, {S_OK, S_OK}, 0},
    {L"StreamLanguage",           WMT_TYPE_WORD,  {NS_E_INVALID_REQUEST, NS_E_INVALID_REQUEST}, {S_OK, S_OK}, 0},
    {L"EnableDiscreteOutput",     WMT_TYPE_BOOL,  {S_OK, E_INVALIDARG}, {S_OK, E_INVALIDARG}, FALSE, true},
    {L"SpeakerConfig",            WMT_TYPE_DWORD, {S_OK, E_INVALIDARG}, {S_OK, E_INVALIDARG}, ~0u, true},
    {L"DynamicRangeControl",      WMT_TYPE_DWORD, {S_OK, E_INVALIDARG}, {S_OK, E_INVALIDARG}, ~0u, true},
    {L"EnableWMAProSPDIFOutput",  WMT_TYPE_BOOL,  {E_INVALIDARG, E_INVALIDARG}, {S_OK, E_INVALIDARG}, FALSE, true},
    {L"AllowInterlacedOutput",    WMT_TYPE_BOOL,  {E_INVALIDARG, S_OK}, {E_INVALIDARG, S_OK}, FALSE},
    {L"EnableFrameInterpolation", WMT_TYPE_BOOL,  {E_INVALIDARG, S_OK}, {E_INVALIDARG, S_OK}, FALSE, true},
    {L"SoftwareScaling",          WMT_TYPE_BOOL,  {E_INVALIDARG, S_OK}, {E_INVALIDARG, S_OK}, TRUE},
    {L"VideoSampleDurations",     WMT_TYPE_BOOL,  {E_INVALIDARG, S_OK}, {E_INVALIDARG, S_OK}, FALSE},
    {L"NeedsPreviousSample",      WMT_TYPE_BOOL,  {E_INVALIDARG, NS_E_INVALID_REQUEST}, {E_INVALIDARG, E_INVALIDARG}, FALSE},
    /* these are the asynchronous reader's */
    {L"DedicatedDeliveryThread",  WMT_TYPE_BOOL,  {NS_E_INVALID_REQUEST, NS_E_INVALID_REQUEST}, {NS_E_INVALID_REQUEST, NS_E_INVALID_REQUEST}, FALSE},
    {L"JustInTimeDecode",         WMT_TYPE_BOOL,  {NS_E_INVALID_REQUEST, NS_E_INVALID_REQUEST}, {NS_E_INVALID_REQUEST, NS_E_INVALID_REQUEST}, FALSE},
    {L"SingleOutputBuffer",       WMT_TYPE_BOOL,  {NS_E_INVALID_REQUEST, NS_E_INVALID_REQUEST}, {NS_E_INVALID_REQUEST, NS_E_INVALID_REQUEST}, FALSE},
};
C_ASSERT(ARRAY_SIZE(output_settings) <= ARRAY_SIZE(((struct wm_stream *)0)->settings));

static int find_output_setting(const WCHAR *name)
{
    unsigned int i;

    for (i = 0; name && i < ARRAY_SIZE(output_settings); ++i)
        if (!wcsicmp(name, output_settings[i].name))
            return i;
    return -1;
}

static HRESULT WINAPI reader_GetOutputSetting(IWMSyncReader2 *iface, DWORD output_num, const WCHAR *name,
        WMT_ATTR_DATATYPE *type, BYTE *value, WORD *length)
{
    struct wm_reader *reader = impl_from_IWMSyncReader2(iface);
    const int index = find_output_setting(name);
    struct wm_stream *stream;
    HRESULT hr;
    WORD size;

    TRACE("reader %p, output_num %lu, name %s, type %p, value %p, length %p.\\n",
            reader, output_num, debugstr_w(name), type, value, length);

    if (!type || !length)
        return E_INVALIDARG;

    EnterCriticalSection(&reader->cs);
    if (!reader->wg_parser)
        hr = E_UNEXPECTED;
    else if (index < 0 || !(stream = get_stream_by_output_number(reader, output_num)))
        hr = E_INVALIDARG;
    else if (SUCCEEDED(hr = output_settings[index].get[!is_audio_stream(stream)]))
    {
        size = output_settings[index].type == WMT_TYPE_WORD ? sizeof(WORD) : sizeof(DWORD);
        if (value && *length < size)
            hr = ASF_E_BUFFERTOOSMALL;
        else if (value)
            memcpy(value, &stream->settings[index], size);
        *length = size;
        *type = output_settings[index].type;
    }
    LeaveCriticalSection(&reader->cs);
    return hr;
}
''')
func('''static HRESULT WINAPI reader_SetOutputSetting(''', '''static HRESULT WINAPI reader_SetOutputSetting(IWMSyncReader2 *iface, DWORD output,
        const WCHAR *name, WMT_ATTR_DATATYPE type, const BYTE *value, WORD size)
{
    struct wm_reader *reader = impl_from_IWMSyncReader2(iface);
    const int index = find_output_setting(name);
    struct wm_stream *stream;
    HRESULT hr;

    TRACE("reader %p, output %lu, name %s, type %#x, value %p, size %u.\\n",
            reader, output, debugstr_w(name), type, value, size);

    EnterCriticalSection(&reader->cs);
    if (!reader->wg_parser)
        hr = E_UNEXPECTED;
    else if (index < 0 || !value || !(stream = get_stream_by_output_number(reader, output)))
        hr = E_INVALIDARG;
    else if (SUCCEEDED(hr = output_settings[index].set[!is_audio_stream(stream)]))
    {
        if (type != output_settings[index].type || size != (type == WMT_TYPE_WORD ? sizeof(WORD) : sizeof(DWORD)))
            hr = E_INVALIDARG;
        else
        {
            stream->settings[index] = type == WMT_TYPE_WORD ? *(const WORD *)value : *(const DWORD *)value;
            if (output_settings[index].ignored && stream->settings[index] != output_settings[index].value)
                FIXME("%s %lu has no effect.\\n", debugstr_w(name), stream->settings[index]);
        }
    }
    LeaveCriticalSection(&reader->cs);
    return hr;
}
''')
# defaults at Open
sub('''        stream->selection = WMT_ON;
        wg_parser_stream_get_current_format(stream->wg_stream, &stream->format);
''', '''        stream->selection = WMT_ON;
        for (j = 0; j < ARRAY_SIZE(output_settings); ++j)
            stream->settings[j] = output_settings[j].value;
        wg_parser_stream_get_current_format(stream->wg_stream, &stream->format);
''')
i = s.index("static HRESULT init_stream(struct wm_reader *reader)\n"); a = "    HRESULT hr;\n    WORD i;\n"; k = s.index(a, i); s = s[:k] + "    HRESULT hr;\n    WORD i, j;\n" + s[k + len(a):]
# the table stands before its first use
i = s.index("/* RetroExtender: what Windows answers about the settings of an output"); j = s.index("static int find_output_setting("); t = s[i:j]; s = s[:i] + s[j:]
k = s.index("static HRESULT init_stream(struct wm_reader *reader)\n"); s = s[:k] + t + s[k:]
# the wrapper is_audio in the attributes
func("static bool stream_has_type(const struct wm_reader *reader, bool video)\n", '''static bool stream_has_type(const struct wm_reader *reader, bool video)
{
    WORD i;

    for (i = 0; i < reader->stream_count; ++i)
        if (is_audio_stream(&reader->streams[i]) != video)
            return true;
    return false;
}
''')
open(f, "w").write(s)
