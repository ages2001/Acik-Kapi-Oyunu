/*
 * shimapi70.c - RetroExtender shim: IMM32 input-context locks and
 *               SHCreateStreamOnFile for systems that have neither
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Found by checking the imports of the ReactOS runtime DLLs REXLDR and
 * REXSETUP put beside programs on Windows NT 3.1 (no IMM32, no SHLWAPI)
 * against REXSHIM: COMCTL32 imports ImmLockIMC / ImmUnlockIMC (measured: the
 * loader's "Entry Point Not Found" box for Mozilla's Firefox installer on
 * NT 3.1), GDI+ imports SHCreateStreamOnFileW.
 *
 *   ImmLockIMC / ImmUnlockIMC / ImmGetIMCLockCount, ImmLockIMCC /
 *   ImmUnlockIMCC / ImmGetIMCCLockCount / ImmGetIMCCSize / ImmCreateIMCC /
 *   ImmDestroyIMCC / ImmReSizeIMCC: the system's where IMM32 is there; else
 *   there is no input method and ImmGetContext gives no context, so a
 *   context lock has nothing to lock (NULL / FALSE / 0, ERROR_INVALID_HANDLE),
 *   and the component memory blocks are plain movable global memory, as in
 *   IMM32.
 *   SHCreateStreamOnFileA / W / Ex: an IStream on a file (Read, Write, Seek,
 *   SetSize, CopyTo, Commit, Revert, Lock/UnlockRegion, Stat, Clone), with
 *   the STGM access, sharing and create modes; the system's where SHLWAPI
 *   has it.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
static FARPROC host70(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = rexsh_host_lib(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define IMM70(fn) host70("IMM32.DLL", fn)

/* ---- IMM32 ----------------------------------------------------------------- */
REXAPI LPVOID WINAPI rex_ImmLockIMC(HANDLE imc)
{
    typedef LPVOID (WINAPI *P)(HANDLE);
    P h = (P)IMM70("ImmLockIMC");
    if (h) return h(imc);
    SetLastError(ERROR_INVALID_HANDLE);                /* no input method: no context exists */
    return NULL;
}
REXAPI BOOL WINAPI rex_ImmUnlockIMC(HANDLE imc)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P h = (P)IMM70("ImmUnlockIMC");
    if (h) return h(imc);
    SetLastError(ERROR_INVALID_HANDLE);
    return FALSE;
}
REXAPI DWORD WINAPI rex_ImmGetIMCLockCount(HANDLE imc)
{
    typedef DWORD (WINAPI *P)(HANDLE);
    P h = (P)IMM70("ImmGetIMCLockCount");
    if (h) return h(imc);
    return 0;
}
REXAPI HANDLE WINAPI rex_ImmCreateIMCC(DWORD size)
{
    typedef HANDLE (WINAPI *P)(DWORD);
    P h = (P)IMM70("ImmCreateIMCC");
    if (h) return h(size);
    return GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size ? size : 1);
}
REXAPI HANDLE WINAPI rex_ImmDestroyIMCC(HANDLE c)
{
    typedef HANDLE (WINAPI *P)(HANDLE);
    P h = (P)IMM70("ImmDestroyIMCC");
    if (h) return h(c);
    return GlobalFree(c);
}
REXAPI LPVOID WINAPI rex_ImmLockIMCC(HANDLE c)
{
    typedef LPVOID (WINAPI *P)(HANDLE);
    P h = (P)IMM70("ImmLockIMCC");
    if (h) return h(c);
    return c ? GlobalLock(c) : NULL;
}
REXAPI BOOL WINAPI rex_ImmUnlockIMCC(HANDLE c)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P h = (P)IMM70("ImmUnlockIMCC");
    if (h) return h(c);
    return c ? GlobalUnlock(c) : FALSE;
}
REXAPI DWORD WINAPI rex_ImmGetIMCCLockCount(HANDLE c)
{
    typedef DWORD (WINAPI *P)(HANDLE);
    P h = (P)IMM70("ImmGetIMCCLockCount");
    if (h) return h(c);
    return c ? (GlobalFlags(c) & GMEM_LOCKCOUNT) : 0;
}
REXAPI DWORD WINAPI rex_ImmGetIMCCSize(HANDLE c)
{
    typedef DWORD (WINAPI *P)(HANDLE);
    P h = (P)IMM70("ImmGetIMCCSize");
    if (h) return h(c);
    return c ? (DWORD)GlobalSize(c) : 0;
}
REXAPI HANDLE WINAPI rex_ImmReSizeIMCC(HANDLE c, DWORD size)
{
    typedef HANDLE (WINAPI *P)(HANDLE, DWORD);
    P h = (P)IMM70("ImmReSizeIMCC");
    if (h) return h(c, size);
    return c ? GlobalReAlloc(c, size ? size : 1, GMEM_ZEROINIT) : NULL;
}

/* ---- SHCreateStreamOnFile ------------------------------------------------- */
static const GUID iid70_unk  = { 0x00000000, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid70_seq  = { 0x0c733a30, 0x2a1c, 0x11ce, { 0xad, 0xe5, 0x00, 0xaa, 0x00, 0x44, 0x77, 0x3d } };
static const GUID iid70_strm = { 0x0000000c, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };

typedef struct {
    void **vt; LONG refs; HANDLE f; DWORD mode; WCHAR name[MAX_PATH];
} F70;
typedef struct { LPWSTR name; DWORD type; ULARGE_INTEGER size; FILETIME m, c, a; DWORD mode, locks; GUID clsid; DWORD state, res; } ST70;

static HRESULT werr70(void) { DWORD e = GetLastError(); return e ? HRESULT_FROM_WIN32(e) : E_FAIL; }
static HRESULT WINAPI s_qi(F70 *o, const GUID *i, void **out)
{
    if (!out) return E_POINTER;
    if (!memcmp(i, &iid70_unk, sizeof(GUID)) || !memcmp(i, &iid70_seq, sizeof(GUID)) || !memcmp(i, &iid70_strm, sizeof(GUID))) {
        *out = o; InterlockedIncrement(&o->refs); return S_OK;
    }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI s_add(F70 *o) { return (ULONG)InterlockedIncrement(&o->refs); }
static ULONG WINAPI s_rel(F70 *o)
{
    LONG n = InterlockedDecrement(&o->refs);
    if (!n) { CloseHandle(o->f); HeapFree(GetProcessHeap(), 0, o); }
    return (ULONG)n;
}
static HRESULT WINAPI s_read(F70 *o, void *b, ULONG n, ULONG *got)
{
    DWORD r = 0;
    if (!b) return STG_E_INVALIDPOINTER;
    if (!ReadFile(o->f, b, n, &r, NULL)) { if (got) *got = 0; return werr70(); }
    if (got) *got = r;
    return r < n ? S_FALSE : S_OK;
}
static HRESULT WINAPI s_write(F70 *o, const void *b, ULONG n, ULONG *put)
{
    DWORD w = 0;
    if (!b) return STG_E_INVALIDPOINTER;
    if (!WriteFile(o->f, b, n, &w, NULL)) { if (put) *put = 0; return werr70(); }
    if (put) *put = w;
    return w < n ? STG_E_MEDIUMFULL : S_OK;
}
static HRESULT WINAPI s_seek(F70 *o, LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER *pos)
{
    LONG hi = move.HighPart; DWORD lo;
    if (origin > 2) return STG_E_INVALIDFUNCTION;
    SetLastError(0);
    lo = SetFilePointer(o->f, (LONG)move.LowPart, &hi, origin);
    if (lo == 0xFFFFFFFFUL && GetLastError()) return STG_E_INVALIDFUNCTION;
    if (pos) { pos->LowPart = lo; pos->HighPart = (DWORD)hi; }
    return S_OK;
}
static HRESULT WINAPI s_setsize(F70 *o, ULARGE_INTEGER size)
{
    LONG oh = 0, hi = (LONG)size.HighPart; DWORD ol;
    ol = SetFilePointer(o->f, 0, &oh, FILE_CURRENT);
    if (SetFilePointer(o->f, (LONG)size.LowPart, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError()) return werr70();
    if (!SetEndOfFile(o->f)) return werr70();
    SetFilePointer(o->f, (LONG)ol, &oh, FILE_BEGIN);
    return S_OK;
}
static HRESULT WINAPI s_copyto(F70 *o, void *to, ULARGE_INTEGER cb, ULARGE_INTEGER *rd, ULARGE_INTEGER *wr)
{
    typedef HRESULT (WINAPI *W)(void *, const void *, ULONG, ULONG *);
    BYTE *buf; ULONGLONG left = ((ULONGLONG)cb.HighPart << 32) | cb.LowPart, tr = 0, tw = 0; HRESULT hr = S_OK;
    if (!to) return STG_E_INVALIDPOINTER;
    buf = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 32768);
    if (!buf) return E_OUTOFMEMORY;
    while (left) {
        DWORD n = left > 32768 ? 32768 : (DWORD)left, r = 0; ULONG w = 0;
        if (!ReadFile(o->f, buf, n, &r, NULL)) { hr = werr70(); break; }
        if (!r) break;
        tr += r;
        hr = ((W)(*(void ***)to)[4])(to, buf, r, &w);
        tw += w;
        if (hr < 0) break;
        left -= r;
    }
    HeapFree(GetProcessHeap(), 0, buf);
    if (rd) { rd->LowPart = (DWORD)tr; rd->HighPart = (DWORD)(tr >> 32); }
    if (wr) { wr->LowPart = (DWORD)tw; wr->HighPart = (DWORD)(tw >> 32); }
    return hr < 0 ? hr : S_OK;
}
static HRESULT WINAPI s_commit(F70 *o, DWORD fl) { (void)fl; return FlushFileBuffers(o->f) || (o->mode & 3) == 0 ? S_OK : werr70(); }
static HRESULT WINAPI s_revert(F70 *o) { (void)o; return S_OK; }
static HRESULT WINAPI s_lock(F70 *o, ULARGE_INTEGER off, ULARGE_INTEGER cb, DWORD t)
{
    (void)t;
    return LockFile(o->f, off.LowPart, off.HighPart, cb.LowPart, cb.HighPart) ? S_OK : STG_E_LOCKVIOLATION;
}
static HRESULT WINAPI s_unlock(F70 *o, ULARGE_INTEGER off, ULARGE_INTEGER cb, DWORD t)
{
    (void)t;
    return UnlockFile(o->f, off.LowPart, off.HighPart, cb.LowPart, cb.HighPart) ? S_OK : STG_E_LOCKVIOLATION;
}
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                                  /* shimapi11.c */
static HRESULT WINAPI s_stat(F70 *o, ST70 *st, DWORD fl)
{
    BY_HANDLE_FILE_INFORMATION bi;
    if (!st) return STG_E_INVALIDPOINTER;
    memset(st, 0, sizeof *st);
    if (!GetFileInformationByHandle(o->f, &bi)) return werr70();
    st->type = 2;                                      /* STGTY_STREAM */
    st->size.LowPart = bi.nFileSizeLow; st->size.HighPart = bi.nFileSizeHigh;
    st->m = bi.ftLastWriteTime; st->c = bi.ftCreationTime; st->a = bi.ftLastAccessTime;
    st->mode = o->mode; st->locks = 1;                 /* LOCK_WRITE */
    if (!(fl & 1)) {                                   /* STATFLAG_NONAME not set: the name */
        const WCHAR *n = o->name + lstrlenW(o->name); int L;
        while (n > o->name && n[-1] != '\\') n--;
        L = lstrlenW(n);
        st->name = (LPWSTR)rex_CoTaskMemAlloc((SIZE_T)(L + 1) * sizeof(WCHAR));
        if (st->name) memcpy(st->name, n, (L + 1) * sizeof(WCHAR));
    }
    return S_OK;
}
static HRESULT WINAPI s_clone(F70 *o, void **out) { (void)o; if (out) *out = NULL; return E_NOTIMPL; }   /* as SHLWAPI's */
static void *vt70[] = { (void *)s_qi, (void *)s_add, (void *)s_rel, (void *)s_read, (void *)s_write, (void *)s_seek,
                        (void *)s_setsize, (void *)s_copyto, (void *)s_commit, (void *)s_revert, (void *)s_lock,
                        (void *)s_unlock, (void *)s_stat, (void *)s_clone };

static HRESULT open70(LPCWSTR file, DWORD mode, DWORD attrs, BOOL create, void **out)
{
    DWORD acc, share, disp; HANDLE f; F70 *o;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!file) return E_INVALIDARG;
    switch (mode & 3) {
    case 0: acc = GENERIC_READ; break;
    case 1: acc = GENERIC_WRITE; break;
    case 2: acc = GENERIC_READ | GENERIC_WRITE; break;
    default: return E_INVALIDARG;
    }
    switch (mode & 0x70) {
    case 0x10: share = 0; break;                                         /* EXCLUSIVE */
    case 0x20: share = FILE_SHARE_READ; break;                           /* DENY_WRITE */
    case 0x30: share = FILE_SHARE_WRITE; break;                          /* DENY_READ */
    default: share = FILE_SHARE_READ | FILE_SHARE_WRITE; break;          /* DENY_NONE, or nothing said */
    }
    if (mode & 0x1000) disp = CREATE_ALWAYS;                             /* STGM_CREATE */
    else disp = create ? CREATE_NEW : OPEN_EXISTING;                     /* FAILIFTHERE */
    if (GetVersion() & 0x80000000UL) {
        char a[MAX_PATH];
        if (!WideCharToMultiByte(CP_ACP, 0, file, -1, a, sizeof a, NULL, NULL)) return E_INVALIDARG;
        f = CreateFileA(a, acc, share, NULL, disp, attrs ? attrs : FILE_ATTRIBUTE_NORMAL, NULL);
    } else f = CreateFileW(file, acc, share, NULL, disp, attrs ? attrs : FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return werr70();
    o = (F70 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *o);
    if (!o) { CloseHandle(f); return E_OUTOFMEMORY; }
    o->vt = vt70; o->refs = 1; o->f = f; o->mode = mode;
    { int i = 0; while (i < MAX_PATH - 1 && file[i]) { o->name[i] = file[i]; i++; } o->name[i] = 0; }   /* no lstrcpynW on NT 3.1 */
    *out = o;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SHCreateStreamOnFileEx(LPCWSTR file, DWORD mode, DWORD attrs, BOOL create, void *tmpl, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, DWORD, DWORD, BOOL, void *, void **);
    P h = (P)host70("SHLWAPI.DLL", "SHCreateStreamOnFileEx");
    if (h) return h(file, mode, attrs, create, tmpl, out);
    if (tmpl) { if (out) *out = NULL; return E_INVALIDARG; }   /* as SHLWAPI: no templates */
    return open70(file, mode, attrs, create, out);
}
REXAPI HRESULT WINAPI rex_SHCreateStreamOnFileW(LPCWSTR file, DWORD mode, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, DWORD, void **);
    P h = (P)host70("SHLWAPI.DLL", "SHCreateStreamOnFileW");
    if (h) return h(file, mode, out);
    return open70(file, mode, 0, FALSE, out);
}
REXAPI HRESULT WINAPI rex_SHCreateStreamOnFileA(LPCSTR file, DWORD mode, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCSTR, DWORD, void **);
    P h = (P)host70("SHLWAPI.DLL", "SHCreateStreamOnFileA");
    WCHAR w[MAX_PATH];
    if (h) return h(file, mode, out);
    if (!file || !MultiByteToWideChar(CP_ACP, 0, file, -1, w, MAX_PATH)) { if (out) *out = NULL; return E_INVALIDARG; }
    return open70(w, mode, 0, FALSE, out);
}
