/*
 * shimapi422.c - RetroExtender shim, batch 422: Media Foundation's source reader
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   mfreadwrite  MFCreateSourceReaderFromURL, MFCreateSourceReaderFromByteStream
 *   mfplat       MFCreateFile, MFCreateMFByteStreamOnStream, -OnStreamEx
 *
 * Programs made for Windows 7 and later read their sounds, music and films
 * with it: games for the Store load every sound that goes to XAudio2 this way.
 * Here it stands on REXMEDIA.DLL (FFmpeg's decoders behind Wine's names,
 * src/media): sound comes out as PCM or float in the form that is asked for,
 * pictures as RGB32, ARGB32, NV12, I420 / IYUV, YV12, YUY2 or UYVY.
 *
 * What it does not do, and says: hand out a stream as it is in the file
 * (ReadSample answers MF_E_INVALIDREQUEST until a decoded type is set), files
 * from the network, protected files, IMFMediaSource (a reader on a program's
 * own source stays E_NOTIMPL, shimapi37.c), BeginRead / BeginWrite of its byte
 * streams.  Bound where the system has no such function (before Windows 7).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI
typedef unsigned __int64 Q422; typedef unsigned char U8_422;
#define V422(o, i, T) (*(T)((*(void ***)(o)) + (i)))         /* a method by its place; T: a pointer to a pointer to a function */
#define REL422(o) V422(o, 2, ULONG (WINAPI **)(void *))((void *)(o))
HRESULT WINAPI rex_MFCreateMediaType(void **out); HRESULT WINAPI rex_MFCreateSample(void **out); HRESULT WINAPI rex_MFCreateMemoryBuffer(DWORD max, void **out);                /* shimapi45.c */
HRESULT WINAPI rex_WindowsCreateString(LPCWSTR s, UINT n, void **h); HRESULT WINAPI rex_WindowsDeleteString(void *h); HRESULT WINAPI rex_RoGetActivationFactory(void *name, const GUID *iid, void **out);
HANDLE WINAPI rex_CreateFileW(LPCWSTR f, DWORD acc, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t);
#define E422(x) ((HRESULT)(x))
#define NOTIMPL422 E422(0x80004001L)
#define POINTER422 E422(0x80004003L)
#define OOM422     E422(0x8007000EL)
#define INVALID422 E422(0x80070057L)
#define BADREQ422  E422(0xC00D36B2L)                         /* MF_E_INVALIDREQUEST */
#define BADSTR422  E422(0xC00D36B3L)                         /* MF_E_INVALIDSTREAMNUMBER */
#define BADTYPE422 E422(0xC00D36B4L)                         /* MF_E_INVALIDMEDIATYPE */
#define NOMORE422  E422(0xC00D36B9L)                         /* MF_E_NO_MORE_TYPES */
#define NOSVC422   E422(0xC00D36BAL)                         /* MF_E_UNSUPPORTED_SERVICE */
#define NOFILE422  E422(0xC00D36C4L)                         /* MF_E_UNSUPPORTED_BYTESTREAM_TYPE */
#define SCHEME422  E422(0xC00D36C3L)                         /* MF_E_UNSUPPORTED_SCHEME */
#define NOATTR422  E422(0xC00D36E6L)                         /* MF_E_ATTRIBUTENOTFOUND */
#define NOCODEC422 E422(0xC00D5212L)                         /* MF_E_TOPO_CODEC_NOT_FOUND */
static const GUID I_UNK = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, I_BS = { 0xAD4C1B00, 0x4BF7, 0x422F, { 0x91, 0x75, 0x75, 0x66, 0x93, 0xD9, 0x13, 0x0D } }, I_SR = { 0x70AE66F2, 0xC809, 0x4E4F, { 0x89, 0x15, 0xBD, 0xCB, 0x40, 0x6B, 0x79, 0x93 } },
    I_CB = { 0xDEEC8D99, 0xFA1D, 0x4D82, { 0x84, 0xC2, 0x2C, 0x89, 0x69, 0x94, 0x48, 0x67 } }, I_STREAM = { 0x0C, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, I_RAS = { 0x905A0FE1, 0xBC53, 0x11DF, { 0x8C, 0x49, 0x00, 0x1E, 0x4F, 0xC6, 0x86, 0xDA } },
    I_BUFF = { 0x71AF914D, 0xC10F, 0x484B, { 0xBC, 0x50, 0x14, 0xBC, 0x62, 0x3B, 0x3A, 0x27 } }, I_ASYNC = { 0x00000036, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, I_BYTES = { 0x905A0FEF, 0xBC53, 0x11DF, { 0x8C, 0x49, 0x00, 0x1E, 0x4F, 0xC6, 0x86, 0xDA } };
static const GUID K_MAJOR = { 0x48EBA18E, 0xF8C9, 0x4687, { 0xBF, 0x11, 0x0A, 0x74, 0xC9, 0xF9, 0x6A, 0x8F } }, K_SUB = { 0xF7E34C9A, 0x42E8, 0x4714, { 0xB7, 0x4B, 0xCB, 0x29, 0xD7, 0x2C, 0x35, 0xE5 } }, K_CH = { 0x37E48BF5, 0x645E, 0x4C5B, { 0x89, 0xDE, 0xAD, 0xA9, 0xE2, 0x9B, 0x69, 0x6A } },
    K_RATE = { 0x5FAEEAE7, 0x0290, 0x4C31, { 0x9E, 0x8A, 0xC5, 0x34, 0xF6, 0x8D, 0x9D, 0xBA } }, K_AVG = { 0x1AAB75C8, 0xCFEF, 0x451C, { 0xAB, 0x95, 0xAC, 0x03, 0x4B, 0x8E, 0x17, 0x31 } }, K_ALIGN = { 0x322DE230, 0x9EEB, 0x43BD, { 0xAB, 0x7A, 0xFF, 0x41, 0x22, 0x51, 0x54, 0x1D } },
    K_BITS = { 0xF2DEB57F, 0x40FA, 0x4764, { 0xAA, 0x33, 0xED, 0x4F, 0x2D, 0x1F, 0xF6, 0x69 } }, K_MASK = { 0x55FB5765, 0x644A, 0x4CAF, { 0x84, 0x79, 0x93, 0x89, 0x83, 0xBB, 0x15, 0x88 } }, K_SIZE = { 0x1652C33D, 0xD6B2, 0x4012, { 0xB8, 0x34, 0x72, 0x03, 0x08, 0x49, 0xA3, 0x7D } },
    K_FPS = { 0xC459A2E8, 0x3D2C, 0x4E44, { 0xB1, 0x32, 0xFE, 0xE5, 0x15, 0x6C, 0x7B, 0xB0 } }, K_PAR = { 0xC6376A1E, 0x8D0A, 0x4027, { 0xBE, 0x45, 0x6D, 0x9A, 0x0A, 0xD3, 0x9B, 0xB6 } }, K_LACE = { 0xE2724BB8, 0xE676, 0x4806, { 0xB4, 0xB2, 0xA8, 0xD6, 0xEF, 0xB4, 0x4C, 0xCD } },
    K_STRIDE = { 0x644B4E48, 0x1E02, 0x4516, { 0xB0, 0xEB, 0xC0, 0x1C, 0xA9, 0xD4, 0x9A, 0xC6 } }, K_FIXED = { 0xB8EBEFAF, 0xB718, 0x4E04, { 0xB0, 0xA9, 0x11, 0x67, 0x75, 0xE3, 0x32, 0x1B } }, K_INDEP = { 0xC9173739, 0x5E56, 0x461C, { 0xB7, 0x13, 0x46, 0xFB, 0x99, 0x5C, 0xB9, 0x5F } },
    K_SSIZE = { 0xDAD3AB78, 0x1990, 0x408B, { 0xBC, 0xE2, 0xEB, 0xA6, 0x73, 0xDA, 0xCC, 0x10 } }, K_DUR = { 0x6C990D33, 0xBB8E, 0x477A, { 0x85, 0x98, 0x0D, 0x5D, 0x96, 0xFC, 0xD8, 0x8A } }, K_CHAR = { 0x6D23F5C8, 0xC5D7, 0x4A9B, { 0x99, 0x71, 0x5D, 0x11, 0xF8, 0xBC, 0xA8, 0x80 } },
    K_ASYNC = { 0x1E3DBEAC, 0xBB43, 0x4C35, { 0xB5, 0x07, 0xCD, 0x64, 0x44, 0x64, 0xC9, 0x65 } }, T_BASE = { 0, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } };
#define AUDS422 0x73647561UL
#define VIDS422 0x73646976UL
static int same422(const GUID *a, const GUID *b) { return !memcmp(a, b, sizeof *a); }
static HRESULT last422(void) { DWORD e = GetLastError(); return e ? (HRESULT)(e | 0x80070000UL) : E422(0x80004005L); }

/* ======================================================================== */
/*  IMFByteStream: a file, an IStream, an IRandomAccessStream                 */
/* ======================================================================== */
typedef struct { const void *v; LONG ref; CRITICAL_SECTION cs; HANDLE h; void *is, *ras; Q422 at; int rd, wr; } BS422;
static HRESULT WINAPI bs_QI(BS422 *b, const GUID *iid, void **out) { if (!out) return POINTER422; *out = NULL; if (!same422(iid, &I_UNK) && !same422(iid, &I_BS)) return E422(0x80004002L); InterlockedIncrement(&b->ref); *out = b; return 0; }
static ULONG WINAPI bs_AddRef(BS422 *b) { InterlockedIncrement(&b->ref); return (ULONG)b->ref; }
static void bs_shut(BS422 *b) { if (b->h) CloseHandle(b->h); if (b->is) REL422(b->is); if (b->ras) REL422(b->ras); b->h = NULL; b->is = b->ras = NULL; }
static ULONG WINAPI bs_Release(BS422 *b) { ULONG r = (ULONG)b->ref - 1; if (InterlockedDecrement(&b->ref) == 0) { bs_shut(b); DeleteCriticalSection(&b->cs); HeapFree(GetProcessHeap(), 0, b); return 0; } return r; }
static HRESULT WINAPI bs_Caps(BS422 *b, DWORD *c) { if (!c) return POINTER422; *c = (b->rd ? 1 : 0) | (b->wr ? 2 : 0) | 4 | 0x800; return 0; }
static HRESULT WINAPI bs_Len(BS422 *b, Q422 *n)
{
    DWORD hi = 0, lo;
    if (!n) return POINTER422; *n = 0;
    if (b->h) { SetLastError(0); lo = GetFileSize(b->h, &hi); if (lo == 0xFFFFFFFFUL && GetLastError()) return last422(); *n = (Q422)hi << 32 | lo; return 0; }
    if (b->is) { DWORD st[24]; HRESULT hr; memset(st, 0, sizeof st); hr = V422(b->is, 12, HRESULT (WINAPI **)(void *, void *, DWORD))(b->is, st, 1); if (hr >= 0) memcpy(n, (BYTE *)st + (sizeof(void *) == 8 ? 16 : 8), 8); return hr; }           /* STATSTG: name, type, size  */
    if (b->ras) return V422(b->ras, 6, HRESULT (WINAPI **)(void *, Q422 *))(b->ras, n);
    return BADREQ422;
}
static HRESULT WINAPI bs_SetLen(BS422 *b, Q422 n) { LONG hi = (LONG)(n >> 32); if (!b->wr || !b->h) return NOTIMPL422; SetLastError(0); if ((SetFilePointer(b->h, (LONG)(DWORD)n, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError()) || !SetEndOfFile(b->h)) return last422(); return 0; }
static HRESULT WINAPI bs_Pos(BS422 *b, Q422 *n) { if (!n) return POINTER422; *n = b->at; return 0; }
static HRESULT WINAPI bs_SetPos(BS422 *b, Q422 n) { b->at = n; return 0; }
static HRESULT WINAPI bs_End(BS422 *b, BOOL *e) { Q422 n; HRESULT hr; if (!e) return POINTER422; hr = bs_Len(b, &n); *e = hr >= 0 && b->at >= n; return hr; }
/* an IRandomAccessStream: GetInputStreamAt, ReadAsync into a Buffer of the Windows Runtime, waited for */
static HRESULT ras_read(void *ras, Q422 at, BYTE *p, ULONG n, ULONG *got)
{
    static const WCHAR name[] = L"Windows.Storage.Streams.Buffer"; void *h = NULL, *f = NULL, *b = NULL, *in = NULL, *op = NULL, *ai = NULL, *r = NULL, *by = NULL; BYTE *q = NULL; int st = 0; DWORD len = 0; HRESULT hr;
    *got = 0;
    if ((hr = rex_WindowsCreateString(name, lstrlenW(name), &h)) >= 0) { hr = rex_RoGetActivationFactory(h, &I_BUFF, &f); rex_WindowsDeleteString(h); }
    if (hr >= 0) hr = V422(f, 6, HRESULT (WINAPI **)(void *, DWORD, void **))(f, n, &b);
    if (hr >= 0) hr = V422(ras, 8, HRESULT (WINAPI **)(void *, Q422, void **))(ras, at, &in);
    if (hr >= 0) hr = V422(in, 6, HRESULT (WINAPI **)(void *, void *, DWORD, int, void **))(in, b, n, 0, &op);
    if (hr >= 0) hr = V422(op, 0, HRESULT (WINAPI **)(void *, const GUID *, void **))(op, &I_ASYNC, &ai);
    while (hr >= 0 && (hr = V422(ai, 7, HRESULT (WINAPI **)(void *, int *))(ai, &st)) >= 0 && !st) Sleep(1);
    if (hr >= 0 && st != 1) hr = E422(0x80004005L);
    if (hr >= 0) hr = V422(op, 10, HRESULT (WINAPI **)(void *, void **))(op, &r);
    if (hr >= 0 && r) { hr = V422(r, 7, HRESULT (WINAPI **)(void *, DWORD *))(r, &len); if (hr >= 0) hr = V422(r, 0, HRESULT (WINAPI **)(void *, const GUID *, void **))(r, &I_BYTES, &by); if (hr >= 0) hr = V422(by, 3, HRESULT (WINAPI **)(void *, BYTE **))(by, &q); if (hr >= 0 && q) { if (len > n) len = n; memcpy(p, q, len); *got = len; } }
    if (by) REL422(by); if (r) REL422(r); if (ai) REL422(ai); if (op) REL422(op); if (in) REL422(in); if (b) REL422(b); if (f) REL422(f);
    return hr;
}
static HRESULT WINAPI bs_Read(BS422 *b, BYTE *p, ULONG n, ULONG *got)
{
    HRESULT hr = 0; ULONG g = 0; LONG hi = (LONG)(b->at >> 32);
    if (!p && n) return POINTER422; if (!b->rd) return E422(0x80070005L);
    EnterCriticalSection(&b->cs);
    if (b->h) { SetLastError(0); if ((SetFilePointer(b->h, (LONG)(DWORD)b->at, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError()) || !ReadFile(b->h, p, n, &g, NULL)) hr = last422(); }
    else if (b->is) { LARGE_INTEGER o; o.QuadPart = (LONGLONG)b->at; hr = V422(b->is, 5, HRESULT (WINAPI **)(void *, LARGE_INTEGER, DWORD, void *))(b->is, o, 0, NULL); if (hr >= 0) hr = V422(b->is, 3, HRESULT (WINAPI **)(void *, void *, ULONG, ULONG *))(b->is, p, n, &g); }
    else if (b->ras) hr = ras_read(b->ras, b->at, p, n, &g);
    else hr = BADREQ422;
    if (hr >= 0) { b->at += g; hr = 0; }
    LeaveCriticalSection(&b->cs);
    if (got) *got = g;
    return hr;
}
static HRESULT WINAPI bs_Write(BS422 *b, const BYTE *p, ULONG n, ULONG *got)
{
    HRESULT hr = 0; ULONG g = 0; LONG hi = (LONG)(b->at >> 32);
    if (got) *got = 0; if (!p && n) return POINTER422; if (!b->wr || !b->h) return E422(0x80070005L);
    EnterCriticalSection(&b->cs); SetLastError(0);
    if ((SetFilePointer(b->h, (LONG)(DWORD)b->at, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError()) || !WriteFile(b->h, p, n, &g, NULL)) hr = last422(); else b->at += g;
    LeaveCriticalSection(&b->cs); if (got) *got = g;
    return hr;
}
static HRESULT WINAPI bs_Begin(BS422 *b, void *p, ULONG n, void *cb, void *st) { (void)b; (void)p; (void)n; (void)cb; (void)st; rexsh_trace("IMFByteStream: BeginRead / BeginWrite are not there", NULL, 0, 0); return NOTIMPL422; }
static HRESULT WINAPI bs_EndA(BS422 *b, void *r, ULONG *n) { (void)b; (void)r; if (n) *n = 0; return NOTIMPL422; }
static HRESULT WINAPI bs_Seek(BS422 *b, int from, LONGLONG off, DWORD fl, Q422 *now) { LONGLONG t = (from ? (LONGLONG)b->at : 0) + off; (void)fl; if (t < 0) return INVALID422; b->at = (Q422)t; if (now) *now = b->at; return 0; }
static HRESULT WINAPI bs_Flush(BS422 *b) { return !b->h || !b->wr || FlushFileBuffers(b->h) ? 0 : last422(); }
static HRESULT WINAPI bs_Close(BS422 *b) { EnterCriticalSection(&b->cs); bs_shut(b); LeaveCriticalSection(&b->cs); return 0; }
static const void *const bs_vt[] = { (void *)bs_QI, (void *)bs_AddRef, (void *)bs_Release, (void *)bs_Caps, (void *)bs_Len, (void *)bs_SetLen, (void *)bs_Pos, (void *)bs_SetPos, (void *)bs_End, (void *)bs_Read, (void *)bs_Begin, (void *)bs_EndA, (void *)bs_Write, (void *)bs_Begin, (void *)bs_EndA, (void *)bs_Seek, (void *)bs_Flush, (void *)bs_Close };
static BS422 *bs_new(HANDLE h, void *is, void *ras, int rd, int wr)
{
    BS422 *b = (BS422 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *b); if (!b) return NULL;
    b->v = bs_vt; b->ref = 1; b->h = h; b->is = is; b->ras = ras; b->rd = rd; b->wr = wr; InitializeCriticalSection(&b->cs);
    return b;
}
/* "file:///C:/a%20b.wav", "C:\a b.wav": the path; 0: another scheme */
static int path422(LPCWSTR u, WCHAR *p, int cap)
{
    static const WCHAR F[] = L"file:"; int i, n = 0, url;
    for (i = 0; F[i]; i++) if ((u[i] | 32) != F[i] && u[i] != F[i]) break;
    url = !F[i];
    if (url) { u += i; for (i = 0; u[i] == '/'; i++) ; u += i; if (i == 2) { p[n++] = '\\'; p[n++] = '\\'; } }
    else for (i = 0; u[i] && u[i] != '\\' && u[i] != '/'; i++) if (u[i] == ':' && i > 1) return 0;                    /* http:, ms-appx: */
    for (; *u && n < cap - 1; u++) {
        WCHAR c = *u;
        if (url && c == '/') c = '\\';
        if (url && c == '%' && u[1] && u[2]) { int k, v = 0; for (k = 1; k < 3; k++) { int d = u[k]; v = v * 16 + (d <= '9' ? d - '0' : (d | 32) - 'a' + 10); } c = (WCHAR)v; u += 2; }
        p[n++] = c;
    }
    p[n] = 0;
    return n > 0;
}
static HRESULT file422(LPCWSTR url, int acc, int open, BS422 **out)
{
    static const DWORD D[] = { OPEN_EXISTING, CREATE_NEW, CREATE_ALWAYS, OPEN_ALWAYS, CREATE_ALWAYS }; WCHAR p[MAX_PATH * 2]; HANDLE h;
    *out = NULL; if (!url) return INVALID422; if (open < 0 || open > 4) return INVALID422;
    if (!path422(url, p, MAX_PATH * 2)) return SCHEME422;
    h = rex_CreateFileW(p, (acc & 1 ? GENERIC_READ : 0) | (acc & 2 ? GENERIC_WRITE : 0), acc & 2 ? 0 : FILE_SHARE_READ, NULL, D[open], FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return last422();
    if ((*out = bs_new(h, NULL, NULL, acc & 1, acc & 2)) == NULL) { CloseHandle(h); return OOM422; }
    if (open == 3) bs_Len(*out, &(*out)->at);
    return 0;
}
static FARPROC host422(const char *dll, const char *fn) { HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL"); FARPROC f = m ? GetProcAddress(m, fn) : NULL; MEMORY_BASIC_INFORMATION mi; if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) f = NULL; return f; }
REXAPI HRESULT WINAPI rex_MFCreateFile(int acc, int open, int fl, LPCWSTR url, void **out)
{
    typedef HRESULT (WINAPI *P)(int, int, int, LPCWSTR, void **); P h = (P)host422("MFPLAT.DLL", "MFCreateFile");
    if (h) return h(acc, open, fl, url, out);
    if (!out) return POINTER422;
    return file422(url, acc, open, (BS422 **)out);
}
static HRESULT on_stream(void *u, int ex, void **out)
{
    void *s = NULL; BS422 *b; int ras = 0;
    if (!u || !out) return POINTER422; *out = NULL;
    if (ex && V422(u, 0, HRESULT (WINAPI **)(void *, const GUID *, void **))(u, &I_RAS, &s) >= 0 && s) ras = 1;
    else if (V422(u, 0, HRESULT (WINAPI **)(void *, const GUID *, void **))(u, &I_STREAM, &s) < 0 || !s) return E422(0x80004002L);
    if ((b = bs_new(NULL, ras ? NULL : s, ras ? s : NULL, 1, 0)) == NULL) { REL422(s); return OOM422; }
    *out = b;
    return 0;
}
REXAPI HRESULT WINAPI rex_MFCreateMFByteStreamOnStream(void *s, void **out) { typedef HRESULT (WINAPI *P)(void *, void **); P h = (P)host422("MFPLAT.DLL", "MFCreateMFByteStreamOnStream"); return h ? h(s, out) : on_stream(s, 0, out); }
REXAPI HRESULT WINAPI rex_MFCreateMFByteStreamOnStreamEx(void *s, void **out) { typedef HRESULT (WINAPI *P)(void *, void **); P h = (P)host422("MFPLAT.DLL", "MFCreateMFByteStreamOnStreamEx"); return h ? h(s, out) : on_stream(s, 1, out); }

/* ======================================================================== */
/*  REXMEDIA.DLL's parser (Wine's names, src/media/rxback.c)                  */
/* ======================================================================== */
/* a format as numbers, in the order of Wine's struct wg_format: [0] what (1 PCM,
 * 2 MPEG-1 sound, 3 AAC, 4 WMA, 5 pictures, then coded pictures); sound: [1] kind of
 * number, [2] channels, [3] mask, [4] rate, [5] bits per second, [6] depth, [7] align,
 * [8] version, [9] layer; pictures: [1] kind, [2] width, [3] height, [4] / [5] pictures
 * per second, [6] - [9] what is cut off */
typedef struct { DWORD f[40]; } WG422;
typedef struct { Q422 pts, dur; DWORD size, stream; U8_422 gap, preroll, delta, has_pts, has_dur, pad[3]; } WGB422;
typedef int (__cdecl *RD422)(void *ctx, LONGLONG at, void *buf, int n);
static struct {
    Q422 (__cdecl *create)(U8_422); void (__cdecl *destroy)(Q422); HRESULT (__cdecl *connect)(Q422, Q422, const WCHAR *); void (__cdecl *disconnect)(Q422); DWORD (__cdecl *count)(Q422); Q422 (__cdecl *stream)(Q422, DWORD);
    void (__cdecl *current)(Q422, WG422 *); void (__cdecl *codec)(Q422, WG422 *); void (__cdecl *enable)(Q422, const WG422 *); void (__cdecl *disable)(Q422); U8_422 (__cdecl *get)(Q422, Q422, WGB422 *); U8_422 (__cdecl *copy)(Q422, void *, DWORD, DWORD); void (__cdecl *release)(Q422);
    Q422 (__cdecl *duration)(Q422); void (__cdecl *seek)(Q422, double, Q422, Q422, DWORD, DWORD); void (__cdecl *reader)(Q422, RD422, void *);
} M;
static int media422(void)
{
    static const char *const N[] = { "wg_parser_create", "wg_parser_destroy", "wg_parser_connect", "wg_parser_disconnect", "wg_parser_get_stream_count", "wg_parser_get_stream", "wg_parser_stream_get_current_format", "wg_parser_stream_get_codec_format", "wg_parser_stream_enable", "wg_parser_stream_disable",
        "wg_parser_stream_get_buffer", "wg_parser_stream_copy_buffer", "wg_parser_stream_release_buffer", "wg_parser_stream_get_duration", "wg_parser_stream_seek", "rx_parser_set_reader" };
    typedef HMODULE (WINAPI *P)(LPCSTR, HANDLE, DWORD); static LONG st; HMODULE c, m; P f; FARPROC p[16]; int i;
    if (st) return st > 0;
#ifndef _WIN64
    c = GetModuleHandleA("REXCORE.DLL"); f = c ? (P)GetProcAddress(c, "LoadLibraryExA") : NULL; m = f ? f("REXMEDIA.DLL", NULL, 0) : LoadLibraryA("REXMEDIA.DLL");
    if (!m) { rexsh_trace("Media Foundation: REXMEDIA.DLL is not there", NULL, GetLastError(), 0); st = -1; return 0; }
    for (i = 0; i < 16; i++) if ((p[i] = GetProcAddress(m, N[i])) == NULL) { rexsh_trace("Media Foundation: REXMEDIA.DLL lacks", N[i], 0, 0); st = -1; return 0; }
    memcpy(&M, p, sizeof p); st = 1;
    return 1;
#else
    (void)c; (void)m; (void)f; (void)p; (void)i; (void)N; st = -1;
    return 0;
#endif
}

/* ======================================================================== */
/*  IMFSourceReader                                                           */
/* ======================================================================== */
typedef struct { Q422 s; WG422 have, codec, want; int sound, on, set, over; } ST422;        /* have: decoded, as the file has it; want: what is given out; set: a decoded type has been chosen */
typedef struct { int what, n; DWORD fl; } RQ422;                                         /* 0 a sample of stream n, 1 flush */
typedef struct { const void *v; LONG ref; CRITICAL_SECTION cs, qs; void *bs; Q422 p, size, dur; int n; ST422 *s; void *cb; HANDLE ev, th; DWORD tid; RQ422 q[64]; int qn; volatile int quit; } SR422;
static int __cdecl sr_feed(void *ctx, LONGLONG at, void *buf, int n)
{
    SR422 *r = (SR422 *)ctx; ULONG got = 0, k; HRESULT hr;
    if ((hr = V422(r->bs, 7, HRESULT (WINAPI **)(void *, Q422))(r->bs, (Q422)at)) < 0) return -1;
    while (n > 0) { k = 0; if ((hr = V422(r->bs, 9, HRESULT (WINAPI **)(void *, BYTE *, ULONG, ULONG *))(r->bs, (BYTE *)buf + got, (ULONG)n, &k)) < 0) return got ? (int)got : -1; if (!k) break; got += k; n -= (int)k; }
    return (int)got;
}
static HRESULT WINAPI sr_QI(SR422 *r, const GUID *iid, void **out) { if (!out) return POINTER422; *out = NULL; if (!same422(iid, &I_UNK) && !same422(iid, &I_SR)) return E422(0x80004002L); InterlockedIncrement(&r->ref); *out = r; return 0; }
static ULONG WINAPI sr_AddRef(SR422 *r) { InterlockedIncrement(&r->ref); return (ULONG)r->ref; }
static void sr_free(SR422 *r)
{
    if (r->p) { M.disconnect(r->p); M.destroy(r->p); }
    if (r->bs) REL422(r->bs); if (r->cb) REL422(r->cb); if (r->ev) CloseHandle(r->ev); if (r->th) CloseHandle(r->th);
    if (r->s) HeapFree(GetProcessHeap(), 0, r->s); DeleteCriticalSection(&r->cs); DeleteCriticalSection(&r->qs); HeapFree(GetProcessHeap(), 0, r);
}
static ULONG WINAPI sr_Release(SR422 *r)
{
    ULONG k = (ULONG)r->ref - 1;
    if (InterlockedDecrement(&r->ref)) return k;
    if (r->th) { if (GetCurrentThreadId() == r->tid) { r->quit = 2; return 0; } r->quit = 1; SetEvent(r->ev); WaitForSingleObject(r->th, INFINITE); }       /* (let go of in the callback: the thread ends by itself and takes the rest away) */
    sr_free(r);
    return 0;
}
static int pick422(SR422 *r, DWORD i)                         /* the number of the stream; -1 */
{
    int k; if (i == 0xFFFFFFFDUL || i == 0xFFFFFFFCUL) { for (k = 0; k < r->n; k++) if (r->s[k].sound == (i == 0xFFFFFFFDUL)) return k; return -1; }
    return i < (DWORD)r->n ? (int)i : -1;
}
static HRESULT WINAPI sr_GetSel(SR422 *r, DWORD i, BOOL *on) { int k = pick422(r, i); if (!on) return POINTER422; if (k < 0) return BADSTR422; *on = r->s[k].on; return 0; }
static HRESULT WINAPI sr_SetSel(SR422 *r, DWORD i, BOOL on)
{
    int k, all = i == 0xFFFFFFFEUL, one = pick422(r, i); if (!all && one < 0) return BADSTR422;
    EnterCriticalSection(&r->cs);
    for (k = 0; k < r->n; k++) if (all || k == one) { ST422 *s = r->s + k; if (s->on == (on != 0)) continue; s->on = on != 0; s->over = 0; if (on) M.enable(s->s, &s->want); else M.disable(s->s); }
    LeaveCriticalSection(&r->cs);
    return 0;
}
static const struct { DWORD d3d; int wg, bpp, planar; } VF422[] = { { 22, 2, 32, 0 }, { 21, 1, 32, 0 }, { 20, 3, 24, 0 }, { 24, 4, 16, 0 }, { 23, 5, 16, 0 }, { 0x3231564EUL, 9, 12, 1 }, { 0x30323449UL, 8, 12, 1 }, { 0x56555949UL, 8, 12, 1 }, { 0x32315659UL, 13, 12, 1 }, { 0x32595559UL, 12, 16, 0 }, { 0x59565955UL, 11, 16, 0 }, { 0x56555941UL, 7, 32, 0 } };       /* RGB32, ARGB32, RGB24, RGB555, RGB565, NV12, I420, IYUV, YV12, YUY2, UYVY, AYUV */
static int bits422(DWORD k) { return k == 1 ? 8 : k == 2 ? 16 : k == 3 ? 24 : k == 6 ? 64 : 32; }
#define U32(k, x) V422(t, 21, HRESULT (WINAPI **)(void *, const GUID *, UINT))(t, &(k), (UINT)(x))
#define U64(k, h, l) V422(t, 22, HRESULT (WINAPI **)(void *, const GUID *, Q422))(t, &(k), (Q422)(DWORD)(h) << 32 | (DWORD)(l))
static HRESULT type422(const WG422 *w, DWORD sub, void **out)           /* sub 0: by the format */
{
    void *t = NULL; GUID g = T_BASE; HRESULT hr; DWORD i, al; if (!out) return POINTER422; *out = NULL;
    if ((hr = rex_MFCreateMediaType(&t)) < 0) return hr;
    g.Data1 = w->f[0] < 5 && w->f[0] ? AUDS422 : VIDS422; V422(t, 24, HRESULT (WINAPI **)(void *, const GUID *, const GUID *))(t, &K_MAJOR, &g);
    if (w->f[0] == 1) {
        if (!sub) sub = w->f[1] >= 5 ? 3 : 1;                /* WAVE_FORMAT_IEEE_FLOAT, _PCM */
        al = w->f[2] * bits422(w->f[1]) / 8; U32(K_CH, w->f[2]); U32(K_RATE, w->f[4]); U32(K_BITS, bits422(w->f[1])); U32(K_ALIGN, al); U32(K_AVG, al * w->f[4]); U32(K_INDEP, 1); if (w->f[2] > 2 && w->f[3]) U32(K_MASK, w->f[3]);
    } else if (w->f[0] < 5 && w->f[0]) {                     /* as it is in the file: only to be looked at */
        if (!sub) sub = w->f[0] == 2 ? (w->f[9] == 3 ? 0x55 : 0x50) : w->f[0] == 3 ? 0x1610 : w->f[8] == 1 ? 0x160 : w->f[8] == 3 ? 0x162 : w->f[8] == 4 ? 0x163 : 0x161;
        if (w->f[2]) U32(K_CH, w->f[2]); if (w->f[4]) U32(K_RATE, w->f[4]); if (w->f[5]) U32(K_AVG, w->f[5] / 8);
    } else {
        static const DWORD C[] = { 0, 0x64697663UL /* cvid */, 0x34363248UL /* H264 */, 0x33564D57UL /* WMV3 */, 0x30355649UL /* IV50 */, 0x3167706DUL /* mpg1 */ }; LONG h = (LONG)w->f[3]; if (h < 0) h = -h;
        if (w->f[0] == 5) for (i = 0; i < sizeof VF422 / sizeof *VF422; i++) if (VF422[i].wg == (int)w->f[1] && (!sub || VF422[i].d3d == sub)) { sub = VF422[i].d3d; U32(K_STRIDE, VF422[i].planar ? w->f[2] : ((w->f[2] * VF422[i].bpp / 8 + 3) & ~3UL)); U32(K_SSIZE, VF422[i].planar ? w->f[2] * h * 3 / 2 : ((w->f[2] * VF422[i].bpp / 8 + 3) & ~3UL) * h); U32(K_FIXED, 1); U32(K_INDEP, 1); break; }
        if (!sub && w->f[0] - 5 < 6) sub = C[w->f[0] - 5];
        U64(K_SIZE, w->f[2], h); if (w->f[4] && w->f[5]) U64(K_FPS, w->f[4], w->f[5]); U64(K_PAR, 1, 1); U32(K_LACE, 2);           /* progressive */
    }
    g.Data1 = sub; V422(t, 24, HRESULT (WINAPI **)(void *, const GUID *, const GUID *))(t, &K_SUB, &g);
    *out = t;
    return 0;
}
static HRESULT WINAPI sr_Native(SR422 *r, DWORD i, DWORD k, void **out) { int n = pick422(r, i); if (!out) return POINTER422; *out = NULL; if (n < 0) return BADSTR422; if (k && k != 0xFFFFFFFFUL) return NOMORE422; return type422(&r->s[n].codec, 0, out); }
static HRESULT WINAPI sr_Current(SR422 *r, DWORD i, void **out) { int n = pick422(r, i); if (!out) return POINTER422; *out = NULL; if (n < 0) return BADSTR422; return type422(r->s[n].set ? &r->s[n].want : &r->s[n].codec, r->s[n].set > 1 ? (DWORD)r->s[n].set : 0, out); }
static HRESULT WINAPI sr_SetType(SR422 *r, DWORD i, DWORD *res, void *t)
{
    int n = pick422(r, i), k; ST422 *s; GUID mj, sb; WG422 w; UINT x; Q422 q; (void)res;
    if (!t) return POINTER422; if (n < 0) return BADSTR422; s = r->s + n;
    if (V422(t, 10, HRESULT (WINAPI **)(void *, const GUID *, GUID *))(t, &K_MAJOR, &mj) < 0 || V422(t, 10, HRESULT (WINAPI **)(void *, const GUID *, GUID *))(t, &K_SUB, &sb) < 0 || memcmp(&mj.Data2, &T_BASE.Data2, 12) || mj.Data1 != (s->sound ? AUDS422 : VIDS422) || memcmp(&sb.Data2, &T_BASE.Data2, 12)) return BADTYPE422;
    if (!s->have.f[0]) return NOCODEC422;                    /* nobody here decodes it */
    w = s->have;
    if (s->sound) {
        if (sb.Data1 != 1 && sb.Data1 != 3) { rexsh_trace("source reader: a stream is not given out undecoded; wave format", NULL, sb.Data1, 0); return BADTYPE422; }
        if (V422(t, 7, HRESULT (WINAPI **)(void *, const GUID *, UINT *))(t, &K_BITS, &x) < 0) x = sb.Data1 == 3 ? 32 : s->have.f[1] < 5 && s->codec.f[0] == 1 ? bits422(s->have.f[1]) : 16;
        w.f[1] = sb.Data1 == 3 ? (x == 32 ? 5 : x == 64 ? 6 : 0) : x == 8 ? 1 : x == 16 ? 2 : x == 24 ? 3 : x == 32 ? 4 : 0; if (!w.f[1]) return BADTYPE422;
        if (V422(t, 7, HRESULT (WINAPI **)(void *, const GUID *, UINT *))(t, &K_CH, &x) >= 0 && x) { if (x > 8) return BADTYPE422; if (x != w.f[2]) { w.f[2] = x; w.f[3] = x == 1 ? 4 : x == 2 ? 3 : 0; } }
        if (V422(t, 7, HRESULT (WINAPI **)(void *, const GUID *, UINT *))(t, &K_RATE, &x) >= 0 && x) w.f[4] = x;
        k = 1;
    } else {
        for (k = 0; k < (int)(sizeof VF422 / sizeof *VF422) && VF422[k].d3d != sb.Data1; k++) ; if (k == sizeof VF422 / sizeof *VF422) return BADTYPE422;
        w.f[1] = (DWORD)VF422[k].wg; if ((LONG)w.f[3] < 0) w.f[3] = 0 - w.f[3]; k = (int)sb.Data1;
        if (V422(t, 8, HRESULT (WINAPI **)(void *, const GUID *, Q422 *))(t, &K_SIZE, &q) >= 0 && q && ((DWORD)(q >> 32) != w.f[2] || (DWORD)q != w.f[3])) { w.f[2] = (DWORD)(q >> 32); w.f[3] = (DWORD)q; }
    }
    EnterCriticalSection(&r->cs); s->want = w; s->set = k; if (s->on) M.enable(s->s, &s->want); LeaveCriticalSection(&r->cs);
    return 0;
}
static HRESULT WINAPI sr_Seek(SR422 *r, const GUID *fmt, const BYTE *pv)
{
    static const GUID z; Q422 at; int k; WORD vt; if (!pv) return POINTER422; if (fmt && !same422(fmt, &z)) return E422(0xC00D36B8L);              /* MF_E_UNSUPPORTED_TIME_FORMAT */
    vt = *(const WORD *)pv; memcpy(&at, pv + 8, 8); if (vt != 20 /* VT_I8 */ && vt != 21) return INVALID422;
    EnterCriticalSection(&r->cs); M.seek(r->s[0].s, 1.0, at, 0, 1, 0); for (k = 0; k < r->n; k++) r->s[k].over = 0; LeaveCriticalSection(&r->cs);
    return 0;
}
static HRESULT sample422(SR422 *r, DWORD i, DWORD *act, DWORD *fl, LONGLONG *ts, void **out)
{
    WGB422 b; void *sm = NULL, *mb = NULL; BYTE *d; int n = i == 0xFFFFFFFEUL ? -2 : pick422(r, i), k; HRESULT hr = 0; Q422 w = 0;
    *act = 0; *fl = 0; *ts = 0; *out = NULL; if (n == -1) return BADSTR422;
    if (n >= 0 && !r->s[n].on) return BADREQ422;
    EnterCriticalSection(&r->cs);
    for (k = 0; k < r->n; k++) if (r->s[k].on && (n < 0 || k == n) && !r->s[k].set) hr = BADREQ422;            /* still the file's own kind */
    memset(&b, 0, sizeof b); if (n >= 0) { w = r->s[n].s; *act = (DWORD)n; }
    if (hr < 0) { rexsh_trace("source reader: ReadSample before SetCurrentMediaType with a decoded type", NULL, 0, 0); goto out; }
    if (n < 0) for (k = 0; k < r->n && !r->s[k].on; k++) ;
    if (n < 0 && k == r->n) { hr = BADREQ422; goto out; }
    if (!M.get(r->p, w, &b)) { *fl = 2; for (k = 0; k < r->n; k++) if (n < 0 || k == n) r->s[k].over = 1; goto out; }      /* MF_SOURCE_READERF_ENDOFSTREAM */
    if (b.stream >= (DWORD)r->n) { hr = E422(0x8000FFFFL); goto out; } *act = b.stream; w = r->s[b.stream].s;
    if ((hr = rex_MFCreateSample(&sm)) >= 0 && (hr = rex_MFCreateMemoryBuffer(b.size, &mb)) >= 0 && (hr = V422(mb, 3, HRESULT (WINAPI **)(void *, BYTE **, DWORD *, DWORD *))(mb, &d, NULL, NULL)) >= 0) {
        if (!M.copy(w, d, 0, b.size)) hr = E422(0x80004005L);
        V422(mb, 4, HRESULT (WINAPI **)(void *))(mb); V422(mb, 6, HRESULT (WINAPI **)(void *, DWORD))(mb, b.size); if (hr >= 0) hr = V422(sm, 42, HRESULT (WINAPI **)(void *, void *))(sm, mb);
        if (b.has_pts) { V422(sm, 36, HRESULT (WINAPI **)(void *, LONGLONG))(sm, (LONGLONG)b.pts); *ts = (LONGLONG)b.pts; } if (b.has_dur) V422(sm, 38, HRESULT (WINAPI **)(void *, LONGLONG))(sm, (LONGLONG)b.dur);
    }
    M.release(w); if (mb) REL422(mb); if (hr < 0) { if (sm) REL422(sm); *fl = 1; } else *out = sm;
out:
    LeaveCriticalSection(&r->cs);
    return hr;
}
static DWORD WINAPI sr_thread(LPVOID p)                      /* with a callback: one after the other; what waits in the queue holds a reference each */
{
    SR422 *r = (SR422 *)p; RQ422 q; DWORD act, fl; LONGLONG ts; void *s; HRESULT hr; int have;
    while (!r->quit) {
        EnterCriticalSection(&r->qs); have = r->qn > 0; if (have) { q = r->q[0]; r->qn--; memmove(r->q, r->q + 1, r->qn * sizeof q); } LeaveCriticalSection(&r->qs);
        if (!have) { WaitForSingleObject(r->ev, INFINITE); continue; }
        if (q.what) V422(r->cb, 4, HRESULT (WINAPI **)(void *, DWORD))(r->cb, (DWORD)q.n);                       /* OnFlush */
        else { hr = sample422(r, (DWORD)q.n, &act, &fl, &ts, &s); V422(r->cb, 3, HRESULT (WINAPI **)(void *, HRESULT, DWORD, DWORD, LONGLONG, void *))(r->cb, hr, act, fl, ts, s); if (s) REL422(s); }
        sr_Release(r);
    }
    if (r->quit == 2) sr_free(r);
    return 0;
}
static HRESULT ask422(SR422 *r, int what, DWORD n)
{
    HRESULT hr = 0;
    EnterCriticalSection(&r->qs);
    if (r->qn == 64) hr = E422(0xC00D36B5L);                 /* MF_E_NOTACCEPTING */
    else { r->q[r->qn].what = what; r->q[r->qn].n = (int)n; r->qn++; InterlockedIncrement(&r->ref); }
    LeaveCriticalSection(&r->qs); SetEvent(r->ev);
    return hr;
}
static HRESULT WINAPI sr_ReadSample(SR422 *r, DWORD i, DWORD ctl, DWORD *act, DWORD *fl, LONGLONG *ts, void **out)
{
    DWORD a, f; LONGLONG t; void *s; HRESULT hr; (void)ctl;
    if (r->cb) { if (act || fl || ts || out) return INVALID422; if (i != 0xFFFFFFFEUL && pick422(r, i) < 0) return BADSTR422; return ask422(r, 0, i); }
    if (!fl) return POINTER422;
    hr = sample422(r, i, &a, &f, &t, &s); *fl = f; if (act) *act = a; if (ts) *ts = t; if (out) *out = s; else if (s) REL422(s);
    return hr;
}
static HRESULT WINAPI sr_Flush(SR422 *r, DWORD i) { if (i != 0xFFFFFFFEUL && pick422(r, i) < 0) return BADSTR422; if (!r->cb) return 0; EnterCriticalSection(&r->qs); for (; r->qn; r->qn--) InterlockedDecrement(&r->ref); LeaveCriticalSection(&r->qs); return ask422(r, 1, i); }
static HRESULT WINAPI sr_Service(SR422 *r, DWORD i, const GUID *svc, const GUID *iid, void **out) { (void)r; (void)i; (void)svc; (void)iid; if (out) *out = NULL; return NOSVC422; }
static HRESULT WINAPI sr_Attr(SR422 *r, DWORD i, const GUID *k, BYTE *pv)
{
    if (!k || !pv) return POINTER422; memset(pv, 0, 16);
    if (i != 0xFFFFFFFFUL) return pick422(r, i) < 0 ? BADSTR422 : NOATTR422;
    if (same422(k, &K_DUR) && r->dur) { *(WORD *)pv = 21 /* VT_UI8 */; memcpy(pv + 8, &r->dur, 8); return 0; }
    if (same422(k, &K_CHAR)) { *(WORD *)pv = 19 /* VT_UI4 */; *(DWORD *)(pv + 8) = 2 | 4; return 0; }                     /* it can seek and wait */
    return NOATTR422;
}
static const void *const sr_vt[] = { (void *)sr_QI, (void *)sr_AddRef, (void *)sr_Release, (void *)sr_GetSel, (void *)sr_SetSel, (void *)sr_Native, (void *)sr_Current, (void *)sr_SetType, (void *)sr_Seek, (void *)sr_ReadSample, (void *)sr_Flush, (void *)sr_Service, (void *)sr_Attr };
static HRESULT reader422(void *bs, void *attr, void **out)   /* takes a reference of bs over */
{
    SR422 *r; HRESULT hr; int i; Q422 d;
    if (!media422()) { REL422(bs); return NOTIMPL422; }
    if ((r = (SR422 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r)) == NULL) { REL422(bs); return OOM422; }
    r->v = sr_vt; r->ref = 1; r->bs = bs; InitializeCriticalSection(&r->cs); InitializeCriticalSection(&r->qs);
    if ((hr = V422(bs, 4, HRESULT (WINAPI **)(void *, Q422 *))(bs, &r->size)) < 0) goto bad;
    if ((r->p = M.create(0)) == 0) { hr = OOM422; goto bad; }
    M.reader(r->p, sr_feed, r);
    if ((hr = M.connect(r->p, r->size, NULL)) < 0) { if (hr == E422(0x80004005L)) hr = NOFILE422; goto bad; }
    r->n = (int)M.count(r->p); if ((r->s = (ST422 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (r->n + 1) * sizeof *r->s)) == NULL) { hr = OOM422; goto bad; }
    for (i = 0; i < r->n; i++) {
        ST422 *s = r->s + i; s->s = M.stream(r->p, (DWORD)i); M.current(s->s, &s->have); M.codec(s->s, &s->codec); s->want = s->have; s->sound = s->codec.f[0] ? s->codec.f[0] < 5 : s->have.f[0] == 1;
        if (s->codec.f[0] == 1 || s->codec.f[0] == 5) s->set = 1;                       /* nothing to decode: can be read at once */
        d = M.duration(s->s); if (d != ~(Q422)0 && d > r->dur) r->dur = d;
        s->on = 1; M.enable(s->s, &s->want);
    }
    if (attr && V422(attr, 17, HRESULT (WINAPI **)(void *, const GUID *, const GUID *, void **))(attr, &K_ASYNC, &I_CB, &r->cb) >= 0 && r->cb) {
        if ((r->ev = CreateEventA(NULL, FALSE, FALSE, NULL)) == NULL || (r->th = CreateThread(NULL, 0x20000, sr_thread, r, 0, &r->tid)) == NULL) { hr = OOM422; goto bad; }
    }
    *out = r;
    return 0;
bad:
    rexsh_trace("source reader: the file is not read", NULL, (DWORD)hr, (DWORD)r->size); sr_free(r);
    return hr;
}
REXAPI HRESULT WINAPI rex_MFCreateSourceReaderFromByteStream(void *bs, void *attr, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, void *, void **); P h = (P)host422("MFREADWRITE.DLL", "MFCreateSourceReaderFromByteStream");
    if (h) return h(bs, attr, out);
    if (!bs || !out) return POINTER422; *out = NULL;
    V422(bs, 1, ULONG (WINAPI **)(void *))(bs);
    return reader422(bs, attr, out);
}
REXAPI HRESULT WINAPI rex_MFCreateSourceReaderFromURL(LPCWSTR url, void *attr, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, void *, void **); P h = (P)host422("MFREADWRITE.DLL", "MFCreateSourceReaderFromURL"); BS422 *b; HRESULT hr;
    if (h) return h(url, attr, out);
    if (!url || !out) return POINTER422; *out = NULL;
    if ((hr = file422(url, 1, 0, &b)) < 0) { if (hr == E422(0x80070002L) || hr == E422(0x80070003L)) rexsh_trace("source reader: no such file", NULL, (DWORD)hr, 0); return hr; }
    return reader422(b, attr, out);
}
