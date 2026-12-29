/*
 * shimapi332.c - RetroExtender shim, batch 332: menu items with the masks of Windows 98 and 2000, on NT 3.51 and 4.0
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 98 and 2000 split MIIM_TYPE ("type and text") into MIIM_FTYPE and
 * MIIM_STRING and added MIIM_BITMAP, with a longer structure.  USER32 of NT 3.51
 * and 4.0 says that it worked and leaves the text as it was (measured on NT 4.0
 * SP1, probe MNUSUB): a new item had no text, a translated menu bar kept the old
 * one.  They are put into the words of the old structure here; what the program
 * did not name stays as the item has it.  A bitmap beside a text cannot be shown
 * there: the text is.
 *
 * Called by the item functions of shimapi12.c, shimapi88.c and shimapi142.c in
 * front of the system's own.  Windows 95: ../uni/rexuni4.c.
 */
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include "rex.h"
#include "shimhost.h"

typedef struct { UINT cb, mask, type, state, id; HMENU sub; HBITMAP chk, unchk; ULONG_PTR data; LPWSTR text; UINT cch; HBITMAP bmp; } MI332;
#define OLD332    ((UINT)offsetof(MI332, bmp))
#define M_TYPE    0x10
#define M_STRING  0x40
#define M_BITMAP  0x80
#define M_FTYPE   0x100
#define M_NEW     (M_STRING | M_BITMAP | M_FTYPE)
#define T_NOTEXT  (MF_BITMAP | MF_SEPARATOR | MF_OWNERDRAW)
typedef BOOL (WINAPI *GET332)(HMENU, UINT, BOOL, MI332 *);
typedef BOOL (WINAPI *PUT332)(HMENU, UINT, BOOL, const MI332 *);

static int old332(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5; }
static GET332 get332(int wide) { return (GET332)GetProcAddress(GetModuleHandleA("USER32.DLL"), wide ? "GetMenuItemInfoW" : "GetMenuItemInfoA"); }

const WCHAR *rexsh_menutext(const WCHAR *in, WCHAR *out, int cap);        /* shimapi187.c: dots, dashes, quotation marks */
/* fn: the system's InsertMenuItem or SetMenuItemInfo */
BOOL rexsh_mii_put(FARPROC fn, HMENU h, UINT item, BOOL bypos, const void *pm, int wide, int insert)
{
    const MI332 *m = (const MI332 *)pm; MI332 c, o; WCHAR cur[512], ty[256]; PUT332 f = (PUT332)fn; GET332 g; int have = 0;
    if (!m || !old332() || m->cb < OLD332) return f(h, item, bypos, m);
    memcpy(&c, m, OLD332); c.cb = OLD332; c.bmp = NULL;
    if (m->mask & M_NEW) {
        c.mask &= ~(UINT)M_NEW;
        if (!(m->mask & M_TYPE)) {
            cur[0] = 0; memset(&o, 0, sizeof o); o.cb = OLD332; o.mask = M_TYPE; o.text = cur; o.cch = wide ? 512 : 1024;
            if (!insert && (m->mask & (M_STRING | M_FTYPE)) != (M_STRING | M_FTYPE) && (g = get332(wide)) != NULL) have = g(h, item, bypos, &o);
            if (!(m->mask & M_FTYPE)) c.type = have ? o.type & ~(UINT)((m->mask & M_STRING) ? T_NOTEXT : 0) : 0;
            if (m->mask & M_STRING) c.type &= ~(UINT)MF_BITMAP;                             /* (a separator or an owner-drawn item says so itself) */
            else if ((m->mask & M_BITMAP) && m->cb > OLD332 && (UINT_PTR)m->bmp > 11 && !(have && !(o.type & T_NOTEXT) && cur[0])) { c.type |= MF_BITMAP; c.text = (LPWSTR)m->bmp; c.cch = 0; }
            else if (have) { c.text = o.text; c.cch = o.cch; }
            else { cur[0] = 0; c.text = cur; c.cch = 0; }
            if (m->mask & (M_STRING | M_FTYPE) || (c.type & MF_BITMAP)) c.mask |= M_TYPE;
            if (!c.mask) return TRUE;                                                         /* a bitmap beside the text, nothing else */
        }
    }
    if (wide && (c.mask & M_TYPE) && !(c.type & T_NOTEXT) && c.text) c.text = (LPWSTR)rexsh_menutext(c.text, ty, 256);
    return f(h, item, bypos, &c);
}
BOOL rexsh_mii_get(FARPROC fn, HMENU h, UINT item, BOOL bypos, void *pm, int wide)
{
    MI332 *m = (MI332 *)pm, c; GET332 f = (GET332)fn; UINT mask, cap; WCHAR none[2]; BOOL r;
    if (!m || !old332() || m->cb < OLD332) return f(h, item, bypos, m);
    memcpy(&c, m, OLD332); c.cb = OLD332; mask = m->mask; cap = m->cch;
    c.mask &= ~(UINT)M_NEW; if (mask & M_NEW) c.mask |= M_TYPE;
    if (!(mask & (M_TYPE | M_STRING))) { none[0] = 0; c.text = none; c.cch = 1; }
    if (!c.text) c.cch = 0;          /* later systems tell the length then; NT 4.0 SP1 writes to address 0 (Process Explorer 17 leaves the count as it was) */
    r = f(h, item, bypos, &c); if (!r) return FALSE;
    if (mask & 1) m->state = c.state;
    if (mask & 2) m->id = c.id;
    if (mask & 4) m->sub = c.sub;
    if (mask & 8) { m->chk = c.chk; m->unchk = c.unchk; }
    if (mask & 0x20) m->data = c.data;
    if (mask & (M_TYPE | M_FTYPE)) m->type = c.type;
    if ((mask & M_BITMAP) && m->cb > OLD332) m->bmp = (c.type & MF_BITMAP) ? (HBITMAP)c.text : NULL;
    if (mask & (M_TYPE | M_STRING)) {
        if (!(c.type & T_NOTEXT)) { m->cch = c.cch; if (m->text && cap && c.text != m->text) m->text = c.text; }
        else if (mask & M_TYPE) { m->text = c.text; m->cch = c.cch; }
        else { m->cch = 0; if (m->text && cap) { if (wide) m->text[0] = 0; else *(char *)m->text = 0; } }
    }
    return TRUE;
}
