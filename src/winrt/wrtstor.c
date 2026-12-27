/*
 * wrtstor.c - RetroExtender's Windows Runtime: folders, files, streams, buffers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * StorageFolder, StorageFile, FileIO, PathIO, the streams on a file or in
 * memory, Buffer, DataReader, DataWriter, CryptographicBuffer.  All calls go
 * to the file functions of REXSHIM, which keep long names on every drive.
 * An operation is over when the call returns: the handler a program sets for
 * its end is called at once.
 */
#include "wrt.h"
#include "../common/rexlegacy.h"
#define OUTP(x) if (!out) return E_POINTER; *out = (x); return S_OK
#define WSS "Windows.Storage.Streams."
#define HR_LAST() (HRESULT)(GetLastError() ? GetLastError() | 0x80070000UL : E_FAIL)
#define HR_EXISTS ((HRESULT)0x800700B7L)
#define HR_CLOSED ((HRESULT)0x80000013L)                     /* RO_E_CLOSED */
static void put_b(WO *o, const char *k, int v) { BYTE b = (BYTE)(v != 0); wrt_put(o, k, 'b', &b, 1); }

typedef HANDLE (WINAPI *P_CF)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); typedef DWORD (WINAPI *P_GA)(LPCWSTR); typedef BOOL (WINAPI *P_CD)(LPCWSTR, LPSECURITY_ATTRIBUTES); typedef BOOL (WINAPI *P_D)(LPCWSTR); typedef BOOL (WINAPI *P_MF)(LPCWSTR, LPCWSTR, DWORD);
typedef HANDLE (WINAPI *P_FF)(LPCWSTR, WIN32_FIND_DATAW *); typedef BOOL (WINAPI *P_FN)(HANDLE, WIN32_FIND_DATAW *); typedef BOOL (WINAPI *P_CP)(LPCWSTR, LPCWSTR, BOOL);
static struct { P_CF create; P_GA attr; P_CD mkdir; P_D rmdir, del; P_MF move; P_FF first; P_FN next; P_CP copy; } F;
static FARPROC either(const char *n) { FARPROC p = GetProcAddress(GetModuleHandleA("REXSHIM.DLL"), n); return p ? p : GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), n); }
static void files(void)
{
    if (F.copy) return;
    F.create = (P_CF)either("CreateFileW"); F.attr = (P_GA)either("GetFileAttributesW"); F.mkdir = (P_CD)either("CreateDirectoryW"); F.rmdir = (P_D)either("RemoveDirectoryW"); F.del = (P_D)either("DeleteFileW"); F.move = (P_MF)either("MoveFileExW"); F.first = (P_FF)either("FindFirstFileW"); F.next = (P_FN)either("FindNextFileW"); F.copy = (P_CP)either("CopyFileW");
}

HANDLE wrt_open(const char *path) { WCHAR w[MAX_PATH]; files(); if (!MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH)) return INVALID_HANDLE_VALUE; return F.create(w, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); }

/* ---- buffers --------------------------------------------------------------------------- */
typedef struct { DWORD cap, len; BYTE *b; } BFR;
static void bfin(WO *o) { BFR *b = (BFR *)o->d; if (b) { wrt_free(b->b); wrt_free(b); } }
static WO *buf_new(const void *p, DWORD len, DWORD cap)
{
    WO *o = wo_new(WSS "Buffer"); BFR *b;
    if (!o) return NULL;
    if ((b = (BFR *)wrt_alloc(sizeof *b)) == NULL || (b->b = (BYTE *)wrt_alloc(cap)) == NULL) { wrt_free(b); wo_rel(o); return NULL; }
    b->cap = cap; b->len = len; if (p) memcpy(b->b, p, len);
    o->d = b; o->fin = bfin;
    return o;
}
static const GUID I_BYTES = { 0x905A0FEF, 0xBC53, 0x11DF, { 0x8C, 0x49, 0x00, 0x1E, 0x4F, 0xC6, 0x86, 0xDA } };
static BYTE *buf_of(void *u, DWORD *len, DWORD *cap)         /* any object that is an IBuffer */
{
    WO *o = wo_of(u); void *p = NULL; BYTE *b = NULL;
    *len = *cap = 0; if (!u) return NULL;
    if (o && o->fin == bfin) { BFR *q = (BFR *)o->d; *len = q->len; *cap = q->cap; return q->b; }
    if (FAILED(((HRESULT (WINAPI *)(void *, DWORD *))VT(u)[6])(u, cap)) || FAILED(((HRESULT (WINAPI *)(void *, DWORD *))VT(u)[7])(u, len)) || FAILED(QI(u, &I_BYTES, &p)) || !p) return NULL;
    ((HRESULT (WINAPI *)(void *, BYTE **))VT(p)[3])(p, &b); RELEASE(p);
    return b;
}
static void buf_len(void *u, DWORD n) { ((HRESULT (WINAPI *)(void *, DWORD))VT(u)[8])(u, n); }
#define BF ((BFR *)t->o->d)
static HRESULT WINAPI bu_cap(WF *t, DWORD *out) { OUTP(BF->cap); }
static HRESULT WINAPI bu_len(WF *t, DWORD *out) { OUTP(BF->len); }
static HRESULT WINAPI bu_set(WF *t, DWORD n) { if (n > BF->cap) return WE_BOUNDS; BF->len = n; return S_OK; }
static HRESULT WINAPI bu_make(WF *t, DWORD n, void **out) { (void)t; if (!out) return E_POINTER; *out = NULL; return wo_out(buf_new(NULL, 0, n), out); }
static HRESULT WINAPI bx_bytes(XF *t, BYTE **out) { OUTP(BF->b); }
static void *const V_BX[] = { (void *)xi_qi, (void *)xi_add, (void *)xi_rel, (void *)bx_bytes };
static const WM M_BU[] = { { "get_Capacity", (void *)bu_cap }, { "get_Length", (void *)bu_len }, { "put_Length", (void *)bu_set }, { NULL, NULL } };
static const WM M_BUF[] = { { "Create", (void *)bu_make }, { NULL, NULL } };

/* ---- streams --------------------------------------------------------------------------------- */
typedef struct { LONG ref; HANDLE h; BYTE *b; DWORD n, cap; CRITICAL_SECTION cs; } SRC;      /* a file, or a piece of memory; clones share it */
typedef struct { SRC *s; ULONGLONG at; int rd, wr; } STR;
static void src_rel(SRC *s) { if (s && rexl_add(&s->ref, -1) == 0) { if (s->h) CloseHandle(s->h); wrt_free(s->b); DeleteCriticalSection(&s->cs); wrt_free(s); } }
static void sfin(WO *o) { STR *s = (STR *)o->d; if (s) { src_rel(s->s); wrt_free(s); } }
static WO *str_new(const char *cls, SRC *src, ULONGLONG at, int rd, int wr)              /* takes a reference of src over */
{
    WO *o = wo_new(cls); STR *s = (STR *)wrt_alloc(sizeof *s);
    if (!o || !s) { src_rel(src); return NULL; }
    s->s = src; s->at = at; s->rd = rd; s->wr = wr; if (o->fin) o->fin(o); o->d = s; o->fin = sfin;
    return o;
}
static SRC *src_new(HANDLE h) { SRC *s = (SRC *)wrt_alloc(sizeof *s); if (s) { s->ref = 1; s->h = h; InitializeCriticalSection(&s->cs); } else if (h) CloseHandle(h); return s; }
static HRESULT ms_init(WO *o) { STR *s = (STR *)wrt_alloc(sizeof *s); SRC *r = src_new(NULL); if (!s || !r) return E_OUTOFMEMORY; s->s = r; s->rd = s->wr = 1; o->d = s; o->fin = sfin; return S_OK; }
static HRESULT src_read(SRC *s, ULONGLONG at, void *p, DWORD n, DWORD *got)
{
    HRESULT hr = S_OK; LONG hi = (LONG)(at >> 32);
    *got = 0; EnterCriticalSection(&s->cs);
    if (s->h) { SetLastError(0); if ((SetFilePointer(s->h, (LONG)(DWORD)at, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError()) || !ReadFile(s->h, p, n, got, NULL)) hr = HR_LAST(); }
    else if (at < s->n) { *got = s->n - (DWORD)at < n ? s->n - (DWORD)at : n; memcpy(p, s->b + (DWORD)at, *got); }
    LeaveCriticalSection(&s->cs);
    return hr;
}
static HRESULT src_size(SRC *s, ULONGLONG n)
{
    HRESULT hr = S_OK; LONG hi = (LONG)(n >> 32);
    EnterCriticalSection(&s->cs);
    if (s->h) { SetLastError(0); if ((SetFilePointer(s->h, (LONG)(DWORD)n, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError()) || !SetEndOfFile(s->h)) hr = HR_LAST(); }
    else if (n > 0x7FFFFFFFUL) hr = E_OUTOFMEMORY;
    else { if (n > s->cap) { DWORD c = s->cap * 2 > (DWORD)n ? s->cap * 2 : (DWORD)n + 64; BYTE *b = s->b ? (BYTE *)HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, s->b, c) : (BYTE *)wrt_alloc(c); if (b) { s->b = b; s->cap = c; } else hr = E_OUTOFMEMORY; } if (SUCCEEDED(hr)) { if ((DWORD)n > s->n) memset(s->b + s->n, 0, (DWORD)n - s->n); s->n = (DWORD)n; } }
    LeaveCriticalSection(&s->cs);
    return hr;
}
static HRESULT src_write(SRC *s, ULONGLONG at, const void *p, DWORD n, DWORD *got)
{
    HRESULT hr = S_OK; LONG hi = (LONG)(at >> 32);
    *got = 0;
    if (!s->h) { if (at + n > s->n && FAILED(hr = src_size(s, at + n))) return hr; EnterCriticalSection(&s->cs); memcpy(s->b + (DWORD)at, p, n); *got = n; LeaveCriticalSection(&s->cs); return S_OK; }
    EnterCriticalSection(&s->cs); SetLastError(0);
    if ((SetFilePointer(s->h, (LONG)(DWORD)at, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError()) || !WriteFile(s->h, p, n, got, NULL)) hr = HR_LAST();
    LeaveCriticalSection(&s->cs);
    return hr;
}
#define ST ((STR *)t->o->d)
#define OPEN if (!ST || !ST->s) return HR_CLOSED
static HRESULT WINAPI st_size(WF *t, ULONGLONG *out) { DWORD hi = 0, lo; OPEN; if (!ST->s->h) { OUTP(ST->s->n); } lo = GetFileSize(ST->s->h, &hi); OUTP((ULONGLONG)hi << 32 | lo); }
static HRESULT WINAPI st_setsize(WF *t, ULONGLONG n) { OPEN; return ST->wr ? src_size(ST->s, n) : E_ACCESSDENIED; }
static HRESULT at_pos(WF *t, ULONGLONG at, int rd, int wr, const char *itf, void **out)
{
    WO *o; HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL; OPEN; rexl_add(&ST->s->ref, 1); o = str_new(NM(t->o->c->name), ST->s, at, rd && ST->rd, wr && ST->wr); if (!o) return E_OUTOFMEMORY;
    hr = wo_qi(o, wrt_iid(itf), out); wo_rel(o);
    return hr;
}
static HRESULT WINAPI st_in(WF *t, ULONGLONG at, void **out) { return at_pos(t, at, 1, 0, WSS "IInputStream", out); }
static HRESULT WINAPI st_outp(WF *t, ULONGLONG at, void **out) { return at_pos(t, at, 0, 1, WSS "IOutputStream", out); }
static HRESULT WINAPI st_clone(WF *t, void **out) { return at_pos(t, 0, 1, 1, WSS "IRandomAccessStream", out); }
static HRESULT WINAPI st_pos(WF *t, ULONGLONG *out) { OPEN; OUTP(ST->at); }
static HRESULT WINAPI st_seek(WF *t, ULONGLONG at) { OPEN; ST->at = at; return S_OK; }
static HRESULT WINAPI st_canr(WF *t, BYTE *out) { OPEN; OUTP((BYTE)ST->rd); }
static HRESULT WINAPI st_canw(WF *t, BYTE *out) { OPEN; OUTP((BYTE)ST->wr); }
HRESULT wrt_decompress(WO *o);                               /* wrtcomp.c */
static HRESULT WINAPI st_read(WF *t, void *buf, DWORD n, int opt, void **out)
{
    static const MIF *k; DWORD len, cap, got = 0; BYTE *b; HRESULT hr; (void)opt;
    if (!out || !buf) return E_POINTER;
    OPEN; b = buf_of(buf, &len, &cap); if (n > cap) return E_INVALIDARG;
    hr = !b && n ? E_INVALIDARG : ST->rd ? wrt_decompress(t->o) : E_ACCESSDENIED; if (SUCCEEDED(hr)) hr = src_read(ST->s, ST->at, b, n, &got);
    if (SUCCEEDED(hr)) { ST->at += got; buf_len(buf, got); }
    if (!k) k = wm_gen2("Windows.Foundation.IAsyncOperationWithProgress`2", WSS "IBuffer", "UInt32");
    return wa_readyx(k, NULL, hr, &buf, out);
}
static HRESULT WINAPI st_write(WF *t, void *buf, void **out)
{
    static const MIF *k; DWORD len, cap, got = 0; BYTE *b; HRESULT hr;
    if (!out || !buf) return E_POINTER;
    OPEN; b = buf_of(buf, &len, &cap); hr = !b && len ? E_INVALIDARG : ST->wr ? src_write(ST->s, ST->at, b, len, &got) : E_ACCESSDENIED;
    if (SUCCEEDED(hr)) ST->at += got;
    if (!k) k = wm_gen2("Windows.Foundation.IAsyncOperationWithProgress`2", "UInt32", "UInt32");
    return wa_readyx(k, NULL, hr, &got, out);
}
static HRESULT WINAPI st_flush(WF *t, void **out) { BYTE y = 1; OPEN; if (ST->s->h && ST->wr) y = (BYTE)(FlushFileBuffers(ST->s->h) != 0); return wa_ready("Boolean", S_OK, &y, out); }
int isle_close(WF *t);                                       /* wrtisle.c */
static HRESULT WINAPI cl_close(WF *t)                        /* IClosable of the classes here */
{
    if (isle_close(t)) return S_OK;
    if (t->o->fin == sfin && ST && ST->s) { src_rel(ST->s); ST->s = NULL; }
    return S_OK;
}
static const WM M_RS[] = { { "get_Size", (void *)st_size }, { "put_Size", (void *)st_setsize }, { "GetInputStreamAt", (void *)st_in }, { "GetOutputStreamAt", (void *)st_outp }, { "get_Position", (void *)st_pos }, { "Seek", (void *)st_seek }, { "CloneStream", (void *)st_clone }, { "get_CanRead", (void *)st_canr }, { "get_CanWrite", (void *)st_canw }, { NULL, NULL } };
static const WM M_IS[] = { { "ReadAsync", (void *)st_read }, { NULL, NULL } };
static const WM M_OS[] = { { "WriteAsync", (void *)st_write }, { "FlushAsync", (void *)st_flush }, { NULL, NULL } };
static const WM M_CL[] = { { "Close", (void *)cl_close }, { NULL, NULL } };
/* for wrthttp.c: a buffer and a stream with these bytes, the bytes of any buffer */
WO *wrt_buffer(const void *p, DWORD n) { return buf_new(p, p ? n : 0, n); }
BYTE *wrt_bufbytes(void *u, DWORD *n) { DWORD c; return buf_of(u, n, &c); }
WO *wrt_memstream(const void *p, DWORD n)
{
    SRC *s = src_new(NULL); DWORD got;
    if (!s || (n && FAILED(src_write(s, 0, p, n, &got)))) { src_rel(s); return NULL; }
    return str_new(WSS "InMemoryRandomAccessStream", s, 0, 1, 1);
}
HRESULT wrt_memmake(WO *o, int rd, int wr) { HRESULT hr = ms_init(o); if (SUCCEEDED(hr)) { ((STR *)o->d)->rd = rd; ((STR *)o->d)->wr = wr; } return hr; }             /* an object becomes a stream in memory; what is in it; put something in, to be read from its begin */
BYTE *wrt_memof(WO *o, DWORD *n) { STR *s = (STR *)o->d; *n = o->fin == sfin && s && s->s ? s->s->n : 0; return *n ? s->s->b : NULL; }
HRESULT wrt_memput(WO *o, const void *p, DWORD n) { STR *s = (STR *)o->d; DWORD got; s->at = 0; return n ? src_write(s->s, 0, p, n, &got) : S_OK; }
static HRESULT open_file(HS path, int write, SRC **out)
{
    HANDLE h; files(); h = F.create(hs_raw(path, NULL), GENERIC_READ | (write ? GENERIC_WRITE : 0), FILE_SHARE_READ | (write ? 0 : FILE_SHARE_WRITE), NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    *out = NULL; if (h == INVALID_HANDLE_VALUE) return HR_LAST();
    return (*out = src_new(h)) != NULL ? S_OK : E_OUTOFMEMORY;
}

/* ---- names ----------------------------------------------------------------------------------------- */
static HS joinp(HS dir, HS name)
{
    WCHAR b[2 * MAX_PATH]; UINT n, m, i; const WCHAR *d = hs_raw(dir, &n), *s = hs_raw(name, &m);
    if (n + m + 2 > 2 * MAX_PATH) return NULL;
    memcpy(b, d, n * 2); if (n && b[n - 1] != '\\') b[n++] = '\\';
    memcpy(b + n, s, m * 2); n += m; for (i = 0; i < n; i++) if (b[i] == '/') b[i] = '\\';
    while (n > 3 && b[n - 1] == '\\') n--;
    return hs_new(b, (int)n);
}
static const WCHAR *lastp(const WCHAR *w) { const WCHAR *b = w; for (; *w; w++) if (*w == '\\' && w[1]) b = w + 1; return b; }
static const WCHAR *extp(const WCHAR *w) { const WCHAR *e = NULL, *b = lastp(w); for (w = b; *w; w++) if (*w == '.') e = w; return e && e != b ? e : w; }
static WO *item(const char *cls, HS path)
{
    WO *o = wo_new(cls); const WCHAR *w = hs_raw(path, NULL), *b = lastp(w), *e; HS h; WIN32_FIND_DATAW fd; HANDLE f; LONGLONG t = 0;
    if (!o) return NULL;
    wrt_put_s(o, "Path", path); h = hs_new(b, -1); wrt_put_s(o, "Name", h); hs_del(h);
    e = extp(w); h = wo_is(o, "Windows.Storage.StorageFile") ? hs_new(b, (int)(e - b)) : hs_new(b, -1); wrt_put_s(o, "DisplayName", h); hs_del(h); wrt_put_s(o, "FolderRelativeId", NULL);
    files(); memset(&fd, 0, sizeof fd); if (F.first && (f = F.first(w, &fd)) != INVALID_HANDLE_VALUE) { t = (LONGLONG)fd.ftCreationTime.dwHighDateTime << 32 | fd.ftCreationTime.dwLowDateTime; if (!t) t = (LONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32 | fd.ftLastWriteTime.dwLowDateTime; FindClose(f); }
    wrt_put(o, "DateCreated", 'v', &t, 8);
    return o;
}
WO *wrt_folder(HS path) { return item("Windows.Storage.StorageFolder", path); }
WO *wrt_file(HS path) { return item("Windows.Storage.StorageFile", path); }
static HS path_of(void *u) { WO *o = wo_of(u); return o ? wrt_get_s(o, "Path") : NULL; }                /* no reference */
/* a name that is free: "name (2).ext" */
static HS free_name(HS p)
{
    WCHAR b[2 * MAX_PATH]; const WCHAR *w = hs_raw(p, NULL), *e = extp(w); int n = (int)(e - w), i; char t[16];
    for (i = 2; i < 10000; i++) { memcpy(b, w, n * 2); wsprintfA(t, " (%d)", i); MultiByteToWideChar(CP_ACP, 0, t, -1, b + n, 16); lstrcatW(b, e); if (F.attr(b) == 0xFFFFFFFFUL) return hs_new(b, -1); }
    return NULL;
}
enum { UNIQUE, REPLACE, FAIL, OPENIT };                      /* CreationCollisionOption */
static HRESULT mkfile(HS *p, int how)                        /* *p may become another one */
{
    HANDLE h; HS q; files();
    if (F.attr(hs_raw(*p, NULL)) != 0xFFFFFFFFUL) { if (how == OPENIT) return S_OK; if (how == FAIL) return HR_EXISTS; if (how == UNIQUE) { if ((q = free_name(*p)) == NULL) return HR_EXISTS; hs_del(*p); *p = q; } }
    h = F.create(hs_raw(*p, NULL), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (h == INVALID_HANDLE_VALUE) return HR_LAST();
    CloseHandle(h);
    return S_OK;
}
static HRESULT give(const char *cls, HRESULT hr, HS p, void **out)      /* the operation with that file or folder; p is taken over */
{
    WO *o = NULL; void *u = NULL; if (SUCCEEDED(hr)) { o = item(!strcmp(cls, "Windows.Storage.StorageFolder") ? cls : "Windows.Storage.StorageFile", p); if (o) u = wo_def(o); else hr = E_OUTOFMEMORY; }
    hs_del(p); hr = wa_ready(cls, hr, &u, out); if (o) wo_rel(o);
    return hr;
}

/* ---- StorageFolder ------------------------------------------------------------------------------------- */
#define SP wrt_get_s(t->o, "Path")
#define SFI "Windows.Storage.StorageFile"
#define SFO "Windows.Storage.StorageFolder"
static HRESULT WINAPI fo_mkfile2(WF *t, HS n, int how, void **out) { HS p = joinp(SP, n); HRESULT hr = p ? mkfile(&p, how) : E_INVALIDARG; return give(SFI, hr, p, out); }
static HRESULT WINAPI fo_mkfile(WF *t, HS n, void **out) { return fo_mkfile2(t, n, FAIL, out); }
static HRESULT WINAPI fo_mkdir2(WF *t, HS n, int how, void **out)
{
    HS p = joinp(SP, n), q; HRESULT hr = S_OK; files();
    if (!p) hr = E_INVALIDARG;
    else if (F.attr(hs_raw(p, NULL)) != 0xFFFFFFFFUL) { if (how == FAIL) hr = HR_EXISTS; else if (how == UNIQUE) { if ((q = free_name(p)) != NULL) { hs_del(p); p = q; } if (!F.mkdir(hs_raw(p, NULL), NULL)) hr = HR_LAST(); } else if (how == REPLACE) { wrt_once("a folder is replaced by an empty one: what is in it stays", ""); hr = E_NOTIMPL; } }
    else { WCHAR b[2 * MAX_PATH]; int i; lstrcpyW(b, hs_raw(p, NULL)); for (i = 3; ; i++) if (!b[i] || b[i] == '\\') { WCHAR c = b[i]; b[i] = 0; if (!F.mkdir(b, NULL) && GetLastError() != ERROR_ALREADY_EXISTS && !c) hr = HR_LAST(); b[i] = c; if (!c) break; } }
    return give(SFO, hr, p, out);
}
static HRESULT WINAPI fo_mkdir(WF *t, HS n, void **out) { return fo_mkdir2(t, n, FAIL, out); }
static HRESULT there(HS p, int dir)                          /* dir: 0 a file, 1 a folder, 2 either */
{ DWORD a; files(); if (!p) return E_INVALIDARG; SetLastError(0); a = F.attr(hs_raw(p, NULL)); if (a == 0xFFFFFFFFUL) return GetLastError() == ERROR_PATH_NOT_FOUND ? (HRESULT)0x80070003L : (HRESULT)0x80070002L; if (dir < 2 && !(a & FILE_ATTRIBUTE_DIRECTORY) == dir) return E_INVALIDARG; return S_OK; }
static HRESULT WINAPI fo_file(WF *t, HS n, void **out) { HS p = joinp(SP, n); return give(SFI, there(p, 0), p, out); }
static HRESULT WINAPI fo_dir(WF *t, HS n, void **out) { HS p = joinp(SP, n); return give(SFO, there(p, 1), p, out); }
static HRESULT getitem(WF *t, HS n, int trying, void **out)
{
    HS p = joinp(SP, n); HRESULT hr = there(p, 2); WO *o = NULL; void *u = NULL;
    if (SUCCEEDED(hr)) { o = F.attr(hs_raw(p, NULL)) & FILE_ATTRIBUTE_DIRECTORY ? wrt_folder(p) : wrt_file(p); if (!o || FAILED(wo_qi(o, wrt_iid("Windows.Storage.IStorageItem"), &u))) hr = E_OUTOFMEMORY; } else if (trying) hr = S_OK;
    hs_del(p); hr = wa_ready("Windows.Storage.IStorageItem", hr, &u, out); if (u) RELEASE(u); if (o) wo_rel(o);
    return hr;
}
static HRESULT WINAPI fo_item(WF *t, HS n, void **out) { return getitem(t, n, 0, out); }
static HRESULT WINAPI fo_try(WF *t, HS n, void **out) { return getitem(t, n, 1, out); }
static const MIF *op_list(const char *elem)                  /* IAsyncOperation<IVectorView<elem>> */
{ const MIF *v = wm_gen("Windows.Foundation.Collections.IVectorView`1", elem); return v ? wm_over(v, "Windows.Foundation.IAsyncOperation`1") : NULL; }
static HRESULT list(WF *t, int dir, const char *elem, void **out)
{
    WO *v = wv_view(elem); WIN32_FIND_DATAW fd; HANDLE f; HS star, p; HRESULT hr = S_OK; void *u;
    if (!out) return E_POINTER;
    *out = NULL; if (!v) return E_OUTOFMEMORY;
    files(); { HS s = hs_a("*.*"); star = joinp(SP, s); hs_del(s); }
    f = star ? F.first(hs_raw(star, NULL), &fd) : INVALID_HANDLE_VALUE; hs_del(star);
    if (f != INVALID_HANDLE_VALUE) {
        do {
            int d = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0; WO *o; HS n;
            if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
            if (dir < 2 && d != dir) continue;
            n = hs_new(fd.cFileName, -1); p = joinp(SP, n); hs_del(n); if (!p) continue;
            o = d ? wrt_folder(p) : wrt_file(p); hs_del(p); if (!o) continue;
            if (dir == 2) { if (SUCCEEDED(wo_qi(o, wrt_iid("Windows.Storage.IStorageItem"), &u))) { wv_add(v, &u); RELEASE(u); } } else { u = wo_def(o); wv_add(v, &u); }
            wo_rel(o);
        } while (F.next(f, &fd));
        FindClose(f);
    } else if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_NO_MORE_FILES) hr = HR_LAST();
    u = wo_def(v); hr = wa_readyx(op_list(elem), NULL, hr, &u, out); wo_rel(v);
    return hr;
}
static HRESULT WINAPI fo_files(WF *t, void **out) { return list(t, 0, SFI, out); }
static HRESULT WINAPI fo_dirs(WF *t, void **out) { return list(t, 1, SFO, out); }
static HRESULT WINAPI fo_items(WF *t, void **out) { return list(t, 2, "Windows.Storage.IStorageItem", out); }
static HRESULT WINAPI fs_path(WF *t, HS s, void **out) { (void)t; return give(SFO, there(s, 1), hs_dup(s), out); }
static const WM M_FO[] = { { "CreateFileAsync#6", (void *)fo_mkfile }, { "CreateFileAsync#7", (void *)fo_mkfile2 }, { "CreateFolderAsync#8", (void *)fo_mkdir }, { "CreateFolderAsync#9", (void *)fo_mkdir2 }, { "GetFileAsync", (void *)fo_file }, { "GetFolderAsync", (void *)fo_dir }, { "GetItemAsync", (void *)fo_item }, { "GetFilesAsync", (void *)fo_files }, { "GetFoldersAsync", (void *)fo_dirs }, { "GetItemsAsync", (void *)fo_items }, { NULL, NULL } };
static const WM M_FO2[] = { { "TryGetItemAsync", (void *)fo_try }, { NULL, NULL } };
static const WM M_FOS[] = { { "GetFolderFromPathAsync", (void *)fs_path }, { NULL, NULL } };

/* ---- IStorageItem ------------------------------------------------------------------------------------------ */
static HRESULT done(HRESULT hr, void **out) { return wa_ready(NULL, hr, NULL, out); }
static HRESULT rename_to(WF *t, HS n, int how, void **out)   /* NameCollisionOption: unique, replace, fail */
{
    WCHAR b[2 * MAX_PATH]; HS p, dir, q; HRESULT hr = S_OK; const WCHAR *w = hs_raw(SP, NULL), *l = lastp(w); WO *o;
    memcpy(b, w, (l - w) * 2); dir = hs_new(b, (int)(l - w)); p = joinp(dir, n); hs_del(dir); files(); if (!p) return done(E_INVALIDARG, out);
    if (F.attr(hs_raw(p, NULL)) != 0xFFFFFFFFUL) { if (how == 2) hr = HR_EXISTS; else if (how == 0 && (q = free_name(p)) != NULL) { hs_del(p); p = q; } }
    if (SUCCEEDED(hr) && !F.move(w, hs_raw(p, NULL), how == 1 ? MOVEFILE_REPLACE_EXISTING : 0)) hr = HR_LAST();
    if (SUCCEEDED(hr) && (o = item(NM(t->o->c->name), p)) != NULL) { wrt_put_s(t->o, "Path", p); wrt_put_s(t->o, "Name", wrt_get_s(o, "Name")); wrt_put_s(t->o, "DisplayName", wrt_get_s(o, "DisplayName")); wo_rel(o); }
    hs_del(p);
    return done(hr, out);
}
static HRESULT WINAPI si_ren(WF *t, HS n, void **out) { return rename_to(t, n, 2, out); }
static HRESULT WINAPI si_ren2(WF *t, HS n, int how, void **out) { return rename_to(t, n, how, out); }
static HRESULT wipe(HS p)                                    /* a folder with all that is in it */
{
    WIN32_FIND_DATAW fd; HANDLE f; HS s = hs_a("*.*"), q = joinp(p, s); HRESULT hr = S_OK;
    hs_del(s); if (!q) return E_INVALIDARG;
    f = F.first(hs_raw(q, NULL), &fd); hs_del(q);
    if (f != INVALID_HANDLE_VALUE) {
        do {
            HS n; if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
            n = hs_new(fd.cFileName, -1); q = joinp(p, n); hs_del(n);
            if (q) { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) hr = wipe(q); else if (!F.del(hs_raw(q, NULL))) hr = HR_LAST(); hs_del(q); }
        } while (SUCCEEDED(hr) && F.next(f, &fd));
        FindClose(f);
    }
    if (SUCCEEDED(hr) && !F.rmdir(hs_raw(p, NULL))) hr = HR_LAST();
    return hr;
}
static HRESULT WINAPI si_del(WF *t, void **out) { HS p = SP; HRESULT hr; files(); if (wo_is(t->o, SFO)) hr = wipe(p); else hr = F.del(hs_raw(p, NULL)) ? S_OK : HR_LAST(); return done(hr, out); }
static HRESULT WINAPI si_del2(WF *t, int how, void **out) { (void)how; return si_del(t, out); }
static HRESULT WINAPI si_props(WF *t, void **out)
{
    WO *o = wo_new("Windows.Storage.FileProperties.BasicProperties"); WIN32_FIND_DATAW fd; HANDLE f; ULONGLONG n = 0; LONGLONG w = 0; HRESULT hr = S_OK; void *u;
    if (!o) return E_OUTOFMEMORY;
    files(); f = F.first(hs_raw(SP, NULL), &fd); if (f != INVALID_HANDLE_VALUE) { n = (ULONGLONG)fd.nFileSizeHigh << 32 | fd.nFileSizeLow; w = (LONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32 | fd.ftLastWriteTime.dwLowDateTime; FindClose(f); } else hr = HR_LAST();
    wrt_put(o, "Size", 'l', &n, 8); wrt_put(o, "DateModified", 'v', &w, 8); wrt_put(o, "ItemDate", 'v', &w, 8); u = wo_def(o); hr = wa_ready("Windows.Storage.FileProperties.BasicProperties", hr, &u, out); wo_rel(o);
    return hr;
}
static HRESULT WINAPI si_attr(WF *t, DWORD *out) { DWORD a; files(); a = F.attr(hs_raw(SP, NULL)); OUTP(a == 0xFFFFFFFFUL ? 0 : a & 0x131); }      /* FileAttributes has read-only, directory, archive, temporary */
static HRESULT WINAPI si_type(WF *t, int k, BYTE *out) { OUTP((BYTE)(wo_is(t->o, SFO) ? (k & 2) != 0 : (k & 1) != 0)); }
static HRESULT WINAPI si_parent(WF *t, void **out) { const WCHAR *w = hs_raw(SP, NULL), *l = lastp(w); int n = (int)(l - w); HS p; if (n > 3) n--; p = hs_new(w, n); return give(SFO, S_OK, p, out); }
static HRESULT WINAPI si_same(WF *t, void *u, BYTE *out) { HS p = NULL; if (!out) return E_POINTER; *out = 0; if (u && SUCCEEDED(((HRESULT (WINAPI *)(void *, HS *))VT(u)[12])(u, &p))) { *out = (BYTE)!lstrcmpiW(hs_raw(p, NULL), hs_raw(SP, NULL)); hs_del(p); } return S_OK; }
static const WM M_SI[] = { { "RenameAsync#6", (void *)si_ren }, { "RenameAsync#7", (void *)si_ren2 }, { "DeleteAsync#8", (void *)si_del }, { "DeleteAsync#9", (void *)si_del2 }, { "GetBasicPropertiesAsync", (void *)si_props }, { "get_Attributes", (void *)si_attr }, { "IsOfType", (void *)si_type }, { NULL, NULL } };
static const WM M_SI2[] = { { "GetParentAsync", (void *)si_parent }, { "IsEqual", (void *)si_same }, { NULL, NULL } };

/* ---- StorageFile ------------------------------------------------------------------------------------------------- */
static HRESULT WINAPI fi_type(WF *t, HS *out) { OUTP(hs_new(extp(hs_raw(SP, NULL)), -1)); }
static const char *mime(const WCHAR *e)
{
    static const char *const m[][2] = { { ".txt", "text/plain" }, { ".xml", "text/xml" }, { ".htm", "text/html" }, { ".html", "text/html" }, { ".css", "text/css" }, { ".js", "application/javascript" }, { ".json", "application/json" }, { ".png", "image/png" }, { ".jpg", "image/jpeg" }, { ".jpeg", "image/jpeg" }, { ".gif", "image/gif" }, { ".bmp", "image/bmp" }, { ".wav", "audio/wav" }, { ".mp3", "audio/mpeg" }, { ".m4a", "audio/mp4" }, { ".mp4", "video/mp4" }, { ".wmv", "video/x-ms-wmv" }, { ".zip", "application/x-zip-compressed" }, { ".pdf", "application/pdf" } };
    int i, k; for (i = 0; i < (int)(sizeof m / sizeof m[0]); i++) { for (k = 0; m[i][0][k] && (WCHAR)m[i][0][k] == (e[k] >= 'A' && e[k] <= 'Z' ? e[k] + 32 : e[k]); k++) ; if (!m[i][0][k] && !e[k]) return m[i][1]; }
    return "";
}
static HRESULT WINAPI fi_mime(WF *t, HS *out) { OUTP(hs_a(mime(extp(hs_raw(t->o->fin == sfin ? wrt_get_s(t->o, "*path") : SP, NULL))))); }
static HRESULT openit(WF *t, int write, const char *res, void **out)
{
    SRC *s; HRESULT hr = open_file(SP, write, &s); WO *o = NULL; void *u = NULL;
    if (SUCCEEDED(hr)) { o = str_new(WSS "FileRandomAccessStream", s, 0, 1, write); if (!o) hr = E_OUTOFMEMORY; else { o->xi[o->nxi++] = wm_iface(WSS "IRandomAccessStreamWithContentType"); o->xi[o->nxi++] = wm_iface(WSS "IContentTypeProvider"); wrt_put_s(o, "*path", SP); hr = wo_qi(o, wrt_iid(res), &u); } }
    hr = wa_ready(res, hr, &u, out); if (u) RELEASE(u); if (o) wo_rel(o);
    return hr;
}
static HRESULT WINAPI fi_open(WF *t, int mode, void **out) { return openit(t, mode == 1, WSS "IRandomAccessStream", out); }
static HRESULT WINAPI fi_open2(WF *t, int mode, int opt, void **out) { (void)opt; return fi_open(t, mode, out); }
static HRESULT WINAPI fi_openseq(WF *t, void **out) { return openit(t, 0, WSS "IInputStream", out); }
static HRESULT WINAPI fi_openread(WF *t, void **out) { return openit(t, 0, WSS "IRandomAccessStreamWithContentType", out); }
static HRESULT copyto(WF *t, void *dir, HS n, int how, int move, HS *res)
{
    HS p, q, d = path_of(dir); HRESULT hr = S_OK; *res = NULL; files();
    if (!d) return E_INVALIDARG;
    p = joinp(d, n ? n : wrt_get_s(t->o, "Name")); if (!p) return E_INVALIDARG;
    if (F.attr(hs_raw(p, NULL)) != 0xFFFFFFFFUL) { if (how == 2) hr = HR_EXISTS; else if (how == 0 && (q = free_name(p)) != NULL) { hs_del(p); p = q; } }
    if (SUCCEEDED(hr) && !(move ? F.move(hs_raw(SP, NULL), hs_raw(p, NULL), MOVEFILE_COPY_ALLOWED | (how == 1 ? MOVEFILE_REPLACE_EXISTING : 0)) : F.copy(hs_raw(SP, NULL), hs_raw(p, NULL), how != 1))) hr = HR_LAST();
    *res = p;
    return hr;
}
static HRESULT WINAPI fi_copy3(WF *t, void *dir, HS n, int how, void **out) { HS p; HRESULT hr = copyto(t, dir, n, how, 0, &p); return give(SFI, hr, p, out); }
static HRESULT WINAPI fi_copy(WF *t, void *dir, void **out) { return fi_copy3(t, dir, NULL, 2, out); }
static HRESULT WINAPI fi_copy2(WF *t, void *dir, HS n, void **out) { return fi_copy3(t, dir, n, 2, out); }
static HRESULT WINAPI fi_copyr(WF *t, void *f, void **out) { HS p = path_of(f); files(); return done(!p ? E_INVALIDARG : F.copy(hs_raw(SP, NULL), hs_raw(p, NULL), FALSE) ? S_OK : HR_LAST(), out); }
static HRESULT WINAPI fi_move3(WF *t, void *dir, HS n, int how, void **out) { HS p; HRESULT hr = copyto(t, dir, n, how, 1, &p); if (SUCCEEDED(hr)) wrt_put_s(t->o, "Path", p); hs_del(p); return done(hr, out); }
static HRESULT WINAPI fi_move(WF *t, void *dir, void **out) { return fi_move3(t, dir, NULL, 2, out); }
static HRESULT WINAPI fi_move2(WF *t, void *dir, HS n, void **out) { return fi_move3(t, dir, n, 2, out); }
static HRESULT WINAPI fi_yes(WF *t, BYTE *out) { (void)t; OUTP(1); }
static HRESULT WINAPI ff_path(WF *t, HS s, void **out) { (void)t; return give(SFI, there(s, 0), hs_dup(s), out); }
HS wrt_uri_file(void *uri)                                   /* ms-appx:///x, ms-appdata:///local/x: the file's name; NULL: another scheme */
{
    WO *o = wo_of(uri); HS s = NULL, h = NULL, dir, r = NULL; HRESULT (WINAPI *f)(void *, HS *); WCHAR d[MAX_PATH]; char sch[24]; UINT n; const WCHAR *w; WO *un = wo_static("Windows.Foundation.Uri"); int k = 0;
    if (!o || !un || strcmp(o->c ? NM(o->c->name) : "", "Windows.Foundation.Uri")) return NULL;
    f = (HRESULT (WINAPI *)(void *, HS *))VT(uri)[17]; f(uri, &s); hs_to_a(s, sch, sizeof sch); hs_del(s); s = NULL;
    f = (HRESULT (WINAPI *)(void *, HS *))VT(uri)[13]; f(uri, &s);
    { WF *u = wo_face(un, wm_iface("Windows.Foundation.IUriEscapeStatics")); if (u) ((HRESULT (WINAPI *)(void *, HS, HS *))VT(u)[6])(u, s, &h); } hs_del(s); w = hs_raw(h, &n);
    if (!lstrcmpA(sch, "ms-appx") || !lstrcmpA(sch, "ms-appx-web")) MultiByteToWideChar(CP_ACP, 0, wrt_package()->dir, -1, d, MAX_PATH);
    else if (!lstrcmpA(sch, "ms-appdata")) { static const char *const p[] = { "/local/", "/roaming/", "/temp/", "/localcache/" }; int i, j; for (i = 0; i < 4; i++) { for (j = 0; p[i][j] && (WCHAR)p[i][j] == (w[j] | (w[j] >= 'A' && w[j] <= 'Z' ? 32 : 0)); j++) ; if (!p[i][j]) break; } if (i == 4) { hs_del(h); return NULL; } lstrcpyW(d, wrt_datadirw(i)); k = lstrlenA(p[i]) - 1; }
    else { hs_del(h); return NULL; }
    while (k < (int)n && w[k] == '/') k++;
    dir = hs_new(d, -1); s = hs_new(w + k, (int)n - k); r = joinp(dir, s);
    if (r && sch[3] == 'a' && sch[6] == 'x' && FAILED(there(r, 0))) {         /* (Logo.png is Logo.scale-100.png on the disk) */
        WCHAR p[MAX_PATH]; HS q; if (wrt_pri_file(hs_raw(s, NULL), NULL, NULL, p) == 2) { q = hs_new(p, -1); hs_del(r); r = joinp(dir, q); hs_del(q); } }
    hs_del(dir); hs_del(s); hs_del(h);
    return r;
}
static HRESULT WINAPI ff_uri(WF *t, void *u, void **out) { HS p = wrt_uri_file(u); (void)t; return give(SFI, p ? there(p, 0) : E_INVALIDARG, p, out); }
static const WM M_FI[] = { { "get_FileType", (void *)fi_type }, { "get_ContentType", (void *)fi_mime }, { "OpenAsync", (void *)fi_open }, { "CopyAsync#10", (void *)fi_copy }, { "CopyAsync#11", (void *)fi_copy2 }, { "CopyAsync#12", (void *)fi_copy3 }, { "CopyAndReplaceAsync", (void *)fi_copyr }, { "MoveAsync#14", (void *)fi_move }, { "MoveAsync#15", (void *)fi_move2 }, { "MoveAsync#16", (void *)fi_move3 }, { NULL, NULL } };
static const WM M_FI2[] = { { "OpenAsync", (void *)fi_open2 }, { NULL, NULL } };
static const WM M_ISR[] = { { "OpenSequentialReadAsync", (void *)fi_openseq }, { NULL, NULL } };
static const WM M_RSR[] = { { "OpenReadAsync", (void *)fi_openread }, { NULL, NULL } };
static const WM M_FAV[] = { { "get_IsAvailable", (void *)fi_yes }, { NULL, NULL } };
static const WM M_FIS[] = { { "GetFileFromPathAsync", (void *)ff_path }, { "GetFileFromApplicationUriAsync", (void *)ff_uri }, { NULL, NULL } };
static const WM M_CT[] = { { "get_ContentType", (void *)fi_mime }, { NULL, NULL } };

/* ---- FileIO, PathIO: whole files ------------------------------------------------------------------------------------- */
static HRESULT slurp(HS p, BYTE **b, DWORD *n)
{
    SRC *s; HRESULT hr = open_file(p, 0, &s); DWORD got = 0;
    *b = NULL; *n = 0; if (FAILED(hr)) return hr;
    *n = GetFileSize(s->h, NULL); if ((*b = (BYTE *)wrt_alloc(*n + 2)) == NULL) hr = E_OUTOFMEMORY; else { hr = src_read(s, 0, *b, *n, &got); *n = got; }
    src_rel(s);
    return hr;
}
static HRESULT spill(HS p, const void *b, DWORD n, int append)
{
    HANDLE h; DWORD w; HRESULT hr = S_OK; files();
    h = F.create(hs_raw(p, NULL), GENERIC_WRITE, 0, NULL, append ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (h == INVALID_HANDLE_VALUE) return HR_LAST();
    if (append) SetFilePointer(h, 0, NULL, FILE_END);
    if (n && !WriteFile(h, b, n, &w, NULL)) hr = HR_LAST();
    CloseHandle(h);
    return hr;
}
HRESULT wrt_slurp(HS p, BYTE **b, DWORD *n) { return slurp(p, b, n); }
HRESULT wrt_spill(HS p, const void *b, DWORD n) { return spill(p, b, n, 0); }
static HS decode(const BYTE *b, DWORD n, int enc)            /* UnicodeEncoding: UTF-8, UTF-16LE, UTF-16BE; a mark at the begin counts more; -1: not said */
{
    HS h; WCHAR *w; int k; DWORD i;
    if (n >= 2 && b[0] == 0xFF && b[1] == 0xFE) enc = 1, b += 2, n -= 2; else if (n >= 2 && b[0] == 0xFE && b[1] == 0xFF) enc = 2, b += 2, n -= 2; else if (n >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF) enc = 0, b += 3, n -= 3;
    if (enc == 1) return hs_new((const WCHAR *)b, (int)(n / 2));
    if ((w = (WCHAR *)wrt_alloc(n * 2 + 2)) == NULL) return NULL;
    if (enc == 2) { for (i = 0; i + 1 < n; i += 2) w[i / 2] = (WCHAR)(b[i] << 8 | b[i + 1]); k = (int)(n / 2); } else k = wrt_utf8(b, (int)n, w);
    h = hs_new(w, k); wrt_free(w);
    return h;
}
static BYTE *encode(HS s, int enc, int mark, DWORD *n)
{
    UINT k, i; const WCHAR *w = hs_raw(s, &k); BYTE *b = (BYTE *)wrt_alloc(k * 3 + 4); DWORD o = 0;
    if (!b) return NULL;
    if (enc == 1 || enc == 2) { if (mark) { b[o++] = enc == 1 ? 0xFF : 0xFE; b[o++] = enc == 1 ? 0xFE : 0xFF; } for (i = 0; i < k; i++) { b[o++] = (BYTE)(enc == 1 ? w[i] : w[i] >> 8); b[o++] = (BYTE)(enc == 1 ? w[i] >> 8 : w[i]); } } else o = (DWORD)wrt_to8(w, (int)k, b);
    *n = o;
    return b;
}
static HS io_path(WF *t, void *who) { return strcmp(NM(t->i->name), "Windows.Storage.IPathIOStatics") ? hs_dup(path_of(who)) : hs_dup((HS)who); }          /* FileIO: a file; PathIO: a name */
static HS io_name(WF *t, void *who)
{
    HS p = io_path(t, who); const WCHAR *w = hs_raw(p, NULL);
    if (w[0] == 'm' && w[1] == 's' && w[2] == '-') { WO *u = wrt_uri(p); HS q = u ? wrt_uri_file(wo_def(u)) : NULL; if (u) wo_rel(u); hs_del(p); return q; }
    return p;
}
static HRESULT WINAPI io_text2(WF *t, void *f, int enc, void **out) { HS p = io_name(t, f), s = NULL; BYTE *b; DWORD n; HRESULT hr = p ? slurp(p, &b, &n) : E_INVALIDARG; if (SUCCEEDED(hr)) s = decode(b, n, enc); if (p) wrt_free(b); hs_del(p); hr = wa_ready("String", hr, &s, out); hs_del(s); return hr; }
static HRESULT WINAPI io_text(WF *t, void *f, void **out) { return io_text2(t, f, 0, out); }
static HRESULT wtext(WF *t, void *f, HS s, int enc, int app, void **out) { HS p = io_name(t, f); DWORD n = 0; BYTE *b = encode(s, enc, !app, &n); HRESULT hr = p && b ? spill(p, b, n, app) : E_INVALIDARG; wrt_free(b); hs_del(p); return done(hr, out); }
static HRESULT WINAPI io_wtext(WF *t, void *f, HS s, void **out) { return wtext(t, f, s, 0, 0, out); }
static HRESULT WINAPI io_wtext2(WF *t, void *f, HS s, int e, void **out) { return wtext(t, f, s, e, 0, out); }
static HRESULT WINAPI io_atext(WF *t, void *f, HS s, void **out) { return wtext(t, f, s, 0, 1, out); }
static HRESULT WINAPI io_atext2(WF *t, void *f, HS s, int e, void **out) { return wtext(t, f, s, e, 1, out); }
static HRESULT WINAPI io_lines2(WF *t, void *f, int enc, void **out)
{
    HS p = io_name(t, f), s; BYTE *b = NULL; DWORD n; HRESULT hr = p ? slurp(p, &b, &n) : E_INVALIDARG; WO *v = wv_new("String"); void *u = NULL; const MIF *k = wm_gen("Windows.Foundation.Collections.IVector`1", "String");
    hs_del(p); if (!v) return E_OUTOFMEMORY;
    if (SUCCEEDED(hr)) { UINT m, i, a = 0; const WCHAR *w; s = decode(b, n, enc); w = hs_raw(s, &m); for (i = 0; i <= m; i++) if (i == m ? i > a : w[i] == '\n') { UINT e = i; HS l; if (e > a && w[e - 1] == '\r') e--; l = hs_new(w + a, (int)(e - a)); wv_add(v, &l); hs_del(l); a = i + 1; } hs_del(s); u = wo_def(v); }
    wrt_free(b); hr = wa_readyx(k ? wm_over(k, "Windows.Foundation.IAsyncOperation`1") : NULL, NULL, hr, &u, out); wo_rel(v);
    return hr;
}
static HRESULT WINAPI io_lines(WF *t, void *f, void **out) { return io_lines2(t, f, 0, out); }
static HRESULT WINAPI io_buf(WF *t, void *f, void **out) { HS p = io_name(t, f); BYTE *b = NULL; DWORD n; HRESULT hr = p ? slurp(p, &b, &n) : E_INVALIDARG; WO *o = NULL; void *u = NULL; if (SUCCEEDED(hr)) { o = buf_new(b, n, n); if (o) u = wo_def(o); else hr = E_OUTOFMEMORY; } wrt_free(b); hs_del(p); hr = wa_ready(WSS "IBuffer", hr, &u, out); if (o) wo_rel(o); return hr; }
static HRESULT WINAPI io_wbuf(WF *t, void *f, void *buf, void **out) { HS p = io_name(t, f); DWORD n, c; BYTE *b = buf_of(buf, &n, &c); HRESULT hr = p && (b || !n) ? spill(p, b, n, 0) : E_INVALIDARG; hs_del(p); return done(hr, out); }
static HRESULT WINAPI io_wbytes(WF *t, void *f, DWORD n, const BYTE *b, void **out) { HS p = io_name(t, f); HRESULT hr = p ? spill(p, b, n, 0) : E_INVALIDARG; hs_del(p); return done(hr, out); }
static const WM M_IO[] = { { "ReadTextAsync#6", (void *)io_text }, { "ReadTextAsync#7", (void *)io_text2 }, { "WriteTextAsync#8", (void *)io_wtext }, { "WriteTextAsync#9", (void *)io_wtext2 }, { "AppendTextAsync#10", (void *)io_atext }, { "AppendTextAsync#11", (void *)io_atext2 }, { "ReadLinesAsync#12", (void *)io_lines }, { "ReadLinesAsync#13", (void *)io_lines2 }, { "ReadBufferAsync", (void *)io_buf }, { "WriteBufferAsync", (void *)io_wbuf }, { "WriteBytesAsync", (void *)io_wbytes }, { NULL, NULL } };

/* ---- DataReader, DataWriter ----------------------------------------------------------------------------------------------- */
typedef struct { BYTE *b; DWORD n, at, cap; IUnknown *s; int enc, big; } DRW;          /* big: ByteOrder.BigEndian is the one that is there at first (0) */
static void dfin(WO *o) { DRW *d = (DRW *)o->d; if (d) { wrt_free(d->b); if (d->s) RELEASE(d->s); wrt_free(d); } }
static HRESULT d_init(WO *o) { DRW *d = (DRW *)wrt_alloc(sizeof *d); if (!d) return E_OUTOFMEMORY; d->big = 1; o->d = d; o->fin = dfin; return S_OK; }
#define DD ((DRW *)t->o->d)
static HRESULT WINAPI d_make(WF *t, IUnknown *s, void **out) { WO *o = wo_new(NM(t->o->c->name)); if (!out) return E_POINTER; *out = NULL; if (!o) return E_OUTOFMEMORY; if (s) ADDREF(s); ((DRW *)o->d)->s = s; return wo_out(o, out); }
static HRESULT WINAPI d_frombuf(WF *t, void *buf, void **out) { WO *o = wo_new(WSS "DataReader"); DWORD n, c; BYTE *b = buf_of(buf, &n, &c); DRW *d; (void)t; if (!out) return E_POINTER; *out = NULL; if (!o) return E_OUTOFMEMORY; d = (DRW *)o->d; if ((d->b = (BYTE *)wrt_alloc(n)) == NULL) return E_OUTOFMEMORY; if (b) memcpy(d->b, b, n); d->n = d->cap = n; return wo_out(o, out); }
static HRESULT WINAPI d_left(WF *t, DWORD *out) { OUTP(DD->n - DD->at); }
static HRESULT WINAPI d_enc(WF *t, int *out) { OUTP(DD->enc); }
static HRESULT WINAPI d_setenc(WF *t, int e) { DD->enc = e; return S_OK; }
static HRESULT WINAPI d_ord(WF *t, int *out) { OUTP(!DD->big); }
static HRESULT WINAPI d_setord(WF *t, int e) { DD->big = !e; return S_OK; }
static HRESULT need(DRW *d, DWORD n, void *p, int swap)
{
    DWORD i; if (d->n - d->at < n) { memset(p, 0, n); return WE_BOUNDS; }
    if (swap && d->big) for (i = 0; i < n; i++) ((BYTE *)p)[i] = d->b[d->at + n - 1 - i]; else memcpy(p, d->b + d->at, n);
    d->at += n;
    return S_OK;
}
static HRESULT WINAPI d_r1(WF *t, BYTE *out) { return out ? need(DD, 1, out, 0) : E_POINTER; }
static HRESULT WINAPI d_rbool(WF *t, BYTE *out) { HRESULT hr; if (!out) return E_POINTER; hr = need(DD, 1, out, 0); *out = (BYTE)(*out != 0); return hr; }
static HRESULT WINAPI d_r2(WF *t, void *out) { return out ? need(DD, 2, out, 1) : E_POINTER; }
static HRESULT WINAPI d_r4(WF *t, void *out) { return out ? need(DD, 4, out, 1) : E_POINTER; }
static HRESULT WINAPI d_r8(WF *t, void *out) { return out ? need(DD, 8, out, 1) : E_POINTER; }
static HRESULT WINAPI d_rguid(WF *t, GUID *g) { HRESULT hr; if (!g) return E_POINTER; if (DD->n - DD->at < 16) return WE_BOUNDS; hr = need(DD, 4, &g->Data1, 1); need(DD, 2, &g->Data2, 1); need(DD, 2, &g->Data3, 1); need(DD, 8, g->Data4, 0); return hr; }
static HRESULT WINAPI d_rbytes(WF *t, DWORD n, BYTE *p) { return p || !n ? need(DD, n, p, 0) : E_POINTER; }
static HRESULT WINAPI d_rbuf(WF *t, DWORD n, void **out) { WO *o; if (!out) return E_POINTER; *out = NULL; if (DD->n - DD->at < n) return WE_BOUNDS; o = buf_new(DD->b + DD->at, n, n); DD->at += n; return wo_out(o, out); }
static HRESULT WINAPI d_rstr(WF *t, DWORD n, HS *out)        /* n: units of the encoding (bytes for UTF-8) */
{ DWORD z = DD->enc ? n * 2 : n; BYTE *p = DD->b + DD->at; if (!out) return E_POINTER; *out = NULL; if (DD->n - DD->at < z) return WE_BOUNDS; DD->at += z; if (!DD->enc) { WCHAR *w = (WCHAR *)wrt_alloc(n * 2 + 2); if (!w) return E_OUTOFMEMORY; *out = hs_new(w, wrt_utf8(p, (int)n, w)); wrt_free(w); return S_OK; } *out = decode(p, z, DD->enc); return S_OK; }
static HRESULT WINAPI d_load(WF *t, DWORD n, void **out)
{
    static const MIF *k; WO *b = buf_new(NULL, 0, n); void *op = NULL, *res = NULL; HRESULT hr = S_OK; DWORD got = 0; DRW *d = DD;
    if (!out) return E_POINTER; if (!b) return E_OUTOFMEMORY;
    if (!d->s) hr = WE_ILLEGAL;
    else if (SUCCEEDED(hr = ((HRESULT (WINAPI *)(void *, void *, DWORD, int, void **))VT(d->s)[6])(d->s, wo_def(b), n, 0, &op)) && op) {
        /* (the program's own stream may take its time) */
        void *inf = NULL; int st = 0, i; if (SUCCEEDED(QI(op, wrt_iid("Windows.Foundation.IAsyncInfo"), &inf))) { for (i = 0; i < 3000; i++) { ((HRESULT (WINAPI *)(void *, int *))VT(inf)[7])(inf, &st); if (st) break; Sleep(10); } RELEASE(inf); }
        hr = ((HRESULT (WINAPI *)(void *, void **))VT(op)[10])(op, &res); if (SUCCEEDED(hr) && res) { DWORD c; BYTE *p = buf_of(res, &got, &c), *q; if ((q = (BYTE *)wrt_alloc(d->n - d->at + got)) == NULL) hr = E_OUTOFMEMORY; else { memcpy(q, d->b + d->at, d->n - d->at); if (p) memcpy(q + (d->n - d->at), p, got); wrt_free(d->b); d->b = q; d->n = d->n - d->at + got; d->at = 0; } RELEASE(res); }
        RELEASE(op);
    }
    wo_rel(b); if (!k) k = wm_gen("Windows.Foundation.IAsyncOperation`1", "UInt32");
    return wa_readyx(k, WSS "DataReaderLoadOperation", hr, &got, out);
}
static HRESULT WINAPI d_detbuf(WF *t, void **out) { WO *o; if (!out) return E_POINTER; *out = NULL; o = buf_new(DD->b + DD->at, DD->n - DD->at, DD->n - DD->at); DD->n = DD->at = 0; return wo_out(o, out); }
static HRESULT WINAPI d_detstr(WF *t, void **out) { OUTP(DD->s); }
static HRESULT WINAPI d_detach(WF *t, void **out) { HRESULT hr = d_detstr(t, out); DD->s = NULL; return hr; }
static const WM M_DR[] = { { "get_UnconsumedBufferLength", (void *)d_left }, { "get_UnicodeEncoding", (void *)d_enc }, { "put_UnicodeEncoding", (void *)d_setenc }, { "get_ByteOrder", (void *)d_ord }, { "put_ByteOrder", (void *)d_setord }, { "ReadByte", (void *)d_r1 }, { "ReadBytes", (void *)d_rbytes }, { "ReadBuffer", (void *)d_rbuf }, { "ReadBoolean", (void *)d_rbool }, { "ReadGuid", (void *)d_rguid },
    { "ReadInt16", (void *)d_r2 }, { "ReadUInt16", (void *)d_r2 }, { "ReadInt32", (void *)d_r4 }, { "ReadUInt32", (void *)d_r4 }, { "ReadSingle", (void *)d_r4 }, { "ReadInt64", (void *)d_r8 }, { "ReadUInt64", (void *)d_r8 }, { "ReadDouble", (void *)d_r8 }, { "ReadDateTime", (void *)d_r8 }, { "ReadTimeSpan", (void *)d_r8 }, { "ReadString", (void *)d_rstr }, { "LoadAsync", (void *)d_load }, { "DetachBuffer", (void *)d_detbuf }, { "DetachStream", (void *)d_detach }, { NULL, NULL } };
static const WM M_DF[] = { { "*", (void *)d_make }, { NULL, NULL } };
static const WM M_DRS[] = { { "FromBuffer", (void *)d_frombuf }, { NULL, NULL } };
static HRESULT addb(DRW *d, const void *p, DWORD n, int swap)
{
    DWORD i;
    if (d->n + n > d->cap) { DWORD c = d->cap * 2 + n + 64; BYTE *q = (BYTE *)wrt_alloc(c); if (!q) return E_OUTOFMEMORY; if (d->b) memcpy(q, d->b, d->n); wrt_free(d->b); d->b = q; d->cap = c; }
    if (swap && d->big) for (i = 0; i < n; i++) d->b[d->n + i] = ((const BYTE *)p)[n - 1 - i]; else memcpy(d->b + d->n, p, n);
    d->n += n;
    return S_OK;
}
static HRESULT WINAPI d_w1(WF *t, BYTE b) { return addb(DD, &b, 1, 0); }
static HRESULT WINAPI d_w2(WF *t, WORD w) { return addb(DD, &w, 2, 1); }
static HRESULT WINAPI d_w4(WF *t, DWORD w) { return addb(DD, &w, 4, 1); }
static HRESULT WINAPI d_w8(WF *t, ULONGLONG w) { return addb(DD, &w, 8, 1); }
static HRESULT WINAPI d_wguid(WF *t, GUID g) { addb(DD, &g.Data1, 4, 1); addb(DD, &g.Data2, 2, 1); addb(DD, &g.Data3, 2, 1); return addb(DD, g.Data4, 8, 0); }
static HRESULT WINAPI d_wbytes(WF *t, DWORD n, const BYTE *b) { return addb(DD, b, n, 0); }
static HRESULT WINAPI d_wbuf(WF *t, void *u) { DWORD n, c; BYTE *b = buf_of(u, &n, &c); return b ? addb(DD, b, n, 0) : n ? E_INVALIDARG : S_OK; }
static HRESULT WINAPI d_wbuf2(WF *t, void *u, DWORD at, DWORD m) { DWORD n, c; BYTE *b = buf_of(u, &n, &c); if (at > n || m > n - at) return WE_BOUNDS; return b ? addb(DD, b + at, m, 0) : E_INVALIDARG; }
static HRESULT WINAPI d_meas(WF *t, HS s, DWORD *out) { UINT k; const WCHAR *w = hs_raw(s, &k); OUTP(DD->enc ? k : (DWORD)wrt_to8(w, (int)k, NULL)); }
static HRESULT WINAPI d_wstr(WF *t, HS s, DWORD *out) { DWORD n = 0; BYTE *b = encode(s, DD->enc, 0, &n); HRESULT hr = b ? addb(DD, b, n, 0) : E_OUTOFMEMORY; wrt_free(b); if (out) *out = DD->enc ? n / 2 : n; return hr; }
static HRESULT WINAPI d_store(WF *t, void **out)
{
    static const MIF *k; DRW *d = DD; HRESULT hr = S_OK; DWORD n = d->n; void *op = NULL; WO *b;
    if (!out) return E_POINTER;
    if (!d->s) hr = WE_ILLEGAL; else if (n) { if ((b = buf_new(d->b, n, n)) == NULL) return E_OUTOFMEMORY; hr = ((HRESULT (WINAPI *)(void *, void *, void **))VT(d->s)[6])(d->s, wo_def(b), &op); if (SUCCEEDED(hr) && op) { ((HRESULT (WINAPI *)(void *, DWORD *))VT(op)[10])(op, &n); RELEASE(op); } wo_rel(b); d->n = 0; }
    if (!k) k = wm_gen("Windows.Foundation.IAsyncOperation`1", "UInt32");
    return wa_readyx(k, WSS "DataWriterStoreOperation", hr, &n, out);
}
static HRESULT WINAPI d_flush(WF *t, void **out) { if (!DD->s) return WE_ILLEGAL; return ((HRESULT (WINAPI *)(void *, void **))VT(DD->s)[7])(DD->s, out); }
static const WM M_DW[] = { { "get_UnstoredBufferLength", (void *)d_left }, { "get_UnicodeEncoding", (void *)d_enc }, { "put_UnicodeEncoding", (void *)d_setenc }, { "get_ByteOrder", (void *)d_ord }, { "put_ByteOrder", (void *)d_setord }, { "WriteByte", (void *)d_w1 }, { "WriteBoolean", (void *)d_w1 }, { "WriteBytes", (void *)d_wbytes }, { "WriteBuffer#13", (void *)d_wbuf }, { "WriteBuffer#14", (void *)d_wbuf2 }, { "WriteGuid", (void *)d_wguid },
    { "WriteInt16", (void *)d_w2 }, { "WriteUInt16", (void *)d_w2 }, { "WriteInt32", (void *)d_w4 }, { "WriteUInt32", (void *)d_w4 }, { "WriteSingle", (void *)d_w4 }, { "WriteInt64", (void *)d_w8 }, { "WriteUInt64", (void *)d_w8 }, { "WriteDouble", (void *)d_w8 }, { "WriteDateTime", (void *)d_w8 }, { "WriteTimeSpan", (void *)d_w8 }, { "WriteString", (void *)d_wstr }, { "MeasureString", (void *)d_meas }, { "StoreAsync", (void *)d_store }, { "FlushAsync", (void *)d_flush }, { "DetachBuffer", (void *)d_detbuf }, { "DetachStream", (void *)d_detach }, { NULL, NULL } };

/* ---- CryptographicBuffer: bytes and their texts ------------------------------------------------------------------------------- */
static HRESULT WINAPI cb_cmp(WF *t, void *a, void *b, BYTE *out) { DWORD n, m, c; BYTE *p = buf_of(a, &n, &c), *q = buf_of(b, &m, &c); (void)t; OUTP((BYTE)(n == m && (!n || !memcmp(p, q, n)))); }
static HRESULT rnd(void *p, DWORD n) { typedef BOOLEAN (WINAPI *P)(void *, ULONG); P f = (P)wrt_shim("SystemFunction036"); return f && f(p, n) ? S_OK : E_FAIL; }
static HRESULT WINAPI cb_rand(WF *t, DWORD n, void **out) { WO *o; HRESULT hr; (void)t; if (!out) return E_POINTER; *out = NULL; if ((o = buf_new(NULL, n, n)) == NULL) return E_OUTOFMEMORY; if (FAILED(hr = rnd(((BFR *)o->d)->b, n))) { wo_rel(o); return hr; } return wo_out(o, out); }
static HRESULT WINAPI cb_randn(WF *t, DWORD *out) { (void)t; return out ? rnd(out, 4) : E_POINTER; }
static HRESULT WINAPI cb_from(WF *t, DWORD n, const BYTE *b, void **out) { (void)t; if (!out) return E_POINTER; *out = NULL; return wo_out(buf_new(b, n, n), out); }
static HRESULT WINAPI cb_to(WF *t, void *u, DWORD *n, BYTE **out) { DWORD k, c; BYTE *b = buf_of(u, &k, &c); (void)t; if (!n || !out) return E_POINTER; *n = 0; if ((*out = (BYTE *)wrt_com(k + 1)) == NULL) return E_OUTOFMEMORY; if (k) memcpy(*out, b, k); *n = k; return S_OK; }
static int hx(WCHAR c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static HRESULT WINAPI cb_unhex(WF *t, HS s, void **out) { UINT n, i; const WCHAR *w = hs_raw(s, &n); WO *o; (void)t; if (!out) return E_POINTER; *out = NULL; if (n & 1) return E_INVALIDARG; if ((o = buf_new(NULL, n / 2, n / 2)) == NULL) return E_OUTOFMEMORY; for (i = 0; i < n; i += 2) { int a = hx(w[i]), b = hx(w[i + 1]); if (a < 0 || b < 0) { wo_rel(o); return E_INVALIDARG; } ((BFR *)o->d)->b[i / 2] = (BYTE)(a << 4 | b); } return wo_out(o, out); }
static HRESULT WINAPI cb_hex(WF *t, void *u, HS *out) { static const char d[] = "0123456789abcdef"; DWORD n, c, i; BYTE *b = buf_of(u, &n, &c); WCHAR *w; (void)t; if (!out) return E_POINTER; if ((w = (WCHAR *)wrt_alloc(n * 4 + 2)) == NULL) return E_OUTOFMEMORY; for (i = 0; i < n; i++) { w[2 * i] = (WCHAR)d[b[i] >> 4]; w[2 * i + 1] = (WCHAR)d[b[i] & 15]; } *out = hs_new(w, (int)(2 * n)); wrt_free(w); return S_OK; }
static HRESULT WINAPI cb_un64(WF *t, HS s, void **out)
{
    UINT n, i; const WCHAR *w = hs_raw(s, &n); WO *o; BFR *b; DWORD v = 0; int k = 0; (void)t;
    if (!out) return E_POINTER;
    *out = NULL; if ((o = buf_new(NULL, 0, n / 4 * 3 + 3)) == NULL) return E_OUTOFMEMORY;
    b = (BFR *)o->d;
    for (i = 0; i < n; i++) { WCHAR c = w[i]; int q = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : c == '=' ? -2 : c <= ' ' ? -3 : -1; if (q == -3) continue; if (q == -2) break; if (q < 0) { wo_rel(o); return E_INVALIDARG; } v = v << 6 | (DWORD)q; k += 6; if (k >= 8) { k -= 8; b->b[b->len++] = (BYTE)(v >> k); } }
    return wo_out(o, out);
}
static HRESULT WINAPI cb_64(WF *t, void *u, HS *out)
{
    static const char d[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; DWORD n, c, i, k = 0; BYTE *b = buf_of(u, &n, &c); WCHAR *w; (void)t;
    if (!out) return E_POINTER; if ((w = (WCHAR *)wrt_alloc((n / 3 + 2) * 8)) == NULL) return E_OUTOFMEMORY;
    for (i = 0; i < n; i += 3) { DWORD v = (DWORD)b[i] << 16 | (i + 1 < n ? (DWORD)b[i + 1] << 8 : 0) | (i + 2 < n ? b[i + 2] : 0); w[k++] = (WCHAR)d[v >> 18]; w[k++] = (WCHAR)d[v >> 12 & 63]; w[k++] = i + 1 < n ? (WCHAR)d[v >> 6 & 63] : (WCHAR)'='; w[k++] = i + 2 < n ? (WCHAR)d[v & 63] : (WCHAR)'='; }
    *out = hs_new(w, (int)k); wrt_free(w);
    return S_OK;
}
static HRESULT WINAPI cb_s2b(WF *t, HS s, int enc, void **out) { DWORD n = 0; BYTE *b = encode(s, enc, 0, &n); (void)t; if (!out) return E_POINTER; *out = NULL; if (!b) return E_OUTOFMEMORY; { WO *o = buf_new(b, n, n); wrt_free(b); return wo_out(o, out); } }
static HRESULT WINAPI cb_b2s(WF *t, int enc, void *u, HS *out) { DWORD n, c; BYTE *b = buf_of(u, &n, &c); (void)t; if (!out) return E_POINTER; *out = NULL; if (!b) return S_OK; if (!enc) { WCHAR *w = (WCHAR *)wrt_alloc(n * 2 + 2); if (!w) return E_OUTOFMEMORY; *out = hs_new(w, wrt_utf8(b, (int)n, w)); wrt_free(w); } else *out = decode(b, n, enc); return S_OK; }
static const WM M_CB[] = { { "Compare", (void *)cb_cmp }, { "GenerateRandom", (void *)cb_rand }, { "GenerateRandomNumber", (void *)cb_randn }, { "CreateFromByteArray", (void *)cb_from }, { "CopyToByteArray", (void *)cb_to }, { "DecodeFromHexString", (void *)cb_unhex }, { "EncodeToHexString", (void *)cb_hex }, { "DecodeFromBase64String", (void *)cb_un64 }, { "EncodeToBase64String", (void *)cb_64 }, { "ConvertStringToBinary", (void *)cb_s2b }, { "ConvertBinaryToString", (void *)cb_b2s }, { NULL, NULL } };

const WI wrt_i_stor[] = {
    { WSS "IBuffer", M_BU, 0 }, { WSS "IBufferFactory", M_BUF, 0 }, { WSS "IRandomAccessStream", M_RS, 0 }, { WSS "IInputStream", M_IS, 0 }, { WSS "IOutputStream", M_OS, 0 }, { "Windows.Foundation.IClosable", M_CL, 0 }, { "Windows.Storage.IStorageFolder", M_FO, 0 }, { "Windows.Storage.IStorageFolder2", M_FO2, 0 }, { "Windows.Storage.IStorageFolderStatics", M_FOS, 0 }, { "Windows.Storage.IStorageItem", M_SI, 0 }, { "Windows.Storage.IStorageItem2", M_SI2, 0 },
    { "Windows.Storage.IStorageFile", M_FI, 0 }, { "Windows.Storage.IStorageFile2", M_FI2, 0 }, { WSS "IInputStreamReference", M_ISR, 0 }, { WSS "IRandomAccessStreamReference", M_RSR, 0 }, { "Windows.Storage.IStorageFilePropertiesWithAvailability", M_FAV, 0 }, { "Windows.Storage.IStorageFileStatics", M_FIS, 0 }, { WSS "IContentTypeProvider", M_CT, 0 },
    { "Windows.Storage.IFileIOStatics", M_IO, 0 }, { "Windows.Storage.IPathIOStatics", M_IO, 0 }, { WSS "IDataReader", M_DR, 0 }, { WSS "IDataReaderFactory", M_DF, 0 }, { WSS "IDataReaderStatics", M_DRS, 0 }, { WSS "IDataWriter", M_DW, 0 }, { WSS "IDataWriterFactory", M_DF, 0 }, { "Windows.Security.Cryptography.ICryptographicBufferStatics", M_CB, 0 }, { NULL, NULL, 0 } };
const WC wrt_c_stor[] = { { WSS "InMemoryRandomAccessStream", ms_init, 0 }, { WSS "DataReader", d_init, 0 }, { WSS "DataWriter", d_init, 0 }, { NULL, NULL, 0 } };
const WX wrt_x_stor[] = { { WSS "Buffer", { 0x905A0FEF, 0xBC53, 0x11DF, { 0x8C, 0x49, 0x00, 0x1E, 0x4F, 0xC6, 0x86, 0xDA } }, V_BX }, { NULL } };
