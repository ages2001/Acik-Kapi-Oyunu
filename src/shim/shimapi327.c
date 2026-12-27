/*
 * shimapi327.c - RetroExtender shim, batch 327: two lists of devices, the system's and REXSHIM's
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 98, ME and NT 4.0 have a SETUPAPI.DLL and a CFGMGR32.DLL, but no
 * list of disks, volumes or USB devices in them: 98 and ME know the
 * interfaces of WDM drivers only, NT 4.0 none.  Rufus and balenaEtcher ask
 * SetupDiGetClassDevs for exactly those and found "0 devices" (measured on 98;
 * on 95, without the DLL, the list of shimapi102.c / 320 - 323 was right).
 *
 * There a program that asks for one of these classes gets REXSHIM's set, if
 * there is anything in it; every other question goes to the system, whose
 * sets and numbers a program that installs a driver needs.  Whose a set or a
 * device is can be seen: REXSHIM's sets carry a mark, its numbers of devices
 * begin at 52580000h.  Each function here hands the system's on to the
 * system's DLL.  On every other system there is only one list, and nothing
 * is asked twice.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexfix.h"
#include "rexdevs.h"

#ifndef REXAPI
#define REXAPI
#endif
#define BASE327 0x52580000UL
static HMODULE g_su, g_cm; static LONG g_ask327;       /* 0 not asked, 1 the system has no list of its own, 2 it has */
static int mixed327(void)
{
    char d[MAX_PATH + 16]; UINT n; DWORD v = GetVersion(), e;
    if (g_ask327) return g_ask327 == 2;
    if (sizeof(void *) != 4 || (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) != 4)) { g_ask327 = 1; return 0; }
    e = GetLastError(); n = GetSystemDirectoryA(d, MAX_PATH);
    if (n && n < MAX_PATH) { lstrcpyA(d + n, "\\SETUPAPI.DLL"); g_su = (LoadLibraryA)(d); if (g_su && !(GetProcAddress)(g_su, "SetupDiEnumDeviceInfo")) g_su = NULL; lstrcpyA(d + n, "\\CFGMGR32.DLL"); g_cm = g_su ? (LoadLibraryA)(d) : NULL; }
    g_ask327 = g_su ? 2 : 1; SetLastError(e);
    return g_ask327 == 2;
}
DWORD dv_dnbase(void) { return mixed327() ? BASE327 : 0; }
static FARPROC fn327(const char *fn) { DWORD e = GetLastError(); FARPROC f = g_cm && fn[0] == 'C' ? (GetProcAddress)(g_cm, fn) : NULL; if (!f && g_su) f = (GetProcAddress)(g_su, fn); SetLastError(e); return f; }
/* the system's function, when the set (the device) is the system's */
static FARPROC set327(HANDLE h, const char *fn)
{
    if (!mixed327() || !h || h == INVALID_HANDLE_VALUE) return NULL;
    return !IsBadReadPtr(h, 4) && *(DWORD *)h == 0x53444552UL /* SETMAGIC, shimapi102.c */ ? NULL : fn327(fn);
}
static FARPROC dn327(DWORD dn, const char *fn) { return mixed327() && dn - BASE327 >= 0x10000UL ? fn327(fn) : NULL; }

#define SET327(R, fn, A, V) R WINAPI rex_##fn A; REXAPI R WINAPI rex27_##fn A { typedef R (WINAPI *P) A; P f = (P)set327(h, #fn); return f ? f V : rex_##fn V; }
#define DN327(R, fn, A, V) R WINAPI rex_##fn A; REXAPI R WINAPI rex27_##fn A { typedef R (WINAPI *P) A; P f = (P)dn327(dn, #fn); return f ? f V : rex_##fn V; }
SET327(BOOL, SetupDiDestroyDeviceInfoList, (HANDLE h), (h))
SET327(BOOL, SetupDiGetDeviceInfoListDetailW, (HANDLE h, BYTE *det), (h, det))
SET327(BOOL, SetupDiGetDeviceInfoListDetailA, (HANDLE h, BYTE *det), (h, det))
SET327(BOOL, SetupDiEnumDeviceInfo, (HANDLE h, DWORD k, void *dd), (h, k, dd))
SET327(BOOL, SetupDiOpenDeviceInfoA, (HANDLE h, LPCSTR id, HWND w, DWORD fl, void *dd), (h, id, w, fl, dd))
SET327(BOOL, SetupDiOpenDeviceInfoW, (HANDLE h, LPCWSTR id, HWND w, DWORD fl, void *dd), (h, id, w, fl, dd))
SET327(BOOL, SetupDiGetDeviceInstanceIdA, (HANDLE h, void *dd, LPSTR b, DWORD n, LPDWORD need), (h, dd, b, n, need))
SET327(BOOL, SetupDiGetDeviceInstanceIdW, (HANDLE h, void *dd, LPWSTR b, DWORD n, LPDWORD need), (h, dd, b, n, need))
/* Windows 2000 does not know the removal policy (SPDRP_REMOVAL_POLICY and the two beside it came with XP): made here of what it
 * does know, the bus and the capabilities.  balenaEtcher's list called a USB stick a fixed disk. */
typedef BOOL (WINAPI *P_RP327)(HANDLE, void *, DWORD, PDWORD, BYTE *, DWORD, PDWORD);
static BOOL prop327(HANDLE h, void *dd, DWORD p, PDWORD t, BYTE *b, DWORD n, PDWORD need, int wide)
{
    static const char *const bus[] = { "USBSTOR", "USB", "SBP2", "1394", "PCMCIA" }; static P_RP327 fa, fw; DWORD v = GetVersion(), e, caps = 0, r = 1; char en[64]; int i; HMODULE m;
    if ((v & 0x80000000UL) || LOWORD(v) != 5) return 2;
    if (!fa && (m = GetModuleHandleA("SETUPAPI.DLL")) != NULL) { fw = (P_RP327)(GetProcAddress)(m, "SetupDiGetDeviceRegistryPropertyW"); fa = (P_RP327)(GetProcAddress)(m, "SetupDiGetDeviceRegistryPropertyA"); }
    if (!fa || !fw) return 2;
    if ((wide ? fw : fa)(h, dd, p, t, b, n, need)) return TRUE;
    if (p < 0x1F || p > 0x21) return FALSE;                                          /* removal policy, the hardware's own, a person's */
    e = GetLastError(); if (p == 0x21) { SetLastError(ERROR_INVALID_DATA); return FALSE; }      /* (nobody has set one) */
    en[0] = 0; if (!fa(h, dd, 0x16 /* SPDRP_ENUMERATOR_NAME */, NULL, (BYTE *)en, sizeof en, NULL)) { SetLastError(e); return FALSE; }
    fa(h, dd, 0x0F /* SPDRP_CAPABILITIES */, NULL, (BYTE *)&caps, sizeof caps, NULL);
    if (caps & 4) r = caps & 0x80 ? 3 : 2;                                           /* removable; may be pulled out at any time */
    for (i = 0; i < (int)(sizeof bus / sizeof bus[0]); i++) if (!lstrcmpiA(en, bus[i])) r = 3;
    if (t) *t = REG_DWORD;
    if (need) *need = 4;
    if (!b || n < 4) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    *(DWORD *)b = r; return TRUE;                                                    /* CM_REMOVAL_POLICY_EXPECT_NO_ / _ORDERLY_ / _SURPRISE_REMOVAL */
}
BOOL WINAPI rex_SetupDiGetDeviceRegistryPropertyA(HANDLE h, void *dd, DWORD p, PDWORD t, BYTE *b, DWORD n, PDWORD need);
BOOL WINAPI rex_SetupDiGetDeviceRegistryPropertyW(HANDLE h, void *dd, DWORD p, PDWORD t, BYTE *b, DWORD n, PDWORD need);
REXAPI BOOL WINAPI rex27_SetupDiGetDeviceRegistryPropertyA(HANDLE h, void *dd, DWORD p, PDWORD t, BYTE *b, DWORD n, PDWORD need)
{ P_RP327 f; BOOL r = prop327(h, dd, p, t, b, n, need, 0); if (r != 2) return r; f = (P_RP327)set327(h, "SetupDiGetDeviceRegistryPropertyA"); return (f ? f : rex_SetupDiGetDeviceRegistryPropertyA)(h, dd, p, t, b, n, need); }
REXAPI BOOL WINAPI rex27_SetupDiGetDeviceRegistryPropertyW(HANDLE h, void *dd, DWORD p, PDWORD t, BYTE *b, DWORD n, PDWORD need)
{ P_RP327 f; BOOL r = prop327(h, dd, p, t, b, n, need, 1); if (r != 2) return r; f = (P_RP327)set327(h, "SetupDiGetDeviceRegistryPropertyW"); return (f ? f : rex_SetupDiGetDeviceRegistryPropertyW)(h, dd, p, t, b, n, need); }
SET327(HKEY, SetupDiOpenDevRegKey, (HANDLE h, void *dd, DWORD scope, DWORD prof, DWORD kt, REGSAM sam), (h, dd, scope, prof, kt, sam))
SET327(BOOL, SetupDiEnumDeviceInterfaces, (HANDLE h, void *dd, const GUID *g, DWORD k, void *out), (h, dd, g, k, out))
SET327(BOOL, SetupDiGetDeviceInterfaceDetailW, (HANDLE h, PVOID id, PVOID det, DWORD n, PDWORD need, void *dd), (h, id, det, n, need, dd))
SET327(BOOL, SetupDiGetDeviceInterfaceDetailA, (HANDLE h, PVOID id, PVOID det, DWORD n, PDWORD need, void *dd), (h, id, det, n, need, dd))
SET327(BOOL, SetupDiGetDevicePropertyW, (HANDLE h, PVOID dd, const void *k, ULONG *type, PBYTE buf, DWORD cap, PDWORD need, DWORD fl), (h, dd, k, type, buf, cap, need, fl))
SET327(BOOL, SetupDiGetDevicePropertyKeys, (HANDLE h, PVOID dd, void *keys, DWORD cap, PDWORD need, DWORD fl), (h, dd, keys, cap, need, fl))
SET327(BOOL, SetupDiOpenDeviceInterfaceA, (HANDLE h, LPCSTR path, DWORD fl, void *d), (h, path, fl, d))
SET327(BOOL, SetupDiOpenDeviceInterfaceW, (HANDLE h, LPCWSTR path, DWORD fl, void *d), (h, path, fl, d))
SET327(HKEY, SetupDiOpenDeviceInterfaceRegKey, (HANDLE h, void *d, DWORD res, REGSAM sam), (h, d, res, sam))
SET327(BOOL, SetupDiDeleteDeviceInfo, (HANDLE h, PVOID dd), (h, dd))
SET327(BOOL, SetupDiDeleteDeviceInterfaceData, (HANDLE h, void *d), (h, d))
SET327(BOOL, SetupDiBuildDriverInfoList, (HANDLE h, PVOID dd, DWORD type), (h, dd, type))
SET327(BOOL, SetupDiEnumDriverInfoA, (HANDLE h, PVOID dd, DWORD type, DWORD k, PVOID o), (h, dd, type, k, o))
SET327(BOOL, SetupDiEnumDriverInfoW, (HANDLE h, PVOID dd, DWORD type, DWORD k, PVOID o), (h, dd, type, k, o))
SET327(BOOL, SetupDiDestroyDriverInfoList, (HANDLE h, PVOID dd, DWORD type), (h, dd, type))
SET327(BOOL, SetupDiGetDriverInfoDetailA, (HANDLE h, PVOID dd, PVOID di, PVOID det, DWORD n, PDWORD need), (h, dd, di, det, n, need))
SET327(BOOL, SetupDiGetDriverInfoDetailW, (HANDLE h, PVOID dd, PVOID di, PVOID det, DWORD n, PDWORD need), (h, dd, di, det, n, need))
SET327(BOOL, SetupDiGetSelectedDriverA, (HANDLE h, PVOID dd, PVOID o), (h, dd, o))
SET327(BOOL, SetupDiGetSelectedDriverW, (HANDLE h, PVOID dd, PVOID o), (h, dd, o))
SET327(BOOL, SetupDiSetSelectedDriverA, (HANDLE h, PVOID dd, PVOID d), (h, dd, d))
SET327(BOOL, SetupDiSetSelectedDriverW, (HANDLE h, PVOID dd, PVOID d), (h, dd, d))
SET327(BOOL, SetupDiSetSelectedDevice, (HANDLE h, PVOID dd), (h, dd))
SET327(BOOL, SetupDiGetSelectedDevice, (HANDLE h, void *dd), (h, dd))
SET327(BOOL, SetupDiCreateDeviceInfoA, (HANDLE h, LPCSTR name, const GUID *g, LPCSTR desc, HWND w, DWORD fl, PVOID dd), (h, name, g, desc, w, fl, dd))
SET327(BOOL, SetupDiCreateDeviceInfoW, (HANDLE h, LPCWSTR name, const GUID *g, LPCWSTR desc, HWND w, DWORD fl, PVOID dd), (h, name, g, desc, w, fl, dd))
SET327(BOOL, SetupDiGetDeviceInstallParamsA, (HANDLE h, void *dd, void *p), (h, dd, p))
SET327(BOOL, SetupDiSetDeviceInstallParamsA, (HANDLE h, void *dd, void *p), (h, dd, p))
SET327(BOOL, SetupDiGetClassInstallParamsA, (HANDLE h, void *dd, void *p, DWORD n, PDWORD need), (h, dd, p, n, need))
SET327(BOOL, SetupDiSetClassInstallParamsA, (HANDLE h, void *dd, const void *p, DWORD n), (h, dd, p, n))
SET327(BOOL, SetupDiGetDeviceInstallParamsW, (HANDLE h, void *dd, void *p), (h, dd, p))
SET327(BOOL, SetupDiSetDeviceInstallParamsW, (HANDLE h, void *dd, void *p), (h, dd, p))
SET327(BOOL, SetupDiGetClassInstallParamsW, (HANDLE h, void *dd, void *p, DWORD n, PDWORD need), (h, dd, p, n, need))
SET327(BOOL, SetupDiSetClassInstallParamsW, (HANDLE h, void *dd, const void *p, DWORD n), (h, dd, p, n))

DN327(DWORD, CM_Get_Parent, (PDWORD out, DWORD dn, ULONG fl), (out, dn, fl))
DN327(DWORD, CM_Get_Child, (PDWORD out, DWORD dn, ULONG fl), (out, dn, fl))
DN327(DWORD, CM_Get_Sibling, (PDWORD out, DWORD dn, ULONG fl), (out, dn, fl))
DN327(DWORD, CM_Get_Device_ID_Size, (PULONG len, DWORD dn, ULONG fl), (len, dn, fl))
DN327(DWORD, CM_Get_Device_IDW, (DWORD dn, LPWSTR b, ULONG n, ULONG fl), (dn, b, n, fl))
DN327(DWORD, CM_Get_Device_IDA, (DWORD dn, LPSTR b, ULONG n, ULONG fl), (dn, b, n, fl))
DN327(DWORD, CM_Get_DevNode_Status, (PULONG st, PULONG prob, DWORD dn, ULONG fl), (st, prob, dn, fl))
DN327(DWORD, CM_Get_DevNode_Registry_PropertyW, (DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl), (dn, p, type, buf, len, fl))
DN327(DWORD, CM_Get_DevNode_PropertyW, (DWORD dn, const void *k, ULONG *type, PBYTE buf, PULONG len, ULONG fl), (dn, k, type, buf, len, fl))
DN327(DWORD, CM_Get_DevNode_Property_ExW, (DWORD dn, const void *k, ULONG *type, PBYTE buf, PULONG len, ULONG fl, HANDLE m), (dn, k, type, buf, len, fl, m))
DN327(DWORD, CM_Get_DevNode_Registry_PropertyA, (DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl), (dn, p, type, buf, len, fl))
DN327(DWORD, CM_Get_DevNode_Registry_Property_ExA, (DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl, HANDLE m), (dn, p, type, buf, len, fl, m))
DN327(DWORD, CM_Get_DevNode_Registry_Property_ExW, (DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl, HANDLE m), (dn, p, type, buf, len, fl, m))
DN327(DWORD, CM_Open_DevNode_Key, (DWORD dn, REGSAM sam, ULONG prof, ULONG disp, PHKEY k, ULONG fl), (dn, sam, prof, disp, k, fl))
DN327(DWORD, CM_Open_DevNode_Key_Ex, (DWORD dn, REGSAM sam, ULONG prof, ULONG disp, PHKEY k, ULONG fl, HANDLE m), (dn, sam, prof, disp, k, fl, m))
DN327(DWORD, CM_Get_Parent_Ex, (PDWORD o, DWORD dn, ULONG fl, HANDLE m), (o, dn, fl, m))
DN327(DWORD, CM_Get_Child_Ex, (PDWORD o, DWORD dn, ULONG fl, HANDLE m), (o, dn, fl, m))
DN327(DWORD, CM_Get_Sibling_Ex, (PDWORD o, DWORD dn, ULONG fl, HANDLE m), (o, dn, fl, m))
DN327(DWORD, CM_Get_DevNode_Status_Ex, (PULONG s, PULONG p, DWORD dn, ULONG fl, HANDLE m), (s, p, dn, fl, m))
DN327(DWORD, CM_Get_Device_ID_ExA, (DWORD dn, LPSTR b, ULONG n, ULONG fl, HANDLE m), (dn, b, n, fl, m))
DN327(DWORD, CM_Get_Device_ID_ExW, (DWORD dn, LPWSTR b, ULONG n, ULONG fl, HANDLE m), (dn, b, n, fl, m))
DN327(DWORD, CM_Get_Device_ID_Size_Ex, (PULONG len, DWORD dn, ULONG fl, HANDLE m), (len, dn, fl, m))
DN327(DWORD, CM_Get_First_Log_Conf, (ULONG_PTR *c, DWORD dn, ULONG fl), (c, dn, fl))
DN327(DWORD, CM_Get_First_Log_Conf_Ex, (ULONG_PTR *c, DWORD dn, ULONG fl, HANDLE m), (c, dn, fl, m))

/* ---- what has no set and no device yet: the classes REXSHIM has a list of ----------------------- */
static int ours327(const GUID *g)
{
    static const struct { DWORD a; WORD b, c; } K[] = { { 0x53F56307UL, 0xB6BF, 0x11D0 }, { 0x53F56308UL, 0xB6BF, 0x11D0 }, { 0x53F5630AUL, 0xB6BF, 0x11D0 }, { 0x53F5630DUL, 0xB6BF, 0x11D0 }, { 0x53F56311UL, 0xB6BF, 0x11D0 },
        { 0x2ACCFE60UL, 0xC130, 0x11D2 }, { 0xA5DCBF10UL, 0x6530, 0x11D2 }, { 0xF18A0E88UL, 0xC30C, 0x11D0 }, { 0x3ABF6F2DUL, 0x71C4, 0x462A } };      /* disk, CD-ROM, partition, volume, floppy; storage port; USB device, hub, host controller */
    int i; if (!g) return 0;
    for (i = 0; i < (int)(sizeof K / sizeof K[0]); i++) if (g->Data1 == K[i].a && g->Data2 == K[i].b && g->Data3 == K[i].c) return 1;
    return 0;
}
HANDLE WINAPI rex_SetupDiGetClassDevsA(const GUID *g, LPCSTR e, HWND w, DWORD fl); HANDLE WINAPI rex_SetupDiGetClassDevsW(const GUID *g, LPCWSTR e, HWND w, DWORD fl);
HANDLE WINAPI rex_SetupDiGetClassDevsExA(const GUID *g, LPCSTR e, HWND w, DWORD fl, HANDLE set, LPCSTR m, PVOID r); HANDLE WINAPI rex_SetupDiGetClassDevsExW(const GUID *g, LPCWSTR e, HWND w, DWORD fl, HANDLE set, LPCWSTR m, PVOID r);
/* 1: H is the answer (ours has devices), 0: the system is asked */
static int kept327(const GUID *g, DWORD fl, HANDLE h)
{
    struct { DWORD cb; GUID g; DWORD dn; ULONG_PTR r; } d; DWORD e = GetLastError();
    if (h == INVALID_HANDLE_VALUE) return 0;
    d.cb = sizeof d; if (rex_SetupDiEnumDeviceInfo(h, 0, &d)) { SetLastError(e); return 1; }
    rex_SetupDiDestroyDeviceInfoList(h); return 0;
}
#define TRY327(g, fl) (mixed327() && ((fl) & 0x10 /* DIGCF_DEVICEINTERFACE */) && !((fl) & 4 /* DIGCF_ALLCLASSES */) && ours327(g))
#define DEVS327(fn, A, V) REXAPI HANDLE WINAPI rex27_##fn A \
{ \
    typedef HANDLE (WINAPI *P) A; P f; HANDLE h; \
    if (TRY327(g, fl)) { h = rex_##fn V; if (kept327(g, fl, h)) return h; } \
    f = mixed327() ? (P)fn327(#fn) : NULL; \
    return f ? f V : rex_##fn V; \
}
DEVS327(SetupDiGetClassDevsA, (const GUID *g, LPCSTR e, HWND w, DWORD fl), (g, e, w, fl))
DEVS327(SetupDiGetClassDevsW, (const GUID *g, LPCWSTR e, HWND w, DWORD fl), (g, e, w, fl))
DEVS327(SetupDiGetClassDevsExA, (const GUID *g, LPCSTR e, HWND w, DWORD fl, HANDLE set, LPCSTR m, PVOID r), (g, e, w, fl, set, m, r))
DEVS327(SetupDiGetClassDevsExW, (const GUID *g, LPCWSTR e, HWND w, DWORD fl, HANDLE set, LPCWSTR m, PVOID r), (g, e, w, fl, set, m, r))
/* a device by its name: the system's first, then ours */
#define LOC327(fn, A, V) DWORD WINAPI rex_##fn A; REXAPI DWORD WINAPI rex27_##fn A { typedef DWORD (WINAPI *P) A; P f = mixed327() ? (P)fn327(#fn) : NULL; DWORD r = f ? f V : 13; return r ? rex_##fn V : r; }
LOC327(CM_Locate_DevNodeA, (PDWORD o, LPSTR id, ULONG fl), (o, id, fl))
LOC327(CM_Locate_DevNodeW, (PDWORD o, LPWSTR id, ULONG fl), (o, id, fl))
LOC327(CM_Locate_DevNode_ExA, (PDWORD o, LPSTR id, ULONG fl, HANDLE m), (o, id, fl, m))
LOC327(CM_Locate_DevNode_ExW, (PDWORD o, LPWSTR id, ULONG fl, HANDLE m), (o, id, fl, m))
/* the interfaces of a class as a list of names: ours when there are any (an empty list is one zero) */
DWORD WINAPI rex_CM_Get_Device_Interface_List_SizeA(PULONG len, const GUID *g, LPCSTR dev, ULONG fl);
static int list327(const GUID *g) { ULONG n = 0; return !mixed327() || (ours327(g) && !rex_CM_Get_Device_Interface_List_SizeA(&n, g, NULL, 0) && n > 1); }
#define IFS327(fn, A, V) DWORD WINAPI rex_##fn A; REXAPI DWORD WINAPI rex27_##fn A { typedef DWORD (WINAPI *P) A; P f = list327(g) ? NULL : (P)fn327(#fn); return f ? f V : rex_##fn V; }
IFS327(CM_Get_Device_Interface_List_SizeA, (PULONG len, const GUID *g, LPCSTR dev, ULONG fl), (len, g, dev, fl))
IFS327(CM_Get_Device_Interface_List_SizeW, (PULONG len, const GUID *g, LPCWSTR dev, ULONG fl), (len, g, dev, fl))
IFS327(CM_Get_Device_Interface_List_Size_ExA, (PULONG len, const GUID *g, LPCSTR dev, ULONG fl, HANDLE m), (len, g, dev, fl, m))
IFS327(CM_Get_Device_Interface_List_Size_ExW, (PULONG len, const GUID *g, LPCWSTR dev, ULONG fl, HANDLE m), (len, g, dev, fl, m))
IFS327(CM_Get_Device_Interface_ListA, (const GUID *g, LPCSTR dev, PCHAR b, ULONG n, ULONG fl), (g, dev, b, n, fl))
IFS327(CM_Get_Device_Interface_ListW, (const GUID *g, LPCWSTR dev, PWCHAR b, ULONG n, ULONG fl), (g, dev, b, n, fl))
IFS327(CM_Get_Device_Interface_List_ExA, (const GUID *g, LPCSTR dev, PCHAR b, ULONG n, ULONG fl, HANDLE m), (g, dev, b, n, fl, m))
IFS327(CM_Get_Device_Interface_List_ExW, (const GUID *g, LPCWSTR dev, PWCHAR b, ULONG n, ULONG fl, HANDLE m), (g, dev, b, n, fl, m))

int rexsh_oldcrypt(const char *fn);                        /* shimlook.c */
int rexsh_devlists_override(const char *name) { return rexfix_devlists(name) || rexsh_oldcrypt(name); }
