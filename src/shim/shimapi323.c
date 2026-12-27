/*
 * shimapi323.c - RetroExtender shim, batch 323: USB devices, hubs and controllers on Windows NT 3.x / 4.0 and 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * These systems have no USB of their own; their USB drivers have a list of the
 * devices for their own tools.  From it come
 *   - the nodes "USB\ROOT_HUB\...", "USB\VID_46F4&PID_0001\<serial number>" of the
 *     tree (rexdevs.h), with the parents and ports they really have
 *   - the hubs a program opens by the names of their interfaces, and the USB
 *     controllers ("\\.\HCD0"), with the control codes of Windows' hub driver:
 *     USB_GET_NODE_INFORMATION, USB_GET_NODE_CONNECTION_INFORMATION(_EX, _EX_V2),
 *     USB_GET_NODE_CONNECTION_NAME, _DRIVERKEY_NAME, _ATTRIBUTES,
 *     USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION, USB_GET_ROOT_HUB_NAME,
 *     GET_HCD_DRIVERKEY_NAME, USB_GET_HUB_INFORMATION_EX, USB_GET_HUB_CAPABILITIES(_EX)
 *
 * Drivers known:
 *   USBNT (github.com/ages2001/USBNT)       "\\.\UsbNt", control code 0022240Ch: controllers,
 *       devices with descriptor fields and strings, places for disks
 *   WINUSB (github.com/ages2001/WINUSB)     Windows 95 / 98 / ME: its VxD (3D34h) answers
 *       the requests of its own USBTREE: WINF_USBTREE, controllers and devices with
 *       strings, WINF_DISKS, the disks with model and drive letters (src/inc/winapi.h)
 *
 * The driver's list holds the strings of a device, not their numbers, and no
 * other descriptors.  The strings are given under the numbers 1 (maker), 2
 * (product) and 3 (serial number), which the device descriptor made here names;
 * other descriptors are refused like by a device that does not answer them
 * (ERROR_GEN_FAILURE).  Fields nobody tells - packet size, number of
 * configurations, open pipes - are 0.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#define RW323 (FILE_SHARE_READ | FILE_SHARE_WRITE)
static DUTREE g_u;
DUTREE *du_tree(void) { return &g_u; }

/* ---- USBNT ------------------------------------------------------------------------
 * its answer: five DWORDs (version, changes, SCSI port, controllers, places), 16 controllers
 * of 44 bytes, 64 devices of 136, 8 places of 52 */
#define UN_SIZE (20 + 16 * 44 + 64 * 136 + 8 * 52)
static void text323(char *o, const BYTE *s, int n)
{ int i = 0, j = 0; while (i < n && s[i] == ' ') i++; for (; i < n && s[i]; i++) o[j++] = (char)(s[i] < ' ' ? ' ' : s[i]); while (j && o[j - 1] == ' ') j--; o[j] = 0; }
static int usbnt323(DUTREE *u)
{
    HANDLE h = CreateFileA("\\\\.\\UsbNt", GENERIC_READ | GENERIC_WRITE, RW323, NULL, OPEN_EXISTING, 0, NULL); BYTE *b, *p; DWORD got = 0; int i, ok = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, UN_SIZE);
    if (b && (DeviceIoControl)(h, 0x0022240CUL, NULL, 0, b, UN_SIZE, &got, NULL) && got >= UN_SIZE && *(DWORD *)b == 1) {
        u->changes = *(DWORD *)(b + 4); u->scsiport = *(int *)(b + 8); u->nhc = *(int *)(b + 12); u->nslot = *(int *)(b + 16); if (u->nhc > 16) u->nhc = 16; if (u->nslot > 8) u->nslot = 8;
        for (i = 0; i < u->nhc; i++) { DUHC *c = &u->hc[i]; p = b + 20 + 44 * i; c->type = p[0]; c->bus = p[1]; c->dev = p[2]; c->fn = p[3]; c->ven = *(WORD *)(p + 4); c->did = *(WORD *)(p + 6); c->ports = p[8]; c->on = p[9] == 1 || p[9] == 3; }
        for (i = 0; i < 64; i++) {
            DUDEV *d = &u->d[i]; p = b + 20 + 16 * 44 + 136 * i; if (p[0] == 0xFF || (!p[0] && i)) continue;
            d->on = 1; d->hc = p[1]; d->parent = p[2] == 0xFF ? -1 : p[2]; d->port = p[3]; d->speed = p[6] == 0 ? 1 : p[6] == 1 ? 0 : p[6]; d->addr = p[7];              /* (its numbers: 0 full, 1 low) */
            d->ver = *(WORD *)(p + 8); d->vid = *(WORD *)(p + 10); d->pid = *(WORD *)(p + 12); d->rev = *(WORD *)(p + 14); d->cls = p[16]; d->sub = p[17]; d->prot = p[18];
            d->ishub = p[19] & 1; d->storage = (p[19] & 0x10) != 0; d->ports = p[20]; d->power = p[21] * (p[6] == 3 ? 8 : 2); d->nif = p[22];
            text323(d->man, p + 24, 31); text323(d->prod, p + 56, 47); text323(d->serial, p + 104, 31);
        }
        for (i = 0; i < u->nslot; i++) {
            DUSLOT *s = &u->s[i]; p = b + 20 + 16 * 44 + 64 * 136 + 52 * i; s->on = p[0] != 0; s->type = p[1]; s->dev = p[2] < 64 && u->d[p[2]].on ? p[2] : -1; s->lun = p[3]; s->uas = p[4] == 0x62; s->ready = p[5]; s->wp = p[6];
            text323(s->vendor, p + 20, 8); text323(s->product, p + 28, 16); text323(s->rev, p + 44, 4);
        }
        ok = 1;
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
    CloseHandle(h);
    return ok;
}

/* ---- WINUSB ------------------------------------------------------------------------ */
int rexsh_dk9_vxd(WORD id, WORD fn, DWORD a0, BYTE *out, DWORD cap, DWORD *got);                /* shimapi245.c */
#define WN_SIZE 156                                                                      /* struct winusbnode, struct windiskinfo: packed */
#define WD_SIZE 106
static char g_wpath[DU_DEV][28], g_wlet[DU_SLOT][12];
static int winusb323(DUTREE *u)
{
    static int id[DU_DEV]; BYTE *b, *p; DWORD got = 0; int i, j, n, k = 0, ok = 0, hop; char *q;
    if (!(GetVersion() & 0x80000000UL)) return 0;
    b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x4000); if (!b) return 0;
    memset(id, 0, sizeof id); memset(g_wpath, 0, sizeof g_wpath); memset(g_wlet, 0, sizeof g_wlet);
    if (rexsh_dk9_vxd(0x3D34, 0x10 /* WINF_USBTREE */, 0, b, 0x4000, &got) && got >= WN_SIZE && got % WN_SIZE == 0) {
        n = (int)(got / WN_SIZE);
        for (i = 0; i < n; i++) {
            p = b + WN_SIZE * i;
            if (p[0] == 1 && (*(WORD *)(p + 4) & 0x3FFF) < DU_HC) {                        /* a controller: its number is in its id */
                int c = *(WORD *)(p + 4) & 0x3FFF; DUHC *h = &u->hc[c]; DWORD pl = *(DWORD *)(p + 40);
                h->type = p[22] ? (p[22] - 1) & 3 : 0; h->bus = (int)(pl >> 8); h->dev = (int)(pl >> 3) & 31; h->fn = (int)pl & 7; h->ven = *(WORD *)(p + 8); h->did = *(WORD *)(p + 10); h->ports = p[20]; h->on = 1; if (c >= u->nhc) u->nhc = c + 1;
            } else if (p[0] == 2 && k < DU_DEV) {
                DUDEV *d = &u->d[k]; id[k] = *(WORD *)(p + 4); k++;
                d->on = 1; d->hc = -1; d->parent = *(WORD *)(p + 6); d->port = p[3]; d->speed = p[2] > 3 ? 3 : p[2]; d->addr = p[19];
                d->vid = *(WORD *)(p + 8); d->pid = *(WORD *)(p + 10); d->rev = *(WORD *)(p + 12); d->ver = *(WORD *)(p + 14); d->cls = p[16]; d->sub = p[17]; d->prot = p[18];
                d->ishub = p[21] == 1 || p[16] == 9; d->storage = p[21] == 4 || p[21] == 5; d->ports = p[20]; d->power = *(WORD *)(p + 24); d->nif = *(WORD *)(p + 26);
                text323(d->man, p + 60, 32); text323(d->prod, p + 92, 40); text323(d->serial, p + 132, 24);
            }
        }
        for (i = 0; i < k; i++) {                                                          /* parents: a controller (4000h and more) or a hub's id */
            DUDEV *d = &u->d[i]; int par = d->parent;
            if (par & 0x4000) { d->hc = par & 0x3FFF; d->parent = -1; continue; }
            for (d->parent = -1, j = 0; j < k; j++) if (id[j] == par) d->parent = j;
        }
        for (i = 0; i < k; i++) {                                                          /* the controller of each, and the name of its place in the driver's device ids: "B00D03F0P1.2" */
            int ports[8], np = 0; DUDEV *d = &u->d[i];
            for (j = i, hop = 0; hop < 8; hop++) { ports[np++] = u->d[j].port; if (u->d[j].parent < 0) break; j = u->d[j].parent; }
            d->hc = u->d[j].hc; if (d->hc < 0 || d->hc >= DU_HC) continue;
            q = g_wpath[i]; wsprintfA(q, "B%02XD%02XF%X", u->hc[d->hc].bus, u->hc[d->hc].dev, u->hc[d->hc].fn);
            for (j = np - 1; j >= 0 && lstrlenA(q) < 22; j--) wsprintfA(q + lstrlenA(q), "%c%u", j == np - 1 ? 'P' : '.', ports[j]);
        }
        ok = 1;
        if (rexsh_dk9_vxd(0x3D34, 0x20 /* WINF_DISKS */, 0, b, 0x4000, &got) && got % WD_SIZE == 0)
            for (i = 0; i < (int)(got / WD_SIZE) && u->nslot < DU_SLOT; i++) {
                DUSLOT *t = &u->s[u->nslot]; char m[44]; int L; p = b + WD_SIZE * i; if (p[1] != 3 || !p[2]) continue;
                t->on = 1; t->ready = 1; t->type = 0; t->dev = -1; for (j = 0; j < k; j++) if (id[j] == *(WORD *)(p + 104)) t->dev = j;
                for (j = 0; j < u->nslot; j++) if (u->s[j].dev == t->dev) t->lun++;
                if (t->dev >= 0) t->uas = u->d[t->dev].prot == 0x62;
                text323(m, p + 32, 41);                                                    /* "vendor product" of the disk's own answer, in one text */
                for (L = 0; m[L] && m[L] != ' '; L++) ;
                if (m[L] && L <= 8) { memcpy(t->vendor, m, (size_t)L); t->vendor[L] = 0; text323(t->product, (BYTE *)m + L + 1, 16); } else text323(t->product, (BYTE *)m, 16);
                text323(g_wlet[u->nslot], p + 94, 10); u->nslot++;
            }
        rexsh_trace("USB: WINUSB's controllers, devices", "", (DWORD)u->nhc, (DWORD)k);
    }
    HeapFree(GetProcessHeap(), 0, b);
    return ok;
}
const char *du_letters(int slot) { return slot >= 0 && slot < DU_SLOT ? g_wlet[slot] : ""; }
void du_hasletters(int dev, const char *let) { int i; for (i = 0; i < g_u.nslot; i++) if (g_u.s[i].dev == dev && !g_wlet[i][0]) rexl_strcpyn(g_wlet[i], let, sizeof g_wlet[i]); }
/* the device behind an entry of WINUSB's in the registry, "WINUSB\VID_46F4&PID_0001\B00D03F0P1"; -1 */
int du_byname(const char *name)
{ int i, n, k = 0; for (i = 0; name[i]; i++) if (name[i] == '\\' || name[i] == '&') k = i + 1; for (i = 0; i < DU_DEV; i++) if (g_u.d[i].on && g_wpath[i][0]) { n = lstrlenA(g_wpath[i]); if (!rexl_strnicmp(g_wpath[i], name + k, (size_t)n) && (!name[k + n] || lstrlenA(name + k) == n + 2)) return i; } return -1; }       /* (its disk's entry has two figures more, the unit) */

/* a number that is another one after every change; it costs the driver nothing (it waits only for one that is the same) */
DWORD rexsh_usb_changes(void)
{
    HANDLE h = CreateFileA("\\\\.\\UsbNt", GENERIC_READ | GENERIC_WRITE, RW323, NULL, OPEN_EXISTING, 0, NULL); DWORD n = 0xFFFFFFFFUL, got = 0, e = GetLastError();
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (!(DeviceIoControl)(h, 0x00222410UL, &n, 4, &n, 4, &got, NULL)) n = 0;
    CloseHandle(h); SetLastError(e);
    return n;
}

/* ---- the nodes ----------------------------------------------------------------------- */
static int hubno323(int node) { int i, n = 0; DVNODE *d; for (i = 0; i <= node; i++) if ((d = dv_any(i)) != NULL && d->kind == DV_HUB) n++; return n; }        /* "Hub_#0001" */
static int devnode323(DUTREE *u, int k, int deep)
{
    DUDEV *d = &u->d[k]; int par, i, neu; char id[200], a[200], s[64]; DVNODE *n;
    if (d->node >= 0) return d->node;
    if (deep > 8) return -1;
    par = d->parent >= 0 && d->parent < DU_DEV && u->d[d->parent].on ? devnode323(u, d->parent, deep + 1) : d->hc >= 0 && d->hc < DU_HC ? u->hc[d->hc].hub : -1;
    dv_clean(s, d->serial, 60, 0);
    for (i = 0; i < DU_DEV; i++) if (i != k && u->d[i].on && u->d[i].node >= 0 && u->d[i].vid == d->vid && u->d[i].pid == d->pid && s[0] && !lstrcmpiA(u->d[i].serial, d->serial)) s[0] = 0;        /* (two of them with one number: not a serial number) */
    if (s[0]) wsprintfA(id, "USB\\VID_%04X&PID_%04X\\%s", d->vid, d->pid, s); else wsprintfA(id, "USB\\VID_%04X&PID_%04X\\5&%X&0&%d", d->vid, d->pid, dv_hash(dv_any(par) ? dv_any(par)->t[DVT_ID] : "USB"), d->port);
    i = dv_add(d->ishub ? DV_HUB : DV_USB, par, id, &neu); d->node = i; if (i < 0) return -1;
    n = dv_any(i); n->num = d->port; n->use = k; n->use2 = d->hc; n->address = (DWORD)d->port;
    if (!neu) return i;
    rexsh_trace("devices: new", id, (DWORD)i, (DWORD)d->port);
    dv_set(i, DVT_DESC, d->ishub ? "Generic USB Hub" : d->storage ? "USB Mass Storage Device" : d->nif > 1 ? "USB Composite Device" : d->prod[0] ? d->prod : "USB Device");
    dv_set(i, DVT_SERVICE, d->ishub ? "usbhub" : d->storage ? "USBSTOR" : d->nif > 1 ? "usbccgp" : ""); dv_set(i, DVT_MFG, d->man); dv_set(i, DVT_PRODUCT, d->prod); dv_class(i, DVC_USB, "USB");
    wsprintfA(a, "Port_#%04d.Hub_#%04d", d->port, hubno323(par)); dv_set(i, DVT_LOCATION, a);
    dv_set(i, DVT_HW, NULL); wsprintfA(a, "USB\\VID_%04X&PID_%04X&REV_%04X", d->vid, d->pid, d->rev); dv_more(i, DVT_HW, a); wsprintfA(a, "USB\\VID_%04X&PID_%04X", d->vid, d->pid); dv_more(i, DVT_HW, a);
    dv_set(i, DVT_COMPAT, NULL);
    { int c = d->cls, sc = d->sub, pr = d->prot, q; if (d->storage && !c) { c = 8; sc = 6; pr = 0x50; for (q = 0; q < u->nslot; q++) if (u->s[q].dev == k && u->s[q].uas) pr = 0x62; }        /* (the class is the interface's) */
      if (c) { wsprintfA(a, "USB\\Class_%02x&SubClass_%02x&Prot_%02x", c, sc, pr); dv_more(i, DVT_COMPAT, a); wsprintfA(a, "USB\\Class_%02x&SubClass_%02x", c, sc); dv_more(i, DVT_COMPAT, a); wsprintfA(a, "USB\\Class_%02x", c); dv_more(i, DVT_COMPAT, a); } }
    { DVNODE *q = dv_any(par); if (q && q->t[DVT_PATHS]) { wsprintfA(id, "%s#USB(%d)", q->t[DVT_PATHS], d->port); dv_set(i, DVT_PATHS, NULL); dv_more(i, DVT_PATHS, id); } }
    n->caps = 0x84 | (s[0] ? 0x10 : 0); n->removal = 3; n->busno = 0; n->has = DVH_CAPS | DVH_ADDRESS | DVH_BUSNO | DVH_REMOVAL;                               /* REMOVABLE, SURPRISEREMOVALOK, UNIQUEID */
    return i;
}
static void nodes323(DUTREE *u)
{
    static const char *const SV[4] = { "usbuhci", "usbohci", "usbehci", "usbxhci" }, *const RH[4] = { "", "", "20", "30" }; int k, i, neu; char id[200], a[200]; DVNODE *n, *c;
    for (k = 0; k < u->nhc; k++) {
        DUHC *h = &u->hc[k]; int t = h->type & 3; h->hub = -1; h->node = (GetVersion() & 0x80000000UL) ? dv9x_pci(h->bus, h->dev, h->fn) : dvnt_pci(h->bus, h->dev, h->fn); if (!h->on) continue;
        c = dv_any(h->node); if (c) { c->use2 = k; dv_set(h->node, DVT_SERVICE, SV[t]); }
        wsprintfA(id, "USB\\ROOT_HUB%s\\4&%X&0", RH[t], dv_hash(c ? c->t[DVT_ID] : SV[t]) + (c ? 0 : (DWORD)k)); i = dv_add(DV_HUB, h->node, id, &neu); h->hub = i; if (i < 0) continue;
        n = dv_any(i); n->num = 0; n->use = -1; n->use2 = k; if (!neu) continue;
        dv_set(i, DVT_DESC, t == 3 ? "USB Root Hub (USB 3.0)" : "USB Root Hub"); dv_set(i, DVT_MFG, "(Standard USB Host Controller)"); dv_set(i, DVT_SERVICE, "usbhub"); dv_class(i, DVC_USB, "USB"); dv_set(i, DVT_HW, NULL);
        wsprintfA(a, "USB\\ROOT_HUB%s&VID%04X&PID%04X", RH[t], h->ven, h->did); dv_more(i, DVT_HW, a); wsprintfA(a, "USB\\ROOT_HUB%s", RH[t]); dv_more(i, DVT_HW, a);
        if (c && c->t[DVT_PATHS]) { wsprintfA(id, "%s#USBROOT(0)", c->t[DVT_PATHS]); dv_set(i, DVT_PATHS, NULL); dv_more(i, DVT_PATHS, id); }
        n->caps = 0; n->busno = 0; n->address = 0; n->has = DVH_CAPS;
    }
    for (k = 0; k < DU_DEV; k++) if (u->d[k].on) devnode323(u, k, 0);
}
void du_scan(void)
{
    static DUTREE t; int i; DWORD e = GetLastError();
    dv_lock();
    memset(&t, 0, sizeof t); t.scsiport = -1; for (i = 0; i < DU_DEV; i++) t.d[i].node = -1; for (i = 0; i < DU_HC; i++) t.hc[i].node = t.hc[i].hub = -1; for (i = 0; i < DU_SLOT; i++) t.s[i].dev = -1;
    t.ok = usbnt323(&t) || winusb323(&t);
    if (t.ok) nodes323(&t);
    g_u = t;
    dv_unlock();
    SetLastError(e);
}

/* ---- hubs and controllers a program has opened ------------------------------------------- */
#define MAXH323 32
static struct { HANDLE h; int node; } g_h[MAXH323]; static long volatile g_nh;
static void remember323(HANDLE h, int node) { int i; dv_lock(); for (i = 0; i < MAXH323 && g_h[i].h; i++) ; if (i < MAXH323) { g_h[i].h = h; g_h[i].node = node; g_nh++; } dv_unlock(); }
HANDLE du_open(int node, DWORD acc)
{
    HANDLE h; (void)acc;                                                                 /* the driver's own device: it takes both rights or none */
    if (GetVersion() & 0x80000000UL) h = (CreateFileA)("\\\\.\\vwin32", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL);       /* (only to have a handle: the answers are the tree's) */
    else h = CreateFileA("\\\\.\\UsbNt", GENERIC_READ | GENERIC_WRITE, RW323, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) remember323(h, node);
    return h;
}
/* CreateFile: a hub's or controller's interface, "\\.\HCD0" (shimapi26.c); 0: no such name */
int rexsh_usb_open(const char *f, DWORD acc, HANDLE *out)
{
    int i, k; DVNODE *n;
    if (!f || f[0] != '\\' || f[1] != '\\' || (f[2] != '.' && f[2] != '?') || f[3] != '\\') return 0;
    if ((f[4] | 32) == 'h' && (f[5] | 32) == 'c' && (f[6] | 32) == 'd' && f[7] >= '0' && f[7] <= '9' && (!f[8] || (f[8] >= '0' && f[8] <= '9' && !f[9]))) {
        k = f[7] - '0'; if (f[8]) k = k * 10 + f[8] - '0';
        if (!g_u.ok) dv_scan();
        if (!g_u.ok || k >= g_u.nhc || !g_u.hc[k].on) return 0;                          /* (the system says that it has none) */
        dv_lock(); for (i = 0; i < dv_count(); i++) if ((n = dv_node(i)) != NULL && n->kind == DV_PCI && n->use2 == k) break;
        if (i == dv_count()) i = -100 - k;                                               /* a controller REXK.SYS has not shown */
        dv_unlock();
        *out = du_open(i, acc); return 1;
    }
    i = dv_ifof(f, NULL); if (i < 0) return 0;
    dv_lock(); n = dv_node(i); k = n && (n->kind == DV_HUB || (n->kind == DV_PCI && (n->cls32 >> 8) == 0x0C03)); dv_unlock();
    if (!k) return 0;
    *out = du_open(i, acc);
    return 1;
}
void rexsh_usb_closed(HANDLE h) { int i; if (!g_nh) return; dv_lock(); for (i = 0; i < MAXH323; i++) if (g_h[i].h == h) { g_h[i].h = NULL; g_nh--; break; } dv_unlock(); }

#define FN323(c) (((c) >> 2) & 0xFFF)
static void ifname323(int node, WCHAR *o)                                                /* a hub's interface as these answers give it, without "\\?\" */
{ static const GUID HUB = { 0xf18a0e88, 0xc30c, 0x11d0, { 0x88, 0x15, 0x00, 0xa0, 0xc9, 0x06, 0xbe, 0xd8 } }; char p[320]; int i; p[4] = 0; dv_ifget(node, &HUB, p); for (i = 0; p[4 + i]; i++) o[i] = (WCHAR)(BYTE)p[4 + i]; o[i] = 0; }
static void devdesc323(const DUDEV *d, BYTE *o)
{
    o[0] = 18; o[1] = 1; *(WORD *)(o + 2) = (WORD)d->ver; o[4] = (BYTE)d->cls; o[5] = (BYTE)d->sub; o[6] = (BYTE)d->prot; o[7] = 0; *(WORD *)(o + 8) = (WORD)d->vid; *(WORD *)(o + 10) = (WORD)d->pid; *(WORD *)(o + 12) = (WORD)d->rev;
    o[14] = (BYTE)(d->man[0] ? 1 : 0); o[15] = (BYTE)(d->prod[0] ? 2 : 0); o[16] = (BYTE)(d->serial[0] ? 3 : 0); o[17] = 0;
}
static int name323(BYTE *out, DWORD no, DWORD at, const WCHAR *w, DWORD *n)              /* { ..., ULONG ActualLength, WCHAR name[] }: at = where the length is */
{
    DWORD want = at + 4 + ((DWORD)lstrlenW(w) + 1) * 2, k;
    if (no < at + 6) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return -1; }
    *(DWORD *)(out + at) = want; k = want <= no ? want : at + 6; if (want <= no) memcpy(out + at + 4, w, want - at - 4); else *(WCHAR *)(out + at + 4) = 0;
    *n = k; return 1;
}
#define BAD323(e) do { SetLastError(e); return -1; } while (0)
static int hub323(const DUTREE *u, int node, DWORD fn, const BYTE *in, DWORD ni, BYTE *o, DWORD no, DWORD *n)
{
    DVNODE *hn = dv_any(node); int hc = hn->use2, me = hn->use, ports, k = 0, i; const DUDEV *d = NULL, *hub = me >= 0 ? &u->d[me] : NULL; BYTE t[600]; WCHAR w[320];
    if (!u->ok || hc < 0 || hc >= u->nhc || (hub && !hub->on)) BAD323(1167 /* ERROR_DEVICE_NOT_CONNECTED */);  /* the hub is gone */
    ports = hub ? hub->ports : u->hc[hc].ports; memset(t, 0, sizeof t);
    if ((fn >= 259 && fn <= 261) || fn == 264 || fn == 272 || fn == 273 || fn == 274 || fn == 279) {
        if (!in || ni < 4) BAD323(ERROR_INVALID_PARAMETER);
        k = *(const int *)in; if (k < 1 || k > ports) BAD323(ERROR_INVALID_PARAMETER);
        for (i = 0; i < DU_DEV; i++) if (u->d[i].on && u->d[i].hc == hc && u->d[i].parent == me && u->d[i].port == k) d = &u->d[i];
    }
    switch (fn) {
    case 258:                                                                            /* USB_NODE_INFORMATION */
        if (no < 76) BAD323(ERROR_INSUFFICIENT_BUFFER);
        t[4] = (BYTE)(7 + 2 * (ports / 8 + 1)); t[5] = 0x29; t[6] = (BYTE)ports; memcpy(o, t, 76); *n = 76;
        return 1;
    case 277:                                                                            /* USB_HUB_INFORMATION_EX */
        if (no < 77) BAD323(ERROR_INSUFFICIENT_BUFFER);
        *(DWORD *)t = hub ? (hub->speed == 3 ? 3 : 2) : 1; *(WORD *)(t + 4) = (WORD)ports; t[6] = (BYTE)(7 + 2 * (ports / 8 + 1)); t[7] = 0x29; t[8] = (BYTE)ports; memcpy(o, t, 77); *n = 77;
        return 1;
    case 271: case 276:                                                                  /* capabilities */
        if (no < 4) BAD323(ERROR_INSUFFICIENT_BUFFER);
        i = hub ? hub->speed >= 2 : u->hc[hc].type >= 2; *(DWORD *)o = fn == 271 ? (DWORD)i : (DWORD)(i ? 3 : 0) | (hub ? 0UL : 0x10UL); *n = 4;
        return 1;
    case 259: case 274:                                                                  /* USB_NODE_CONNECTION_INFORMATION(_EX) */
        if (no < 35) BAD323(ERROR_INSUFFICIENT_BUFFER);
        *(int *)t = k;
        if (d) { devdesc323(d, t + 4); t[22] = 1; t[23] = (BYTE)(fn == 274 ? d->speed : d->speed == 0); t[24] = (BYTE)d->ishub; *(WORD *)(t + 25) = (WORD)d->addr; *(DWORD *)(t + 31) = 1; }        /* (a device in the driver's list is configured: its first configuration) */
        memcpy(o, t, 35); *n = 35;
        return 1;
    case 272:                                                                            /* USB_NODE_CONNECTION_ATTRIBUTES */
        if (no < 12) BAD323(ERROR_INSUFFICIENT_BUFFER);
        ((DWORD *)o)[0] = (DWORD)k; ((DWORD *)o)[1] = d != NULL; ((DWORD *)o)[2] = 0; *n = 12;
        return 1;
    case 279:                                                                            /* ..._INFORMATION_EX_V2 */
        if (ni < 16 || no < 16 || ((const DWORD *)in)[1] != 16) BAD323(ERROR_INVALID_PARAMETER);
        ((DWORD *)o)[0] = (DWORD)k; ((DWORD *)o)[1] = 16; ((DWORD *)o)[2] = u->hc[hc].type == 3 ? 7 : u->hc[hc].type == 2 ? 3 : 1; ((DWORD *)o)[3] = d && d->speed == 3 ? 3 : 0; *n = 16;
        return 1;
    case 261:                                                                            /* the hub in this port */
        if (!d || !d->ishub) w[0] = 0; else ifname323(d->node, w);
        if (no >= 4) *(int *)o = k;
        return name323(o, no, 4, w, n);
    case 260: {                                                                          /* a descriptor */
        const BYTE *q = in + 4; int type, idx, L = 0; const char *s = NULL;
        if (ni < 12 || no < 12) BAD323(ERROR_INVALID_PARAMETER);
        if (!d) BAD323(ERROR_GEN_FAILURE);
        type = q[3]; idx = q[2];
        if (type == 1) { devdesc323(d, t); L = 18; }
        else if (type == 3 && !idx) { t[0] = 4; t[1] = 3; t[2] = 9; t[3] = 4; L = 4; }
        else if (type == 3) { s = idx == 1 ? d->man : idx == 2 ? d->prod : idx == 3 ? d->serial : ""; if (s[0]) { L = 2 + 2 * lstrlenA(s); t[0] = (BYTE)L; t[1] = 3; for (i = 0; s[i]; i++) t[2 + 2 * i] = (BYTE)s[i]; } }
        if (!L) BAD323(ERROR_GEN_FAILURE);
        if (L > *(const WORD *)(q + 6)) L = *(const WORD *)(q + 6); if ((DWORD)L > no - 12) L = (int)(no - 12);
        if (o != in) memcpy(o, in, 12); memcpy(o + 12, t, (size_t)L); *n = 12 + (DWORD)L;
        return 1; }
    case 264: BAD323(ERROR_GEN_FAILURE);                                                 /* no driver keys on these systems */
    }
    BAD323(ERROR_INVALID_FUNCTION);
}
static int hcd323(const DUTREE *u, int node, DWORD fn, BYTE *o, DWORD no, DWORD *n)
{
    int k = node <= -100 ? -100 - node : dv_any(node)->use2; WCHAR w[320];
    if (!u->ok || k < 0 || k >= u->nhc || !u->hc[k].on) BAD323(1167 /* ERROR_DEVICE_NOT_CONNECTED */);
    if (fn == 258) { ifname323(u->hc[k].hub, w); return name323(o, no, 0, w, n); }        /* USB_ROOT_HUB_NAME */
    if (fn == 265) BAD323(ERROR_GEN_FAILURE);
    BAD323(ERROR_INVALID_FUNCTION);
}
/* DeviceIoControl on such a handle: 1 answered, -1 failed with the error set, 0 not one of these handles */
int rexsh_devname(HANDLE h, WCHAR *name, int *kind, DWORD *num, DWORD *part);                /* shimapi151.c: disks and CD-ROM drives */
int rexsh_usb_ioctl(HANDLE h, DWORD code, const void *in, DWORD ni, void *out, DWORD no, LPDWORD ret, LPOVERLAPPED ov)
{
    int i, node = 0, r; DWORD n = 0; DVNODE *d; DUTREE *u;
    if (!g_nh || h == NULL) return 0;
    dv_lock();
    for (i = 0; i < MAXH323 && g_h[i].h != h; i++) ;
    if (i == MAXH323) { dv_unlock(); return 0; }
    node = g_h[i].node;
    if ((code >> 16) != 0x22 || (code & 0xC003)) {
        WCHAR nm[300]; int kd; DWORD a, b;
        if (rexsh_devname(h, nm, &kd, &a, &b)) { g_h[i].h = NULL; g_nh--; dv_unlock(); return 0; }       /* a disk: the hub was closed behind our back (NtClose), and its number is another handle now */
        dv_unlock(); SetLastError(ERROR_INVALID_FUNCTION); return -1;
    }
    dv_fresh(100); u = du_tree(); d = dv_any(node);                                      /* as it is now */
    r = node <= -100 || (d && d->kind == DV_PCI) ? hcd323(u, node, FN323(code), (BYTE *)out, out ? no : 0, &n) : d ? hub323(u, node, FN323(code), (const BYTE *)in, ni, (BYTE *)out, out ? no : 0, &n) : -1;
    dv_unlock();
    if (r > 0) { if (ret) *ret = n; if (ov) { ov->Internal = 0; ov->InternalHigh = n; if (ov->hEvent) SetEvent(ov->hEvent); } SetLastError(0); }
    return r;
}
