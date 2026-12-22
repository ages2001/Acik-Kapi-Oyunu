/*
 * shimapi242.c - RetroExtender shim, batch 242: HeapFree of nothing, and
 *                functions of NTDLL the ReactOS runtime DLLs use, on
 *                Windows 95 / 98 / ME
 * by ages2001
 *
 * HeapFree(heap, 0, NULL) does nothing on Windows NT and returns TRUE; the
 * runtime DLLs and many programs rely on it.  Windows 95 takes the block's
 * header from address -4: an access violation KERNEL32 handles itself.  Two
 * things are wrong with that (measured with Notepad++ 8.9.9.1): it costs far
 * more than the call, for every single one; and the exception is raised on
 * the stack of the caller, where it needs room that is there already - the
 * pages below are only committed when they are touched, which the exception
 * dispatcher itself cannot do.  In a new thread, whose stack has one page,
 * the program ended with "invalid page fault in KERNEL32.DLL at bff858cd".
 *
 * NTDLL.DLL of Windows 9x exports some forty functions; the ReactOS / Wine
 * DLLs beside a program import more (REXNET.DLL: NtQuerySystemTime,
 * RtlCompareString, RtlInitString - it did not load, error 31; RPCRT4, OLE32,
 * MSI, SETUPAPI the others).  They are made of KERNEL32's here.  Where the
 * system has the function (every Windows NT) it is not taken over.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
typedef LONG NTST;
#define ST_OK        ((NTST)0)
#define ST_TIMEOUT   ((NTST)0x00000102L)
#define ST_PENDING   ((NTST)0x00000103L)
#define ST_ALERTED   ((NTST)0x000000C0L)          /* STATUS_USER_APC */
#define ST_NOTSUPP   ((NTST)0xC00000BBL)
#define ST_INVPARAM  ((NTST)0xC000000DL)
typedef struct { USHORT Length, MaximumLength; char *Buffer; } STR242;
typedef struct { USHORT Length, MaximumLength; WCHAR *Buffer; } USTR242;
typedef struct { ULONG Length; HANDLE Root; USTR242 *Name; ULONG Attr; void *sd, *sq; } OA242;
typedef struct { NTST Status; ULONG_PTR Information; } IOSB242;

BOOL WINAPI rex_ReadFile(HANDLE h, LPVOID buf, DWORD n, LPDWORD got, LPOVERLAPPED ov);                 /* shimapi26.c */
BOOL WINAPI rex_WriteFile(HANDLE h, LPCVOID buf, DWORD n, LPDWORD put, LPOVERLAPPED ov);
BOOL WINAPI rex_ConnectNamedPipe(HANDLE h, LPOVERLAPPED ov);
BOOL WINAPI rex_DeviceIoControl(HANDLE h, DWORD code, LPVOID in, DWORD ni, LPVOID out, DWORD no, LPDWORD got, LPOVERLAPPED ov);
BOOL WINAPI rex_CancelIo(HANDLE h);                                                                    /* shimapi11.c */
BOOL WINAPI rex_DisconnectNamedPipe(HANDLE h);                                                         /* shimapi30.c */
BOOL WINAPI rex_PeekNamedPipe(HANDLE h, LPVOID buf, DWORD n, LPDWORD got, LPDWORD avail, LPDWORD left);
BOOL WINAPI rex_TransactNamedPipe(HANDLE h, LPVOID in, DWORD ni, LPVOID out, DWORD no, LPDWORD got, LPOVERLAPPED ov);

static int is9x242(void) { return (GetVersion() & 0x80000000UL) != 0; }
static NTST st242(DWORD e)
{
    static const struct { DWORD e; DWORD s; } M[] = {
        { ERROR_SUCCESS, 0 }, { ERROR_INVALID_HANDLE, 0xC0000008 }, { ERROR_ACCESS_DENIED, 0xC0000022 }, { ERROR_NOT_ENOUGH_MEMORY, 0xC0000017 },
        { ERROR_OUTOFMEMORY, 0xC0000017 }, { ERROR_INVALID_PARAMETER, 0xC000000D }, { ERROR_FILE_NOT_FOUND, 0xC0000034 }, { ERROR_PATH_NOT_FOUND, 0xC000003A },
        { ERROR_HANDLE_EOF, 0xC0000011 }, { ERROR_BROKEN_PIPE, 0xC000014B }, { ERROR_NO_DATA, 0xC00000B1 }, { ERROR_PIPE_NOT_CONNECTED, 0xC00000B0 },
        { ERROR_PIPE_CONNECTED, 0xC00000B2 }, { ERROR_PIPE_LISTENING, 0xC00000B3 }, { ERROR_PIPE_BUSY, 0xC00000AC }, { ERROR_BAD_PIPE, 0xC00000AD },
        { ERROR_MORE_DATA, 0x80000005 }, { ERROR_IO_PENDING, 0x00000103 }, { ERROR_OPERATION_ABORTED, 0xC0000120 }, { ERROR_NOT_SUPPORTED, 0xC00000BB },
        { ERROR_CALL_NOT_IMPLEMENTED, 0xC0000002 }, { ERROR_INVALID_FUNCTION, 0xC0000010 }, { ERROR_SEM_TIMEOUT, 0xC00000B5 }, { ERROR_SHARING_VIOLATION, 0xC0000043 },
        { ERROR_LOCK_VIOLATION, 0xC0000054 }, { ERROR_DISK_FULL, 0xC000007F }, { ERROR_ALREADY_EXISTS, 0x40000000 }, { ERROR_NETNAME_DELETED, 0xC000020C } };
    int i;
    for (i = 0; i < (int)(sizeof M / sizeof M[0]); i++) if (M[i].e == e) return (NTST)M[i].s;
    return (NTST)0xC0000001UL;                                                                         /* STATUS_UNSUCCESSFUL */
}

/* ---- the heap ------------------------------------------------------------------------------------ */
REXAPI BOOL WINAPI rex_HeapFree(HANDLE h, DWORD f, LPVOID p) { return p ? HeapFree(h, f, p) : TRUE; }

/* ---- strings, SIDs, time -------------------------------------------------------------------------- */
REXAPI void WINAPI rex_RtlInitString(STR242 *s, const char *t)
{
    int n = t ? lstrlenA(t) : 0;
    if (n > 0xFFFE) n = 0xFFFE;
    s->Buffer = (char *)t; s->Length = (USHORT)n; s->MaximumLength = (USHORT)(t ? n + 1 : 0);
}
static int up242(BYTE c) { return c >= 'a' && c <= 'z' ? c - 32 : c >= 0x80 ? (BYTE)(ULONG_PTR)CharUpperA((LPSTR)(ULONG_PTR)c) : c; }
REXAPI LONG WINAPI rex_RtlCompareString(const STR242 *a, const STR242 *b, BOOLEAN ci)
{
    int i, n = a->Length < b->Length ? a->Length : b->Length;
    for (i = 0; i < n; i++) {
        int x = (BYTE)a->Buffer[i], y = (BYTE)b->Buffer[i];
        if (ci) { x = up242((BYTE)x); y = up242((BYTE)y); }
        if (x != y) return x - y;
    }
    return (LONG)a->Length - (LONG)b->Length;
}
REXAPI BOOLEAN WINAPI rex_RtlEqualString(const STR242 *a, const STR242 *b, BOOLEAN ci)
{ return (BOOLEAN)(a->Length == b->Length && !rex_RtlCompareString(a, b, ci)); }
REXAPI ULONG WINAPI rex_RtlLengthSid(const BYTE *sid) { return 8 + 4 * (ULONG)sid[1]; }
REXAPI NTST WINAPI rex_NtQuerySystemTime(LARGE_INTEGER *t)
{
    SYSTEMTIME s; FILETIME f;
    if (!t) return ST_INVPARAM;
    GetSystemTime(&s); SystemTimeToFileTime(&s, &f);
    ((DWORD *)t)[0] = f.dwLowDateTime; ((DWORD *)t)[1] = f.dwHighDateTime;
    return ST_OK;
}

/* ---- handles, waiting ------------------------------------------------------------------------------ */
REXAPI NTST WINAPI rex_NtClose(HANDLE h) { return CloseHandle(h) ? ST_OK : st242(GetLastError()); }
static DWORD ms242(const LARGE_INTEGER *t)                  /* NULL: for ever; below zero: from now on, in 100 ns; else a time */
{
    LONGLONG v; LARGE_INTEGER now;
    if (!t) return INFINITE;
    memcpy(&v, t, 8);
    if (v > 0) { LONGLONG n; rex_NtQuerySystemTime(&now); memcpy(&n, &now, 8); v = n - v; if (v >= 0) return 0; }
    v = -v;
    v = (v + 9999) / 10000;
    return v >= (LONGLONG)0xFFFFFFFEUL ? 0xFFFFFFFEUL : (DWORD)v;
}
REXAPI NTST WINAPI rex_NtWaitForSingleObject(HANDLE h, BOOLEAN alert, const LARGE_INTEGER *t)
{
    DWORD r = WaitForSingleObjectEx(h, ms242(t), alert);
    if (r == WAIT_FAILED) return st242(GetLastError());
    return r == WAIT_TIMEOUT ? ST_TIMEOUT : r == WAIT_IO_COMPLETION ? ST_ALERTED : (NTST)r;
}
REXAPI NTST WINAPI rex_NtDelayExecution(BOOLEAN alert, const LARGE_INTEGER *t) { return SleepEx(ms242(t), alert) ? ST_ALERTED : ST_OK; }

/* ---- sections ---------------------------------------------------------------------------------------- */
REXAPI NTST WINAPI rex_NtCreateSection(HANDLE *out, ACCESS_MASK acc, const OA242 *oa, const LARGE_INTEGER *max, ULONG prot, ULONG attr, HANDLE file)
{
    SECURITY_ATTRIBUTES sa; char name[MAX_PATH]; const char *n = NULL; int k = 0, i; DWORD hi = 0, lo = 0;
    (void)acc;
    if (!out) return ST_INVPARAM;
    *out = NULL;
    if (attr & 0x01000000UL) return ST_NOTSUPP;                        /* SEC_IMAGE: no image sections on 9x */
    if (oa && oa->Name && oa->Name->Length) {
        for (i = 0; i < oa->Name->Length / 2 && k < MAX_PATH - 1; i++) name[k++] = (char)(oa->Name->Buffer[i] < 0x80 ? oa->Name->Buffer[i] : '_');
        name[k] = 0; n = name;
        for (i = 0; name[i]; i++) if (name[i] == '\\') n = name + i + 1;      /* \BaseNamedObjects\<name> */
    }
    if (max) { lo = ((const DWORD *)max)[0]; hi = ((const DWORD *)max)[1]; }
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = oa && (oa->Attr & 2) != 0;      /* OBJ_INHERIT */
    SetLastError(0);
    *out = CreateFileMappingA(file ? file : INVALID_HANDLE_VALUE, &sa, prot | (attr & 0x0F000000UL & ~0x08000000UL), hi, lo, n);
    if (!*out) return st242(GetLastError());
    if (GetLastError() == ERROR_ALREADY_EXISTS && !(oa && (oa->Attr & 0x80) /* OBJ_OPENIF */)) { CloseHandle(*out); *out = NULL; return (NTST)0xC0000035UL; }
    return ST_OK;
}

/* ---- files and pipes: every call ends before it returns ------------------------------------------------- */
typedef void (WINAPI *APC242)(void *ctx, IOSB242 *io, ULONG res);
static NTST end242(BOOL ok, DWORD n, HANDLE ev, APC242 apc, void *ctx, IOSB242 *io)
{
    NTST s = ok ? ST_OK : st242(GetLastError());
    if (io) { io->Status = s; io->Information = n; }
    if (s == ST_OK || s == (NTST)0x80000005UL) { if (ev) SetEvent(ev); if (apc) apc(ctx, io, 0); }
    return s;
}
REXAPI NTST WINAPI rex_NtReadFile(HANDLE h, HANDLE ev, APC242 apc, void *ctx, IOSB242 *io, void *buf, ULONG n, const LARGE_INTEGER *off, ULONG *key)
{
    DWORD got = 0; BOOL ok; (void)key;
    if (ev) ResetEvent(ev);
    if (off && ((const LONG *)off)[1] >= 0) { LONG hi = ((const LONG *)off)[1]; SetFilePointer(h, ((const LONG *)off)[0], &hi, FILE_BEGIN); }
    ok = rex_ReadFile(h, buf, n, &got, NULL);
    if (ok && !got && n && GetFileType(h) == FILE_TYPE_DISK) { SetLastError(ERROR_HANDLE_EOF); ok = FALSE; }
    return end242(ok, got, ev, apc, ctx, io);
}
REXAPI NTST WINAPI rex_NtWriteFile(HANDLE h, HANDLE ev, APC242 apc, void *ctx, IOSB242 *io, const void *buf, ULONG n, const LARGE_INTEGER *off, ULONG *key)
{
    DWORD put = 0; BOOL ok; (void)key;
    if (ev) ResetEvent(ev);
    if (off && ((const LONG *)off)[1] >= 0) { LONG hi = ((const LONG *)off)[1]; SetFilePointer(h, ((const LONG *)off)[0], &hi, FILE_BEGIN); }
    ok = rex_WriteFile(h, buf, n, &put, NULL);
    return end242(ok, put, ev, apc, ctx, io);
}
REXAPI NTST WINAPI rex_NtFsControlFile(HANDLE h, HANDLE ev, APC242 apc, void *ctx, IOSB242 *io, ULONG code, void *in, ULONG ni, void *out, ULONG no)
{
    DWORD got = 0; BOOL ok;
    if (ev) ResetEvent(ev);
    switch (code) {
    case 0x110004: ok = rex_DisconnectNamedPipe(h); break;                                               /* FSCTL_PIPE_DISCONNECT */
    case 0x110008: ok = rex_ConnectNamedPipe(h, NULL); if (!ok && GetLastError() == ERROR_PIPE_CONNECTED) { if (io) { io->Status = st242(ERROR_PIPE_CONNECTED); io->Information = 0; } return st242(ERROR_PIPE_CONNECTED); } break;      /* LISTEN */
    case 0x11400C: {                                                                                     /* PEEK: state, bytes there, messages, length, data */
        DWORD *d = (DWORD *)out, avail = 0, left = 0;
        if (no < 16) return ST_INVPARAM;
        ok = rex_PeekNamedPipe(h, no > 16 ? (BYTE *)out + 16 : NULL, no - 16, &got, &avail, &left);
        if (ok) { d[0] = 3; d[1] = avail; d[2] = avail ? 1 : 0; d[3] = got + left; got += 16; }
        break;
    }
    case 0x11C017: ok = rex_TransactNamedPipe(h, in, ni, out, no, &got, NULL); break;                     /* TRANSCEIVE */
    default: ok = rex_DeviceIoControl(h, code, in, ni, out, no, &got, NULL);
    }
    return end242(ok, got, ev, apc, ctx, io);
}
REXAPI NTST WINAPI rex_NtCancelIoFile(HANDLE h, IOSB242 *io)
{ BOOL ok = rex_CancelIo(h); NTST s = ok ? ST_OK : st242(GetLastError()); if (io) { io->Status = s; io->Information = 0; } return s; }

/* ---- RTL_RESOURCE: many readers or one writer ------------------------------------------------------------- */
typedef struct { CRITICAL_SECTION cs; HANDLE rsem; ULONG rwait; HANDLE wsem; ULONG wwait; LONG active; DWORD owner; DWORD boost; void *dbg; } RES242;     /* active: readers, or -1 per entry of the writer */
REXAPI void WINAPI rex_RtlInitializeResource(RES242 *r)
{
    memset(r, 0, sizeof *r);
    InitializeCriticalSection(&r->cs);
    r->rsem = CreateSemaphoreA(NULL, 0, 0x7FFFFFFF, NULL); r->wsem = CreateSemaphoreA(NULL, 0, 0x7FFFFFFF, NULL);
}
REXAPI void WINAPI rex_RtlDeleteResource(RES242 *r)
{ DeleteCriticalSection(&r->cs); if (r->rsem) CloseHandle(r->rsem); if (r->wsem) CloseHandle(r->wsem); memset((BYTE *)r + sizeof r->cs, 0, sizeof *r - sizeof r->cs); }
REXAPI BYTE WINAPI rex_RtlAcquireResourceExclusive(RES242 *r, BYTE wait)
{
    DWORD me = GetCurrentThreadId();
    for (;;) {
        EnterCriticalSection(&r->cs);
        if (r->active == 0 || (r->active < 0 && r->owner == me)) { r->active--; r->owner = me; LeaveCriticalSection(&r->cs); return 1; }
        if (!wait) { LeaveCriticalSection(&r->cs); return 0; }
        r->wwait++;
        LeaveCriticalSection(&r->cs);
        WaitForSingleObject(r->wsem, INFINITE);
    }
}
REXAPI BYTE WINAPI rex_RtlAcquireResourceShared(RES242 *r, BYTE wait)
{
    DWORD me = GetCurrentThreadId();
    for (;;) {
        EnterCriticalSection(&r->cs);
        if (r->active < 0 && r->owner == me) { r->active--; LeaveCriticalSection(&r->cs); return 1; }
        if (r->active >= 0 && !r->wwait) { r->active++; LeaveCriticalSection(&r->cs); return 1; }
        if (r->active > 0) { r->active++; LeaveCriticalSection(&r->cs); return 1; }        /* readers inside: the writer waits for them anyway */
        if (!wait) { LeaveCriticalSection(&r->cs); return 0; }
        r->rwait++;
        LeaveCriticalSection(&r->cs);
        WaitForSingleObject(r->rsem, INFINITE);
    }
}
REXAPI void WINAPI rex_RtlReleaseResource(RES242 *r)
{
    EnterCriticalSection(&r->cs);
    if (r->active > 0) r->active--; else if (r->active < 0 && !++r->active) r->owner = 0;
    if (r->active == 0) {
        if (r->wwait) { r->wwait--; ReleaseSemaphore(r->wsem, 1, NULL); }
        else if (r->rwait) { ULONG n = r->rwait; r->rwait = 0; ReleaseSemaphore(r->rsem, (LONG)n, NULL); }
    }
    LeaveCriticalSection(&r->cs);
}

/* the rule for functions the system has (rexh_heap9x in rexhost.h says the same at preparation) */
int rexsh_heap9x_override(const char *name) { return is9x242() && !rexl_ncmp(name, "HeapFree"); }
