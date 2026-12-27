/*
 * windowscodecs_late.c - what Wine 11.0's WINDOWSCODECS.DLL leaves out
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Five functions of Windows that are only names in Wine's list: the two
 * string enumerator calls WPF makes (BitmapMetadata), and the three about
 * metadata by its format, made here of the component factory's methods and
 * IWICPersistStream.
 *
 * libtiff and libjpeg write a message to stderr where a program gave them no
 * handler of its own.  The function they ask for the stream is the Universal
 * CRT's; MSVCRT.DLL has the table it stands for.
 */
#define COBJMACROS
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <objbase.h>
#include <wincodec.h>
#include <wincodecsdk.h>

extern __declspec(dllimport) char _iob[3][32];                  /* FILE of MSVCRT.DLL: 32 bytes */
void * __cdecl __acrt_iob_func(unsigned i) { return i < 3 ? _iob[i] : NULL; }

HRESULT WINAPI ImagingFactory_CreateInstance(REFIID iid, void **out);

HRESULT WINAPI IEnumString_Next_WIC_Proxy(IEnumString *e, ULONG n, LPOLESTR *s, ULONG *got) { return IEnumString_Next(e, n, s, got); }
HRESULT WINAPI IEnumString_Reset_WIC_Proxy(IEnumString *e) { return IEnumString_Reset(e); }

HRESULT WINAPI WICMatchMetadataContent(REFGUID container, const GUID *vendor, IStream *s, GUID *format)
{
    IWICComponentFactory *f; IWICMetadataReader *r = NULL; HRESULT hr;
    if (!container || !s || !format) return E_INVALIDARG;
    hr = ImagingFactory_CreateInstance(&IID_IWICComponentFactory, (void **)&f);
    if (FAILED(hr)) return hr;
    hr = IWICComponentFactory_CreateMetadataReaderFromContainer(f, container, vendor, WICMetadataCreationFailUnknown, s, &r);
    if (SUCCEEDED(hr) && r) { hr = IWICMetadataReader_GetMetadataFormat(r, format); IWICMetadataReader_Release(r); }
    IWICComponentFactory_Release(f);
    return hr;
}
HRESULT WINAPI WICSerializeMetadataContent(REFGUID container, IWICMetadataWriter *w, DWORD options, IStream *s)
{
    IWICPersistStream *p; HRESULT hr;
    if (!container || !w || !s) return E_INVALIDARG;
    hr = IWICMetadataWriter_QueryInterface(w, &IID_IWICPersistStream, (void **)&p);
    if (FAILED(hr)) return hr;
    hr = IWICPersistStream_SaveEx(p, s, options, FALSE);
    IWICPersistStream_Release(p);
    return hr;
}
HRESULT WINAPI WICGetMetadataContentSize(REFGUID container, IWICMetadataWriter *w, ULARGE_INTEGER *size)
{
    IStream *s; STATSTG st; HRESULT hr;
    if (!size) return E_INVALIDARG;
    hr = CreateStreamOnHGlobal(NULL, TRUE, &s);
    if (FAILED(hr)) return hr;
    hr = WICSerializeMetadataContent(container, w, WICPersistOptionDefault, s);
    if (SUCCEEDED(hr)) hr = IStream_Stat(s, &st, STATFLAG_NONAME);
    if (SUCCEEDED(hr)) *size = st.cbSize;
    IStream_Release(s);
    return hr;
}
