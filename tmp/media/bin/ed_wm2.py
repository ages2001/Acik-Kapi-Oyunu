f = "/home/claude/wt/media/build/mediasrc/build/wsrc/b/wm_reader.c"
s = open(f).read()
def sub(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:120])
    s = s.replace(a, b)
def cut(first, last, new):
    global s
    i = s.index(first); j = s.index(last, i); s = s[:i] + new + s[j:]

# INSSBuffer: the length can be asked for
sub('''static HRESULT WINAPI buffer_GetLength(INSSBuffer *iface, DWORD *size)
{
    FIXME("iface %p, size %p, stub!\\n", iface, size);
    return E_NOTIMPL;
}
''', '''static HRESULT WINAPI buffer_GetLength(INSSBuffer *iface, DWORD *size)
{
    struct buffer *buffer = impl_from_INSSBuffer(iface);

    TRACE("buffer %p, size %p.\\n", buffer, size);

    if (!size)
        return E_INVALIDARG;

    *size = buffer->size;
    return S_OK;
}
''')
# stream configuration: what the file says of the stream
sub('''static HRESULT WINAPI stream_config_GetStreamName(IWMStreamConfig *iface, WCHAR *name, WORD *len)
{
    FIXME("iface %p, name %p, len %p, stub!\\n", iface, name, len);
    return E_NOTIMPL;
}
''', '''static HRESULT copy_name(const WCHAR *from, WCHAR *name, WORD *len)
{
    const WORD size = wcslen(from) + 1, capacity = len ? *len : 0;

    if (!len)
        return E_INVALIDARG;
    *len = size;
    if (!name)
        return S_OK;
    if (capacity < size)
        return ASF_E_BUFFERTOOSMALL;
    memcpy(name, from, size * sizeof(WCHAR));
    return S_OK;
}

static HRESULT WINAPI stream_config_GetStreamName(IWMStreamConfig *iface, WCHAR *name, WORD *len)
{
    struct stream_config *config = impl_from_IWMStreamConfig(iface);
    WCHAR title[128] = {0};
    char *tag;

    TRACE("config %p, name %p, len %p.\\n", config, name, len);

    if (config->stream->wg_stream && (tag = wg_parser_stream_get_tag(config->stream->wg_stream, WG_PARSER_TAG_NAME)))
    {
        MultiByteToWideChar(CP_UTF8, 0, tag, -1, title, ARRAY_SIZE(title) - 1);
        free(tag);
    }
    return copy_name(title, name, len);         /* (most streams have none) */
}
''')
sub('''static HRESULT WINAPI stream_config_GetConnectionName(IWMStreamConfig *iface, WCHAR *name, WORD *len)
{
    FIXME("iface %p, name %p, len %p, stub!\\n", iface, name, len);
    return E_NOTIMPL;
}
''', '''static HRESULT WINAPI stream_config_GetConnectionName(IWMStreamConfig *iface, WCHAR *name, WORD *len)
{
    struct stream_config *config = impl_from_IWMStreamConfig(iface);
    WCHAR number[16];

    TRACE("config %p, name %p, len %p.\\n", config, name, len);

    /* what connects the stream with its output here: its number */
    swprintf(number, ARRAY_SIZE(number), L"%u", config->stream->index + 1);
    return copy_name(number, name, len);
}
''')
sub('''static HRESULT WINAPI stream_config_GetBitrate(IWMStreamConfig *iface, DWORD *bitrate)
{
    FIXME("iface %p, bitrate %p, stub!\\n", iface, bitrate);
    return E_NOTIMPL;
}
''', '''static HRESULT WINAPI stream_config_GetBitrate(IWMStreamConfig *iface, DWORD *bitrate)
{
    struct stream_config *config = impl_from_IWMStreamConfig(iface);

    TRACE("config %p, bitrate %p.\\n", config, bitrate);

    if (!bitrate)
        return E_INVALIDARG;

    *bitrate = rx_stream_bitrate(config->stream->wg_stream);
    return S_OK;
}
''')
sub('''static HRESULT WINAPI stream_props_GetType(IWMMediaProps *iface, GUID *major_type)
{
    FIXME("iface %p, major_type %p, stub!\\n", iface, major_type);
    return E_NOTIMPL;
}
''', '''static HRESULT WINAPI stream_props_GetType(IWMMediaProps *iface, GUID *major_type)
{
    struct stream_config *config = impl_from_IWMMediaProps(iface);
    return IWMStreamConfig_GetStreamType(&config->IWMStreamConfig_iface, major_type);
}
''')
# the packets of an ASF file
sub('''static HRESULT WINAPI packet_size_GetMaxPacketSize(IWMPacketSize2 *iface, DWORD *size)
{
    FIXME("iface %p, size %p, stub!\\n", iface, size);
    return E_NOTIMPL;
}
''', '''static HRESULT WINAPI packet_size_GetMaxPacketSize(IWMPacketSize2 *iface, DWORD *size)
{
    struct wm_reader *reader = impl_from_IWMPacketSize2(iface);
    struct rx_info info = {0};

    TRACE("reader %p, size %p.\\n", reader, size);

    if (!size)
        return E_INVALIDARG;

    EnterCriticalSection(&reader->cs);
    if (reader->wg_parser)
        rx_parser_info(reader->wg_parser, &info);
    LeaveCriticalSection(&reader->cs);
    *size = info.packet;
    return info.packet ? S_OK : NS_E_INVALID_REQUEST;
}
''')

# ---- attributes
attr = '''/* RetroExtender: the attributes of a file.  Wine 11.0 knows Duration and Seekable, and only by name. */
struct attribute
{
    WCHAR name[80];
    WMT_ATTR_DATATYPE type;
    DWORD size;                 /* of the value, in bytes */
    union { QWORD q; DWORD d; } u;
    WCHAR *text;                /* a string's value */
};

static bool stream_has_type(const struct wm_reader *reader, bool video)
{
    static const GUID audio = {0x73647561, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
    WORD i;

    for (i = 0; i < reader->stream_count; ++i)
    {
        AM_MEDIA_TYPE mt;
        bool is_audio;

        if (!amt_from_wg_format(&mt, &reader->streams[i].format, true))
            continue;
        is_audio = IsEqualGUID(&mt.majortype, &audio);
        FreeMediaType(&mt);
        if (is_audio != video)
            return true;
    }
    return false;
}

/* what the reader can say of every file, then what the file says of itself; false: there are no more */
static bool get_attribute(struct wm_reader *reader, unsigned int index, struct attribute *attr)
{
    static const struct { const WCHAR *name; WMT_ATTR_DATATYPE type; } known[] =
    {
        {L"Duration", WMT_TYPE_QWORD}, {L"Bitrate", WMT_TYPE_DWORD}, {L"Seekable", WMT_TYPE_BOOL}, {L"Broadcast", WMT_TYPE_BOOL}, {L"Is_Protected", WMT_TYPE_BOOL},
        {L"HasAudio", WMT_TYPE_BOOL}, {L"HasImage", WMT_TYPE_BOOL}, {L"HasVideo", WMT_TYPE_BOOL}, {L"CurrentBitrate", WMT_TYPE_DWORD},
        {L"HasAttachedImages", WMT_TYPE_BOOL}, {L"FileSize", WMT_TYPE_QWORD},
    };
    struct rx_info info;

    memset(attr, 0, sizeof(*attr));
    if (index >= ARRAY_SIZE(known))
    {
        if (!rx_parser_tag(reader->wg_parser, index - ARRAY_SIZE(known), attr->name, &attr->text))
            return false;
        attr->type = WMT_TYPE_STRING;
        attr->size = (wcslen(attr->text) + 1) * sizeof(WCHAR);
        if (!wcsicmp(attr->name, L"IsVBR"))
        {
            attr->type = WMT_TYPE_BOOL;
            attr->size = sizeof(BOOL);
            attr->u.d = attr->text[0] && wcscmp(attr->text, L"0");
        }
        return true;
    }

    rx_parser_info(reader->wg_parser, &info);
    wcscpy(attr->name, known[index].name);
    attr->type = known[index].type;
    attr->size = attr->type == WMT_TYPE_QWORD ? sizeof(QWORD) : sizeof(DWORD);
    switch (index)
    {
        case 0: attr->u.q = wg_parser_stream_get_duration(wg_parser_get_stream(reader->wg_parser, 0)); break;
        case 1: case 8: attr->u.d = info.bitrate; break;
        case 2: attr->u.d = TRUE; break;
        case 4: attr->u.d = info.guarded; break;
        case 5: attr->u.d = stream_has_type(reader, false); break;
        case 7: attr->u.d = stream_has_type(reader, true); break;
        case 9: attr->u.d = info.pictures; break;
        case 10: attr->u.q = reader->file_size; break;
    }
    return true;
}

static HRESULT copy_attribute(const struct attribute *attr, WMT_ATTR_DATATYPE *type, BYTE *value, DWORD *size)
{
    const DWORD capacity = *size;

    *size = attr->size;
    if (value && capacity < attr->size)
        return ASF_E_BUFFERTOOSMALL;
    if (type)
        *type = attr->type;
    if (value)
        memcpy(value, attr->type == WMT_TYPE_STRING ? (const void *)attr->text : &attr->u, attr->size);
    return S_OK;
}

static HRESULT count_attributes(struct wm_reader *reader, WORD stream_number, const WCHAR *name, WORD *indices, WORD *count)
{
    const WORD capacity = *count;
    struct attribute attr;
    unsigned int i;
    HRESULT hr = S_OK;

    EnterCriticalSection(&reader->cs);
    *count = 0;
    if (!reader->wg_parser)
        hr = NS_E_INVALID_REQUEST;
    else if (stream_number && stream_number != 0xffff)
        hr = stream_number <= reader->stream_count ? S_OK : E_INVALIDARG;       /* (a stream of its own has none) */
    else for (i = 0; get_attribute(reader, i, &attr); ++i)
    {
        free(attr.text);
        if (name && wcscmp(name, attr.name))
            continue;
        if (indices && *count < capacity)
            indices[*count] = i;
        ++*count;
    }
    LeaveCriticalSection(&reader->cs);
    if (hr == S_OK && indices && *count > capacity)
        hr = ASF_E_BUFFERTOOSMALL;
    return hr;
}

static HRESULT attribute_by_index(struct wm_reader *reader, WORD stream_number, WORD index, WCHAR *name, WORD *name_len,
        WMT_ATTR_DATATYPE *type, BYTE *value, DWORD *size)
{
    struct attribute attr;
    HRESULT hr, hr2;

    if (!name_len || !size)
        return E_INVALIDARG;

    EnterCriticalSection(&reader->cs);
    if (!reader->wg_parser)
        hr = NS_E_INVALID_REQUEST;
    else if ((stream_number && stream_number != 0xffff) || !get_attribute(reader, index, &attr))
        hr = E_INVALIDARG;
    else
    {
        hr = copy_name(attr.name, name, name_len);
        hr2 = copy_attribute(&attr, type, value, size);
        if (SUCCEEDED(hr))
            hr = hr2;
        free(attr.text);
    }
    LeaveCriticalSection(&reader->cs);
    return hr;
}

static HRESULT WINAPI header_info_GetAttributeCount(IWMHeaderInfo3 *iface, WORD stream_number, WORD *count)
{
    struct wm_reader *reader = impl_from_IWMHeaderInfo3(iface);

    TRACE("reader %p, stream_number %u, count %p.\\n", reader, stream_number, count);

    if (!count)
        return E_INVALIDARG;
    return count_attributes(reader, stream_number, NULL, NULL, count);
}

static HRESULT WINAPI header_info_GetAttributeByIndex(IWMHeaderInfo3 *iface, WORD index, WORD *stream_number,
        WCHAR *name, WORD *name_len, WMT_ATTR_DATATYPE *type, BYTE *value, WORD *size)
{
    struct wm_reader *reader = impl_from_IWMHeaderInfo3(iface);
    DWORD length = size ? *size : 0;
    HRESULT hr;

    TRACE("reader %p, index %u, stream_number %p, name %p, name_len %p, type %p, value %p, size %p.\\n",
            reader, index, stream_number, name, name_len, type, value, size);

    if (!stream_number || !size)
        return E_INVALIDARG;
    hr = attribute_by_index(reader, *stream_number, index, name, name_len, type, value, &length);
    *size = min(length, 0xffff);
    return hr;
}

static HRESULT WINAPI header_info_GetAttributeByName(IWMHeaderInfo3 *iface, WORD *stream_number,
        const WCHAR *name, WMT_ATTR_DATATYPE *type, BYTE *value, WORD *size)
{
    struct wm_reader *reader = impl_from_IWMHeaderInfo3(iface);
    HRESULT hr = ASF_E_NOTFOUND;
    struct attribute attr;
    unsigned int i;
    DWORD length;

    TRACE("reader %p, stream_number %p, name %s, type %p, value %p, size %u.\\n",
            reader, stream_number, debugstr_w(name), type, value, *size);

    if (!stream_number || !name || !size)
        return E_INVALIDARG;

    if (*stream_number && *stream_number != 0xffff)
    {
        WARN("Requesting %s of stream %u, returning ASF_E_NOTFOUND.\\n", debugstr_w(name), *stream_number);
        return ASF_E_NOTFOUND;
    }

    length = *size;
    EnterCriticalSection(&reader->cs);
    if (!reader->wg_parser)
        hr = NS_E_INVALID_REQUEST;
    else for (i = 0; hr == ASF_E_NOTFOUND && get_attribute(reader, i, &attr); ++i)
    {
        if (!wcsicmp(name, attr.name))
        {
            hr = copy_attribute(&attr, type, value, &length);
            *size = min(length, 0xffff);
        }
        free(attr.text);
    }
    LeaveCriticalSection(&reader->cs);
    if (hr == ASF_E_NOTFOUND)
        WARN("The file has no %s.\\n", debugstr_w(name));
    return hr;
}

'''
cut("static HRESULT WINAPI header_info_GetAttributeCount(IWMHeaderInfo3 *iface,", "static HRESULT WINAPI header_info_SetAttribute(", attr)
cut("static HRESULT WINAPI header_info_GetAttributeCountEx(", "static HRESULT WINAPI header_info_ModifyAttribute(", '''static HRESULT WINAPI header_info_GetAttributeCountEx(IWMHeaderInfo3 *iface, WORD stream_number, WORD *count)
{
    return header_info_GetAttributeCount(iface, stream_number, count);
}

static HRESULT WINAPI header_info_GetAttributeIndices(IWMHeaderInfo3 *iface, WORD stream_number,
        const WCHAR *name, WORD *lang_index, WORD *indices, WORD *count)
{
    struct wm_reader *reader = impl_from_IWMHeaderInfo3(iface);

    TRACE("reader %p, stream_number %u, name %s, lang_index %p, indices %p, count %p.\\n",
            reader, stream_number, debugstr_w(name), lang_index, indices, count);

    if (!count)
        return E_INVALIDARG;
    return count_attributes(reader, stream_number, name, indices, count);
}

static HRESULT WINAPI header_info_GetAttributeByIndexEx(IWMHeaderInfo3 *iface,
        WORD stream_number, WORD index, WCHAR *name, WORD *name_len,
        WMT_ATTR_DATATYPE *type, WORD *lang_index, BYTE *value, DWORD *size)
{
    struct wm_reader *reader = impl_from_IWMHeaderInfo3(iface);

    TRACE("reader %p, stream_number %u, index %u, name %p, name_len %p, type %p, lang_index %p, value %p, size %p.\\n",
            reader, stream_number, index, name, name_len, type, lang_index, value, size);

    if (lang_index)
        *lang_index = 0;
    return attribute_by_index(reader, stream_number, index, name, name_len, type, value, size);
}

''')
sub('''static HRESULT WINAPI header_info_GetMarkerCount(IWMHeaderInfo3 *iface, WORD *count)
{
    FIXME("iface %p, count %p, stub!\\n", iface, count);
    return E_NOTIMPL;
}
''', '''static HRESULT WINAPI header_info_GetMarkerCount(IWMHeaderInfo3 *iface, WORD *count)
{
    TRACE("iface %p, count %p.\\n", iface, count);

    if (!count)
        return E_INVALIDARG;
    *count = 0;                 /* (what a file has of them is not read) */
    return S_OK;
}
''')
sub('''static HRESULT WINAPI header_info_GetScriptCount(IWMHeaderInfo3 *iface, WORD *count)
{
    FIXME("iface %p, count %p, stub!\\n", iface, count);
    return E_NOTIMPL;
}
''', '''static HRESULT WINAPI header_info_GetScriptCount(IWMHeaderInfo3 *iface, WORD *count)
{
    TRACE("iface %p, count %p.\\n", iface, count);

    if (!count)
        return E_INVALIDARG;
    *count = 0;                 /* (what a file has of them is not read) */
    return S_OK;
}
''')
# Close: the streams of the parser are gone, a stream configuration may still be held
sub('''    wg_parser_destroy(reader->wg_parser);
    reader->wg_parser = 0;

    if (reader->source_stream)
        IStream_Release(reader->source_stream);
''', '''    wg_parser_destroy(reader->wg_parser);
    reader->wg_parser = 0;
    for (i = 0; i < reader->stream_count; ++i)
        reader->streams[i].wg_stream = 0;

    if (reader->source_stream)
        IStream_Release(reader->source_stream);
''')
sub('''static HRESULT WINAPI reader_Close(IWMSyncReader2 *iface)
{
    struct wm_reader *reader = impl_from_IWMSyncReader2(iface);
''', '''static HRESULT WINAPI reader_Close(IWMSyncReader2 *iface)
{
    struct wm_reader *reader = impl_from_IWMSyncReader2(iface);
    WORD i;
''')
# the functions that go to the parser need an open file
sub('''    if (!stream_number && !output_number && !ret_stream_number)
        return E_INVALIDARG;

    EnterCriticalSection(&reader->cs);

    if (!stream_number)
''', '''    if (!stream_number && !output_number && !ret_stream_number)
        return E_INVALIDARG;

    EnterCriticalSection(&reader->cs);

    if (!reader->wg_parser)
    {
        LeaveCriticalSection(&reader->cs);
        return NS_E_INVALID_REQUEST;
    }

    if (!stream_number)
''')
sub('''    reader->start_time = start;

    wg_parser_stream_seek(''', '''    if (!reader->wg_parser)
    {
        LeaveCriticalSection(&reader->cs);
        return NS_E_INVALID_REQUEST;
    }

    /* (a sample of which a part was given out is not what the next call wants) */
    free_stream_buffers(reader);
    reader->start_time = start;

    wg_parser_stream_seek(''')
sub('''    if (!(stream = get_stream_by_output_number(reader, output)))
    {
        hr = E_INVALIDARG;
        goto out;
    }

    wg_parser_stream_get_current_format(stream->wg_stream, &pref_format);
''', '''    if (!reader->wg_parser || !(stream = get_stream_by_output_number(reader, output)))
    {
        hr = E_INVALIDARG;
        goto out;
    }

    wg_parser_stream_get_current_format(stream->wg_stream, &pref_format);
''')
sub('''    stream->format = format;
    wg_parser_stream_enable(stream->wg_stream, &format);
''', '''    free_stream_buffers(reader);
    stream->format = format;
    wg_parser_stream_enable(stream->wg_stream, &format);
''')
open(f, "w").write(s)
