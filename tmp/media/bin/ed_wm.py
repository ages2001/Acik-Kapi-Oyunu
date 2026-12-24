import re
f = "/home/claude/wt/media/build/mediasrc/build/wsrc/b/wm_reader.c"
s = open(f).read()
def sub(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:120])
    s = s.replace(a, b)
def cut(first, last, new):                      # from the line that begins with first up to (not with) the one that begins with last
    global s
    i = s.index(first); j = s.index(last, i); s = s[:i] + new + s[j:]

sub('#include "wmsdk.h"\n', '#include "wmsdk.h"\n#include "rxmedia.h"\n')
sub("    CRITICAL_SECTION shutdown_cs;\n", "")
sub("    HANDLE read_thread;\n    HANDLE read_sem;\n    bool read_thread_shutdown;\n", "")
# the file is read by the thread that needs its data
cut("static DWORD CALLBACK read_thread(void *arg)\n", "static struct wm_reader *impl_from_IWMProfile3(", '''/* RetroExtender: the parser asks for the data in the thread that needs them; Wine 11.0 has a thread that reads */
static int read_source(void *arg, LONGLONG offset, void *data, int size)
{
    struct wm_reader *reader = arg;
    LARGE_INTEGER large_offset;
    ULONG ret_size = 0;
    HRESULT hr;

    large_offset.QuadPart = offset;
    if (reader->file)
    {
        if (!SetFilePointerEx(reader->file, large_offset, NULL, FILE_BEGIN)
                || !ReadFile(reader->file, data, size, &ret_size, NULL))
        {
            ERR("Failed to read %d bytes at offset %I64d, error %lu.\\n", size, offset, GetLastError());
            return -1;
        }
    }
    else if (FAILED(hr = IStream_Seek(reader->source_stream, large_offset, STREAM_SEEK_SET, NULL))
            || FAILED(hr = IStream_Read(reader->source_stream, data, size, &ret_size)))
    {
        ERR("Failed to read %d bytes at offset %I64d, hr %#lx.\\n", size, offset, hr);
        return -1;
    }
    return ret_size;
}

''')
sub('''    reader->wg_parser = wg_parser;
    reader->read_thread_shutdown = false;

    if (!(reader->read_sem = CreateSemaphoreA(NULL, 1, LONG_MAX, NULL)))
    {
        hr = E_OUTOFMEMORY;
        goto out_destroy_parser;
    }

    if (!(reader->read_thread = CreateThread(NULL, 0, read_thread, reader, 0, NULL)))
    {
        hr = E_OUTOFMEMORY;
        goto out_destroy_parser;
    }

    if (FAILED(hr = wg_parser_connect(reader->wg_parser, reader->file_size, reader->filename)))
    {
        ERR("Failed to connect parser, hr %#lx.\\n", hr);
        goto out_shutdown_thread;
    }
''', '''    reader->wg_parser = wg_parser;
    rx_parser_set_reader(wg_parser, read_source, reader);

    if (FAILED(hr = wg_parser_connect(reader->wg_parser, reader->file_size, reader->filename)))
    {
        WARN("Failed to connect parser, hr %#lx.\\n", hr);
        hr = hr == E_FAIL ? NS_E_INVALID_INPUT_FORMAT : hr;
        goto out_disconnect_parser;
    }
''')
sub('''            AM_SEEKING_AbsolutePositioning, AM_SEEKING_NoPositioning);
    /* Pause the read thread */
    if (WaitForSingleObject(reader->read_sem, INFINITE) != WAIT_OBJECT_0)
    {
        ERR("Failed to wait for read semaphore.\\n");
        goto out_disconnect_parser;
    }
    return S_OK;

out_disconnect_parser:
    wg_parser_disconnect(reader->wg_parser);

out_shutdown_thread:
    EnterCriticalSection(&reader->shutdown_cs);
    reader->read_thread_shutdown = true;
    LeaveCriticalSection(&reader->shutdown_cs);
    WaitForSingleObject(reader->read_thread, INFINITE);
    CloseHandle(reader->read_thread);
    reader->read_thread = NULL;

out_destroy_parser:
    if (reader->read_sem)
    {
        CloseHandle(reader->read_sem);
        reader->read_sem = NULL;
    }
    wg_parser_destroy(reader->wg_parser);
''', '''            AM_SEEKING_AbsolutePositioning, AM_SEEKING_NoPositioning);
    return S_OK;

out_disconnect_parser:
    wg_parser_disconnect(reader->wg_parser);
    wg_parser_destroy(reader->wg_parser);
''')
sub('''    ReleaseSemaphore(reader->read_sem, 1, NULL);

    free_stream_buffers(reader);

    wg_parser_disconnect(reader->wg_parser);

    EnterCriticalSection(&reader->shutdown_cs);
    reader->read_thread_shutdown = true;
    LeaveCriticalSection(&reader->shutdown_cs);
    WaitForSingleObject(reader->read_thread, INFINITE);
    CloseHandle(reader->read_thread);
    CloseHandle(reader->read_sem);
    reader->read_thread = NULL;
    reader->read_sem = NULL;
''', '''    free_stream_buffers(reader);

    wg_parser_disconnect(reader->wg_parser);
''', 2)
sub('''    reader->wg_parser = wg_parser;
    reader->read_thread_shutdown = false;
    if (!(reader->read_sem = CreateSemaphoreA(NULL, 1, LONG_MAX, NULL)))
    {
        hr = E_OUTOFMEMORY;
        goto out_destroy_parser;
    }

    if (!(reader->read_thread = CreateThread(NULL, 0, read_thread, reader, 0, NULL)))
    {
        hr = E_OUTOFMEMORY;
        goto out_destroy_parser;
    }

    if (FAILED(hr = wg_parser_connect(reader->wg_parser, reader->file_size, reader->filename)))
    {
        ERR("Failed to connect parser, hr %#lx.\\n", hr);
        goto out_shutdown_thread;
    }
''', '''    reader->wg_parser = wg_parser;
    rx_parser_set_reader(wg_parser, read_source, reader);
    if (FAILED(hr = wg_parser_connect(reader->wg_parser, reader->file_size, reader->filename)))
    {
        ERR("Failed to connect parser, hr %#lx.\\n", hr);
        goto out_disconnect_parser;
    }
''')
sub('''            AM_SEEKING_AbsolutePositioning, AM_SEEKING_NoPositioning);
    if (WaitForSingleObject(reader->read_sem, INFINITE) != WAIT_OBJECT_0)
    {
        ERR("Failed to wait for read semaphore.\\n");
        goto out_shutdown_thread;
    }

    return S_OK;

out_shutdown_thread:
    EnterCriticalSection(&reader->shutdown_cs);
    reader->read_thread_shutdown = true;
    LeaveCriticalSection(&reader->shutdown_cs);
    WaitForSingleObject(reader->read_thread, INFINITE);
    CloseHandle(reader->read_thread);
    reader->read_thread = NULL;

out_destroy_parser:
    if (reader->read_sem)
    {
        CloseHandle(reader->read_sem);
        reader->read_sem = NULL;
    }
    free_stream_buffers(reader);
    wg_parser_destroy(reader->wg_parser);
''', '''            AM_SEEKING_AbsolutePositioning, AM_SEEKING_NoPositioning);

    return S_OK;

out_disconnect_parser:
    wg_parser_disconnect(reader->wg_parser);
    wg_parser_destroy(reader->wg_parser);
''')
s = s.replace("        reader->shutdown_cs.DebugInfo->Spare[0] = 0;\n", "")
sub("        DeleteCriticalSection(&reader->shutdown_cs);\n", "")
sub("    InitializeCriticalSectionEx(&object->shutdown_cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);\n", "")
sub("    InitializeCriticalSectionEx(&object->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);\n", "    InitializeCriticalSection(&object->cs);\n")
s = s.replace("    ReleaseSemaphore(reader->read_sem, 1, NULL);\n", "")
s = s.replace('''    if (WaitForSingleObject(reader->read_sem, INFINITE) != WAIT_OBJECT_0)
        ERR("Failed to wait for read thread to pause.\\n");
''', "")
s = s.replace('''            if (WaitForSingleObject(reader->read_sem, INFINITE) != WAIT_OBJECT_0)
                ERR("Failed to wait for read thread to pause.\\n");
''', "")
open(f, "w").write(s)
