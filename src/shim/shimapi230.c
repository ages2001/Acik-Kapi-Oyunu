/*
 * shimapi230.c - RetroExtender shim, batch 230: devices - their properties, lists, drivers to choose from, HID
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   setupapi / cfgmgr32
 *     SetupDiGetDevicePropertyW SetupDiGetDevicePropertyKeys CM_Get_DevNode_PropertyW     (Windows Vista)
 *     CM_Get_DevNode_Registry_PropertyA CM_Get_Device_ID_List(_Size)A/W
 *     CM_Get_Device_Interface_List(_Size)A/W CM_Open_DevNode_Key CM_Get_Version
 *     the ..._Ex forms and CM_Connect_Machine for this computer, log_conf and res_des
 *     SetupDiOpenDeviceInterfaceA/W SetupDiOpenDeviceInterfaceRegKey SetupDiDeleteDeviceInfo
 *     SetupDiGet/SetDeviceInstallParamsA/W SetupDiGet/SetClassInstallParamsA/W
 *     SetupDiBuildDriverInfoList SetupDiEnumDriverInfoA/W SetupDiDestroyDriverInfoList
 *     SetupDiGetDriverInfoDetailA/W SetupDiGet/SetSelectedDriverA/W SetupDiGet/SetSelectedDevice
 *     SetupDiCallClassInstaller SetupDiCreateDeviceInfoA/W SetupDiSetDeviceRegistryPropertyA/W
 *     SetupDiRegisterDeviceInfo SetupDiRemoveDevice SetupDiChangeState SetupDiRestartDevices
 *     SwDevicePropertySet, newdev DiUninstallDevice DiInstallDevice
 *   hid       all of HidD_ and HidP_ REXSHIM did not have
 *
 * The devices are those of shimapi102.c: PCI functions, disks, drives, volumes, USB devices.
 * What is asked about them gets the true answer - also "there is none": no
 * driver package fits, no key in the registry, no human interface device (that
 * class of devices came with Windows 98 and 2000).  What would change a device
 * fails; nothing here could do it.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

#ifndef REXAPI
#define REXAPI
#endif
int rexsh_dev_next(int after); int rexsh_dev_id(int i, char *b); int rexsh_dev_prop(int i, DWORD p, DWORD *type, char *b, int *istext);        /* shimapi102.c */
int rexsh_dev_of_node(DWORD dn); DWORD rexsh_dev_node(int i); int rexsh_dev_parent(int i); int rexsh_dev_of_set(HANDLE h, const void *dd); BOOL rexsh_dev_drop(HANDLE h, const void *dd);
int rexsh_dev_open_if(HANDLE h, const char *path, void *out); int rexsh_dev_text(int i, int t, char *b, int cap);        /* t: rexdevs.h */
#define CR_OK          0
#define CR_POINTER     3
#define CR_FLAG        4
#define CR_DEVNODE     5
#define CR_LOGCONF     6
#define CR_RESDES      7
#define CR_NODEVNODE   0x0D
#define CR_NOMORELOG   0x0E
#define CR_NOMORERES   0x0F
#define CR_SMALL       0x1A
#define CR_NOVALUE     0x25
#define CR_NOKEY       0x2E
#define CR_MACHINE     0x2F
#define CR_DATA        0x1F
#define E_NOKEY230     0xE0000204UL                            /* ERROR_KEY_DOES_NOT_EXIST */
#define E_NOSEL230     0xE0000203UL                            /* ERROR_NO_DRIVER_SELECTED */
#define E_NOIF230      0xE0000225UL                            /* ERROR_NO_SUCH_DEVICE_INTERFACE */
#define E_NOPAR230     0xE0000215UL                            /* ERROR_NO_CLASSINSTALL_PARAMS */
static BOOL no230(DWORD e) { SetLastError(e); return FALSE; }
static void narrow230(char *a, int n, const WCHAR *w) { a[0] = 0; if (w) WideCharToMultiByte(CP_ACP, 0, w, -1, a, n, NULL, NULL); }

/* ==== properties by key ====================================================== */
typedef struct { GUID fmt; ULONG pid; } PK230;                                        /* DEVPROPKEY */
static const GUID F_DEV230  = { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } };     /* the registry properties, number + 2 */
static const GUID F_INST230 = { 0x78c34fc8, 0x104a, 0x4aca, { 0x9e, 0xa4, 0x52, 0x4d, 0x52, 0x99, 0x6e, 0x57 } };
static const GUID F_REL230  = { 0x4340a6c5, 0x93fa, 0x4706, { 0x97, 0x2c, 0x7b, 0x64, 0x80, 0x08, 0xa5, 0xa7 } };
static const GUID F_PRES230 = { 0x540b947e, 0x8b40, 0x45bc, { 0xa8, 0xa2, 0x6a, 0x0b, 0x89, 0x4c, 0xbd, 0xa2 } };
static const GUID F_NAME230 = { 0xb725f130, 0x47ef, 0x101a, { 0xa5, 0xf1, 0x02, 0x60, 0x8c, 0x9e, 0xeb, 0xac } };
#define SAME230(a, b) (!memcmp(&(a), &(b), sizeof(GUID)))
#define T_U32 7
#define T_GUID 0xD
#define T_BOOL 0x11
#define T_STR 0x12
#define T_BIN 0x1003
#define T_LIST 0x2012
static int hex230(const char *s, int n) { int v = 0; while (n--) { int c = *s++; v = v * 16 + (c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } return v; }
static void guid230(const char *s, GUID *g)                                            /* "{xxxxxxxx-....}" */
{
    int i; static const BYTE at[8] = { 20, 22, 25, 27, 29, 31, 33, 35 };
    g->Data1 = ((DWORD)hex230(s + 1, 4) << 16) | (DWORD)hex230(s + 5, 4); g->Data2 = (WORD)hex230(s + 10, 4); g->Data3 = (WORD)hex230(s + 15, 4);
    for (i = 0; i < 8; i++) g->Data4[i] = (BYTE)hex230(s + at[i], 2);
}
/* value of a key into o (2048 bytes); its length in bytes, -1: the device has none */
static int value230(int dev, const PK230 *k, ULONG *type, BYTE *o)
{
    char v[1024]; DWORD t = 0; int n, tx = 0, p = -1, i;
    if (SAME230(k->fmt, F_DEV230) && k->pid >= 2) p = (int)k->pid - 2;
    else if (SAME230(k->fmt, F_NAME230) && k->pid == 10) p = 0;
    if (p >= 0) {
        n = rexsh_dev_prop(dev, (DWORD)p, &t, v, &tx); if (n < 0) return -1;
        if (tx && p == 8) { *type = T_GUID; guid230(v, (GUID *)o); return sizeof(GUID); }
        if (tx) { *type = t == REG_MULTI_SZ ? T_LIST : T_STR; return MultiByteToWideChar(CP_ACP, 0, v, n, (LPWSTR)o, 1024) * (int)sizeof(WCHAR); }
        *type = p == 0x13 ? T_GUID : t == REG_DWORD ? T_U32 : T_BIN; memcpy(o, v, (size_t)n);
        return n;
    }
    if (SAME230(k->fmt, F_INST230) && k->pid == 256) { n = rexsh_dev_id(dev, v) + 1; *type = T_STR; return MultiByteToWideChar(CP_ACP, 0, v, n, (LPWSTR)o, 1024) * (int)sizeof(WCHAR); }
    if (SAME230(k->fmt, F_REL230)) switch (k->pid) {
    case 2: *type = T_U32; *(DWORD *)o = 0x01800008UL; return 4;                       /* started */
    case 3: *type = T_U32; *(DWORD *)o = 0; return 4;                                  /* no problem */
    case 8: i = rexsh_dev_parent(dev); if (i < -1) return -1; n = rexsh_dev_id(i, v) + 1; *type = T_STR; return MultiByteToWideChar(CP_ACP, 0, v, n, (LPWSTR)o, 1024) * (int)sizeof(WCHAR);
    case 9: case 10: {                                                                 /* children, siblings */
        int me = dev, par = rexsh_dev_parent(dev), at = 0;
        for (i = rexsh_dev_next(-1); i != -3; i = rexsh_dev_next(i)) {
            if (k->pid == 9 ? rexsh_dev_parent(i) != me : (i == me || par < -1 || rexsh_dev_parent(i) != par)) continue;
            n = rexsh_dev_id(i, v) + 1; if (at + n > 1000) break;
            at += MultiByteToWideChar(CP_ACP, 0, v, n, (LPWSTR)o + at, 1000 - at);
        }
        if (!at) return -1;
        ((LPWSTR)o)[at++] = 0; *type = T_LIST; return at * (int)sizeof(WCHAR);
    }
    }
    if (SAME230(k->fmt, F_PRES230) && k->pid == 4) { n = rexsh_dev_text(dev, DVT_PRODUCT, v, 1000); if (n < 0) return -1; *type = T_STR; return MultiByteToWideChar(CP_ACP, 0, v, n + 1, (LPWSTR)o, 1024) * (int)sizeof(WCHAR); }        /* DEVPKEY_Device_BusReportedDeviceDesc */
    if (SAME230(k->fmt, F_PRES230) && k->pid == 5) { *type = T_BOOL; o[0] = 0xFF; return 1; }
    return -1;
}
REXAPI DWORD WINAPI rex_CM_Get_DevNode_PropertyW(DWORD dn, const PK230 *k, ULONG *type, PBYTE buf, PULONG len, ULONG fl)
{
    BYTE o[2048]; ULONG t = 0, cap; int n, d;
    if (!k || !type || !len || (*len && !buf)) return CR_POINTER;
    if (fl & ~0x20000000UL) return CR_FLAG;
    d = rexsh_dev_of_node(dn); if (d == -3) return CR_DEVNODE;
    n = value230(d, k, &t, o); cap = *len; *type = 0;
    if (n < 0) { *len = 0; return CR_NOVALUE; }
    *type = t; *len = (ULONG)n;
    if (cap < (ULONG)n) return CR_SMALL;
    memcpy(buf, o, (size_t)n);
    return CR_OK;
}
REXAPI DWORD WINAPI rex_CM_Get_DevNode_Property_ExW(DWORD dn, const PK230 *k, ULONG *type, PBYTE buf, PULONG len, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_DevNode_PropertyW(dn, k, type, buf, len, fl); }
REXAPI BOOL WINAPI rex_SetupDiGetDevicePropertyW(HANDLE h, PVOID dd, const PK230 *k, ULONG *type, PBYTE buf, DWORD cap, PDWORD need, DWORD fl)
{
    BYTE o[2048]; ULONG t = 0; int n, d = rexsh_dev_of_set(h, dd);
    if (d == -3) return FALSE;
    if (!k || !type || (cap && !buf)) return no230(ERROR_INVALID_PARAMETER);
    if (fl) return no230(1004 /* ERROR_INVALID_FLAGS */);
    n = value230(d, k, &t, o);
    if (n < 0) { *type = 0; if (need) *need = 0; return no230(1168 /* ERROR_NOT_FOUND */); }
    *type = t; if (need) *need = (DWORD)n;
    if (cap < (DWORD)n) return no230(ERROR_INSUFFICIENT_BUFFER);
    memcpy(buf, o, (size_t)n);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiGetDevicePropertyKeys(HANDLE h, PVOID dd, PK230 *keys, DWORD cap, PDWORD need, DWORD fl)
{
    BYTE o[2048]; ULONG t; PK230 k; DWORD n = 0; int i, d = rexsh_dev_of_set(h, dd);
    if (d == -3) return FALSE;
    if (fl) return no230(1004);
    if (cap && !keys) return no230(ERROR_INVALID_USER_BUFFER);
#define KEY230 do { if (value230(d, &k, &t, o) >= 0) { if (n < cap) keys[n] = k; n++; } } while (0)
    k.fmt = F_DEV230; for (i = 0; i < 0x26; i++) { k.pid = (ULONG)i + 2; KEY230; }
    k.fmt = F_INST230; k.pid = 256; KEY230;
    k.fmt = F_REL230; for (i = 2; i < 11; i++) { k.pid = (ULONG)i; KEY230; }
    k.fmt = F_PRES230; k.pid = 4; KEY230; k.pid = 5; KEY230;
    k.fmt = F_NAME230; k.pid = 10; KEY230;
#undef KEY230
    if (need) *need = n;
    return n <= cap ? TRUE : no230(ERROR_INSUFFICIENT_BUFFER);
}
REXAPI DWORD WINAPI rex_CM_Get_DevNode_Registry_PropertyA(DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl)
{
    char v[1024]; DWORD t = 0; int n, tx, d; ULONG cap;
    (void)fl;
    if (!len) return CR_POINTER;
    d = rexsh_dev_of_node(dn); if (d == -3) return CR_DEVNODE;
    n = p ? rexsh_dev_prop(d, p - 1, &t, v, &tx) : -1; if (n < 0) return CR_NOVALUE;
    if (type) *type = t;
    cap = *len; *len = (ULONG)n;
    if (!buf || cap < (ULONG)n) return CR_SMALL;
    memcpy(buf, v, (size_t)n);
    return CR_OK;
}
REXAPI DWORD WINAPI rex_CM_Get_DevNode_Registry_Property_ExA(DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_DevNode_Registry_PropertyA(dn, p, type, buf, len, fl); }
DWORD WINAPI rex_CM_Get_DevNode_Registry_PropertyW(DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl);
REXAPI DWORD WINAPI rex_CM_Get_DevNode_Registry_Property_ExW(DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_DevNode_Registry_PropertyW(dn, p, type, buf, len, fl); }

/* ==== lists of ids and of interfaces ========================================= */
/* the ids that pass the filter, one after the other, a zero at the end; o NULL: only counted (characters) */
static DWORD ids230(const char *flt, ULONG fl, char *o, ULONG cap, ULONG *count)
{
    char id[300], v[1024]; ULONG at = 0; int i, n, k = flt ? lstrlenA(flt) : 0, tx, any = 0; DWORD t, how = fl & 0x23F;
    if (fl & ~0x10033FUL) return CR_FLAG;
    if (how && !k) return CR_POINTER;
    if (!o) dv_fresh(300);                                                             /* the question for the size comes first: what is there now */
    for (i = rexsh_dev_next(-2); i != -3; i = rexsh_dev_next(i)) {
        n = rexsh_dev_id(i, id);
        if (how & 1) { char c = id[k < n ? k : n]; if (k > n || c != '\\') continue; id[k] = 0; tx = lstrcmpiA(id, flt); id[k] = c; if (tx) continue; }        /* an enumerator, or one with a device's name */
        else if (how & 0x200) { if (rexsh_dev_prop(i, 8, &t, v, &tx) < 0 || lstrcmpiA(v, flt)) continue; }                                                     /* a class's GUID */
        else if (how == 2) { if (rexsh_dev_prop(i, 4, &t, v, &tx) < 0 || lstrcmpiA(v, flt)) continue; }                                                         /* the driver that serves it: Rufus finds the USB disks so */
        else if (how) continue;                                                        /* relations, bus: nothing has any */
        if (o) { if (at + (ULONG)n + 2 > cap) return CR_SMALL; memcpy(o + at, id, (size_t)n + 1); }
        at += (ULONG)n + 1; any = 1;
    }
    if (o) { if (at + 1 > cap) return CR_SMALL; o[at] = 0; }
    at++; if (!any) { if (o && at < cap) o[at] = 0; at++; }
    *count = at;
    return CR_OK;
}
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_List_SizeA(PULONG len, LPCSTR f, ULONG fl) { return len ? ids230(f, fl, NULL, 0, len) : CR_POINTER; }
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_List_SizeW(PULONG len, LPCWSTR f, ULONG fl) { char a[300]; narrow230(a, 300, f); return len ? ids230(f ? a : NULL, fl, NULL, 0, len) : CR_POINTER; }
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_ListA(LPCSTR f, PCHAR b, ULONG n, ULONG fl) { ULONG c; return b && n ? ids230(f, fl, b, n, &c) : CR_POINTER; }
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_ListW(LPCWSTR f, PWCHAR b, ULONG n, ULONG fl)
{
    char a[300], *t; ULONG c, i; DWORD r;
    if (!b || !n) return CR_POINTER;
    narrow230(a, 300, f); t = (char *)HeapAlloc(GetProcessHeap(), 0, n); if (!t) return 2 /* CR_OUT_OF_MEMORY */;
    r = ids230(f ? a : NULL, fl, t, n, &c);
    if (r == CR_OK) for (i = 0; i < c && i < n; i++) b[i] = (WCHAR)(BYTE)t[i];
    HeapFree(GetProcessHeap(), 0, t);
    return r;
}
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_List_Size_ExA(PULONG len, LPCSTR f, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_ID_List_SizeA(len, f, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_List_Size_ExW(PULONG len, LPCWSTR f, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_ID_List_SizeW(len, f, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_List_ExA(LPCSTR f, PCHAR b, ULONG n, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_ID_ListA(f, b, n, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_List_ExW(LPCWSTR f, PWCHAR b, ULONG n, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_ID_ListW(f, b, n, fl); }

typedef struct { DWORD cb; GUID cls; DWORD fl; ULONG_PTR res; } DIF230; typedef struct { DWORD cb; GUID cls; DWORD dn; ULONG_PTR res; } DID230;
HANDLE WINAPI rex_SetupDiGetClassDevsA(const GUID *g, LPCSTR e, HWND w, DWORD fl); BOOL WINAPI rex_SetupDiEnumDeviceInterfaces(HANDLE h, PVOID dd, const GUID *g, DWORD k, DIF230 *out);
BOOL WINAPI rex_SetupDiGetDeviceInterfaceDetailA(HANDLE h, PVOID id, PVOID det, DWORD n, PDWORD need, PVOID dd); BOOL WINAPI rex_SetupDiDestroyDeviceInfoList(HANDLE h);
static DWORD ifs230(const GUID *g, const char *dev, char *o, ULONG cap, ULONG *count)
{
    HANDLE h; DIF230 d; DID230 dd; union { DWORD cb; char b[4 + 320]; } det; DWORD k; ULONG at = 0, L; char id[300]; DWORD r = CR_OK;
    if (!g) return CR_POINTER;
    h = rex_SetupDiGetClassDevsA(g, NULL, NULL, 0x12); if (h == INVALID_HANDLE_VALUE) return 0x13 /* CR_FAILURE */;
    for (k = 0; ; k++) {
        d.cb = sizeof d; if (!rex_SetupDiEnumDeviceInterfaces(h, NULL, g, k, &d)) break;
        det.cb = sizeof(void *) == 8 ? 8 : 5; dd.cb = sizeof dd; if (!rex_SetupDiGetDeviceInterfaceDetailA(h, &d, &det, sizeof det, NULL, &dd)) continue;
        if (dev && dev[0]) { rexsh_dev_id(rexsh_dev_of_node(dd.dn), id); if (lstrcmpiA(id, dev)) continue; }
        L = (ULONG)lstrlenA(det.b + 4) + 1;
        if (o) { if (at + L + 1 > cap) { r = CR_SMALL; break; } memcpy(o + at, det.b + 4, L); }
        at += L;
    }
    rex_SetupDiDestroyDeviceInfoList(h);
    if (r) return r;
    if (o) { if (at + 1 > cap) return CR_SMALL; o[at] = 0; }
    *count = at + 1;
    return CR_OK;
}
REXAPI DWORD WINAPI rex_CM_Get_Device_Interface_List_SizeA(PULONG len, const GUID *g, LPCSTR dev, ULONG fl) { (void)fl; return len ? ifs230(g, dev, NULL, 0, len) : CR_POINTER; }
REXAPI DWORD WINAPI rex_CM_Get_Device_Interface_List_SizeW(PULONG len, const GUID *g, LPCWSTR dev, ULONG fl) { char a[300]; (void)fl; narrow230(a, 300, dev); return len ? ifs230(g, a, NULL, 0, len) : CR_POINTER; }
REXAPI DWORD WINAPI rex_CM_Get_Device_Interface_ListA(const GUID *g, LPCSTR dev, PCHAR b, ULONG n, ULONG fl) { ULONG c; (void)fl; return b && n ? ifs230(g, dev, b, n, &c) : CR_POINTER; }
REXAPI DWORD WINAPI rex_CM_Get_Device_Interface_ListW(const GUID *g, LPCWSTR dev, PWCHAR b, ULONG n, ULONG fl)
{
    char a[300], *t; ULONG c, i; DWORD r;
    (void)fl;
    if (!b || !n) return CR_POINTER;
    narrow230(a, 300, dev); t = (char *)HeapAlloc(GetProcessHeap(), 0, n); if (!t) return 2;
    r = ifs230(g, a, t, n, &c);
    if (r == CR_OK) for (i = 0; i < c; i++) b[i] = (WCHAR)(BYTE)t[i];
    HeapFree(GetProcessHeap(), 0, t);
    return r;
}
REXAPI DWORD WINAPI rex_CM_Get_Device_Interface_List_Size_ExA(PULONG len, const GUID *g, LPCSTR dev, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_Interface_List_SizeA(len, g, dev, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Device_Interface_List_Size_ExW(PULONG len, const GUID *g, LPCWSTR dev, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_Interface_List_SizeW(len, g, dev, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Device_Interface_List_ExA(const GUID *g, LPCSTR dev, PCHAR b, ULONG n, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_Interface_ListA(g, dev, b, n, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Device_Interface_List_ExW(const GUID *g, LPCWSTR dev, PWCHAR b, ULONG n, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_Interface_ListW(g, dev, b, n, fl); }

/* ==== keys, other computers, resources ======================================= */
REXAPI WORD WINAPI rex_CM_Get_Version(void) { return 0x0400; }
REXAPI WORD WINAPI rex_CM_Get_Version_Ex(HANDLE m) { (void)m; return 0x0400; }
REXAPI DWORD WINAPI rex_CM_Open_DevNode_Key(DWORD dn, REGSAM sam, ULONG prof, ULONG disp, PHKEY k, ULONG fl)
{ (void)sam; (void)prof; (void)disp; (void)fl; if (!k) return CR_POINTER; *k = NULL; return rexsh_dev_of_node(dn) == -3 ? CR_DEVNODE : CR_NOKEY; }        /* no keys of devices without Plug and Play */
REXAPI DWORD WINAPI rex_CM_Open_DevNode_Key_Ex(DWORD dn, REGSAM sam, ULONG prof, ULONG disp, PHKEY k, ULONG fl, HANDLE m) { (void)m; return rex_CM_Open_DevNode_Key(dn, sam, prof, disp, k, fl); }
static int here230(const char *name)                                                  /* "\\this-computer" */
{ char me[MAX_COMPUTERNAME_LENGTH + 1]; DWORD n = sizeof me; if (!name || !name[0]) return 1; if (name[0] == '\\' && name[1] == '\\') name += 2; return GetComputerNameA(me, &n) && !lstrcmpiA(me, name); }
#define HERE230 ((HANDLE)(ULONG_PTR)0x52455831UL)
REXAPI DWORD WINAPI rex_CM_Connect_MachineA(LPCSTR name, HANDLE *m) { if (!m) return CR_POINTER; *m = NULL; if (!here230(name)) return CR_MACHINE; *m = HERE230; return CR_OK; }
REXAPI DWORD WINAPI rex_CM_Connect_MachineW(LPCWSTR name, HANDLE *m) { char a[MAX_PATH]; narrow230(a, MAX_PATH, name); return rex_CM_Connect_MachineA(a, m); }
REXAPI DWORD WINAPI rex_CM_Disconnect_Machine(HANDLE m) { return m == HERE230 ? CR_OK : 0x35 /* CR_INVALID_MACHINENAME */; }
DWORD WINAPI rex_CM_Get_Parent(PDWORD o, DWORD dn, ULONG fl); DWORD WINAPI rex_CM_Get_Child(PDWORD o, DWORD dn, ULONG fl); DWORD WINAPI rex_CM_Get_Sibling(PDWORD o, DWORD dn, ULONG fl); DWORD WINAPI rex_CM_Get_DevNode_Status(PULONG s, PULONG p, DWORD dn, ULONG fl);
DWORD WINAPI rex_CM_Get_Device_IDA(DWORD dn, LPSTR b, ULONG n, ULONG fl); DWORD WINAPI rex_CM_Get_Device_IDW(DWORD dn, LPWSTR b, ULONG n, ULONG fl); DWORD WINAPI rex_CM_Get_Device_ID_Size(PULONG len, DWORD dn, ULONG fl);
DWORD WINAPI rex_CM_Locate_DevNodeA(PDWORD o, LPSTR id, ULONG fl); DWORD WINAPI rex_CM_Locate_DevNodeW(PDWORD o, LPWSTR id, ULONG fl);
REXAPI DWORD WINAPI rex_CM_Get_Parent_Ex(PDWORD o, DWORD dn, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Parent(o, dn, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Child_Ex(PDWORD o, DWORD dn, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Child(o, dn, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Sibling_Ex(PDWORD o, DWORD dn, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Sibling(o, dn, fl); }
REXAPI DWORD WINAPI rex_CM_Get_DevNode_Status_Ex(PULONG s, PULONG p, DWORD dn, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_DevNode_Status(s, p, dn, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_ExA(DWORD dn, LPSTR b, ULONG n, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_IDA(dn, b, n, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_ExW(DWORD dn, LPWSTR b, ULONG n, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_IDW(dn, b, n, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_Size_Ex(PULONG len, DWORD dn, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_Device_ID_Size(len, dn, fl); }
REXAPI DWORD WINAPI rex_CM_Locate_DevNode_ExA(PDWORD o, LPSTR id, ULONG fl, HANDLE m) { (void)m; return rex_CM_Locate_DevNodeA(o, id, fl); }
REXAPI DWORD WINAPI rex_CM_Locate_DevNode_ExW(PDWORD o, LPWSTR id, ULONG fl, HANDLE m) { (void)m; return rex_CM_Locate_DevNodeW(o, id, fl); }
/* what a device was given is known to the drivers only */
REXAPI DWORD WINAPI rex_CM_Get_First_Log_Conf(ULONG_PTR *c, DWORD dn, ULONG fl) { if ((fl & ~0xFUL) || fl > 5) return CR_FLAG; if (c) *c = 0; return rexsh_dev_of_node(dn) == -3 ? CR_DEVNODE : CR_NOMORELOG; }
REXAPI DWORD WINAPI rex_CM_Get_First_Log_Conf_Ex(ULONG_PTR *c, DWORD dn, ULONG fl, HANDLE m) { (void)m; return rex_CM_Get_First_Log_Conf(c, dn, fl); }
REXAPI DWORD WINAPI rex_CM_Get_Next_Log_Conf(ULONG_PTR *n, ULONG_PTR c, ULONG fl) { (void)c; (void)fl; if (n) *n = 0; return CR_LOGCONF; }
REXAPI DWORD WINAPI rex_CM_Free_Log_Conf_Handle(ULONG_PTR c) { (void)c; return CR_LOGCONF; }
REXAPI DWORD WINAPI rex_CM_Get_Next_Res_Des(ULONG_PTR *n, ULONG_PTR r, ULONG id, PULONG got, ULONG fl) { (void)r; (void)id; (void)got; (void)fl; if (n) *n = 0; return CR_RESDES; }
REXAPI DWORD WINAPI rex_CM_Free_Res_Des_Handle(ULONG_PTR r) { (void)r; return CR_RESDES; }
REXAPI DWORD WINAPI rex_CM_Get_Res_Des_Data_Size(PULONG n, ULONG_PTR r, ULONG fl) { (void)r; (void)fl; if (!n) return CR_POINTER; *n = 0; return CR_RESDES; }
REXAPI DWORD WINAPI rex_CM_Get_Res_Des_Data(ULONG_PTR r, PVOID b, ULONG n, ULONG fl) { (void)r; (void)b; (void)n; (void)fl; return CR_RESDES; }

/* ==== a set's further functions ============================================== */
REXAPI BOOL WINAPI rex_SetupDiOpenDeviceInterfaceA(HANDLE h, LPCSTR path, DWORD fl, DIF230 *d)
{
    int r;
    if (!path || (d && d->cb != sizeof *d)) return no230(ERROR_INVALID_PARAMETER);
    (void)fl; SetLastError(0); r = lstrlenA(path) > 4 ? rexsh_dev_open_if(h, path, d) : -3;
    if (r == -3) return no230(GetLastError() == ERROR_INVALID_HANDLE ? ERROR_INVALID_HANDLE : E_NOIF230);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiOpenDeviceInterfaceW(HANDLE h, LPCWSTR path, DWORD fl, DIF230 *d) { char a[MAX_PATH]; narrow230(a, MAX_PATH, path); return rex_SetupDiOpenDeviceInterfaceA(h, path ? a : NULL, fl, d); }
REXAPI HKEY WINAPI rex_SetupDiOpenDeviceInterfaceRegKey(HANDLE h, DIF230 *d, DWORD res, REGSAM sam) { (void)h; (void)res; (void)sam; SetLastError(!d || d->cb != sizeof *d ? ERROR_INVALID_USER_BUFFER : ERROR_FILE_NOT_FOUND); return (HKEY)INVALID_HANDLE_VALUE; }
REXAPI BOOL WINAPI rex_SetupDiDeleteDeviceInfo(HANDLE h, PVOID dd) { return rexsh_dev_drop(h, dd); }
REXAPI BOOL WINAPI rex_SetupDiDeleteDeviceInterfaceData(HANDLE h, DIF230 *d) { DID230 x; if (!d || d->cb != sizeof *d) return no230(ERROR_INVALID_USER_BUFFER); memset(&x, 0, sizeof x); x.cb = sizeof x; x.dn = rexsh_dev_node((int)d->res - 1); return rexsh_dev_drop(h, &x); }

/* parameters a program notes down for a set or for one of its devices: kept, handed out again */
typedef struct N230 { struct N230 *next; HANDLE set; int dev, kind; DWORD cb; BYTE b[1]; } N230;                /* kind 0: installation, 1: for the class installer, 2: the device chosen */
static N230 *g_n230; static CRITICAL_SECTION g_cs230; static LONG g_i230;
static BOOL keep230(HANDLE h, int dev, int kind, const void *p, DWORD cb)
{
    N230 *n = NULL, **q, *o;
    if (p) { n = (N230 *)HeapAlloc(GetProcessHeap(), 0, sizeof *n + cb); if (!n) return no230(ERROR_NOT_ENOUGH_MEMORY); n->set = h; n->dev = dev; n->kind = kind; n->cb = cb; memcpy(n->b, p, cb); }
    rexl_cs_once(&g_i230, &g_cs230); EnterCriticalSection(&g_cs230);
    for (q = &g_n230; (o = *q) != NULL; ) if (o->set == h && o->dev == dev && o->kind == kind) { *q = o->next; HeapFree(GetProcessHeap(), 0, o); } else q = &o->next;
    if (n) { n->next = g_n230; g_n230 = n; }
    LeaveCriticalSection(&g_cs230);
    return TRUE;
}
static DWORD kept230(HANDLE h, int dev, int kind, void *p, DWORD cap)                   /* its length, 0: none */
{
    N230 *n; DWORD r = 0;
    rexl_cs_once(&g_i230, &g_cs230); EnterCriticalSection(&g_cs230);
    for (n = g_n230; n; n = n->next) if (n->set == h && n->dev == dev && n->kind == kind) { r = n->cb; if (p && cap) memcpy(p, n->b, r < cap ? r : cap); break; }
    LeaveCriticalSection(&g_cs230);
    return r;
}
static int one230(HANDLE h, PVOID dd)                                                 /* a device of the set, or (-1) the set itself */
{ DID230 x; int r; if (dd) return rexsh_dev_of_set(h, dd); memset(&x, 0, sizeof x); SetLastError(0); r = rexsh_dev_of_set(h, &x); return r == -3 && GetLastError() == ERROR_INVALID_HANDLE ? -3 : -1; }
#if !defined(_WIN64)
#pragma pack(push, 1)
#endif
typedef struct { DWORD cb, fl, flex; HWND w; PVOID fn, ctx, queue; ULONG_PTR cres; DWORD res; char path[MAX_PATH]; } IPA230;
typedef struct { DWORD cb, fl, flex; HWND w; PVOID fn, ctx, queue; ULONG_PTR cres; DWORD res; WCHAR path[MAX_PATH]; } IPW230;
#if !defined(_WIN64)
#pragma pack(pop)
#endif
#define PARAMS230(suf, T) \
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInstallParams##suf(HANDLE h, PVOID dd, T *p) \
{ int d = one230(h, dd); if (d == -3) return FALSE; if (!p || p->cb != sizeof *p) return no230(ERROR_INVALID_USER_BUFFER); if (kept230(h, d, 0, NULL, 0) == sizeof *p) kept230(h, d, 0, p, sizeof *p); else { memset(p, 0, sizeof *p); p->cb = sizeof *p; } return TRUE; } \
REXAPI BOOL WINAPI rex_SetupDiSetDeviceInstallParams##suf(HANDLE h, PVOID dd, T *p) \
{ int d = one230(h, dd); if (d == -3) return FALSE; if (!p || p->cb != sizeof *p) return no230(ERROR_INVALID_USER_BUFFER); return keep230(h, d, 0, p, sizeof *p); } \
REXAPI BOOL WINAPI rex_SetupDiGetClassInstallParams##suf(HANDLE h, PVOID dd, DWORD *p, DWORD n, PDWORD need) \
{ int d = one230(h, dd); DWORD c; if (d == -3) return FALSE; if (p && n < 8) return no230(ERROR_INVALID_USER_BUFFER); c = kept230(h, d, 1, NULL, 0); if (!c) return no230(E_NOPAR230); if (need) *need = c; if (n < c) return no230(ERROR_INSUFFICIENT_BUFFER); kept230(h, d, 1, p, n); return TRUE; } \
REXAPI BOOL WINAPI rex_SetupDiSetClassInstallParams##suf(HANDLE h, PVOID dd, const DWORD *p, DWORD n) \
{ int d = one230(h, dd); if (d == -3) return FALSE; if (p && (n < 8 || p[0] != 8 || !p[1])) return no230(ERROR_INVALID_PARAMETER); return keep230(h, d, 1, n ? p : NULL, n); }
PARAMS230(A, IPA230)
PARAMS230(W, IPW230)

/* ---- drivers to choose from: no package of a later Windows is known here, the search finds none -------- */
REXAPI BOOL WINAPI rex_SetupDiBuildDriverInfoList(HANDLE h, PVOID dd, DWORD type) { if (one230(h, dd) == -3) return FALSE; return type == 1 || type == 2 ? TRUE : no230(ERROR_INVALID_PARAMETER); }
REXAPI BOOL WINAPI rex_SetupDiEnumDriverInfoA(HANDLE h, PVOID dd, DWORD type, DWORD k, PVOID o) { (void)type; (void)k; (void)o; if (one230(h, dd) == -3) return FALSE; return no230(ERROR_NO_MORE_ITEMS); }
REXAPI BOOL WINAPI rex_SetupDiEnumDriverInfoW(HANDLE h, PVOID dd, DWORD type, DWORD k, PVOID o) { return rex_SetupDiEnumDriverInfoA(h, dd, type, k, o); }
REXAPI BOOL WINAPI rex_SetupDiDestroyDriverInfoList(HANDLE h, PVOID dd, DWORD type) { (void)type; return one230(h, dd) != -3; }
REXAPI BOOL WINAPI rex_SetupDiGetDriverInfoDetailA(HANDLE h, PVOID dd, PVOID di, PVOID det, DWORD n, PDWORD need) { (void)di; (void)det; (void)n; (void)need; if (one230(h, dd) == -3) return FALSE; return no230(ERROR_INVALID_PARAMETER); }
REXAPI BOOL WINAPI rex_SetupDiGetDriverInfoDetailW(HANDLE h, PVOID dd, PVOID di, PVOID det, DWORD n, PDWORD need) { return rex_SetupDiGetDriverInfoDetailA(h, dd, di, det, n, need); }
REXAPI BOOL WINAPI rex_SetupDiGetSelectedDriverA(HANDLE h, PVOID dd, PVOID o) { (void)o; if (one230(h, dd) == -3) return FALSE; return no230(E_NOSEL230); }
REXAPI BOOL WINAPI rex_SetupDiGetSelectedDriverW(HANDLE h, PVOID dd, PVOID o) { return rex_SetupDiGetSelectedDriverA(h, dd, o); }
REXAPI BOOL WINAPI rex_SetupDiSetSelectedDriverA(HANDLE h, PVOID dd, PVOID d) { if (one230(h, dd) == -3) return FALSE; return d ? no230(ERROR_INVALID_PARAMETER) : TRUE; }      /* (none: that is so already) */
REXAPI BOOL WINAPI rex_SetupDiSetSelectedDriverW(HANDLE h, PVOID dd, PVOID d) { return rex_SetupDiSetSelectedDriverA(h, dd, d); }
REXAPI BOOL WINAPI rex_SetupDiSetSelectedDevice(HANDLE h, PVOID dd) { int d; if (!dd) return no230(ERROR_INVALID_PARAMETER); d = rexsh_dev_of_set(h, dd); return d != -3 && keep230(h, -1, 2, dd, sizeof(DID230)); }
REXAPI BOOL WINAPI rex_SetupDiGetSelectedDevice(HANDLE h, DID230 *dd)
{ if (one230(h, NULL) == -3) return FALSE; if (!dd || dd->cb != sizeof *dd) return no230(ERROR_INVALID_USER_BUFFER); return kept230(h, -1, 2, dd, sizeof *dd) ? TRUE : no230(0xE0000211UL /* ERROR_NO_DEVICE_SELECTED */); }

/* ---- what would change devices ---------------------------------------------- */
#define NOCHANGE230(name, params, h, dd) REXAPI BOOL WINAPI rex_##name params { return one230(h, dd) == -3 ? FALSE : no230(ERROR_NOT_SUPPORTED); }
NOCHANGE230(SetupDiCallClassInstaller, (DWORD fn, HANDLE h, PVOID dd), h, ((void)fn, dd))
NOCHANGE230(SetupDiSetDeviceRegistryPropertyA, (HANDLE h, PVOID dd, DWORD p, const BYTE *b, DWORD n), h, ((void)p, (void)b, (void)n, dd))
NOCHANGE230(SetupDiSetDeviceRegistryPropertyW, (HANDLE h, PVOID dd, DWORD p, const BYTE *b, DWORD n), h, ((void)p, (void)b, (void)n, dd))
NOCHANGE230(SetupDiRegisterDeviceInfo, (HANDLE h, PVOID dd, DWORD fl, PVOID cmp, PVOID ctx, PVOID dup), h, ((void)fl, (void)cmp, (void)ctx, (void)dup, dd))
NOCHANGE230(SetupDiRemoveDevice, (HANDLE h, PVOID dd), h, dd)
NOCHANGE230(SetupDiUnremoveDevice, (HANDLE h, PVOID dd), h, dd)
NOCHANGE230(SetupDiChangeState, (HANDLE h, PVOID dd), h, dd)
NOCHANGE230(SetupDiRestartDevices, (HANDLE h, PVOID dd), h, dd)
NOCHANGE230(SetupDiInstallDevice, (HANDLE h, PVOID dd), h, dd)
NOCHANGE230(SetupDiSelectBestCompatDrv, (HANDLE h, PVOID dd), h, dd)
REXAPI BOOL WINAPI rex_SetupDiCreateDeviceInfoA(HANDLE h, LPCSTR name, const GUID *g, LPCSTR desc, HWND w, DWORD fl, PVOID dd) { (void)desc; (void)w; (void)fl; (void)dd; if (one230(h, NULL) == -3) return FALSE; return no230(name && g ? ERROR_NOT_SUPPORTED : ERROR_INVALID_PARAMETER); }
REXAPI BOOL WINAPI rex_SetupDiCreateDeviceInfoW(HANDLE h, LPCWSTR name, const GUID *g, LPCWSTR desc, HWND w, DWORD fl, PVOID dd) { (void)desc; return rex_SetupDiCreateDeviceInfoA(h, name ? "x" : NULL, g, NULL, w, fl, dd); }
REXAPI BOOL WINAPI rex_DiUninstallDevice(HWND w, HANDLE h, PVOID dd, DWORD fl, PBOOL boot) { (void)w; if (fl) return no230(1004); if (boot) *boot = FALSE; return rexsh_dev_of_set(h, dd) == -3 ? FALSE : no230(ERROR_NOT_SUPPORTED); }
REXAPI BOOL WINAPI rex_DiInstallDevice(HWND w, HANDLE h, PVOID dd, PVOID drv, DWORD fl, PBOOL boot) { (void)w; (void)drv; (void)fl; if (boot) *boot = FALSE; return rexsh_dev_of_set(h, dd) == -3 ? FALSE : no230(ERROR_NOT_SUPPORTED); }
REXAPI HRESULT WINAPI rex_SwDevicePropertySet(PVOID dev, ULONG n, const void *p) { (void)n; (void)p; return dev ? (HRESULT)0x80070032L : E_INVALIDARG; }

/* ==== human interface devices ================================================= */
/* Every function takes a device of that class or what one gave: there are none
 * here, and the answers are those for something else in its place. */
#define BADPP230 ((LONG)0xC0110001L)                                                  /* HIDP_STATUS_INVALID_PREPARSED_DATA */
static BOOLEAN hidh230(HANDLE h) { DWORD t; if (!h || h == INVALID_HANDLE_VALUE) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; } SetLastError(0); t = GetFileType(h); if (t == FILE_TYPE_UNKNOWN && GetLastError()) SetLastError(ERROR_INVALID_HANDLE); else SetLastError(ERROR_INVALID_FUNCTION); return FALSE; }
#define HIDD230(name, params, use) REXAPI BOOLEAN WINAPI rex_HidD_##name params { use; return hidh230(h); }
HIDD230(GetAttributes, (HANDLE h, PVOID a), (void)a)
HIDD230(GetPreparsedData, (HANDLE h, PVOID *p), if (p) *p = NULL)
HIDD230(FlushQueue, (HANDLE h), (void)0)
HIDD230(GetConfiguration, (HANDLE h, PVOID c, ULONG n), (void)c; (void)n)
HIDD230(SetConfiguration, (HANDLE h, PVOID c, ULONG n), (void)c; (void)n)
HIDD230(GetFeature, (HANDLE h, PVOID b, ULONG n), (void)b; (void)n)
HIDD230(SetFeature, (HANDLE h, PVOID b, ULONG n), (void)b; (void)n)
HIDD230(GetInputReport, (HANDLE h, PVOID b, ULONG n), (void)b; (void)n)
HIDD230(SetOutputReport, (HANDLE h, PVOID b, ULONG n), (void)b; (void)n)
HIDD230(GetNumInputBuffers, (HANDLE h, PULONG n), (void)n)
HIDD230(SetNumInputBuffers, (HANDLE h, ULONG n), (void)n)
HIDD230(GetPhysicalDescriptor, (HANDLE h, PVOID b, ULONG n), (void)b; (void)n)
HIDD230(GetManufacturerString, (HANDLE h, PVOID b, ULONG n), (void)b; (void)n)
HIDD230(GetProductString, (HANDLE h, PVOID b, ULONG n), (void)b; (void)n)
HIDD230(GetSerialNumberString, (HANDLE h, PVOID b, ULONG n), (void)b; (void)n)
HIDD230(GetIndexedString, (HANDLE h, ULONG i, PVOID b, ULONG n), (void)i; (void)b; (void)n)
HIDD230(GetMsGenreDescriptor, (HANDLE h, PVOID b, ULONG n), (void)b; (void)n)
REXAPI BOOLEAN WINAPI rex_HidD_FreePreparsedData(PVOID p) { (void)p; SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
#define HIDP230(name, params, use) REXAPI LONG WINAPI rex_HidP_##name params { use; return BADPP230; }
HIDP230(GetCaps, (PVOID pp, PVOID c), (void)pp; (void)c)
HIDP230(GetButtonCaps, (int rt, PVOID c, PUSHORT n, PVOID pp), (void)rt; (void)c; (void)n; (void)pp)
HIDP230(GetValueCaps, (int rt, PVOID c, PUSHORT n, PVOID pp), (void)rt; (void)c; (void)n; (void)pp)
HIDP230(GetSpecificButtonCaps, (int rt, USHORT pg, USHORT ln, USHORT us, PVOID c, PUSHORT n, PVOID pp), (void)rt; (void)pg; (void)ln; (void)us; (void)c; (void)n; (void)pp)
HIDP230(GetSpecificValueCaps, (int rt, USHORT pg, USHORT ln, USHORT us, PVOID c, PUSHORT n, PVOID pp), (void)rt; (void)pg; (void)ln; (void)us; (void)c; (void)n; (void)pp)
HIDP230(GetLinkCollectionNodes, (PVOID c, PULONG n, PVOID pp), (void)c; (void)n; (void)pp)
HIDP230(GetExtendedAttributes, (int rt, USHORT di, PVOID pp, PVOID a, PULONG n), (void)rt; (void)di; (void)pp; (void)a; (void)n)
HIDP230(InitializeReportForID, (int rt, UCHAR id, PVOID pp, PCHAR r, ULONG n), (void)rt; (void)id; (void)pp; (void)r; (void)n)
HIDP230(GetData, (int rt, PVOID d, PULONG n, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)d; (void)n; (void)pp; (void)r; (void)rn)
HIDP230(SetData, (int rt, PVOID d, PULONG n, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)d; (void)n; (void)pp; (void)r; (void)rn)
HIDP230(GetUsages, (int rt, USHORT pg, USHORT ln, PUSHORT u, PULONG n, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)pg; (void)ln; (void)u; (void)n; (void)pp; (void)r; (void)rn)
HIDP230(GetUsagesEx, (int rt, USHORT ln, PVOID u, PULONG n, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)ln; (void)u; (void)n; (void)pp; (void)r; (void)rn)
HIDP230(SetUsages, (int rt, USHORT pg, USHORT ln, PUSHORT u, PULONG n, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)pg; (void)ln; (void)u; (void)n; (void)pp; (void)r; (void)rn)
HIDP230(UnsetUsages, (int rt, USHORT pg, USHORT ln, PUSHORT u, PULONG n, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)pg; (void)ln; (void)u; (void)n; (void)pp; (void)r; (void)rn)
HIDP230(GetUsageValue, (int rt, USHORT pg, USHORT ln, USHORT us, PULONG v, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)pg; (void)ln; (void)us; (void)v; (void)pp; (void)r; (void)rn)
HIDP230(SetUsageValue, (int rt, USHORT pg, USHORT ln, USHORT us, ULONG v, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)pg; (void)ln; (void)us; (void)v; (void)pp; (void)r; (void)rn)
HIDP230(GetScaledUsageValue, (int rt, USHORT pg, USHORT ln, USHORT us, PLONG v, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)pg; (void)ln; (void)us; (void)v; (void)pp; (void)r; (void)rn)
HIDP230(SetScaledUsageValue, (int rt, USHORT pg, USHORT ln, USHORT us, LONG v, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)pg; (void)ln; (void)us; (void)v; (void)pp; (void)r; (void)rn)
HIDP230(GetUsageValueArray, (int rt, USHORT pg, USHORT ln, USHORT us, PCHAR v, USHORT vn, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)pg; (void)ln; (void)us; (void)v; (void)vn; (void)pp; (void)r; (void)rn)
HIDP230(SetUsageValueArray, (int rt, USHORT pg, USHORT ln, USHORT us, PCHAR v, USHORT vn, PVOID pp, PCHAR r, ULONG rn), (void)rt; (void)pg; (void)ln; (void)us; (void)v; (void)vn; (void)pp; (void)r; (void)rn)
REXAPI ULONG WINAPI rex_HidP_MaxDataListLength(int rt, PVOID pp) { (void)rt; (void)pp; return 0; }
/* two lists of usages: what the second has not and what is new in it; these need no device */
REXAPI LONG WINAPI rex_HidP_UsageListDifference(const USHORT *was, const USHORT *is, PUSHORT gone, PUSHORT made, ULONG n)
{
    ULONG i, j, g = 0, m = 0;
    for (i = 0; i < n && was[i]; i++) { for (j = 0; j < n && is[j] && is[j] != was[i]; j++) ; if (j == n || !is[j]) gone[g++] = was[i]; }
    for (i = 0; i < n && is[i]; i++) { for (j = 0; j < n && was[j] && was[j] != is[i]; j++) ; if (j == n || !was[j]) made[m++] = is[i]; }
    while (g < n) gone[g++] = 0;
    while (m < n) made[m++] = 0;
    return 0x00110000L;                                                               /* HIDP_STATUS_SUCCESS */
}
