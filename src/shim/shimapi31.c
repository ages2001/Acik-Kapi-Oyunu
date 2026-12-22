/*
 * shimapi31.c - RetroExtender shim: what Electron / Chromium import that the
 *               other batches do not provide
 * by ages2001
 *
 * Found by tools/simrex.py on electron-legacy 44.10.2 (Chromium 152) for
 * every tier; each function here is a real implementation, or fails the way
 * the real one fails when the system cannot do what is asked.
 *
 *   ws2_32    GetAddrInfoW FreeAddrInfoW GetNameInfoW
 *             (on the ANSI resolver of shimapi4.c where the system has none)
 *   ntdll     RtlGetLastNtStatus
 *             RtlImageDirectoryEntryToData
 *             NtQueryInformationFile NtSetInformationFile NtWriteFile
 *             NtDeleteKey   (Windows 9x: its NTDLL has none of these)
 *   crypt32   CertVerifyTimeValidity
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

#define WSAEINVAL_31   10022
#define WSAEFAULT_31   10014
#define WSA_NOMEM_31   8
static FARPROC host31(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}

/* ---- GetAddrInfoW / FreeAddrInfoW / GetNameInfoW ----------------------------
 * The UTF-16 forms (Windows XP SP2) are the ANSI ones with the strings
 * converted.  ADDRINFOW has the layout of ADDRINFOA with a wide canonical
 * name; the result list is converted into one allocation per entry so that
 * FreeAddrInfoW frees it the same way. */
typedef struct rex_ai31 {
    int ai_flags, ai_family, ai_socktype, ai_protocol;
    size_t ai_addrlen;
    void *ai_canonname;
    void *ai_addr;
    struct rex_ai31 *ai_next;
} REX_AI31;
int WINAPI rex_getaddrinfo(const char *node, const char *service, const REX_AI31 *hints, REX_AI31 **res);   /* shimapi4.c */
void WINAPI rex_freeaddrinfo(REX_AI31 *ai);
int WINAPI rex_getnameinfo(const void *sa, int salen, char *host, DWORD hl, char *serv, DWORD sl, int flags);

static int w2u31(const WCHAR *w, char *a, int cb)
{   /* host names: IDN in punycode already, so the ANSI code page carries them */
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, a, cb, NULL, NULL)) return 0;
    return 1;
}
REXAPI void WINAPI rex_FreeAddrInfoW(REX_AI31 *ai)
{
    while (ai) { REX_AI31 *n = ai->ai_next; LocalFree(ai); ai = n; }
}
REXAPI int WINAPI rex_GetAddrInfoW(const WCHAR *node, const WCHAR *service, const REX_AI31 *hints, REX_AI31 **res)
{
    char n[1024], s[64]; REX_AI31 *a = NULL, *p, *head = NULL, **tail = &head; int r;
    if (!res) { SetLastError(WSAEINVAL_31); return WSAEINVAL_31; }
    *res = NULL;
    if (node && !w2u31(node, n, sizeof n)) { SetLastError(WSAEINVAL_31); return WSAEINVAL_31; }
    if (service && !w2u31(service, s, sizeof s)) { SetLastError(WSAEINVAL_31); return WSAEINVAL_31; }
    r = rex_getaddrinfo(node ? n : NULL, service ? s : NULL, hints, &a);
    if (r) { SetLastError((DWORD)r); return r; }
    for (p = a; p; p = p->ai_next) {
        int cn = p->ai_canonname ? MultiByteToWideChar(CP_ACP, 0, (const char *)p->ai_canonname, -1, NULL, 0) : 0;
        REX_AI31 *w = (REX_AI31 *)LocalAlloc(LPTR, sizeof *w + p->ai_addrlen + (size_t)cn * 2 + 8);
        if (!w) { rex_FreeAddrInfoW(head); rex_freeaddrinfo(a); SetLastError(WSA_NOMEM_31); return WSA_NOMEM_31; }
        *w = *p;
        w->ai_next = NULL;
        w->ai_addr = (BYTE *)(w + 1);
        memcpy(w->ai_addr, p->ai_addr, p->ai_addrlen);
        if (cn) {
            w->ai_canonname = (BYTE *)(w + 1) + ((p->ai_addrlen + 1) & ~(size_t)1);
            MultiByteToWideChar(CP_ACP, 0, (const char *)p->ai_canonname, -1, (WCHAR *)w->ai_canonname, cn);
        } else w->ai_canonname = NULL;
        *tail = w; tail = &w->ai_next;
    }
    rex_freeaddrinfo(a);
    *res = head;
    return 0;
}
REXAPI int WINAPI rex_GetNameInfoW(const void *sa, int salen, WCHAR *host, DWORD hl, WCHAR *serv, DWORD sl, int flags)
{
    char h[1025], s[64]; int r;
    r = rex_getnameinfo(sa, salen, host && hl ? h : NULL, sizeof h, serv && sl ? s : NULL, sizeof s, flags);
    if (r) { SetLastError((DWORD)r); return r; }
    if (host && hl && !MultiByteToWideChar(CP_ACP, 0, h, -1, host, (int)hl)) { SetLastError(WSAEFAULT_31); return WSAEFAULT_31; }
    if (serv && sl && !MultiByteToWideChar(CP_ACP, 0, s, -1, serv, (int)sl)) { SetLastError(WSAEFAULT_31); return WSAEFAULT_31; }
    return 0;
}

/* ---- RtlGetLastNtStatus -------------------------------------------------------
 * The NTSTATUS behind the last Win32 error, kept in the TEB since Windows XP.
 * Older systems keep none, so the status is given back from the error code
 * (the reverse of RtlNtStatusToDosError for the codes programs test for;
 * others as a "Win32 error" status, FACILITY_WIN32 | code, which is what the
 * system itself does for codes that came from user mode). */
REXAPI LONG WINAPI rex_RtlGetLastNtStatus(void)
{
    typedef LONG (WINAPI *P)(void);
    P real = (P)host31("NTDLL.DLL", "RtlGetLastNtStatus");
    DWORD e;
    if (real) return real();
    e = GetLastError();
    switch (e) {
    case 0:                           return 0;
    case ERROR_FILE_NOT_FOUND:        return (LONG)0xC0000034UL;   /* STATUS_OBJECT_NAME_NOT_FOUND */
    case ERROR_PATH_NOT_FOUND:        return (LONG)0xC000003AUL;   /* STATUS_OBJECT_PATH_NOT_FOUND */
    case ERROR_ACCESS_DENIED:         return (LONG)0xC0000022UL;
    case ERROR_INVALID_HANDLE:        return (LONG)0xC0000008UL;
    case ERROR_NOT_ENOUGH_MEMORY:
    case ERROR_OUTOFMEMORY:           return (LONG)0xC0000017UL;   /* STATUS_NO_MEMORY */
    case ERROR_SHARING_VIOLATION:     return (LONG)0xC0000043UL;
    case ERROR_LOCK_VIOLATION:        return (LONG)0xC0000054UL;
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS:        return (LONG)0xC0000035UL;   /* STATUS_OBJECT_NAME_COLLISION */
    case ERROR_INVALID_PARAMETER:     return (LONG)0xC000000DUL;
    case ERROR_INSUFFICIENT_BUFFER:   return (LONG)0xC0000023UL;   /* STATUS_BUFFER_TOO_SMALL */
    case ERROR_MORE_DATA:             return (LONG)0x80000005UL;   /* STATUS_BUFFER_OVERFLOW */
    case ERROR_HANDLE_EOF:            return (LONG)0xC0000011UL;
    case ERROR_DISK_FULL:             return (LONG)0xC000007FUL;
    case ERROR_DIR_NOT_EMPTY:         return (LONG)0xC0000101UL;
    case ERROR_NOT_SUPPORTED:         return (LONG)0xC00000BBUL;
    case ERROR_CALL_NOT_IMPLEMENTED:  return (LONG)0xC0000002UL;
    case ERROR_BROKEN_PIPE:           return (LONG)0xC000014BUL;
    case ERROR_NO_DATA:               return (LONG)0xC00000B1UL;
    case ERROR_PIPE_BUSY:             return (LONG)0xC00000AEUL;
    case ERROR_OPERATION_ABORTED:     return (LONG)0xC0000120UL;
    case ERROR_IO_PENDING:            return (LONG)0x00000103UL;
    case ERROR_DELETE_PENDING:        return (LONG)0xC0000056UL;
    }
    return (LONG)(0xC0070000UL | (e & 0xFFFF));
}

/* ---- RtlImageDirectoryEntryToData ---------------------------------------------
 * A data directory of a loaded image (mapped) or of an image read as a file
 * (mapped = FALSE: the address is converted through the section table). */
REXAPI PVOID WINAPI rex_RtlImageDirectoryEntryToData(PVOID base, BOOLEAN mapped, USHORT dir, PULONG size)
{
    typedef PVOID (WINAPI *P)(PVOID, BOOLEAN, USHORT, PULONG);
    P real = (P)host31("NTDLL.DLL", "RtlImageDirectoryEntryToData");
    BYTE *b = (BYTE *)((ULONG_PTR)base & ~(ULONG_PTR)1);       /* bit 0 set: a "data file" mapping (LoadLibraryEx) */
    IMAGE_NT_HEADERS *nt; IMAGE_DATA_DIRECTORY *dd; DWORD nrva, rva, sz; IMAGE_SECTION_HEADER *sec; int i; BYTE *opt;
    if (real) return real(base, mapped, dir, size);
    if (size) *size = 0;
    if (!b || ((IMAGE_DOS_HEADER *)b)->e_magic != IMAGE_DOS_SIGNATURE) return NULL;
    nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return NULL;
    opt = (BYTE *)&nt->OptionalHeader;                         /* PE32: directories at +96; PE32+ (a 64-bit image read as data): +112 */
    if (nt->OptionalHeader.Magic == 0x10B) { nrva = *(DWORD *)(opt + 92); dd = (IMAGE_DATA_DIRECTORY *)(opt + 96); }
    else { nrva = *(DWORD *)(opt + 108); dd = (IMAGE_DATA_DIRECTORY *)(opt + 112); }
    if (dir >= nrva || !dd[dir].VirtualAddress) return NULL;
    rva = dd[dir].VirtualAddress; sz = dd[dir].Size;
    if (size) *size = sz;
    if (mapped && !((ULONG_PTR)base & 1)) return b + rva;
    if (rva < nt->OptionalHeader.SizeOfHeaders) return b + rva;
    sec = (IMAGE_SECTION_HEADER *)((BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (rva >= sec[i].VirtualAddress && rva < sec[i].VirtualAddress + sec[i].SizeOfRawData)
            return b + sec[i].PointerToRawData + (rva - sec[i].VirtualAddress);
    if (size) *size = 0;
    return NULL;
}

/* ---- NtQueryInformationFile / NtSetInformationFile / NtWriteFile on 9x --------
 * Windows 9x has file handles but no native file API.  The classes that
 * describe an open file are answered from GetFileInformationByHandle and the
 * file pointer; those that need the file's name (Windows 9x keeps it nowhere
 * that a handle leads to) fail with STATUS_INVALID_INFO_CLASS /
 * STATUS_NOT_SUPPORTED as they do on systems that lack a class. */
typedef struct { LONG Status; ULONG_PTR Information; } IOSB31;
BOOL WINAPI rex_GetFileInformationByHandle(HANDLE h, LPBY_HANDLE_FILE_INFORMATION fi);   /* shimapi32.c */
#define ST_OK            0
#define ST_INVALID_CLASS ((LONG)0xC0000003UL)
#define ST_LENGTH        ((LONG)0xC0000004UL)   /* STATUS_INFO_LENGTH_MISMATCH */
#define ST_HANDLE        ((LONG)0xC0000008UL)
#define ST_NOT_SUPPORTED ((LONG)0xC00000BBUL)
#define ST_UNSUCCESSFUL  ((LONG)0xC0000001UL)
#define ST_NOT_IMPL      ((LONG)0xC0000002UL)
static void ft2li31(const FILETIME *f, LARGE_INTEGER *l) { l->LowPart = f->dwLowDateTime; l->HighPart = (LONG)f->dwHighDateTime; }
static LONG st_of31(DWORD e)
{
    switch (e) {
    case ERROR_INVALID_HANDLE:  return ST_HANDLE;
    case ERROR_ACCESS_DENIED:   return (LONG)0xC0000022UL;
    case ERROR_DISK_FULL:       return (LONG)0xC000007FUL;
    case ERROR_LOCK_VIOLATION:  return (LONG)0xC0000054UL;
    case ERROR_HANDLE_EOF:      return (LONG)0xC0000011UL;
    case ERROR_INVALID_PARAMETER: return (LONG)0xC000000DUL;
    }
    return (LONG)(0xC0070000UL | (e & 0xFFFF));
}
static LONG finish31(IOSB31 *io, LONG st, ULONG_PTR info)
{
    if (io) { io->Status = st; io->Information = info; }
    return st;
}
/* Windows NT: the long names and the classes of later systems (shimapi220.c) */
LONG rexsh_nt_queryfile(void *q, HANDLE h, IOSB31 *io, PVOID buf, ULONG len, int cls);
REXAPI LONG WINAPI rex_NtQueryInformationFile(HANDLE h, IOSB31 *io, PVOID buf, ULONG len, int cls)
{
    typedef LONG (WINAPI *P)(HANDLE, IOSB31 *, PVOID, ULONG, int);
    P real = (P)host31("NTDLL.DLL", "NtQueryInformationFile");
    BY_HANDLE_FILE_INFORMATION fi; BYTE *o = (BYTE *)buf;
    if (real) return rexsh_nt_queryfile((void *)real, h, io, buf, len, cls);
    if (!buf) return finish31(io, (LONG)0xC0000005UL, 0);
    if (cls == 14) {                                       /* FilePositionInformation */
        LONG hi = 0; DWORD lo;
        if (len < 8) return finish31(io, ST_LENGTH, 0);
        lo = SetFilePointer(h, 0, &hi, FILE_CURRENT);
        if (lo == 0xFFFFFFFFUL && GetLastError() != NO_ERROR) return finish31(io, st_of31(GetLastError()), 0);
        ((LARGE_INTEGER *)o)->LowPart = lo; ((LARGE_INTEGER *)o)->HighPart = hi;
        return finish31(io, ST_OK, 8);
    }
    if (cls != 4 && cls != 5 && cls != 6 && cls != 34 && cls != 35) return finish31(io, ST_INVALID_CLASS, 0);
    if (!rex_GetFileInformationByHandle(h, &fi)) return finish31(io, st_of31(GetLastError()), 0);   /* (directories of shimapi32.c too) */
    switch (cls) {
    case 4:                                                /* FileBasicInformation: 4 times, attributes */
        if (len < 40) return finish31(io, ST_LENGTH, 0);
        memset(o, 0, 40);
        ft2li31(&fi.ftCreationTime, (LARGE_INTEGER *)o); ft2li31(&fi.ftLastAccessTime, (LARGE_INTEGER *)(o + 8));
        ft2li31(&fi.ftLastWriteTime, (LARGE_INTEGER *)(o + 16)); ft2li31(&fi.ftLastWriteTime, (LARGE_INTEGER *)(o + 24));
        *(DWORD *)(o + 32) = fi.dwFileAttributes;
        return finish31(io, ST_OK, 40);
    case 5: {                                              /* FileStandardInformation */
        DWORD clu = 4096;
        if (len < 24) return finish31(io, ST_LENGTH, 0);
        memset(o, 0, 24);
        ((LARGE_INTEGER *)(o + 8))->LowPart = fi.nFileSizeLow; ((LARGE_INTEGER *)(o + 8))->HighPart = (LONG)fi.nFileSizeHigh;
        {   /* allocation: the size rounded up to the cluster (4 KB when it cannot be asked) */
            ULONGLONG s = ((ULONGLONG)fi.nFileSizeHigh << 32) | fi.nFileSizeLow;
            s = (s + clu - 1) / clu * clu;
            ((LARGE_INTEGER *)o)->QuadPart = (LONGLONG)s;
        }
        *(DWORD *)(o + 16) = fi.nNumberOfLinks;
        o[20] = 0;                                         /* DeletePending */
        o[21] = (fi.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
        return finish31(io, ST_OK, 24);
    }
    case 6:                                                /* FileInternalInformation: the file index */
        if (len < 8) return finish31(io, ST_LENGTH, 0);
        ((LARGE_INTEGER *)o)->LowPart = fi.nFileIndexLow; ((LARGE_INTEGER *)o)->HighPart = (LONG)fi.nFileIndexHigh;
        return finish31(io, ST_OK, 8);
    case 34:                                               /* FileNetworkOpenInformation */
        if (len < 56) return finish31(io, ST_LENGTH, 0);
        memset(o, 0, 56);
        ft2li31(&fi.ftCreationTime, (LARGE_INTEGER *)o); ft2li31(&fi.ftLastAccessTime, (LARGE_INTEGER *)(o + 8));
        ft2li31(&fi.ftLastWriteTime, (LARGE_INTEGER *)(o + 16)); ft2li31(&fi.ftLastWriteTime, (LARGE_INTEGER *)(o + 24));
        ((LARGE_INTEGER *)(o + 40))->LowPart = fi.nFileSizeLow; ((LARGE_INTEGER *)(o + 40))->HighPart = (LONG)fi.nFileSizeHigh;
        *(LARGE_INTEGER *)(o + 32) = *(LARGE_INTEGER *)(o + 40);
        *(DWORD *)(o + 48) = fi.dwFileAttributes;
        return finish31(io, ST_OK, 56);
    default:                                               /* 35 FileAttributeTagInformation */
        if (len < 8) return finish31(io, ST_LENGTH, 0);
        *(DWORD *)o = fi.dwFileAttributes; *(DWORD *)(o + 4) = 0;
        return finish31(io, ST_OK, 8);
    }
}
REXAPI LONG WINAPI rex_NtSetInformationFile(HANDLE h, IOSB31 *io, PVOID buf, ULONG len, int cls)
{
    typedef LONG (WINAPI *P)(HANDLE, IOSB31 *, PVOID, ULONG, int);
    P real = (P)host31("NTDLL.DLL", "NtSetInformationFile");
    BYTE *o = (BYTE *)buf;
    if (real) return real(h, io, buf, len, cls);
    if (!buf) return finish31(io, (LONG)0xC0000005UL, 0);
    switch (cls) {
    case 14: case 20: case 19: {                           /* position; end of file; allocation (as end of file) */
        LONG hi; DWORD lo, cur = 0; LONG curhi = 0;
        if (len < 8) return finish31(io, ST_LENGTH, 0);
        if (cls == 19) {                                   /* allocation smaller than the data cannot be had; larger is a hint */
            BY_HANDLE_FILE_INFORMATION fi;
            if (!GetFileInformationByHandle(h, &fi)) return finish31(io, st_of31(GetLastError()), 0);
            if (((ULONGLONG)fi.nFileSizeHigh << 32 | fi.nFileSizeLow) <= (ULONGLONG)((LARGE_INTEGER *)o)->QuadPart) return finish31(io, ST_OK, 0);
        }
        if (cls != 14) { cur = SetFilePointer(h, 0, &curhi, FILE_CURRENT); }
        hi = ((LARGE_INTEGER *)o)->HighPart; lo = ((LARGE_INTEGER *)o)->LowPart;
        if (SetFilePointer(h, (LONG)lo, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError() != NO_ERROR)
            return finish31(io, st_of31(GetLastError()), 0);
        if (cls != 14) {
            BOOL ok = SetEndOfFile(h); DWORD e = GetLastError();
            SetFilePointer(h, (LONG)cur, &curhi, FILE_BEGIN);
            if (!ok) return finish31(io, st_of31(e), 0);
        }
        return finish31(io, ST_OK, 0);
    }
    case 4: {                                              /* FileBasicInformation: the times (attributes need the name) */
        FILETIME c, a, w; const LARGE_INTEGER *t = (const LARGE_INTEGER *)o;
        if (len < 40) return finish31(io, ST_LENGTH, 0);
        c.dwLowDateTime = t[0].LowPart; c.dwHighDateTime = (DWORD)t[0].HighPart;
        a.dwLowDateTime = t[1].LowPart; a.dwHighDateTime = (DWORD)t[1].HighPart;
        w.dwLowDateTime = t[2].LowPart; w.dwHighDateTime = (DWORD)t[2].HighPart;
        if (!SetFileTime(h, t[0].QuadPart > 0 ? &c : NULL, t[1].QuadPart > 0 ? &a : NULL, t[2].QuadPart > 0 ? &w : NULL))
            return finish31(io, st_of31(GetLastError()), 0);
        return finish31(io, ST_OK, 0);
    }
    }
    return finish31(io, cls == 13 || cls == 10 ? ST_NOT_SUPPORTED : ST_INVALID_CLASS, 0);   /* disposition, rename: need the name */
}
REXAPI LONG WINAPI rex_NtWriteFile(HANDLE h, HANDLE ev, PVOID apc, PVOID ctx, IOSB31 *io, PVOID buf, ULONG len,
                                   PLARGE_INTEGER off, PULONG key)
{
    typedef LONG (WINAPI *P)(HANDLE, HANDLE, PVOID, PVOID, IOSB31 *, PVOID, ULONG, PLARGE_INTEGER, PULONG);
    P real = (P)host31("NTDLL.DLL", "NtWriteFile");
    DWORD done = 0;
    (void)key;
    if (real) return real(h, ev, apc, ctx, io, buf, len, off, key);
    if (apc) return finish31(io, ST_NOT_SUPPORTED, 0);
    if (off && !(off->HighPart == -1 && (off->LowPart == 0xFFFFFFFEUL || off->LowPart == 0xFFFFFFFFUL))) {
        LONG hi = off->HighPart;
        if (SetFilePointer(h, (LONG)off->LowPart, &hi, FILE_BEGIN) == 0xFFFFFFFFUL && GetLastError() != NO_ERROR)
            return finish31(io, st_of31(GetLastError()), 0);
    } else if (off && off->LowPart == 0xFFFFFFFFUL)        /* FILE_WRITE_TO_END_OF_FILE */
        SetFilePointer(h, 0, NULL, FILE_END);
    if (!WriteFile(h, buf, len, &done, NULL)) return finish31(io, st_of31(GetLastError()), done);
    if (ev) SetEvent(ev);
    return finish31(io, ST_OK, done);
}
/* NtDeleteKey: Windows 9x deletes a key by its parent and name, and a key
 * handle leads to neither - refused as not implemented, which programs
 * already handle (Chromium falls back to RegDeleteKey). */
REXAPI LONG WINAPI rex_NtDeleteKey(HANDLE k)
{
    typedef LONG (WINAPI *P)(HANDLE);
    P real = (P)host31("NTDLL.DLL", "NtDeleteKey");
    if (real) return real(k);
    return ST_NOT_IMPL;
}

/* ---- CertVerifyTimeValidity -----------------------------------------------------
 * -1 before NotBefore, +1 after NotAfter, 0 inside; no time = now.  CERT_INFO:
 * dwVersion, SerialNumber (blob), SignatureAlgorithm (LPSTR + blob), Issuer
 * (blob), then NotBefore and NotAfter. */
REXAPI LONG WINAPI rex_CertVerifyTimeValidity(LPFILETIME t, PVOID info)
{
    typedef LONG (WINAPI *P)(LPFILETIME, PVOID);
    P real = (P)host31("CRYPT32.DLL", "CertVerifyTimeValidity");
    FILETIME now; SYSTEMTIME st; const FILETIME *nb, *na;
    if (real) return real(t, info);
    if (!t) { GetSystemTime(&st); SystemTimeToFileTime(&st, &now); t = &now; }
    nb = (const FILETIME *)((BYTE *)info + 4 + 8 + 12 + 8);
    na = nb + 1;
    if (CompareFileTime(t, nb) < 0) return -1;
    if (CompareFileTime(t, na) > 0) return 1;
    return 0;
}
