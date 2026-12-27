/*
 * shimapi330.c - RetroExtender shim, batch 330: device questions of Windows XP and 7 on Windows 2000, XP and Vista
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   cfgmgr32  CM_Get_Device_ID_List(_Size)(_Ex)A/W
 *   kernel32  DeviceIoControl: IOCTL_USB_GET_NODE_CONNECTION_INFORMATION_EX (Windows 2000)
 *
 * CM_GETIDLIST_FILTER_PRESENT (100h: only devices that are there) and
 * CM_GETIDLIST_FILTER_CLASS (200h) came with Windows 7.  A system before it
 * answers "invalid flag" and gives no list at all (measured on Windows 2000:
 * Rufus did not know which disks are USB sticks, "????:????").  The system is
 * asked without them, and each device of its list is looked at here.
 *
 * NT 3.x, 4.0 and Windows 9x: the list of shimapi230.c.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define PRESENT330 0x100UL
#define CLASS330   0x200UL
#define BADFLAG330 4                                                       /* CR_INVALID_FLAG */
static FARPROC cm330(const char *fn) { FARPROC f = rexl_proc("CFGMGR32.DLL", fn); return f ? f : rexl_proc("SETUPAPI.DLL", fn); }
static int nt5_330(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5; }

/* the list without the flags the system does not know, then what they mean; everything in the ANSI form (ids are ASCII).  n: the room, 0: how much is needed */
static DWORD list330(const char *filt, ULONG fl, HANDLE mach, char *out, ULONG n, ULONG *need)
{
    typedef DWORD (WINAPI *S)(PULONG, LPCSTR, ULONG, HANDLE); typedef DWORD (WINAPI *L)(LPCSTR, PCHAR, ULONG, ULONG, HANDLE);
    typedef DWORD (WINAPI *O)(DWORD *, char *, ULONG, HANDLE); typedef DWORD (WINAPI *R)(DWORD, ULONG, PULONG, PVOID, PULONG, ULONG, HANDLE);
    S sz = (S)cm330("CM_Get_Device_ID_List_Size_ExA"); L ls = (L)cm330("CM_Get_Device_ID_List_ExA"); O lo = (O)cm330("CM_Locate_DevNode_ExA"); R rp = (R)cm330("CM_Get_DevNode_Registry_Property_ExA");
    ULONG base = fl & ~(PRESENT330 | CLASS330), len = 0, at = 0, k; DWORD r, dn; char *b, *p, g[64]; const char *f = fl & CLASS330 ? NULL : filt;
    if (!sz || !ls || !lo || ((fl & CLASS330) && (!rp || !filt || (base & 0xFF)))) return BADFLAG330;
    if ((r = sz(&len, f, base, mach)) != 0) return r;
    if ((b = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len + 2)) == NULL) return 2;                     /* CR_OUT_OF_MEMORY */
    r = len ? ls(f, b, len, base, mach) : 0;
    if (!r) {
        for (p = b; *p; p += k) {
            k = (ULONG)lstrlenA(p) + 1;
            if (lo(&dn, p, fl & PRESENT330 ? 0 : 1 /* CM_LOCATE_DEVNODE_PHANTOM */, mach)) { if (fl & (PRESENT330 | CLASS330)) continue; }
            else if (fl & CLASS330) { ULONG c = sizeof g; g[0] = 0; if (rp(dn, 9 /* CM_DRP_CLASSGUID */, NULL, g, &c, 0, mach) || lstrcmpiA(g, filt)) continue; }
            if (out && at + k + 1 <= n) memcpy(out + at, p, k);
            at += k;
        }
        if (out && at < n) out[at] = 0;
        at++; if (need) *need = at;
        if (out && at > n) r = 0x1A;                                                                                 /* CR_BUFFER_SMALL */
    }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}
static void ansi330(const WCHAR *w, char *a) { int i; for (i = 0; w && w[i] && i < 299; i++) a[i] = (char)(w[i] < 128 ? w[i] : '?'); a[i] = 0; }
#define NEW330(fl) (nt5_330() && ((fl) & (PRESENT330 | CLASS330)))
DWORD WINAPI rex_CM_Get_Device_ID_List_Size_ExA(PULONG len, LPCSTR f, ULONG fl, HANDLE m); DWORD WINAPI rex_CM_Get_Device_ID_List_Size_ExW(PULONG len, LPCWSTR f, ULONG fl, HANDLE m);
DWORD WINAPI rex_CM_Get_Device_ID_List_ExA(LPCSTR f, PCHAR b, ULONG n, ULONG fl, HANDLE m); DWORD WINAPI rex_CM_Get_Device_ID_List_ExW(LPCWSTR f, PWCHAR b, ULONG n, ULONG fl, HANDLE m);
REXAPI DWORD WINAPI rexb_CM_Get_Device_ID_List_Size_ExA(PULONG len, LPCSTR f, ULONG fl, HANDLE m)
{
    typedef DWORD (WINAPI *P)(PULONG, LPCSTR, ULONG, HANDLE); P s; DWORD r;
    if (!nt5_330() || (s = (P)cm330("CM_Get_Device_ID_List_Size_ExA")) == NULL) return rex_CM_Get_Device_ID_List_Size_ExA(len, f, fl, m);
    r = s(len, f, fl, m); return r == BADFLAG330 && len && NEW330(fl) ? list330(f, fl, m, NULL, 0, len) : r;
}
REXAPI DWORD WINAPI rexb_CM_Get_Device_ID_List_Size_ExW(PULONG len, LPCWSTR f, ULONG fl, HANDLE m)
{
    typedef DWORD (WINAPI *P)(PULONG, LPCWSTR, ULONG, HANDLE); P s; DWORD r; char a[300];
    if (!nt5_330() || (s = (P)cm330("CM_Get_Device_ID_List_Size_ExW")) == NULL) return rex_CM_Get_Device_ID_List_Size_ExW(len, f, fl, m);
    r = s(len, f, fl, m); if (r != BADFLAG330 || !len || !NEW330(fl)) return r;
    ansi330(f, a); return list330(f ? a : NULL, fl, m, NULL, 0, len);
}
REXAPI DWORD WINAPI rexb_CM_Get_Device_ID_List_ExA(LPCSTR f, PCHAR b, ULONG n, ULONG fl, HANDLE m)
{
    typedef DWORD (WINAPI *P)(LPCSTR, PCHAR, ULONG, ULONG, HANDLE); P s; DWORD r;
    if (!nt5_330() || (s = (P)cm330("CM_Get_Device_ID_List_ExA")) == NULL) return rex_CM_Get_Device_ID_List_ExA(f, b, n, fl, m);
    r = s(f, b, n, fl, m); return r == BADFLAG330 && b && n && NEW330(fl) ? list330(f, fl, m, b, n, NULL) : r;
}
REXAPI DWORD WINAPI rexb_CM_Get_Device_ID_List_ExW(LPCWSTR f, PWCHAR b, ULONG n, ULONG fl, HANDLE m)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, PWCHAR, ULONG, ULONG, HANDLE); P s; DWORD r; char a[300], *t; ULONG c = 0, i;
    if (!nt5_330() || (s = (P)cm330("CM_Get_Device_ID_List_ExW")) == NULL) return rex_CM_Get_Device_ID_List_ExW(f, b, n, fl, m);
    r = s(f, b, n, fl, m); if (r != BADFLAG330 || !b || !n || !NEW330(fl)) return r;
    if ((t = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n)) == NULL) return 2;
    ansi330(f, a); r = list330(f ? a : NULL, fl, m, t, n, &c);
    if (!r) for (i = 0; i < c && i < n; i++) b[i] = (WCHAR)(BYTE)t[i];
    HeapFree(GetProcessHeap(), 0, t);
    return r;
}
REXAPI DWORD WINAPI rexb_CM_Get_Device_ID_List_SizeA(PULONG len, LPCSTR f, ULONG fl) { return rexb_CM_Get_Device_ID_List_Size_ExA(len, f, fl, NULL); }
REXAPI DWORD WINAPI rexb_CM_Get_Device_ID_List_SizeW(PULONG len, LPCWSTR f, ULONG fl) { return rexb_CM_Get_Device_ID_List_Size_ExW(len, f, fl, NULL); }
REXAPI DWORD WINAPI rexb_CM_Get_Device_ID_ListA(LPCSTR f, PCHAR b, ULONG n, ULONG fl) { return rexb_CM_Get_Device_ID_List_ExA(f, b, n, fl, NULL); }
REXAPI DWORD WINAPI rexb_CM_Get_Device_ID_ListW(LPCWSTR f, PWCHAR b, ULONG n, ULONG fl) { return rexb_CM_Get_Device_ID_List_ExW(f, b, n, fl, NULL); }

/* USB_NODE_CONNECTION_INFORMATION_EX came with XP.  It has the form of the older one but for one byte: "low speed" (0 or 1)
 * there, USB_DEVICE_SPEED here.  Windows 2000's own hub driver knows low and full speed only (that of SP4 with USB 2.0
 * answers the newer code itself).  1 answered, 0 not this code, or the system has no answer either */
int rexsh_usbex(HANDLE h, DWORD code, const void *in, DWORD ni, void *out, DWORD no, LPDWORD ret)
{
    BYTE *b; DWORD got = 0, e; int r = 0;
    if (code != 0x00220448UL || LOWORD(GetVersion()) != 5 || !in || ni < 4 || !out || no < 35) return 0;
    if ((b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, no)) == NULL) return 0;
    *(DWORD *)b = *(const DWORD *)in;
    if ((DeviceIoControl)(h, 0x0022040CUL, b, no, b, no, &got, NULL) && got >= 35 && got <= no) { b[23] = (BYTE)(b[23] ? 0 : 1); memcpy(out, b, got); if (ret) *ret = got; r = 1; }
    e = GetLastError(); HeapFree(GetProcessHeap(), 0, b); if (!r) SetLastError(e);
    return r;
}
