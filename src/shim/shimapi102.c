/*
 * RetroExtender - REXSHIM: SetupDi / Configuration Manager device lists on
 * systems without Plug and Play, or with one that knows no disks (Windows NT
 * 3.x / 4.0, 95, 98, ME).
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * Measured with GPU-Z 2.72 on NT 3.1: "Could not enumerate PNP devices. Did
 * you disable the Plug and Play service?" - it finds the graphics card by
 * SetupDiGetClassDevs and the device's properties.  BOOTICE 1.3.4 and Rufus
 * 4.16 list disks and sticks by GUID_DEVINTERFACE_DISK, and Rufus looks up the
 * way from a USB hub to the disk by CM_Get_Child, _Sibling and _Parent.
 *
 * The devices are those of the tree of rexdevs.h (shimapi320.c), under a root
 * devnode "HTREE\ROOT\0".  What a device has no value for is refused with
 * ERROR_INVALID_DATA / CR_NO_SUCH_VALUE, as Windows does; driver and hardware
 * keys do not exist (ERROR_KEY_DOES_NOT_EXIST).
 *
 * A list is made of what is there when the program asks for it: each
 * SetupDiGetClassDevs looks round again, so a stick that has come or gone
 * since is seen.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

#define REXAPI
#ifndef ERROR_INVALID_MACHINENAME
#define ERROR_INVALID_MACHINENAME 0xE0000220UL
#endif
#ifndef ERROR_KEY_DOES_NOT_EXIST
#define ERROR_KEY_DOES_NOT_EXIST 0xE0000204UL
#endif
#ifndef ERROR_NO_SUCH_DEVINST
#define ERROR_NO_SUCH_DEVINST 0xE000020BUL
#endif

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

/* ---- ids and properties ----------------------------------------------------- */
#define ROOTID "HTREE\\ROOT\\0"
static int instid102(int i, char *b) { DVNODE *n = dv_any(i); lstrcpyA(b, n ? n->t[DVT_ID] : ROOTID); return lstrlenA(b); }        /* b: 300 */
static int guidstr102(const GUID *g, char *b)
{
    return wsprintfA(b, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", (unsigned long)g->Data1, g->Data2, g->Data3,
                     g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}
static const GUID G_BUS_PCI = { 0xc8ebdfb0, 0xb510, 0x11d0, { 0x80, 0xe5, 0x00, 0xa0, 0xc9, 0x25, 0x42, 0xe3 } }, G_BUS_USB = { 0x9d7debbc, 0xc85d, 0x11d1, { 0x9e, 0xb4, 0x00, 0x60, 0x08, 0xc3, 0xa1, 0x9a } };
/* a device property: its type and value (length in bytes; text in ANSI, made wide below); -1: the device has none */
static int prop102(int i, DWORD p, DWORD *type, char *b, int *istext)
{
    static const signed char TX[0x26] = { DVT_DESC, DVT_HW, DVT_COMPAT, -1, DVT_SERVICE, -1, -1, DVT_CLASS, -1, DVT_DRIVER, -1, DVT_MFG, DVT_FRIENDLY, DVT_LOCATION, DVT_NT, -1, -1, -1, -1, -1, -1, -1, DVT_ENUM,
                                          -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, DVT_PATHS, -1, -1 };
    DVNODE *n = dv_node(i); int L; const char *s; DWORD v;
    if (!n) return -1;
    *istext = 1; *type = REG_SZ;
    if (p == 0x08) return n->cls.Data1 ? guidstr102(&n->cls, b) + 1 : -1;                  /* SPDRP_CLASSGUID */
    if (p < 0x26 && TX[p] >= 0) {
        s = n->t[TX[p]]; if (!s) return -1;
        if (DVT_ISLIST(TX[p])) { *type = REG_MULTI_SZ; for (L = 0; s[L]; L += lstrlenA(s + L) + 1) ; L++; } else L = lstrlenA(s) + 1;
        if (L > 1000) return -1;
        memcpy(b, s, (size_t)L);
        return L;
    }
    *istext = 0; *type = REG_DWORD;
    switch (p) {
    case 0x0A: case 0x22: v = 0; break;                                                    /* CONFIGFLAGS, INSTALL_STATE: installed */
    case 0x0F: if (!(n->has & DVH_CAPS)) return -1; v = n->caps; break;
    case 0x10: if (n->kind != DV_PCI) return -1; v = (DWORD)(n->use >> 3 & 31); break;     /* UI_NUMBER */
    case 0x13: if (n->kind != DV_PCI && n->kind != DV_USB && n->kind != DV_HUB) return -1; *type = REG_BINARY; memcpy(b, n->kind == DV_PCI ? &G_BUS_PCI : &G_BUS_USB, sizeof(GUID)); return sizeof(GUID);        /* BUSTYPEGUID */
    case 0x14: if (n->kind == DV_PCI) v = 5; else if (n->kind == DV_USB || n->kind == DV_HUB) v = 15; else return -1; break;                                              /* LEGACYBUSTYPE: PCIBus, PNPBus */
    case 0x15: if (!(n->has & DVH_BUSNO)) return -1; v = n->busno; break;
    case 0x1C: if (!(n->has & DVH_ADDRESS)) return -1; v = n->address; break;
    case 0x1F: case 0x20: if (!(n->has & DVH_REMOVAL)) return -1; v = n->removal; break;   /* REMOVAL_POLICY, its hardware default */
    default: return -1;
    }
    *(DWORD *)b = v;
    return 4;
}

/* ---- device information sets ------------------------------------------ */
#define SETMAGIC 0x53444552UL   /* "REDS" */
#define MAXSET 512
typedef struct { DWORD magic; GUID cls; int hascls; int n; short idx[MAXSET]; int isif; } RX102_SET;     /* isif: the devices with an interface of the class (hascls 0: of any) */
typedef struct { DWORD cbSize; GUID ClassGuid; DWORD DevInst; ULONG_PTR Reserved; } RX102_DID;

#define DIGCF_DEFAULT_ 0x01
#define DIGCF_PRESENT_ 0x02
#define DIGCF_ALLCLASSES_ 0x04
#define DIGCF_PROFILE_ 0x08
#define DIGCF_DEVICEINTERFACE_ 0x10
/* devnode handles: index + 2 (1: the root), behind a base where the system has numbers of its own (shimapi327.c) */
#define ROOTDN (dv_dnbase() + 1)
#define DN_OF(i) (dv_dnbase() + (DWORD)((i) + 2))
#define IX_OF(dn) ((int)((dn) - dv_dnbase()) - 2)

static RX102_SET *set102(HANDLE h)
{
    RX102_SET *s = (RX102_SET *)h;
    if (!s || s == (RX102_SET *)INVALID_HANDLE_VALUE || IsBadReadPtr(s, sizeof(DWORD)) || s->magic != SETMAGIC) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    return s;
}
static RX102_SET *newset102(const GUID *g)
{
    RX102_SET *s = (RX102_SET *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s);
    if (!s) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    s->magic = SETMAGIC;
    if (g) { s->cls = *g; s->hascls = 1; }
    return s;
}
static void into102(RX102_SET *s, int i) { int k; for (k = 0; k < s->n; k++) if (s->idx[k] == i) return; if (s->n < MAXSET) s->idx[s->n++] = (short)i; }
/* enumr: a list of devices by the first part of their ids ("USB") or by a whole id; for interfaces the id of the device */
static int named102(const DVNODE *n, const char *e)
{
    int k;
    if (!e || !e[0]) return 1;
    for (k = 0; e[k] && e[k] != '\\'; k++) ;
    if (e[k]) return !lstrcmpiA(n->t[DVT_ID], e);
    return n->t[DVT_ENUM] && !lstrcmpiA(n->t[DVT_ENUM], e);
}
void rexsh_watch_disks(void);                                                               /* shimapi326.c: tells the program when one comes or goes */
static HANDLE classdevs102(const GUID *g, const char *enumr, DWORD fl)
{
    RX102_SET *s; int i, k; DVNODE *n; int pass;
    if (!(fl & DIGCF_ALLCLASSES_) && !g) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    s = newset102((fl & DIGCF_ALLCLASSES_) ? NULL : g);
    if (!s) return INVALID_HANDLE_VALUE;
    s->isif = (fl & DIGCF_DEVICEINTERFACE_) != 0;
    rexsh_watch_disks();
    dv_fresh(100); dv_lock();
    for (pass = 0; pass < 2; pass++) for (i = 0; i < dv_count(); i++) {                     /* disks by their numbers: the order of the system */
        if ((n = dv_node(i)) == NULL || !named102(n, enumr) || (n->kind == DV_DISK) != !pass) continue;
        if (s->isif) {
            if (fl & DIGCF_ALLCLASSES_) { if (n->kind != DV_OTHER && n->kind != DV_FTDISK) into102(s, i); }
            else if (dv_ifget(i, g, NULL)) into102(s, i);
        } else if ((fl & DIGCF_ALLCLASSES_) || !memcmp(&n->cls, g, sizeof(GUID))) into102(s, i);
    }
    for (i = 1; i < s->n; i++) for (k = i; k > 0; k--) {
        DVNODE *a = dv_any(s->idx[k - 1]), *b = dv_any(s->idx[k]); short t;
        if (a->kind != b->kind || (a->kind != DV_DISK && a->kind != DV_CDROM && a->kind != DV_VOLUME) || a->num <= b->num) break;
        t = s->idx[k]; s->idx[k] = s->idx[k - 1]; s->idx[k - 1] = t;
    }
    dv_unlock();
    rexsh_trace(s->isif ? "SetupDiGetClassDevs: interfaces of class (Data1); devices" : "SetupDiGetClassDevs: class (Data1), flags; devices", enumr, g ? g->Data1 : 0, ((DWORD)s->n << 16) | fl);
    SetLastError(0);
    return (HANDLE)s;
}
REXAPI HANDLE WINAPI rex_SetupDiGetClassDevsA(const GUID *g, LPCSTR e, HWND w, DWORD fl) { (void)w; return classdevs102(g, e, fl); }
REXAPI HANDLE WINAPI rex_SetupDiGetClassDevsW(const GUID *g, LPCWSTR e, HWND w, DWORD fl)
{
    char a[300]; (void)w;
    a[0] = 0; if (e) WideCharToMultiByte(CP_ACP, 0, e, -1, a, sizeof a, NULL, NULL);
    return classdevs102(g, a, fl);
}
REXAPI HANDLE WINAPI rex_SetupDiGetClassDevsExA(const GUID *g, LPCSTR e, HWND w, DWORD fl, HANDLE set, LPCSTR m, PVOID r)
{
    (void)w; (void)r;
    if (m && m[0]) { SetLastError(ERROR_INVALID_MACHINENAME); return INVALID_HANDLE_VALUE; }
    if (set && set != INVALID_HANDLE_VALUE) {
        RX102_SET *s = set102(set), *t; int i;
        if (!s) return INVALID_HANDLE_VALUE;
        t = (RX102_SET *)classdevs102(g, e, fl);
        if (t == (RX102_SET *)INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;
        for (i = 0; i < t->n; i++) into102(s, t->idx[i]);
        t->magic = 0; HeapFree(GetProcessHeap(), 0, t);
        return set;
    }
    return classdevs102(g, e, fl);
}
REXAPI HANDLE WINAPI rex_SetupDiGetClassDevsExW(const GUID *g, LPCWSTR e, HWND w, DWORD fl, HANDLE set, LPCWSTR m, PVOID r)
{
    char a[300], ma[8];
    a[0] = 0; if (e) WideCharToMultiByte(CP_ACP, 0, e, -1, a, sizeof a, NULL, NULL);
    ma[0] = 0; if (m && m[0]) { ma[0] = 'x'; ma[1] = 0; }
    return rex_SetupDiGetClassDevsExA(g, a, w, fl, set, ma, r);
}
REXAPI HANDLE WINAPI rex_SetupDiCreateDeviceInfoList(const GUID *g, HWND w)
{
    RX102_SET *s; (void)w;
    s = newset102(g);
    return s ? (HANDLE)s : INVALID_HANDLE_VALUE;
}
REXAPI HANDLE WINAPI rex_SetupDiCreateDeviceInfoListExW(const GUID *g, HWND w, LPCWSTR m, PVOID r)
{
    (void)r;
    if (m && m[0]) { SetLastError(ERROR_INVALID_MACHINENAME); return INVALID_HANDLE_VALUE; }
    return rex_SetupDiCreateDeviceInfoList(g, w);
}
REXAPI HANDLE WINAPI rex_SetupDiCreateDeviceInfoListExA(const GUID *g, HWND w, LPCSTR m, PVOID r)
{
    (void)r;
    if (m && m[0]) { SetLastError(ERROR_INVALID_MACHINENAME); return INVALID_HANDLE_VALUE; }
    return rex_SetupDiCreateDeviceInfoList(g, w);
}
REXAPI BOOL WINAPI rex_SetupDiDestroyDeviceInfoList(HANDLE h)
{
    RX102_SET *s = set102(h);
    if (!s) return FALSE;
    s->magic = 0;
    HeapFree(GetProcessHeap(), 0, s);
    return TRUE;
}
/* SP_DEVINFO_LIST_DETAIL_DATA_W: cbSize, ClassGuid, RemoteMachineHandle, RemoteMachineName[263] */
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInfoListDetailW(HANDLE h, BYTE *det)
{
    RX102_SET *s = set102(h);
    if (!s) return FALSE;
    if (!det || *(DWORD *)det < 4 + sizeof(GUID) + sizeof(HANDLE) + 2) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    memcpy(det + 4, &s->cls, sizeof(GUID));
    *(HANDLE *)(det + 4 + sizeof(GUID)) = NULL;
    *(WCHAR *)(det + 4 + sizeof(GUID) + sizeof(HANDLE)) = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInfoListDetailA(HANDLE h, BYTE *det)
{
    RX102_SET *s = set102(h);
    if (!s) return FALSE;
    if (!det || *(DWORD *)det < 4 + sizeof(GUID) + sizeof(HANDLE) + 1) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    memcpy(det + 4, &s->cls, sizeof(GUID));
    *(HANDLE *)(det + 4 + sizeof(GUID)) = NULL;
    *(det + 4 + sizeof(GUID) + sizeof(HANDLE)) = 0;
    return TRUE;
}
static void fill102(RX102_DID *dd, int i)
{
    memcpy(&dd->ClassGuid, &dv_any(i)->cls, sizeof(GUID));
    dd->DevInst = DN_OF(i);
    dd->Reserved = (ULONG_PTR)(i + 1);
}
REXAPI BOOL WINAPI rex_SetupDiEnumDeviceInfo(HANDLE h, DWORD k, RX102_DID *dd)
{
    RX102_SET *s = set102(h);
    if (!s) return FALSE;
    if (!dd || dd->cbSize != sizeof(RX102_DID)) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    if ((int)k >= s->n) { SetLastError(ERROR_NO_MORE_ITEMS); return FALSE; }
    dv_lock(); fill102(dd, s->idx[k]); dv_unlock();
    return TRUE;
}
/* the device of a SP_DEVINFO_DATA: index, -1 when it is not one of ours */
static int dev102(const RX102_DID *dd)
{
    int i;
    if (!dd || dd->cbSize != sizeof(RX102_DID)) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
    i = IX_OF(dd->DevInst);
    if (!dv_any(i)) { SetLastError(ERROR_NO_SUCH_DEVINST); return -1; }
    return i;
}
REXAPI BOOL WINAPI rex_SetupDiOpenDeviceInfoA(HANDLE h, LPCSTR id, HWND w, DWORD fl, RX102_DID *dd)
{
    RX102_SET *s = set102(h); int i;
    (void)w; (void)fl;
    if (!s) return FALSE;
    if (!id) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    dv_lock(); i = dv_find(id); if (i < 0) { dv_scan(); i = dv_find(id); }
    if (i < 0) { dv_unlock(); SetLastError(ERROR_NO_SUCH_DEVINST); return FALSE; }
    into102(s, i);
    if (dd && dd->cbSize == sizeof(RX102_DID)) fill102(dd, i);
    dv_unlock();
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiOpenDeviceInfoW(HANDLE h, LPCWSTR id, HWND w, DWORD fl, RX102_DID *dd)
{
    char a[300];
    a[0] = 0; if (id) WideCharToMultiByte(CP_ACP, 0, id, -1, a, sizeof a, NULL, NULL);
    return rex_SetupDiOpenDeviceInfoA(h, id ? a : NULL, w, fl, dd);
}
static BOOL outstr102(const char *v, int len, BYTE *buf, DWORD cap, DWORD *need, int wide)
{
    /* len: characters with the terminating NUL(s) */
    DWORD n = (DWORD)len * (wide ? 2 : 1);
    if (need) *need = n;
    if (!buf || cap < n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (wide) MultiByteToWideChar(CP_ACP, 0, v, len, (LPWSTR)buf, len); else memcpy(buf, v, (size_t)len);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInstanceIdA(HANDLE h, RX102_DID *dd, LPSTR b, DWORD n, LPDWORD need)
{
    char id[300]; int i, L = 0;
    if (!set102(h)) return FALSE;
    dv_lock(); i = dev102(dd); if (i >= 0) L = instid102(i, id); dv_unlock();
    if (i < 0) return FALSE;
    return outstr102(id, L + 1, (BYTE *)b, n, need, 0);
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInstanceIdW(HANDLE h, RX102_DID *dd, LPWSTR b, DWORD n, LPDWORD need)
{
    char id[300]; int i, L = 0; BOOL r; DWORD nb = 0;
    if (!set102(h)) return FALSE;
    dv_lock(); i = dev102(dd); if (i >= 0) L = instid102(i, id); dv_unlock();
    if (i < 0) return FALSE;
    r = outstr102(id, L + 1, (BYTE *)b, n * 2, &nb, 1);
    if (need) *need = nb / 2;
    return r;
}
static BOOL regprop102(HANDLE h, RX102_DID *dd, DWORD p, PDWORD type, BYTE *buf, DWORD cap, PDWORD need, int wide)
{
    char v[1024]; int i, n, tx; DWORD t = 0;
    if (!set102(h)) return FALSE;
    dv_lock();
    i = dev102(dd);
    n = i >= 0 ? prop102(i, p, &t, v, &tx) : -2;
    dv_unlock();
    rexsh_trace("SetupDiGetDeviceRegistryProperty: property, length", n > 0 && tx ? v : NULL, p, (DWORD)n);
    if (n == -2) return FALSE;
    if (n < 0) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
    if (type) *type = t;
    if (tx) return outstr102(v, n, buf, cap, need, wide);
    if (need) *need = (DWORD)n;
    if (!buf || cap < (DWORD)n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memcpy(buf, v, (size_t)n);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceRegistryPropertyA(HANDLE h, RX102_DID *dd, DWORD p, PDWORD t, BYTE *b, DWORD n, PDWORD need)
{ return regprop102(h, dd, p, t, b, n, need, 0); }
REXAPI BOOL WINAPI rex_SetupDiGetDeviceRegistryPropertyW(HANDLE h, RX102_DID *dd, DWORD p, PDWORD t, BYTE *b, DWORD n, PDWORD need)
{ return regprop102(h, dd, p, t, b, n, need, 1); }
/* no hardware or driver keys without Plug and Play */
REXAPI HKEY WINAPI rex_SetupDiOpenDevRegKey(HANDLE h, RX102_DID *dd, DWORD scope, DWORD prof, DWORD kt, REGSAM sam)
{
    int i;
    (void)scope; (void)prof; (void)kt; (void)sam;
    if (!set102(h)) return (HKEY)INVALID_HANDLE_VALUE;
    dv_lock(); i = dev102(dd); dv_unlock();
    if (i < 0) return (HKEY)INVALID_HANDLE_VALUE;
    rexsh_trace("SetupDiOpenDevRegKey: no key (scope, key type)", NULL, scope, kt);
    SetLastError(ERROR_KEY_DOES_NOT_EXIST);
    return (HKEY)INVALID_HANDLE_VALUE;
}
/* SP_DEVICE_INTERFACE_DATA */
typedef struct { DWORD cbSize; GUID cls; DWORD flags; ULONG_PTR res; } RX102_DIF;
REXAPI BOOL WINAPI rex_SetupDiEnumDeviceInterfaces(HANDLE h, RX102_DID *dd, const GUID *g, DWORD k, RX102_DIF *out)
{
    RX102_SET *s = set102(h); int i, at = 0;
    if (!s) return FALSE;
    if (!out || out->cbSize != sizeof *out) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    dv_lock();
    if (s->isif && g && (!s->hascls || !memcmp(&s->cls, g, sizeof(GUID)))) for (i = 0; i < s->n; i++) {
        if ((dd && dd->DevInst != DN_OF(s->idx[i])) || !dv_ifget(s->idx[i], g, NULL)) continue;
        if (at++ != (int)k) continue;
        out->cls = *g; out->flags = 1 /* SPINT_ACTIVE */; out->res = (ULONG_PTR)(s->idx[i] + 1);
        dv_unlock();
        return TRUE;
    }
    dv_unlock();
    if (!k) rexsh_trace("SetupDiEnumDeviceInterfaces: none (interface class Data1)", NULL, g ? g->Data1 : 0, 0);
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}
/* SP_DEVICE_INTERFACE_DETAIL_DATA: cbSize (5 or 6), then the path */
static BOOL ifdetail102(HANDLE h, const RX102_DIF *id, BYTE *det, DWORD n, PDWORD need, RX102_DID *dd, int wide)
{
    int i; char pth[320]; DWORD want; int L;
    if (!set102(h)) return FALSE;
    if (!id || id->cbSize != sizeof *id) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    dv_lock();
    i = (int)id->res - 1;
    if (!dv_ifget(i, &id->cls, pth)) { dv_unlock(); SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (dd && dd->cbSize == sizeof(RX102_DID)) fill102(dd, i);
    dv_unlock();
    L = lstrlenA(pth) + 1; want = 4 + (DWORD)L * (wide ? 2 : 1);
    if (want < (wide ? 6U : 5U)) want = wide ? 6 : 5;
    if (need) *need = want;
    if (!det || n < want) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (wide) MultiByteToWideChar(CP_ACP, 0, pth, L, (LPWSTR)(det + 4), L); else memcpy(det + 4, pth, (size_t)L);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInterfaceDetailW(HANDLE h, PVOID id, PVOID det, DWORD n, PDWORD need, RX102_DID *dd)
{ return ifdetail102(h, (const RX102_DIF *)id, (BYTE *)det, n, need, dd, 1); }
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInterfaceDetailA(HANDLE h, PVOID id, PVOID det, DWORD n, PDWORD need, RX102_DID *dd)
{ return ifdetail102(h, (const RX102_DIF *)id, (BYTE *)det, n, need, dd, 0); }

/* ---- Configuration Manager ---------------------------------------------- */
#define CR_SUCCESS_ 0
#define CR_INVALID_POINTER_ 3
#define CR_INVALID_DEVNODE_ 5
#define CR_BUFFER_SMALL_ 0x1A
#define CR_NO_SUCH_DEVNODE_ 0x0D
#define CR_NO_SUCH_VALUE_ 0x25

static void first102(void) { if (!dv_count()) dv_scan(); }                                  /* a program that starts here */
static int okdn102(DWORD dn) { return dn == ROOTDN || dv_node(IX_OF(dn)) != NULL; }
REXAPI DWORD WINAPI rex_CM_Get_Parent(PDWORD out, DWORD dn, ULONG fl)
{
    DVNODE *n; DWORD r = CR_SUCCESS_;
    (void)fl;
    if (!out) return CR_INVALID_POINTER_;
    dv_lock(); first102();
    if (!okdn102(dn)) r = CR_INVALID_DEVNODE_;
    else if (dn == ROOTDN) r = CR_NO_SUCH_DEVNODE_;
    else { n = dv_node(IX_OF(dn)); *out = dv_node(n->parent) ? DN_OF(n->parent) : ROOTDN; }
    dv_unlock();
    return r;
}
static int kids102(int par, int after)
{
    int i; DVNODE *n;
    for (i = after + 1; i < dv_count(); i++) if ((n = dv_node(i)) != NULL && (dv_node(n->parent) ? n->parent : -1) == par) return i;
    return -1;
}
REXAPI DWORD WINAPI rex_CM_Get_Child(PDWORD out, DWORD dn, ULONG fl)
{
    int k = -1; DWORD r;
    (void)fl;
    if (!out) return CR_INVALID_POINTER_;
    dv_lock(); first102();
    if (!okdn102(dn)) r = CR_INVALID_DEVNODE_;
    else { k = kids102(dn == ROOTDN ? -1 : IX_OF(dn), -1); r = k < 0 ? CR_NO_SUCH_DEVNODE_ : CR_SUCCESS_; }
    dv_unlock();
    if (!r) *out = DN_OF(k);
    return r;
}
REXAPI DWORD WINAPI rex_CM_Get_Sibling(PDWORD out, DWORD dn, ULONG fl)
{
    int k = -1, i; DWORD r; DVNODE *n;
    (void)fl;
    if (!out) return CR_INVALID_POINTER_;
    dv_lock();
    if (!okdn102(dn)) r = CR_INVALID_DEVNODE_;
    else if (dn == ROOTDN) r = CR_NO_SUCH_DEVNODE_;
    else { i = IX_OF(dn); n = dv_node(i); k = kids102(dv_node(n->parent) ? n->parent : -1, i); r = k < 0 ? CR_NO_SUCH_DEVNODE_ : CR_SUCCESS_; }
    dv_unlock();
    if (!r) *out = DN_OF(k);
    return r;
}
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_Size(PULONG len, DWORD dn, ULONG fl)
{
    char id[300]; DWORD r = CR_SUCCESS_;
    (void)fl;
    if (!len) return CR_INVALID_POINTER_;
    dv_lock();
    if (!okdn102(dn)) r = CR_INVALID_DEVNODE_; else *len = (ULONG)instid102(dn == ROOTDN ? -1 : IX_OF(dn), id);
    dv_unlock();
    return r;
}
static DWORD devid102(DWORD dn, BYTE *b, ULONG n, int wide)
{
    char id[300]; int L;
    if (!b) return CR_INVALID_POINTER_;
    dv_lock();
    if (!okdn102(dn)) { dv_unlock(); return CR_INVALID_DEVNODE_; }
    L = instid102(dn == ROOTDN ? -1 : IX_OF(dn), id);
    dv_unlock();
    if ((ULONG)L > n) return CR_BUFFER_SMALL_;
    if (wide) { MultiByteToWideChar(CP_ACP, 0, id, L, (LPWSTR)b, L); if ((ULONG)L < n) ((LPWSTR)b)[L] = 0; }
    else { memcpy(b, id, (size_t)L); if ((ULONG)L < n) b[L] = 0; }
    return CR_SUCCESS_;
}
REXAPI DWORD WINAPI rex_CM_Get_Device_IDW(DWORD dn, LPWSTR b, ULONG n, ULONG fl) { (void)fl; return devid102(dn, (BYTE *)b, n, 1); }
REXAPI DWORD WINAPI rex_CM_Get_Device_IDA(DWORD dn, LPSTR b, ULONG n, ULONG fl) { (void)fl; return devid102(dn, (BYTE *)b, n, 0); }
static DWORD locate102(PDWORD out, const char *id)
{
    int i;
    if (!out) return CR_INVALID_POINTER_;
    if (!id || !id[0] || !lstrcmpiA(id, ROOTID)) { *out = ROOTDN; return CR_SUCCESS_; }
    dv_lock(); first102(); i = dv_find(id); if (i < 0) { dv_scan(); i = dv_find(id); } dv_unlock();
    if (i < 0) return CR_NO_SUCH_DEVNODE_;
    *out = DN_OF(i);
    return CR_SUCCESS_;
}
REXAPI DWORD WINAPI rex_CM_Locate_DevNodeA(PDWORD out, LPSTR id, ULONG fl) { (void)fl; return locate102(out, id); }
REXAPI DWORD WINAPI rex_CM_Locate_DevNodeW(PDWORD out, LPWSTR id, ULONG fl)
{
    char a[300]; (void)fl;
    a[0] = 0; if (id) WideCharToMultiByte(CP_ACP, 0, id, -1, a, sizeof a, NULL, NULL);
    return locate102(out, a);
}
/* DN_HAS_PROBLEM is not set: the device is there.  DN_REMOVABLE: a stick */
REXAPI DWORD WINAPI rex_CM_Get_DevNode_Status(PULONG st, PULONG prob, DWORD dn, ULONG fl)
{
    DVNODE *n; DWORD r = CR_SUCCESS_;
    (void)fl;
    if (!st || !prob) return CR_INVALID_POINTER_;
    dv_lock();
    if (!okdn102(dn)) r = CR_INVALID_DEVNODE_;
    else { n = dv_node(IX_OF(dn)); *st = 0x01800008UL /* DN_NT_ENUMERATOR | DN_NT_DRIVER | DN_STARTED */ | (n && (n->has & DVH_CAPS) && (n->caps & 4) ? 0x00004000UL : 0); *prob = 0; }
    dv_unlock();
    return r;
}
REXAPI DWORD WINAPI rex_CM_Get_DevNode_Registry_PropertyW(DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl)
{
    char v[1024]; int n, tx; DWORD t = 0;
    (void)fl;
    if (!len) return CR_INVALID_POINTER_;
    dv_lock();
    if (!okdn102(dn) || dn == ROOTDN) { dv_unlock(); return dn == ROOTDN ? CR_NO_SUCH_VALUE_ : CR_INVALID_DEVNODE_; }
    n = prop102(IX_OF(dn), p - 1 /* CM_DRP_x = SPDRP_x + 1 */, &t, v, &tx);
    dv_unlock();
    if (n < 0) return CR_NO_SUCH_VALUE_;
    if (type) *type = t;
    if (tx) {
        ULONG need = (ULONG)n * 2;
        if (!buf || *len < need) { *len = need; return CR_BUFFER_SMALL_; }
        MultiByteToWideChar(CP_ACP, 0, v, n, (LPWSTR)buf, n); *len = need;
    } else {
        if (!buf || *len < (ULONG)n) { *len = (ULONG)n; return CR_BUFFER_SMALL_; }
        memcpy(buf, v, (size_t)n); *len = (ULONG)n;
    }
    return CR_SUCCESS_;
}

/* ---- for the other device functions (shimapi230.c) ---------------------------
 * A device is a number, -1 the root. */
int rexsh_dev_next(int after)                                 /* the next device behind this one (-2: the first is the root), -3: none */
{
    int r;
    dv_lock(); first102();
    if (after < -1) r = -1; else { for (r = after + 1; r < dv_count() && !dv_node(r); r++) ; if (r >= dv_count()) r = -3; }
    dv_unlock();
    return r;
}
int rexsh_dev_id(int i, char *b) { int n; dv_lock(); n = instid102(i, b); dv_unlock(); return n; }          /* b: 300 */
int rexsh_dev_prop(int i, DWORD p, DWORD *type, char *b, int *istext) { int n; dv_lock(); n = i < 0 ? -1 : prop102(i, p, type, b, istext); dv_unlock(); return n; }        /* b: 1024 */
int rexsh_dev_text(int i, int t, char *b, int cap) { DVNODE *n; int L = -1; dv_lock(); n = dv_node(i); if (n && n->t[t]) { L = lstrlenA(n->t[t]); if (L < cap) lstrcpyA(b, n->t[t]); else L = -1; } dv_unlock(); return L; }
int rexsh_dev_of_node(DWORD dn) { int r; dv_lock(); r = !okdn102(dn) ? -3 : dn == ROOTDN ? -1 : IX_OF(dn); dv_unlock(); return r; }
DWORD rexsh_dev_node(int i) { return i < 0 ? ROOTDN : DN_OF(i); }
int rexsh_dev_parent(int i) { int r; DVNODE *n; dv_lock(); n = dv_node(i); r = !n ? -3 : dv_node(n->parent) ? n->parent : -1; dv_unlock(); return r; }
/* the device of a set's SP_DEVINFO_DATA; -3: the set or the device is none (last error) */
int rexsh_dev_of_set(HANDLE h, const void *dd) { int r; if (!set102(h)) return -3; dv_lock(); r = dev102((const RX102_DID *)dd); dv_unlock(); return r < 0 ? -3 : r; }
BOOL rexsh_dev_drop(HANDLE h, const void *dd)
{
    RX102_SET *s = set102(h); int i, k;
    if (!s) return FALSE;
    dv_lock(); i = dev102((const RX102_DID *)dd);
    if (i >= 0) for (k = 0; k < s->n; k++) if (s->idx[k] == i) { for (s->n--; k < s->n; k++) s->idx[k] = s->idx[k + 1]; break; }
    dv_unlock();
    return i >= 0;
}
/* the interface with this path goes into the set; its device, -3: none */
int rexsh_dev_open_if(HANDLE h, const char *path, void *out)
{
    RX102_SET *s = set102(h); RX102_DIF *d = (RX102_DIF *)out; GUID g; int hit;
    if (!s) return -3;
    hit = dv_ifof(path, &g); if (hit < 0) return -3;
    dv_lock(); into102(s, hit); s->isif = 1; if (s->hascls && memcmp(&s->cls, &g, sizeof(GUID))) s->hascls = 0; dv_unlock();
    if (d) { d->cls = g; d->flags = 1; d->res = (ULONG_PTR)(hit + 1); }
    return hit;
}
