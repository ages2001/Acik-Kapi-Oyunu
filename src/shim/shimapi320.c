/*
 * shimapi320.c - RetroExtender shim, batch 320: the tree of this computer's devices
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * See rexdevs.h.  A node is a device; its number stays the same as long as the
 * process lives, also when the device goes and comes back.  A device is known
 * by its instance id, made the way Windows 2000 and later make it from the same
 * facts: "USBSTOR\DISK&VEN_QEMU&PROD_QEMU_HARDDISK&REV_2.5+\REX00000001&0".
 * The names of interfaces follow from it, "\\?\usbstor#disk&ven_...#{53f56307-...}",
 * and CreateFile (shimapi26.c) opens what they stand for.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

#define MAX320 512
static DVNODE *g_n[MAX320]; static int g_nn; static DWORD g_look, g_at;
static CRITICAL_SECTION g_cs320; static long volatile g_cs320i;

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

void dv_lock(void) { rexl_cs_once_(&g_cs320i, &g_cs320); EnterCriticalSection(&g_cs320); }
void dv_unlock(void) { LeaveCriticalSection(&g_cs320); }
int dv_count(void) { return g_nn; }
DVNODE *dv_any(int i) { return i >= 0 && i < g_nn ? g_n[i] : NULL; }
DVNODE *dv_node(int i) { return i >= 0 && i < g_nn && g_n[i]->here ? g_n[i] : NULL; }
int dv_find(const char *id) { int i; for (i = 0; i < g_nn; i++) if (g_n[i]->here && !lstrcmpiA(g_n[i]->t[DVT_ID], id)) return i; return -1; }

void dv_set(int i, int t, const char *s)
{
    char *o; int n;
    if (i < 0 || i >= g_nn) return;
    if (g_n[i]->t[t]) { if (s && !DVT_ISLIST(t) && !lstrcmpA(s, g_n[i]->t[t])) return; HeapFree(GetProcessHeap(), 0, g_n[i]->t[t]); g_n[i]->t[t] = NULL; }
    if (!s || !s[0]) return;
    n = lstrlenA(s); o = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n + 2); if (!o) return;
    memcpy(o, s, (size_t)n); o[n] = o[n + 1] = 0; g_n[i]->t[t] = o;
}
static int listlen320(const char *l) { int n = 0; if (!l) return 0; while (l[n]) n += lstrlenA(l + n) + 1; return n; }                /* without the last zero */
void dv_more(int i, int t, const char *s)
{
    char *o, *was; int n, k;
    if (i < 0 || i >= g_nn || !s || !s[0]) return;
    was = g_n[i]->t[t]; n = listlen320(was); k = lstrlenA(s);
    o = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(n + k + 2)); if (!o) return;
    if (n) memcpy(o, was, (size_t)n);
    memcpy(o + n, s, (size_t)k + 1); o[n + k + 1] = 0;
    if (was) HeapFree(GetProcessHeap(), 0, was);
    g_n[i]->t[t] = o;
}
void dv_class(int i, DWORD first, const char *name)
{
    static const GUID OLD = { 0, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } }, USB = { DVC_USB, 0xc465, 0x11cf, { 0x80, 0x56, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } },
                      VOL = { DVC_VOLUME, 0x812a, 0x11d0, { 0xbe, 0xc7, 0x08, 0x00, 0x2b, 0xe2, 0x09, 0x2f } }, HID = { DVC_HID, 0x74d3, 0x11d0, { 0xb6, 0xfe, 0x00, 0xa0, 0xc9, 0x0f, 0x57, 0xda } };
    if (i < 0 || i >= g_nn) return;
    g_n[i]->cls = first == DVC_USB ? USB : first == DVC_VOLUME ? VOL : first == DVC_HID ? HID : OLD; g_n[i]->cls.Data1 = first;
    dv_set(i, DVT_CLASS, name);
}
DWORD dv_hash(const char *s) { DWORD h = 0x811C9DC5UL; for (; *s; s++) { BYTE c = (BYTE)*s; if (c >= 'a' && c <= 'z') c = (BYTE)(c - 32); h = (h ^ c) * 0x01000193UL; } return h; }
void dv_clean(char *d, const char *s, int n, int pad)
{
    int i, L = 0;
    for (i = 0; i < n && s[i]; i++) if (s[i] != ' ') L = i + 1;                       /* the blanks behind it do not count */
    for (i = 0; i < L; i++) { BYTE c = (BYTE)s[i]; d[i] = (char)(c <= ' ' || c > 0x7E || c == ',' ? '_' : c); }
    if (pad) for (; i < n; i++) d[i] = '_';
    d[i] = 0;
}
int dv_add(int kind, int parent, const char *id, int *isnew)
{
    int i; DVNODE *n; char up[300];
    if (isnew) *isnew = 0;
    for (i = 0; id[i] && i < 299; i++) up[i] = (char)(id[i] >= 'a' && id[i] <= 'z' ? id[i] - 32 : id[i]);        /* the ids of the device manager are in capitals */
    up[i] = 0;
    for (i = 0; i < g_nn; i++) if (!lstrcmpA(g_n[i]->t[DVT_ID], up)) {
        n = g_n[i]; if (!n->here && isnew) *isnew = 1;
        n->stamp = g_look; n->here = 1; n->parent = parent;
        return i;
    }
    if (g_nn == MAX320) return -1;
    n = (DVNODE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *n); if (!n) return -1;
    i = g_nn; g_n[i] = n; g_nn++;
    dv_set(i, DVT_ID, up);
    if (!n->t[DVT_ID]) { g_nn--; HeapFree(GetProcessHeap(), 0, n); return -1; }
    { int k; char e[40]; for (k = 0; up[k] && up[k] != '\\' && k < 39; k++) e[k] = up[k]; e[k] = 0; dv_set(i, DVT_ENUM, e); }
    n->kind = kind; n->parent = parent; n->stamp = g_look; n->here = 1; n->num = n->use = n->use2 = -1;
    if (isnew) *isnew = 1;
    return i;
}
void dv_scan(void)
{
    int i; DWORD e = GetLastError();
    dv_lock();
    g_look++;
    if (GetVersion() & 0x80000000UL) dv9x_scan(); else dvnt_scan();
    for (i = 0; i < g_nn; i++) if (g_n[i]->here && g_n[i]->stamp != g_look) { g_n[i]->here = 0; rexsh_trace("devices: gone", g_n[i]->t[DVT_ID], (DWORD)i, 0); }
    g_at = GetTickCount();
    dv_unlock();
    SetLastError(e);
}
void dv_fresh(DWORD ms) { if (!g_look || GetTickCount() - g_at > ms) dv_scan(); }

/* ---- interfaces ---------------------------------------------------------------- */
#define G320(a, b, c, d0, d1, d2, d3, d4, d5, d6, d7) { a, b, c, { d0, d1, d2, d3, d4, d5, d6, d7 } }
static const struct { GUID g; int kind; } IF320[] = {
    { G320(0x53f56307, 0xb6bf, 0x11d0, 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b), DV_DISK },   { G320(0x53f56308, 0xb6bf, 0x11d0, 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b), DV_CDROM },
    { G320(0x53f56311, 0xb6bf, 0x11d0, 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b), DV_FLOPPY }, { G320(0x53f5630d, 0xb6bf, 0x11d0, 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b), DV_VOLUME },
    { G320(0x53f5630d, 0xb6bf, 0x11d0, 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b), DV_CDROM },  { G320(0x53f5630d, 0xb6bf, 0x11d0, 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b), DV_FLOPPY },    /* the mount manager's: they hold a volume */
    { G320(0xa5dcbf10, 0x6530, 0x11d2, 0x90, 0x1f, 0x00, 0xc0, 0x4f, 0xb9, 0x51, 0xed), DV_USB },    { G320(0xf18a0e88, 0xc30c, 0x11d0, 0x88, 0x15, 0x00, 0xa0, 0xc9, 0x06, 0xbe, 0xd8), DV_HUB },
    { G320(0x3abf6f2d, 0x71c4, 0x462a, 0x8a, 0x92, 0x1e, 0x68, 0x61, 0xe6, 0xaf, 0x27), DV_PCI },    { G320(0x2accfe60, 0xc130, 0x11d2, 0xb0, 0x82, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b), DV_PCI }
};
#define NIF320 ((int)(sizeof IF320 / sizeof IF320[0]))
int dv_ifget(int i, const GUID *g, char *path)
{
    DVNODE *n = dv_node(i); int k, L; const char *s;
    if (!n || !g) return 0;
    for (k = 0; k < NIF320; k++) if (IF320[k].kind == n->kind && !memcmp(&IF320[k].g, g, sizeof(GUID))) break;
    if (k == NIF320) return 0;
    if (n->kind == DV_PCI && (g->Data1 == 0x3abf6f2dUL ? (n->cls32 >> 8) != 0x0C03 || n->use2 < 0 : (n->cls32 >> 16) != 1)) return 0;            /* a USB controller whose driver told of it; an adapter for disks */
    if (path) {
        s = n->t[DVT_ID]; lstrcpyA(path, "\\\\?\\");
        for (L = 4; *s && L < 250; s++, L++) path[L] = (char)(*s == '\\' ? '#' : *s >= 'A' && *s <= 'Z' ? *s + 32 : *s);
        wsprintfA(path + L, "#{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", (unsigned long)g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
    }
    return 1;
}
static int looks320(const char *p)                                                     /* "\\?\...#...#{...}": worth a look */
{
    int i, h = 0;
    if (!p || p[0] != '\\' || p[1] != '\\' || (p[2] != '?' && p[2] != '.') || p[3] != '\\') return 0;
    for (i = 4; p[i]; i++) { if (p[i] == '#') h++; if (p[i] == '{' && h && p[i - 1] == '#') return i; }
    return 0;
}
static int find320(const char *path, GUID *g)
{
    char b[320]; int i, k;
    for (i = 0; i < g_nn; i++) if (g_n[i]->here) for (k = 0; k < NIF320; k++)
        if (IF320[k].kind == g_n[i]->kind && dv_ifget(i, &IF320[k].g, b) && !lstrcmpiA(b + 4, path + 4)) { if (g) *g = IF320[k].g; return i; }
    return -1;
}
int dv_ifof(const char *path, GUID *g)
{
    int i; static DWORD asked;
    if (!looks320(path)) return -1;
    dv_lock(); i = find320(path, g); dv_unlock();
    if (i >= 0 || GetTickCount() - asked < 500) return i;
    asked = GetTickCount(); dv_scan();                                                 /* (a name kept from an earlier run, or one that has just come) */
    dv_lock(); i = find320(path, g); dv_unlock();
    return i;
}
int dv_iftarget(const char *path, char *out)
{
    int i, r = 0; DVNODE *n;
    if ((i = dv_ifof(path, NULL)) < 0) return 0;
    dv_lock(); n = dv_node(i);
    if (n && (n->kind == DV_HUB || (n->kind == DV_PCI && (n->cls32 >> 8) == 0x0C03))) r = 2;
    else if (n && n->t[DVT_DOS]) { lstrcpyA(out, n->t[DVT_DOS]); r = 1; }
    dv_unlock();
    return r;
}
