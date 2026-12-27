/*
 * RetroExtender - REXSHIM: dropping files on OLE drop targets (NT 3.x).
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
 * Programs of today take dropped files through OLE: RegisterDragDrop(hwnd,
 * IDropTarget) and an IDataObject with CF_HDROP.  On Windows NT 3.x files
 * are dragged from File Manager, which only knows the older way -
 * DragAcceptFiles and WM_DROPFILES - and NT 3.1 has no OLE32 at all, so
 * such a program took no file dropped on it.
 *
 * RegisterDragDrop here (NT 3.x) keeps the target, marks the window with
 * DragAcceptFiles and subclasses it; WM_DROPFILES becomes the target's
 * DragEnter / DragOver / Drop with a data object that offers CF_HDROP
 * (wide names, as Windows NT 4.0's shell gives it).  Where the system's
 * OLE32 has RegisterDragDrop (NT 3.5 and 3.51) it is called too, for drags
 * between OLE programs.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
typedef LRESULT (CALLBACK *RX93_SUB)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
REXAPI BOOL WINAPI rex_SetWindowSubclass(HWND w, RX93_SUB fn, UINT_PTR id, DWORD_PTR ref);    /* shimapi19.c */
REXAPI BOOL WINAPI rex_RemoveWindowSubclass(HWND w, RX93_SUB fn, UINT_PTR id);
REXAPI LRESULT WINAPI rex_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp);
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap);                          /* shimapi90.c */

typedef struct { void **vt; } COM93;                      /* any COM object */
#define CALL93(o, slot) ((void **)((COM93 *)(o))->vt)[slot]
typedef ULONG (WINAPI *ADDREF93)(void *);
/* IDropTarget: 3 DragEnter(obj, keys, POINTL (by value), *eff) 4 DragOver(keys, pt, *eff) 5 DragLeave 6 Drop */
typedef HRESULT (WINAPI *ENTER93)(void *, void *, DWORD, LONG, LONG, DWORD *);
typedef HRESULT (WINAPI *OVER93)(void *, DWORD, LONG, LONG, DWORD *);
typedef HRESULT (WINAPI *LEAVE93)(void *);
typedef HRESULT (WINAPI *DROP93)(void *, void *, DWORD, LONG, LONG, DWORD *);

static const char P_TGT93[] = "RexDropTarget";
static const GUID iid93_unk  = { 0x00000000, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid93_data = { 0x0000010E, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid93_enum = { 0x00000103, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };

static int nt3x93(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3;
}
static FARPROC sh93(const char *fn)
{
    HMODULE m = GetModuleHandleA("SHELL32.DLL");
    if (!m) m = LoadLibraryA("SHELL32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
static FARPROC ole93(const char *fn)
{
    HMODULE m = GetModuleHandleA("OLE32.DLL");
    FARPROC f;
    if (!m) return NULL;                     /* only an OLE32 the program has loaded */
    f = GetProcAddress(m, fn);
    return f;
}

/* ---- FORMATETC / STGMEDIUM, as OLE lays them out ---- */
typedef struct { WORD cf; void *ptd; DWORD aspect; LONG index; DWORD tymed; } FMT93;
typedef struct { DWORD tymed; HGLOBAL h; void *unk; } MED93;

/* ---- IEnumFORMATETC with CF_HDROP alone ---- */
typedef struct { void **vt; LONG refs; ULONG at; } EN93;
static void **envt93(void);
static HRESULT WINAPI en_qi(EN93 *t, const GUID *iid, void **out)
{
    if (!out) return E_POINTER;
    if (!memcmp(iid, &iid93_unk, sizeof *iid) || !memcmp(iid, &iid93_enum, sizeof *iid)) {
        *out = t; InterlockedIncrement(&t->refs); return S_OK;
    }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI en_add(EN93 *t) { return (ULONG)InterlockedIncrement(&t->refs); }
static ULONG WINAPI en_rel(EN93 *t)
{
    LONG r = InterlockedDecrement(&t->refs);
    if (!r) HeapFree(GetProcessHeap(), 0, t);
    return (ULONG)r;
}
static HRESULT WINAPI en_next(EN93 *t, ULONG n, FMT93 *f, ULONG *got)
{
    ULONG k = 0;
    if (n && f && t->at == 0) {
        f->cf = CF_HDROP; f->ptd = NULL; f->aspect = 1; f->index = -1; f->tymed = 1;
        t->at = 1; k = 1;
    }
    if (got) *got = k;
    return k == n ? S_OK : S_FALSE;
}
static HRESULT WINAPI en_skip(EN93 *t, ULONG n) { t->at += n; return t->at <= 1 ? S_OK : S_FALSE; }
static HRESULT WINAPI en_reset(EN93 *t) { t->at = 0; return S_OK; }
static HRESULT WINAPI en_clone(EN93 *t, EN93 **out)
{
    EN93 *c = (EN93 *)HeapAlloc(GetProcessHeap(), 0, sizeof *c);
    if (!out) return E_POINTER;
    if (!c) { *out = NULL; return E_OUTOFMEMORY; }
    c->vt = envt93(); c->refs = 1; c->at = t->at; *out = c;
    return S_OK;
}
static void **envt93(void)
{
    static void *vt[7];
    if (!vt[0]) {
        vt[0] = (void *)en_qi; vt[1] = (void *)en_add; vt[2] = (void *)en_rel; vt[3] = (void *)en_next;
        vt[4] = (void *)en_skip; vt[5] = (void *)en_reset; vt[6] = (void *)en_clone;
    }
    return vt;
}

/* ---- IDataObject holding a DROPFILES block ---- */
typedef struct { void **vt; LONG refs; HGLOBAL drop; } DO93;
static HRESULT WINAPI do_qi(DO93 *t, const GUID *iid, void **out)
{
    if (!out) return E_POINTER;
    if (!memcmp(iid, &iid93_unk, sizeof *iid) || !memcmp(iid, &iid93_data, sizeof *iid)) {
        *out = t; InterlockedIncrement(&t->refs); return S_OK;
    }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI do_add(DO93 *t) { return (ULONG)InterlockedIncrement(&t->refs); }
static ULONG WINAPI do_rel(DO93 *t)
{
    LONG r = InterlockedDecrement(&t->refs);
    if (!r) { if (t->drop) GlobalFree(t->drop); HeapFree(GetProcessHeap(), 0, t); }
    return (ULONG)r;
}
static int ours93(const FMT93 *f)
{
    return f && f->cf == CF_HDROP && (f->tymed & 1) && (f->aspect == 0 || f->aspect == 1);
}
static HRESULT WINAPI do_get(DO93 *t, const FMT93 *f, MED93 *m)
{
    DWORD n; HGLOBAL c; void *s, *d;
    if (!m) return E_POINTER;
    if (!ours93(f)) return (HRESULT)0x80040064L;           /* DV_E_FORMATETC */
    n = (DWORD)GlobalSize(t->drop);
    c = GlobalAlloc(GMEM_MOVEABLE, n);
    if (!c) return E_OUTOFMEMORY;
    s = GlobalLock(t->drop); d = GlobalLock(c);
    CopyMemory(d, s, n);
    GlobalUnlock(c); GlobalUnlock(t->drop);
    m->tymed = 1; m->h = c; m->unk = NULL;
    return S_OK;
}
static HRESULT WINAPI do_gethere(DO93 *t, const FMT93 *f, MED93 *m) { (void)t; (void)f; (void)m; return E_NOTIMPL; }
static HRESULT WINAPI do_query(DO93 *t, const FMT93 *f) { (void)t; return ours93(f) ? S_OK : (HRESULT)0x80040064L; }
static HRESULT WINAPI do_canon(DO93 *t, const FMT93 *in, FMT93 *out)
{
    (void)t;
    if (!out) return E_POINTER;
    if (in) *out = *in;
    out->ptd = NULL;
    return 0x00040130L;                                     /* DATA_S_SAMEFORMATETC */
}
static HRESULT WINAPI do_set(DO93 *t, const FMT93 *f, MED93 *m, BOOL rel) { (void)t; (void)f; (void)m; (void)rel; return E_NOTIMPL; }
static HRESULT WINAPI do_enum(DO93 *t, DWORD dir, EN93 **out)
{
    EN93 *e;
    (void)t;
    if (!out) return E_POINTER;
    if (dir != 1) { *out = NULL; return E_NOTIMPL; }        /* DATADIR_GET only */
    e = (EN93 *)HeapAlloc(GetProcessHeap(), 0, sizeof *e);
    if (!e) { *out = NULL; return E_OUTOFMEMORY; }
    e->vt = envt93(); e->refs = 1; e->at = 0; *out = e;
    return S_OK;
}
static HRESULT WINAPI do_adv(DO93 *t, const FMT93 *f, DWORD a, void *s, DWORD *c) { (void)t; (void)f; (void)a; (void)s; (void)c; return (HRESULT)0x80040003L; }
static HRESULT WINAPI do_unadv(DO93 *t, DWORD c) { (void)t; (void)c; return (HRESULT)0x80040003L; }
static HRESULT WINAPI do_enadv(DO93 *t, void **e) { (void)t; if (e) *e = NULL; return (HRESULT)0x80040003L; }
static void **dovt93(void)
{
    static void *vt[12];
    if (!vt[0]) {
        vt[0] = (void *)do_qi; vt[1] = (void *)do_add; vt[2] = (void *)do_rel; vt[3] = (void *)do_get;
        vt[4] = (void *)do_gethere; vt[5] = (void *)do_query; vt[6] = (void *)do_canon; vt[7] = (void *)do_set;
        vt[8] = (void *)do_enum; vt[9] = (void *)do_adv; vt[10] = (void *)do_unadv; vt[11] = (void *)do_enadv;
    }
    return vt;
}

/* DragQueryFile on NT 3.1: File Manager hands over short names; the long
 * names of REXSHIM's maps (shimapi90.c) are given, as later Windows does.
 * A count (index 0xFFFFFFFF) and names without a map pass unchanged. */
REXAPI UINT WINAPI rex_DragQueryFileW(HDROP hd, UINT i, LPWSTR buf, UINT cap)
{
    typedef UINT (WINAPI *QW)(HDROP, UINT, LPWSTR, UINT);
    QW q = (QW)sh93("DragQueryFileW");
    WCHAR sh[MAX_PATH], lg[MAX_PATH]; const WCHAR *r; UINT n;
    if (!q) return 0;
    if (i == 0xFFFFFFFFU || !nt3x93()) return q(hd, i, buf, cap);
    if (q(hd, i, NULL, 0) >= MAX_PATH || !q(hd, i, sh, MAX_PATH)) return q(hd, i, buf, cap);
    r = rexsh_lfn_long(sh, lg, MAX_PATH);
    n = (UINT)lstrlenW(r);
    if (!buf) return n;
    if (!cap) return 0;
    if (n >= cap) n = cap - 1;
    CopyMemory(buf, r, n * sizeof(WCHAR)); buf[n] = 0;
    return n;
}
REXAPI UINT WINAPI rex_DragQueryFileA(HDROP hd, UINT i, LPSTR buf, UINT cap)
{
    typedef UINT (WINAPI *QA)(HDROP, UINT, LPSTR, UINT);
    QA q = (QA)sh93("DragQueryFileA");
    WCHAR w[MAX_PATH]; char a[MAX_PATH * 2]; UINT n;
    if (!q) return 0;
    if (i == 0xFFFFFFFFU || !nt3x93() || !rex_DragQueryFileW(hd, i, w, MAX_PATH)) return q(hd, i, buf, cap);
    n = (UINT)WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL);
    if (!n) return q(hd, i, buf, cap);
    n--;
    if (!buf) return n;
    if (!cap) return 0;
    if (n >= cap) n = cap - 1;
    CopyMemory(buf, a, n); buf[n] = 0;
    return n;
}

/* DROPFILES (pFiles, pt, fNC, fWide) and the wide names of a WM_DROPFILES */
static HGLOBAL block93(HDROP hd, POINT pt)
{
    typedef UINT (WINAPI *QW)(HDROP, UINT, LPWSTR, UINT);
    QW q = (QW)sh93("DragQueryFileW");
    UINT n, i; DWORD total = 0; HGLOBAL g; BYTE *b; WCHAR *w;
    if (!q) return NULL;
    n = q(hd, 0xFFFFFFFFU, NULL, 0);
    for (i = 0; i < n; i++) total += rex_DragQueryFileW(hd, i, NULL, 0) + 1;
    g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 20 + (total + 1) * sizeof(WCHAR));
    if (!g) return NULL;
    b = (BYTE *)GlobalLock(g);
    *(DWORD *)b = 20; *(LONG *)(b + 4) = pt.x; *(LONG *)(b + 8) = pt.y; *(DWORD *)(b + 12) = 0; *(DWORD *)(b + 16) = 1;
    w = (WCHAR *)(b + 20);
    for (i = 0; i < n; i++) { UINT k = rex_DragQueryFileW(hd, i, w, total + 1); w += k + 1; }
    *w = 0;
    GlobalUnlock(g);
    return g;
}

static LRESULT CALLBACK sub93(HWND h, UINT m, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (m == WM_DROPFILES) {
        typedef BOOL (WINAPI *QP)(HDROP, LPPOINT);
        typedef void (WINAPI *DF)(HDROP);
        void *t = (void *)rexsh_prop_get(h, P_TGT93);
        HDROP hd = (HDROP)wp; POINT pt; DO93 *o; DWORD eff, keys = 0;
        QP qp = (QP)sh93("DragQueryPoint"); DF fin = (DF)sh93("DragFinish");
        if (!t) return rex_DefSubclassProc(h, m, wp, lp);
        pt.x = pt.y = 0;
        if (qp) qp(hd, &pt);
        ClientToScreen(h, &pt);
        o = (DO93 *)HeapAlloc(GetProcessHeap(), 0, sizeof *o);
        if (o) {
            o->vt = dovt93(); o->refs = 1; o->drop = block93(hd, pt);
            if (o->drop) {
                if (GetKeyState(VK_CONTROL) < 0) keys |= MK_CONTROL;
                if (GetKeyState(VK_SHIFT) < 0) keys |= MK_SHIFT;
                eff = 7;                                     /* DROPEFFECT_COPY | MOVE | LINK */
                ((ULONG (WINAPI *)(void *))CALL93(t, 1))(t);
                if (SUCCEEDED(((ENTER93)CALL93(t, 3))(t, o, keys | MK_LBUTTON, pt.x, pt.y, &eff)) && eff) {
                    eff = 7;
                    ((OVER93)CALL93(t, 4))(t, keys | MK_LBUTTON, pt.x, pt.y, &eff);
                }
                if (eff) {
                    eff = 7;
                    ((DROP93)CALL93(t, 6))(t, o, keys, pt.x, pt.y, &eff);
                    rexsh_trace("drop: files given to the OLE drop target", NULL, eff, 0);
                } else ((LEAVE93)CALL93(t, 5))(t);
                ((ULONG (WINAPI *)(void *))CALL93(t, 2))(t);
            }
            do_rel(o);
        }
        if (fin) fin(hd);
        return 0;
    }
    if (m == WM_NCDESTROY) {
        void *t = (void *)rexsh_prop_remove(h, P_TGT93);
        if (t) ((ULONG (WINAPI *)(void *))CALL93(t, 2))(t);
        rex_RemoveWindowSubclass(h, sub93, 93);
    }
    return rex_DefSubclassProc(h, m, wp, lp);
}

REXAPI HRESULT WINAPI rex_RegisterDragDrop(HWND h, void *t)
{
    typedef HRESULT (WINAPI *P)(HWND, void *);
    typedef void (WINAPI *AF)(HWND, BOOL);
    P sys = (P)ole93("RegisterDragDrop");
    AF af;
    if (!nt3x93()) return sys ? sys(h, t) : (HRESULT)0x80004001L;
    if (!t) return E_INVALIDARG;
    if (!IsWindow(h)) return (HRESULT)0x80040100L;          /* DRAGDROP_E_INVALIDHWND */
    if (rexsh_prop_get(h, P_TGT93)) return (HRESULT)0x80040101L;   /* DRAGDROP_E_ALREADYREGISTERED */
    if (sys) sys(h, t);                                     /* NT 3.5x: OLE drags too */
    ((ULONG (WINAPI *)(void *))CALL93(t, 1))(t);
    if (!rexsh_prop_set(h, P_TGT93, (HANDLE)t)) { ((ULONG (WINAPI *)(void *))CALL93(t, 2))(t); return E_OUTOFMEMORY; }
    rex_SetWindowSubclass(h, sub93, 93, 0);
    af = (AF)sh93("DragAcceptFiles");
    if (af) af(h, TRUE);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_RevokeDragDrop(HWND h)
{
    typedef HRESULT (WINAPI *P)(HWND);
    typedef void (WINAPI *AF)(HWND, BOOL);
    P sys = (P)ole93("RevokeDragDrop");
    void *t; AF af;
    if (!nt3x93()) return sys ? sys(h) : (HRESULT)0x80004001L;
    if (sys) sys(h);
    t = (void *)rexsh_prop_remove(h, P_TGT93);
    if (!t) return (HRESULT)0x80040100L;                    /* DRAGDROP_E_NOTREGISTERED */
    rex_RemoveWindowSubclass(h, sub93, 93);
    af = (AF)sh93("DragAcceptFiles");
    if (af && IsWindow(h)) af(h, FALSE);
    ((ULONG (WINAPI *)(void *))CALL93(t, 2))(t);
    return S_OK;
}

/* the two take over the system's OLE32 ones on NT 3.5x (File Manager drops) */
int rexsh_dnd_override(const char *name)
{
    if (!nt3x93()) return 0;
    return !rexl_ncmp(name, "RegisterDragDrop") || !rexl_ncmp(name, "RevokeDragDrop") ||
           !rexl_ncmp(name, "DragQueryFileW") || !rexl_ncmp(name, "DragQueryFileA");
}
