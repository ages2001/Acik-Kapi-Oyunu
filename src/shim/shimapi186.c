/*
 * shimapi186.c - RetroExtender shim: volume information of an open file
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GetVolumeInformationByHandleW came with Windows Vista (Mozilla's installer
 * asks it whether the volume of its own file keeps named streams).  Windows
 * NT answers the same questions to NtQueryVolumeInformationFile, which is
 * what this function uses there; Windows 9x cannot ask by handle, there it
 * fails with ERROR_CALL_NOT_IMPLEMENTED.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

typedef struct { LONG status; ULONG_PTR info; } IOSB186;
typedef LONG (WINAPI *QVI186)(HANDLE, IOSB186 *, PVOID, ULONG, int);
typedef struct { LARGE_INTEGER created; ULONG serial; ULONG len; BYTE objects; WCHAR label[1]; } FSV186;      /* FileFsVolumeInformation (1) */
typedef struct { ULONG flags; LONG maxname; ULONG len; WCHAR name[1]; } FSA186;                               /* FileFsAttributeInformation (5) */

/* len bytes of s with a NUL into out; FALSE: no room (Windows says ERROR_BAD_LENGTH) */
static BOOL text186(const WCHAR *s, ULONG len, LPWSTR out, DWORD cap)
{
    if (!out || !cap) return TRUE;
    if (len / sizeof(WCHAR) >= cap) { SetLastError(ERROR_BAD_LENGTH); return FALSE; }
    memcpy(out, s, len); out[len / sizeof(WCHAR)] = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetVolumeInformationByHandleW(HANDLE f, LPWSTR label, DWORD nlabel, LPDWORD serial, LPDWORD maxname,
                                                     LPDWORD flags, LPWSTR fs, DWORD nfs)
{
    typedef ULONG (WINAPI *TOWIN)(LONG);
    static QVI186 q; static TOWIN tw; HMODULE m;
    union { LARGE_INTEGER al; BYTE b[600]; } u; IOSB186 io; LONG st;
    if (!q) {
        m = GetModuleHandleA("NTDLL.DLL");
        if (m && !(GetVersion() & 0x80000000UL)) { tw = (TOWIN)GetProcAddress(m, "RtlNtStatusToDosError"); q = (QVI186)GetProcAddress(m, "NtQueryVolumeInformationFile"); }
        if (!q) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    }
    if ((label && nlabel) || serial) {
        FSV186 *v = (FSV186 *)u.b;
        memset(&u, 0, sizeof u); io.status = 0; io.info = 0;
        st = q(f, &io, u.b, sizeof u - 2, 1);
        if (st < 0) { SetLastError(tw ? tw(st) : ERROR_INVALID_HANDLE); return FALSE; }
        if (serial) *serial = v->serial;
        if (!text186(v->label, v->len, label, nlabel)) return FALSE;
    }
    if (maxname || flags || (fs && nfs)) {
        FSA186 *a = (FSA186 *)u.b;
        memset(&u, 0, sizeof u); io.status = 0; io.info = 0;
        st = q(f, &io, u.b, sizeof u - 2, 5);
        if (st < 0) { SetLastError(tw ? tw(st) : ERROR_INVALID_HANDLE); return FALSE; }
        if (maxname) *maxname = (DWORD)a->maxname;
        if (flags) *flags = a->flags;
        if (!text186(a->name, a->len, fs, nfs)) return FALSE;
    }
    return TRUE;
}
