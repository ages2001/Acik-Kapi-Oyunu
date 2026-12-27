/*
 * shimapi220.c - RetroExtender shim, batch 220: the native questions about files on older Windows NT
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ntdll  NtQueryDirectoryFile   (libuv - Node.js, Electron - lists folders with it, Cygwin too)
 *          NtQueryInformationFile
 *
 * Two things differ from what today's programs expect:
 *
 *  - Windows NT 3.1 has 8.3 names on FAT drives.  REXSHIM keeps the long ones
 *    (shimapi90.c) and FindFirstFile gives them back; asked natively, the system
 *    answered PROGRA~1 (measured with Wine's file test).  Here the
 *    folder is read entry by entry and each gets its long name; the mask is
 *    compared with that one.
 *  - Each system knows the classes of its time.  NT 3.1 - 4.0 refuse the folder
 *    classes with file numbers, 2000 and XP those with 128-bit numbers; the
 *    answer is put together from FileBothDirectoryInformation and the file's own
 *    number.  Of a file: network open (NT 4.0), attributes with reparse tag,
 *    compression, links, normalised name, 128-bit number, FileStatInformation.
 *
 * What a system cannot know (who has the file open, NUMA node, ...) stays
 * STATUS_INVALID_INFO_CLASS, its own answer.
 */
#include <windows.h>
#include <stddef.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

typedef struct { LONG Status; ULONG_PTR Information; } IOSB220;
typedef struct { USHORT n, max; WCHAR *s; } US220;
typedef struct { ULONG len; HANDLE root; US220 *name; ULONG attr; PVOID sd, sqos; } OA220;
typedef LONG (WINAPI *PQD220)(HANDLE, HANDLE, PVOID, PVOID, IOSB220 *, PVOID, ULONG, int, BOOLEAN, US220 *, BOOLEAN);
typedef LONG (WINAPI *PQI220)(HANDLE, IOSB220 *, PVOID, ULONG, int);
#define S_CLASS220    ((LONG)0xC0000003UL)
#define S_LENGTH220   ((LONG)0xC0000004UL)
#define S_FAULT220    ((LONG)0xC0000005UL)
#define S_NOFILE220   ((LONG)0xC000000FUL)
#define S_MEMORY220   ((LONG)0xC0000017UL)
#define S_OVER220     ((LONG)0x80000005UL)
#define S_NOMORE220   ((LONG)0x80000006UL)
#define S_PENDING220  ((LONG)0x103)

DWORD WINAPI rex_GetFinalPathNameByHandleW(HANDLE h, LPWSTR buf, DWORD cch, DWORD flags);    /* shimapi32.c */
int rexsh_lfn_active(void);                                                                  /* shimapi90.c */
void *rexsh_lfn_open(const WCHAR *dir);
int rexsh_lfn_entry(void *s, WCHAR *name, WCHAR *alt);
int rexsh_lfn_match(const WCHAR *mask, const WCHAR *name, const WCHAR *alt);
void rexsh_lfn_shut(void *s);
const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap);
int rexsh_apc_own(void);                                                                     /* shimapi217.c */
int rexsh_apc_put(DWORD tid, void *fn, int kind, ULONG_PTR a, DWORD lo, DWORD hi, void *tag);

static LONG done220(IOSB220 *io, LONG st, ULONG_PTR info) { if (io) { io->Status = st; io->Information = info; } return st; }

/* the path behind a handle, "C:\dir"; 0: none, or not on a drive */
static int path220(HANDLE h, WCHAR *w)                                       /* w: MAX_PATH * 2 */
{
    WCHAR b[MAX_PATH * 2]; DWORD n = rex_GetFinalPathNameByHandleW(h, b, MAX_PATH * 2, 0); int k;
    if (!n || n >= MAX_PATH * 2) return 0;
    k = b[0] == '\\' && b[1] == '\\' && b[2] == '?' && b[3] == '\\' ? 4 : 0;
    if (!b[k] || b[k + 1] != ':') return 0;
    lstrcpyW(w, b + k);
    return (int)n - k;
}

/* ---- the mask a folder's handle is read with: the first call gives it, the later ones go on with it ---- */
typedef struct { HANDLE h; int any; WCHAR m[MAX_PATH]; } MASK220;
static MASK220 *g_m220[32]; static int g_n220; static CRITICAL_SECTION g_cs220; static LONG g_i220;
void rexsh_mask_closed(HANDLE h)
{
    int i;
    if (!g_n220) return;
    rexl_cs_once(&g_i220, &g_cs220); EnterCriticalSection(&g_cs220);
    for (i = 0; i < g_n220; i++) if (g_m220[i]->h == h) { HeapFree(GetProcessHeap(), 0, g_m220[i]); g_m220[i] = g_m220[--g_n220]; break; }
    LeaveCriticalSection(&g_cs220);
}
static int all220(const US220 *m) { return !m || !m->s || !m->n || (m->n == 2 && m->s[0] == '*') || (m->n == 6 && m->s[0] == '*' && m->s[1] == '.' && m->s[2] == '*'); }
static int mask220(HANDLE h, const US220 *m, BOOLEAN restart, WCHAR *out)     /* 1: out (MAX_PATH) is the mask */
{
    int i, r = 0, n;
    if (all220(m) && !g_n220) return 0;
    rexl_cs_once(&g_i220, &g_cs220); EnterCriticalSection(&g_cs220);
    for (i = 0; i < g_n220 && g_m220[i]->h != h; i++) ;
    if (i < g_n220 && restart) { HeapFree(GetProcessHeap(), 0, g_m220[i]); g_m220[i] = g_m220[--g_n220]; i = g_n220; }
    if (i == g_n220 && !all220(m)) {
        if (g_n220 == 32) { HeapFree(GetProcessHeap(), 0, g_m220[0]); g_m220[0] = g_m220[--g_n220]; i = g_n220; }
        g_m220[i] = (MASK220 *)HeapAlloc(GetProcessHeap(), 0, sizeof(MASK220));
        if (g_m220[i]) {
            n = m->n / 2; if (n > MAX_PATH - 1) n = MAX_PATH - 1;
            g_m220[i]->h = h; g_m220[i]->any = 0; memcpy(g_m220[i]->m, m->s, (size_t)n * sizeof(WCHAR)); g_m220[i]->m[n] = 0; g_n220++;
        } else i = g_n220 + 1;
    }
    if (i < g_n220) { lstrcpyW(out, g_m220[i]->m); r = 1; }
    LeaveCriticalSection(&g_cs220);
    return r;
}

/* has this handle's mask found something?  set: it has now */
static int any220(HANDLE h, int set)
{
    int i, r = 0;
    rexl_cs_once(&g_i220, &g_cs220); EnterCriticalSection(&g_cs220);
    for (i = 0; i < g_n220; i++) if (g_m220[i]->h == h) { r = g_m220[i]->any; if (set) g_m220[i]->any = 1; break; }
    LeaveCriticalSection(&g_cs220);
    return r;
}
/* where the name stands in an entry of the class; 0: not a folder class known here */
static ULONG head220(int cls)
{
    switch (cls) {
    case 1:  return 64;                                                      /* FileDirectoryInformation */
    case 2:  return 68;                                                      /* FileFullDirectoryInformation */
    case 3:  return 94;                                                      /* FileBothDirectoryInformation */
    case 12: return 12;                                                      /* FileNamesInformation */
    case 37: return 104;                                                     /* FileIdBothDirectoryInformation */
    case 38: return 80;                                                      /* FileIdFullDirectoryInformation */
    case 60: return 88;                                                      /* FileIdExtdDirectoryInformation */
    case 63: return 114;                                                     /* FileIdExtdBothDirectoryInformation */
    }
    return 0;
}
/* a file's number, as GetFileInformationByHandle gives it: 0 where it cannot be opened */
static void number220(HANDLE dir, WCHAR *name, int bytes, void *id)
{
    typedef LONG (WINAPI *POF)(HANDLE *, DWORD, OA220 *, IOSB220 *, ULONG, ULONG); typedef LONG (WINAPI *PCL)(HANDLE);
    POF of = (POF)rexl_proc("NTDLL.DLL", "NtOpenFile"); PQI220 qi = (PQI220)rexl_proc("NTDLL.DLL", "NtQueryInformationFile"); PCL cl = (PCL)rexl_proc("NTDLL.DLL", "NtClose");
    OA220 oa; US220 u; IOSB220 io; HANDLE f;
    memset(id, 0, 8);
    if (bytes == 2 && name[0] == '.') bytes = 0;                             /* the folder itself */
    else if (bytes == 4 && name[0] == '.' && name[1] == '.') return;
    u.n = u.max = (USHORT)bytes; u.s = name;
    memset(&oa, 0, sizeof oa); oa.len = sizeof oa; oa.root = dir; oa.name = &u; oa.attr = 0x40;      /* OBJ_CASE_INSENSITIVE */
    if (!of || !qi || !cl || of(&f, FILE_READ_ATTRIBUTES, &oa, &io, 7, 0x4000 /* FILE_OPEN_FOR_BACKUP_INTENT */) < 0) return;
    if (qi(f, &io, id, 8, 6) < 0) memset(id, 0, 8);
    cl(f);
}
typedef struct { DWORD next, idx; LARGE_INTEGER ct, at, wt, ch, eof, alloc; DWORD attr, nl, ea; BYTE sl, r; WCHAR sh[12]; WCHAR name[MAX_PATH + 1]; } BOTH220;      /* as class 3 is laid out */
#define NAMEAT220 94

LONG rexsh_nt_querydir(void *real, HANDLE h, HANDLE ev, PVOID apc, PVOID ctx, IOSB220 *io, PVOID buf, ULONG len, int cls, BOOLEAN single, US220 *mask, BOOLEAN restart)
{
    union { LARGE_INTEGER al; BYTE b[NAMEAT220 + 2 * (MAX_PATH + 2)]; } t; WCHAR dir[MAX_PATH * 2], sh[MAX_PATH * 2], pat[MAX_PATH], raw[MAX_PATH], name[MAX_PATH], alt[14]; LARGE_INTEGER id;
    ULONG hd = head220(cls), used = 0, last = 0; BYTE *o = (BYTE *)buf; LONG st = 0; IOSB220 s; HANDLE e; int own, n, k, cnt = 0, filt = 0; US220 star, *give = mask; void *lf = NULL;
    static WCHAR STAR[] = L"*"; PQD220 q = (PQD220)real;
    if (!hd) return q(h, ev, apc, ctx, io, buf, len, cls, single, mask, restart);
    if (rexsh_lfn_active() && (n = path220(h, dir)) != 0) {
        const WCHAR *r = rexsh_lfn(dir, sh, MAX_PATH * 2, 0);
        if (r != sh) lstrcpyW(sh, r);
        lf = rexsh_lfn_open(sh);
    }
    if (!lf) {
        st = q(h, ev, apc, ctx, io, buf, len, cls, single, mask, restart);
        if (st != S_CLASS220 || cls <= 12) return st;                        /* the system knows the class */
    }
    if (len < hd + 2) { rexsh_lfn_shut(lf); return done220(io, S_LENGTH220, 0); }
    if (!buf) { rexsh_lfn_shut(lf); return done220(io, S_FAULT220, 0); }
    if (lf) {                                                                /* the system lists everything, the mask is compared here */
        filt = mask220(h, mask, restart, pat);
        star.n = star.max = 2; star.s = STAR; give = mask ? &star : NULL;
    }
    own = (e = CreateEventW(NULL, TRUE, FALSE, NULL)) != NULL;
    for (;;) {
        BOTH220 *b = (BOTH220 *)t.b; ULONG need; BYTE *p;
        if (cnt && len - used < hd + 510) break;                             /* the next name might not fit: it stays in the folder's list */
        memset(&t, 0, sizeof t);
        st = q(h, e, NULL, NULL, &s, &t, sizeof t - 4, 3, TRUE, give, restart);
        if (st == S_PENDING220) { WaitForSingleObject(own ? e : h, INFINITE); st = s.Status; }
        restart = FALSE;
        if (st < 0 && st != S_OVER220) break;
        n = (int)(b->nl / 2); if (n > MAX_PATH - 1) n = MAX_PATH - 1;
        memcpy(name, t.b + NAMEAT220, (size_t)n * sizeof(WCHAR)); name[n] = 0;
        k = b->sl / 2; if (k > 12) k = 12;
        memcpy(alt, t.b + 70, (size_t)k * sizeof(WCHAR)); alt[k] = 0;
        id.QuadPart = 0;
        lstrcpyW(raw, name);
        if (lf && !rexsh_lfn_entry(lf, name, alt)) continue;
        if (filt && !rexsh_lfn_match(pat, name, alt)) continue;
        if (hd == 104 || hd == 80 || hd == 88 || hd == 114) number220(h, raw, n * 2, &id);
        n = lstrlenW(name); k = lstrlenW(alt);
        need = hd + (ULONG)n * 2; p = o + used;
        memset(p, 0, hd);
        if (hd == 12) { ((DWORD *)p)[1] = b->idx; ((DWORD *)p)[2] = (DWORD)n * 2; }
        else {
            memcpy(p, t.b, 64); *(DWORD *)p = 0; *(DWORD *)(p + 60) = (DWORD)n * 2;
            if (hd > 64) *(DWORD *)(p + 64) = b->ea;
            if (hd == 94 || hd == 104) { p[68] = (BYTE)(k * 2); memcpy(p + 70, alt, (size_t)k * 2); }
            if (hd == 104) memcpy(p + 96, &id, 8);
            if (hd == 80 || hd == 88 || hd == 114) memcpy(p + 72, &id, 8);
            if (hd == 114) { p[88] = (BYTE)(k * 2); memcpy(p + 90, alt, (size_t)k * 2); }
        }
        if (cnt) *(DWORD *)(o + last) = used - last;
        last = used; cnt++;
        if (need > len - used) {                                             /* (only the first one: cut off, as the system does) */
            memcpy(p + hd, name, (size_t)((len - used - hd) & ~1UL)); used = len; st = S_OVER220;
            break;
        }
        memcpy(p + hd, name, (size_t)n * 2); used += need; st = 0;
        if (single) break;
        if (((used + 7) & ~7UL) >= len) break;
        used = (used + 7) & ~7UL;
    }
    if (cnt) { if (st != S_OVER220) st = 0; if (used > len) used = len; if (filt) any220(h, 1); }
    else { used = 0; if (st == S_NOMORE220 && filt && !any220(h, 0)) st = S_NOFILE220; }
    if (own) CloseHandle(e);
    rexsh_lfn_shut(lf);
    done220(io, st, used);
    if (st >= 0 || st == S_OVER220) {
        if (ev) SetEvent(ev);
        if (apc) {
            typedef LONG (WINAPI *PQA)(HANDLE, PVOID, PVOID, PVOID, PVOID); PQA qa = (PQA)rexl_proc("NTDLL.DLL", "NtQueueApcThread");
            if (qa) qa(GetCurrentThread(), apc, ctx, io, NULL);
            else if (rexsh_apc_own()) rexsh_apc_put(GetCurrentThreadId(), apc, 1, (ULONG_PTR)ctx, (DWORD)(ULONG_PTR)io, 0, NULL);
        }
    }
    return st;
}

/* ---- of a file ------------------------------------------------------------------------------------ */
static LONG basic220(PQI220 q, HANDLE h, LARGE_INTEGER *b, LARGE_INTEGER *s)           /* b: 5 (times, attributes), s: 3 (allocated, size, links and flags) */
{
    IOSB220 io; LONG st = q(h, &io, b, 40, 4);
    return st < 0 ? st : q(h, &io, s, 24, 5);
}
LONG rexsh_nt_queryfile(void *real, HANDLE h, IOSB220 *io, PVOID buf, ULONG len, int cls)
{
    WCHAR w[MAX_PATH * 2], l[MAX_PATH * 2]; LARGE_INTEGER b[5], s[3]; IOSB220 x; BYTE *o = (BYTE *)buf; LONG st; int n, k; PQI220 q = (PQI220)real;
    int lfn = (cls == 9 || cls == 21 || cls == 48) && rexsh_lfn_active() && buf && path220(h, w);
    if (!lfn) {
        st = q(h, io, buf, len, cls);
        if (st != S_CLASS220 || !buf) return st;
    }
    switch (cls) {
    case 9: case 48: {                                                       /* FileNameInformation, FileNormalizedNameInformation: "\dir\file" */
        const WCHAR *r; ULONG c;
        if (len < 8) return done220(io, S_LENGTH220, 0);
        if (!lfn && !path220(h, w)) return done220(io, S_CLASS220, 0);
        r = rexsh_lfn_active() ? rexsh_lfn_long(w, l, MAX_PATH * 2) : w; c = (ULONG)lstrlenW(r + 2) * 2;
        *(DWORD *)o = c;
        if (c > len - 4) { memcpy(o + 4, r + 2, (len - 4) & ~1UL); return done220(io, S_OVER220, len); }
        memcpy(o + 4, r + 2, c);
        return done220(io, 0, c + 4);
    }
    case 21: {                                                               /* FileAlternateNameInformation: the 8.3 name */
        const WCHAR *r = rexsh_lfn(w, l, MAX_PATH * 2, 0); ULONG c;
        if (len < 8) return done220(io, S_LENGTH220, 0);
        for (n = k = 0; r[n]; n++) if (r[n] == '\\') k = n + 1;
        c = (ULONG)(n - k) * 2; *(DWORD *)o = c;
        if (c > len - 4) { memcpy(o + 4, r + k, (len - 4) & ~1UL); return done220(io, S_OVER220, len); }
        memcpy(o + 4, r + k, c);
        return done220(io, 0, c + 4);
    }
    case 28:                                                                 /* FileCompressionInformation (NT 3.51): not compressed, all of it */
        if (len < 16) return done220(io, S_LENGTH220, 0);
        if ((st = q(h, &x, s, 24, 5)) < 0) return done220(io, st, 0);
        memset(o, 0, 16); memcpy(o, &s[1], 8);
        return done220(io, 0, 16);
    case 34:                                                                 /* FileNetworkOpenInformation */
        if (len < 56) return done220(io, S_LENGTH220, 0);
        if ((st = basic220(q, h, b, s)) < 0) return done220(io, st, 0);
        memset(o, 0, 56); memcpy(o, b, 32); memcpy(o + 32, s, 16); *(DWORD *)(o + 48) = *(DWORD *)&b[4];
        return done220(io, 0, 56);
    case 35:                                                                 /* FileAttributeTagInformation: no reparse points before 2000 */
        if (len < 8) return done220(io, S_LENGTH220, 0);
        if ((st = q(h, &x, b, 40, 4)) < 0) return done220(io, st, 0);
        ((DWORD *)o)[0] = *(DWORD *)&b[4]; ((DWORD *)o)[1] = 0;
        return done220(io, 0, 8);
    case 43:                                                                 /* FileIoPriorityHintInformation: every request has the normal one */
        if (len < 4) return done220(io, S_LENGTH220, 0);
        *(DWORD *)o = 2;
        return done220(io, 0, 4);
    case 51: {                                                               /* FileIsRemoteDeviceInformation */
        typedef LONG (WINAPI *PQV)(HANDLE, IOSB220 *, PVOID, ULONG, int); PQV v = (PQV)rexl_proc("NTDLL.DLL", "NtQueryVolumeInformationFile"); DWORD d[2];
        if (len < 1) return done220(io, S_LENGTH220, 0);
        if (!v) break;
        if ((st = v(h, &x, d, 8, 4)) < 0) return done220(io, st, 0);         /* FileFsDeviceInformation */
        o[0] = (BYTE)((d[1] & 0x10) != 0);                                   /* FILE_REMOTE_DEVICE */
        return done220(io, 0, 1);
    }
    case 54:                                                                 /* FileStandardLinkInformation */
        if (len < 12) return done220(io, S_LENGTH220, 0);
        if ((st = q(h, &x, s, 24, 5)) < 0) return done220(io, st, 0);
        ((DWORD *)o)[0] = ((DWORD *)o)[1] = *(DWORD *)&s[2]; *(DWORD *)(o + 8) = 0; o[8] = ((BYTE *)&s[2])[4]; o[9] = ((BYTE *)&s[2])[5];
        return done220(io, 0, 12);
    case 59: case 68: {                                                      /* FileIdInformation: the volume's number, the file's; FileStatInformation */
        LARGE_INTEGER id; DWORD v[8], acc = 0;
        if (len < (cls == 59 ? 24UL : 72UL)) return done220(io, S_LENGTH220, 0);
        if ((st = q(h, &x, &id, 8, 6)) < 0) return done220(io, st, 0);
        if (cls == 59) {
            typedef LONG (WINAPI *PQV)(HANDLE, IOSB220 *, PVOID, ULONG, int); PQV vf = (PQV)rexl_proc("NTDLL.DLL", "NtQueryVolumeInformationFile");
            memset(v, 0, sizeof v);
            if (!vf || ((st = vf(h, &x, v, sizeof v, 1)) < 0 && st != S_OVER220)) return done220(io, S_CLASS220, 0);      /* FileFsVolumeInformation */
            memset(o, 0, 24); *(DWORD *)o = v[2]; memcpy(o + 8, &id, 8);
            return done220(io, 0, 24);
        }
        if ((st = basic220(q, h, b, s)) < 0) return done220(io, st, 0);
        if (q(h, &x, &acc, 4, 8) < 0) acc = 0;                               /* FileAccessInformation */
        memset(o, 0, 72); memcpy(o, &id, 8); memcpy(o + 8, b, 32); memcpy(o + 40, s, 16);
        *(DWORD *)(o + 56) = *(DWORD *)&b[4]; *(DWORD *)(o + 64) = *(DWORD *)&s[2]; *(DWORD *)(o + 68) = acc;
        return done220(io, 0, 72);
    }
    }
    return done220(io, S_CLASS220, 0);
}
