/*
 * shimapi42.c - RetroExtender shim: ReadDirectoryChangesW where the system
 *               has none (Windows NT 3.x, Windows 9x)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ReadDirectoryChangesW is NT 4.0.  Chromium watches files with it (the
 * hosts file for its DNS cache: "DNS hosts watch failed to start" on NT
 * 3.1), libuv's fs.watch too.  The systems before it have only
 * FindFirstChangeNotification, which says that something changed, not what.
 * REXSHIM keeps a list of the directory (with its subdirectories when
 * asked), waits on the change notification, lists the directory again and
 * reports the difference as FILE_NOTIFY_INFORMATION records:
 *
 *   FILE_ACTION_ADDED / REMOVED      a name that appeared / went
 *   FILE_ACTION_RENAMED_OLD / _NEW   a name that went and one that appeared
 *                                    in the same look, with the same size,
 *                                    times and attributes
 *   FILE_ACTION_MODIFIED             size, last-write time, attributes or
 *                                    creation time changed (as the filter asks)
 *
 * On NT 3.1's FAT drives the names are the long ones, and the file REX keeps
 * them in is not reported (measured with Java's WatchService: it was told of
 * _REXLFN.TXT).
 *
 * The list starts with the first call, as the system's recording does.
 * Changes between two calls are kept for the next one; when they do not fit
 * the buffer the call returns 0 bytes, the documented "too many changes,
 * look again" answer.  The call may be synchronous, or overlapped with an
 * event (ov->Internal / InternalHigh are set as by the system, so
 * GetOverlappedResult works) or on a completion port of REXSHIM's
 * (shimapi11.c); a completion routine is called in the thread that asked, in
 * its next alertable wait (QueueUserAPC: the system's, or shimapi217.c's before
 * Windows NT 4.0); hEvent is the program's own then, as documented - VS Code's
 * watcher keeps a pointer in it.  CancelIo / CancelIoEx and CloseHandle end a
 * pending call with ERROR_OPERATION_ABORTED.
 *
 * The directory handle comes from CreateFile with FILE_FLAG_BACKUP_SEMANTICS;
 * its path is found with GetFinalPathNameByHandle (REXSHIM's: shimapi32.c),
 * on Windows 9x from REXSHIM's own directory handles.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

DWORD WINAPI rex_GetFinalPathNameByHandleW(HANDLE h, LPWSTR buf, DWORD cch, DWORD flags);   /* shimapi32.c */
int rexsh_d9_path(HANDLE h, char *out, int cb);                                           /* shimapi32.c */
DWORD WINAPI rex_QueueUserAPC(PAPCFUNC fn, HANDLE th, ULONG_PTR data); int rexsh_apc_own(void);      /* shimapi217.c */
int rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key);                               /* shimapi11.c */
void rexsh_port_queue(void *port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov, DWORD err);

/* the listing of the other file functions: long names on NT 3.1's FAT drives, without the file they are kept in (shimapi90.c) */
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);                  /* the name the system itself has for it */
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR p, WIN32_FIND_DATAW *d); BOOL WINAPI rex_FindNextFileW(HANDLE h, WIN32_FIND_DATAW *d); BOOL WINAPI rex_FindClose(HANDLE h);

#define RDC_MAX     32          /* watched directory handles */
#define RDC_ENTRIES 20000       /* names kept per watch */
#define STATUS_CANCELLED_ 0xC0000120UL

typedef struct { WCHAR *name; DWORD attr, size, wlo, whi, clo, chi; } RX_DENT;
typedef struct {
    HANDLE dir, note;
    char path[MAX_PATH];
    BOOL subtree; DWORD filter;
    RX_DENT *ent; int nent;
    BYTE *pend; DWORD npend, cappend; int overflow;   /* records waiting for a call */
    /* the call that waits */
    BYTE *buf; DWORD len; LPOVERLAPPED ov; LPDWORD ret; LPOVERLAPPED_COMPLETION_ROUTINE cr; HANDLE crthread;
    HANDLE syncev;              /* a synchronous call waits on this */
    DWORD syncres, syncerr;
    int busy;
} RX_RDC;

static RX_RDC *g_rdc[RDC_MAX];
static CRITICAL_SECTION g_rcs; static LONG volatile g_rcs_st;
static HANDLE g_rwake, g_rthread;
static void rlock(void) { rexl_cs_once(&g_rcs_st, &g_rcs); EnterCriticalSection(&g_rcs); }
#define runlock() LeaveCriticalSection(&g_rcs)

/* ---- listing ---------------------------------------------------------------- */
static WCHAR up42(WCHAR c) { return c >= 'a' && c <= 'z' ? (WCHAR)(c - 32) : c; }
static int cmp42(const void *a, const void *b)           /* (Windows 9x has no lstrcmpiW) */
{
    const WCHAR *x = ((const RX_DENT *)a)->name, *y = ((const RX_DENT *)b)->name;
    while (*x && up42(*x) == up42(*y)) { x++; y++; }
    return (int)up42(*x) - (int)up42(*y);
}
static void sort42(RX_DENT *e, int n)
{   /* shell sort: no CRT qsort in every build */
    int gap, i, j;
    for (gap = n / 2; gap > 0; gap /= 2)
        for (i = gap; i < n; i++) {
            RX_DENT t = e[i];
            for (j = i; j >= gap && cmp42(&e[j - gap], &t) > 0; j -= gap) e[j] = e[j - gap];
            e[j] = t;
        }
}
static int len42(const WCHAR *s) { int n = 0; while (s[n]) n++; return n; }
static void freelist42(RX_DENT *e, int n) { int i; if (!e) return; for (i = 0; i < n; i++) HeapFree(GetProcessHeap(), 0, e[i].name); HeapFree(GetProcessHeap(), 0, e); }
/* the next object of a folder; first: *h is opened */
static int next42(HANDLE *h, const WCHAR *pat, WIN32_FIND_DATAW *d, int first)
{
    WIN32_FIND_DATAA a; char p[MAX_PATH * 2];
    if (!(GetVersion() & 0x80000000UL)) {
        if (!first) return rex_FindNextFileW(*h, d);
        return (*h = rex_FindFirstFileW(pat, d)) != INVALID_HANDLE_VALUE;
    }
    if (first) { WideCharToMultiByte(CP_ACP, 0, pat, -1, p, sizeof p, NULL, NULL); *h = FindFirstFileA(p, &a); if (*h == INVALID_HANDLE_VALUE) return 0; }
    else if (!FindNextFileA(*h, &a)) return 0;
    memcpy(d, &a, (size_t)((BYTE *)a.cFileName - (BYTE *)&a));
    MultiByteToWideChar(CP_ACP, 0, a.cFileName, -1, d->cFileName, MAX_PATH);
    return 1;
}
static int list42(const WCHAR *root, const WCHAR *rel, BOOL sub, RX_DENT **pe, int *pn, int *cap)
{
    WCHAR pat[MAX_PATH * 2]; WIN32_FIND_DATAW fd; HANDLE h; int over = 0, lr = len42(root), ll = len42(rel), k;
    if (lr + ll + 4 > MAX_PATH) return 1;
    memcpy(pat, root, lr * 2); k = lr; if (ll) { pat[k++] = '\\'; memcpy(pat + k, rel, ll * 2); k += ll; }
    pat[k++] = '\\'; pat[k++] = '*'; pat[k] = 0;
    if (!next42(&h, pat, &fd, 1)) return 0;
    do {
        WCHAR *nm; int lf = len42(fd.cFileName);
        if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
        if (*pn >= RDC_ENTRIES) { over = 1; break; }
        if (*pn >= *cap) {
            int c = *cap ? *cap * 2 : 256; RX_DENT *n2 = (RX_DENT *)HeapAlloc(GetProcessHeap(), 0, c * sizeof *n2);
            if (!n2) { over = 1; break; }
            if (*pe) { memcpy(n2, *pe, *pn * sizeof *n2); HeapFree(GetProcessHeap(), 0, *pe); }
            *pe = n2; *cap = c;
        }
        nm = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (ll + lf + 2) * 2);
        if (!nm) { over = 1; break; }
        k = 0; if (ll) { memcpy(nm, rel, ll * 2); k = ll; nm[k++] = '\\'; }
        memcpy(nm + k, fd.cFileName, (lf + 1) * 2);
        (*pe)[*pn].name = nm;
        (*pe)[*pn].attr = fd.dwFileAttributes; (*pe)[*pn].size = fd.nFileSizeLow;
        (*pe)[*pn].wlo = fd.ftLastWriteTime.dwLowDateTime; (*pe)[*pn].whi = fd.ftLastWriteTime.dwHighDateTime;
        (*pe)[*pn].clo = fd.ftCreationTime.dwLowDateTime; (*pe)[*pn].chi = fd.ftCreationTime.dwHighDateTime;
        (*pn)++;
        if (sub && (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) over |= list42(root, nm, sub, pe, pn, cap);
    } while (!over && next42(&h, NULL, &fd, 0));
    if (GetVersion() & 0x80000000UL) FindClose(h); else rex_FindClose(h);
    return over;
}
static int snapshot42(RX_RDC *w, RX_DENT **pe, int *pn)
{
    int cap = 0, over; WCHAR root[MAX_PATH];
    *pe = NULL; *pn = 0;
    if (!MultiByteToWideChar(CP_ACP, 0, w->path, -1, root, MAX_PATH)) return 1;
    over = list42(root, L"", w->subtree, pe, pn, &cap);
    if (*pe) sort42(*pe, *pn);
    return over;
}

/* ---- records ------------------------------------------------------------------ */
static void rec42(RX_RDC *w, DWORD action, const WCHAR *name)
{
    int n = len42(name); DWORD sz, need, prev;
    sz = (12 + n * 2 + 3) & ~3UL;                       /* NextEntryOffset, Action, FileNameLength, FileName, DWORD-aligned */
    if (w->overflow) return;
    if (w->npend + sz > 64 * 1024) { w->overflow = 1; return; }
    need = w->npend + sz;
    if (need > w->cappend) {
        DWORD c = w->cappend ? w->cappend * 2 : 1024; BYTE *nb;
        while (c < need) c *= 2;
        nb = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, c);
        if (!nb) { w->overflow = 1; return; }
        if (w->pend) { memcpy(nb, w->pend, w->npend); HeapFree(GetProcessHeap(), 0, w->pend); }
        w->pend = nb; w->cappend = c;
    }
    if (w->npend) {                                     /* chain the previous record to this one */
        DWORD off = 0, next;
        for (;;) { memcpy(&next, w->pend + off, 4); if (!next) break; off += next; }
        prev = w->npend - off;
        memcpy(w->pend + off, &prev, 4);
    }
    memset(w->pend + w->npend, 0, sz);
    memcpy(w->pend + w->npend + 4, &action, 4);
    { DWORD bl = (DWORD)n * 2; memcpy(w->pend + w->npend + 8, &bl, 4); }
    memcpy(w->pend + w->npend + 12, name, n * 2);
    w->npend += sz;
}
/* the difference of two sorted lists */
static void diff42(RX_RDC *w, RX_DENT *o, int no, RX_DENT *n, int nn)
{
    int i = 0, j = 0, k; DWORD f = w->filter;
    int *gone = NULL, *came = NULL, ng = 0, nc = 0;
    gone = (int *)HeapAlloc(GetProcessHeap(), 0, (no + 1) * sizeof(int));
    came = (int *)HeapAlloc(GetProcessHeap(), 0, (nn + 1) * sizeof(int));
    if (!gone || !came) { w->overflow = 1; goto out; }
    while (i < no || j < nn) {
        int c = i >= no ? 1 : j >= nn ? -1 : cmp42(&o[i], &n[j]);
        if (c < 0) { gone[ng++] = i++; continue; }
        if (c > 0) { came[nc++] = j++; continue; }
        {
            int isdir = (n[j].attr & FILE_ATTRIBUTE_DIRECTORY) != 0, mod = 0;
            if ((f & 0x08) && !isdir && o[i].size != n[j].size) mod = 1;                     /* SIZE */
            if ((f & 0x10) && (o[i].wlo != n[j].wlo || o[i].whi != n[j].whi)) mod = 1;       /* LAST_WRITE */
            if ((f & 0x04) && o[i].attr != n[j].attr) mod = 1;                               /* ATTRIBUTES */
            if ((f & 0x40) && (o[i].clo != n[j].clo || o[i].chi != n[j].chi)) mod = 1;       /* CREATION */
            if (mod) rec42(w, 3 /* FILE_ACTION_MODIFIED */, n[j].name);
        }
        i++; j++;
    }
    /* a name that went and one that came alike: a rename */
    for (k = 0; k < ng; k++) {
        RX_DENT *a = &o[gone[k]]; int m, hit = -1; DWORD want = (a->attr & FILE_ATTRIBUTE_DIRECTORY) ? 0x02 : 0x01;
        if (!(f & want)) continue;
        for (m = 0; m < nc && hit < 0; m++) {
            RX_DENT *b;
            if (came[m] < 0) continue;
            b = &n[came[m]];
            if (b->attr == a->attr && b->size == a->size && b->wlo == a->wlo && b->whi == a->whi &&
                b->clo == a->clo && b->chi == a->chi) hit = m;
        }
        if (hit >= 0) {
            rec42(w, 4 /* RENAMED_OLD_NAME */, a->name);
            rec42(w, 5 /* RENAMED_NEW_NAME */, n[came[hit]].name);
            came[hit] = -1; gone[k] = -1;
        }
    }
    for (k = 0; k < ng; k++) if (gone[k] >= 0) {
        DWORD want = (o[gone[k]].attr & FILE_ATTRIBUTE_DIRECTORY) ? 0x02 : 0x01;
        if (f & want) rec42(w, 2 /* FILE_ACTION_REMOVED */, o[gone[k]].name);
    }
    for (k = 0; k < nc; k++) if (came[k] >= 0) {
        DWORD want = (n[came[k]].attr & FILE_ATTRIBUTE_DIRECTORY) ? 0x02 : 0x01;
        if (f & want) rec42(w, 1 /* FILE_ACTION_ADDED */, n[came[k]].name);
    }
out:
    if (gone) HeapFree(GetProcessHeap(), 0, gone);
    if (came) HeapFree(GetProcessHeap(), 0, came);
}

/* ---- completing a call (lock held) ---------------------------------------- */
typedef struct { LPOVERLAPPED_COMPLETION_ROUTINE cr; DWORD err, bytes; LPOVERLAPPED ov; } RX_CRARG;
static void CALLBACK crapc42(ULONG_PTR p)
{
    RX_CRARG *a = (RX_CRARG *)p;
    a->cr(a->err, a->bytes, a->ov);
    HeapFree(GetProcessHeap(), 0, a);
}
static void complete42(RX_RDC *w, DWORD err)
{
    DWORD bytes = 0; void *port; ULONG_PTR key;
    if (!w->busy) return;
    if (!err) {
        if (w->overflow || w->npend > w->len) bytes = 0;    /* too much: "look again" */
        else { memcpy(w->buf, w->pend, w->npend); bytes = w->npend; }
        w->npend = 0; w->overflow = 0;
    }
    w->busy = 0;
    if (w->ov) {
        w->ov->Internal = err ? (err == ERROR_OPERATION_ABORTED ? STATUS_CANCELLED_ : 0xC0000001UL) : 0;
        w->ov->InternalHigh = bytes;
        if (w->ret) *w->ret = bytes;
        if (w->cr) {
            RX_CRARG *a = (RX_CRARG *)HeapAlloc(GetProcessHeap(), 0, sizeof *a);
            if (a) { a->cr = w->cr; a->err = err; a->bytes = bytes; a->ov = w->ov; }
            if (a && (!w->crthread || !rex_QueueUserAPC(crapc42, w->crthread, (ULONG_PTR)a))) HeapFree(GetProcessHeap(), 0, a);
        } else if (!((ULONG_PTR)w->ov->hEvent & 1) && rexsh_port_find(w->dir, &port, &key)) {
            rexsh_port_queue(port, bytes, key, w->ov, err);    /* low bit set: kept off the port, as documented */
        }
        if (w->ov->hEvent && !w->cr) SetEvent((HANDLE)((ULONG_PTR)w->ov->hEvent & ~(ULONG_PTR)1));
    } else {
        w->syncres = bytes; w->syncerr = err;
        if (w->syncev) SetEvent(w->syncev);
    }
    if (w->crthread) { CloseHandle(w->crthread); w->crthread = NULL; }
}

static void rescan42(RX_RDC *w)
{
    RX_DENT *ne; int nn, over;
    over = snapshot42(w, &ne, &nn);
    diff42(w, w->ent, w->nent, ne, nn);
    if (over) w->overflow = 1;
    freelist42(w->ent, w->nent);
    w->ent = ne; w->nent = nn;
}

static DWORD WINAPI watch42(LPVOID unused)
{
    (void)unused;
    for (;;) {
        HANDLE hs[MAXIMUM_WAIT_OBJECTS]; RX_RDC *ws[MAXIMUM_WAIT_OBJECTS]; int n = 1, i; DWORD r;
        hs[0] = g_rwake;
        rlock();
        for (i = 0; i < RDC_MAX && n < MAXIMUM_WAIT_OBJECTS; i++)
            if (g_rdc[i] && g_rdc[i]->note != INVALID_HANDLE_VALUE) { hs[n] = g_rdc[i]->note; ws[n] = g_rdc[i]; n++; }
        runlock();
        r = WaitForMultipleObjects((DWORD)n, hs, FALSE, INFINITE);
        if (r == WAIT_FAILED) { Sleep(100); continue; }
        if (r == WAIT_OBJECT_0 || r >= WAIT_OBJECT_0 + (DWORD)n) continue;
        rlock();
        for (i = 0; i < RDC_MAX; i++) if (g_rdc[i] == ws[r - WAIT_OBJECT_0]) break;
        if (i < RDC_MAX) {
            RX_RDC *w = g_rdc[i];
            Sleep(0);
            FindNextChangeNotification(w->note);
            rescan42(w);
            if (w->busy && (w->npend || w->overflow)) complete42(w, 0);
        }
        runlock();
    }
}

static RX_RDC *find42(HANDLE h) { int i; for (i = 0; i < RDC_MAX; i++) if (g_rdc[i] && g_rdc[i]->dir == h) return g_rdc[i]; return NULL; }

REXAPI BOOL WINAPI rex_ReadDirectoryChangesW(HANDLE dir, LPVOID buf, DWORD len, BOOL sub, DWORD filter,
                                             LPDWORD ret, LPOVERLAPPED ov, LPOVERLAPPED_COMPLETION_ROUTINE cr)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPVOID, DWORD, BOOL, DWORD, LPDWORD, LPOVERLAPPED, LPOVERLAPPED_COMPLETION_ROUTINE);
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); P f = k ? (P)GetProcAddress(k, "ReadDirectoryChangesW") : NULL;
    RX_RDC *w; int i, slot = -1;
    {   /* the system's, never REXSHIM's own */
        MEMORY_BASIC_INFORMATION mi; HMODULE self = GetModuleHandleA("REXSHIM.DLL");
        if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) f = NULL;
    }
    if (f) return f(dir, buf, len, sub, filter, ret, ov, cr);
    if (!buf || len < 16 || !filter || (filter & ~0x17FUL)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (((ULONG_PTR)buf & 3)) { SetLastError(ERROR_NOACCESS); return FALSE; }
    if (cr && !rexsh_apc_own() && !GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "QueueUserAPC")) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    rlock();
    w = find42(dir);
    if (!w) {
        WCHAR wp[MAX_PATH + 8]; char p[MAX_PATH], sp[MAX_PATH]; const char *sys; DWORD n, a;
        p[0] = 0;
        if (GetVersion() & 0x80000000UL) { if (!rexsh_d9_path(dir, p, sizeof p)) p[0] = 0; }
        else if ((n = rex_GetFinalPathNameByHandleW(dir, wp, MAX_PATH + 8, 0)) > 0 && n < MAX_PATH + 8) {
            const WCHAR *q = wp;
            if (q[0] == '\\' && q[1] == '\\' && q[2] == '?' && q[3] == '\\') q += 4;       /* "\\?\C:\..." */
            WideCharToMultiByte(CP_ACP, 0, q, -1, p, sizeof p, NULL, NULL);
        }
        /* (GetFinalPathNameByHandle tells the long name; the calls to the system need its own: error 123 on NT 3.1 for "JCON3 folder") */
        sys = (GetVersion() & 0x80000000UL) ? p : rexsh_lfn_a(p, sp, sizeof sp, 0);
        a = p[0] ? GetFileAttributesA(sys) : 0xFFFFFFFFUL;
        if (a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY)) {
            runlock(); SetLastError(ERROR_INVALID_FUNCTION); return FALSE;      /* not a directory handle */
        }
        for (i = 0; i < RDC_MAX; i++) if (!g_rdc[i]) { slot = i; break; }
        w = slot >= 0 ? (RX_RDC *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *w) : NULL;
        if (!w) { runlock(); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        w->dir = dir; lstrcpyA(w->path, p); w->subtree = sub; w->filter = filter;
        w->note = FindFirstChangeNotificationA(sys, sub, filter & 0x7F);
        if (w->note == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, w); runlock(); SetLastError(e); return FALSE; }
        snapshot42(w, &w->ent, &w->nent);
        g_rdc[slot] = w;
        if (!g_rwake) {
            DWORD tid;
            g_rwake = CreateEventA(NULL, FALSE, FALSE, NULL);
            g_rthread = g_rwake ? CreateThread(NULL, 0, watch42, NULL, 0, &tid) : NULL;
        }
    }
    if (w->busy) { runlock(); SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    w->filter = filter; w->subtree = sub;
    w->buf = (BYTE *)buf; w->len = len; w->ov = ov; w->ret = ret; w->cr = cr; w->busy = 1;
    if (cr) DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &w->crthread, 0, FALSE, DUPLICATE_SAME_ACCESS);
    if (ov) {
        ov->Internal = 0x103;                           /* STATUS_PENDING */
        ov->InternalHigh = 0;
        if (ov->hEvent && !cr) ResetEvent((HANDLE)((ULONG_PTR)ov->hEvent & ~(ULONG_PTR)1));
        if (w->npend || w->overflow) complete42(w, 0);  /* changes already waiting */
        runlock();
        if (g_rwake) SetEvent(g_rwake);
        if (ret) *ret = 0;
        return TRUE;                                    /* as the system: queued, the result comes later */
    }
    /* synchronous: wait for the watcher */
    w->syncev = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (w->npend || w->overflow) complete42(w, 0);
    runlock();
    if (g_rwake) SetEvent(g_rwake);
    if (w->syncev) WaitForSingleObject(w->syncev, INFINITE);
    rlock();
    if (w->syncev) { CloseHandle(w->syncev); w->syncev = NULL; }
    {
        DWORD res = w->syncres, err = w->syncerr;
        runlock();
        if (ret) *ret = res;
        if (err) { SetLastError(err); return FALSE; }
        return TRUE;
    }
}

/* CancelIo / CancelIoEx / CloseHandle on a watched directory */
int rexsh_rdc_cancel(HANDLE h)
{
    RX_RDC *w; int r = 0;
    if (!g_rcs_st) return 0;
    rlock();
    w = find42(h);
    if (w && w->busy) { complete42(w, ERROR_OPERATION_ABORTED); r = 1; }
    runlock();
    return r;
}
void rexsh_rdc_close(HANDLE h)
{
    RX_RDC *w; int i;
    if (!g_rcs_st) return;
    rlock();
    for (i = 0; i < RDC_MAX; i++) if (g_rdc[i] && g_rdc[i]->dir == h) break;
    if (i < RDC_MAX) {
        w = g_rdc[i];
        if (w->busy) complete42(w, ERROR_OPERATION_ABORTED);
        FindCloseChangeNotification(w->note);
        freelist42(w->ent, w->nent);
        if (w->pend) HeapFree(GetProcessHeap(), 0, w->pend);
        g_rdc[i] = NULL;
        HeapFree(GetProcessHeap(), 0, w);
    }
    runlock();
    if (g_rwake) SetEvent(g_rwake);
}
