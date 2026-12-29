/*
 * rexroom.h - REXLDR: a preparation comes to its end, or leaves everything as it was
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2.
 *
 * A preparation writes the runtime beside a program, then puts the prepared
 * program in the original's place.  On a full drive the runtime was missing
 * and the program was changed all the same: "The dynamic link library
 * REXSHIM.DLL could not be found" (a tester's Windows NT 3.51, Google's
 * set-up).  Now every file is written only if the drive has the room for it.
 * After the first one that does not fit nothing more is written, only counted;
 * at the end what this run has written is deleted, what it has put in place
 * gets its original back, and the user hears how much room is missing.
 */
#ifndef REXROOM_H
#define REXROOM_H

typedef struct rm_ent { struct rm_ent *next; DWORD kb; int kind; char f[MAX_PATH], b[MAX_PATH]; } rm_ent;
#define RM_NEW 0                        /* f: written by this run, it was not there before */
#define RM_PUT 1                        /* f: prepared and in place, b: its original */
#define RM_WANT 2                       /* f: did not fit */
static rm_ent *g_rm; static int g_full, g_nofit;

static void rm_add(int kind, const char *f, const char *b, DWORD kb)
{
    rm_ent *e;
    for (e = g_rm; e; e = e->next) if (e->kind == kind && !rex_stricmp(e->f, f)) return;
    e = (rm_ent *)calloc(1, sizeof *e); if (!e) return;
    e->kind = kind; e->kb = kb; rex_strlcpy(e->f, f, MAX_PATH); if (b) rex_strlcpy(e->b, b, MAX_PATH);
    e->next = g_rm; g_rm = e;
}
static DWORD rm_kb(const char *f)                             /* a file's size; 0: none */
{
    WIN32_FIND_DATAA d; HANDLE h = FindFirstFileA(f, &d); if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h); return d.nFileSizeHigh ? 0x3FFFFFUL : d.nFileSizeLow / 1024 + 1;
}
static DWORD rm_free(const char *f)                           /* KB free on its drive; the largest number when that is not known */
{
    char r[4]; DWORD a, b, c, e; double k;
    if (!f[0] || f[1] != ':') return 0xFFFFFFFFUL;
    r[0] = f[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
    if (!GetDiskFreeSpaceA(r, &a, &b, &c, &e)) return 0xFFFFFFFFUL;
    k = (double)a * b * c / 1024.0; return k > 4000000000.0 ? 0xFFFFFFFFUL : (DWORD)k;
}
#define RM_SPARE 256                    /* KB that stay free */
static int rm_fits(const char *to, DWORD kb)                  /* (a file that is there gives its own room back) */
{
    DWORD f = rm_free(to), was; if (f == 0xFFFFFFFFUL) return 1;
    was = rm_kb(to); return kb + RM_SPARE <= f + was;
}
static int rm_there(const char *f) { return GetFileAttributesA(f) != 0xFFFFFFFFUL; }
static int rm_noroom(DWORD e) { return e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL; }
/* it does not fit.  An older one that is there still serves: nothing of the preparation is missing then */
static void rm_want(const char *to, DWORD kb, int was)
{
    ldr_trace(was ? "REXLDR: no room to renew" : "REXLDR: no room for", to, kb, rm_free(to));
    if (was) return;
    g_full = 1; rm_add(RM_WANT, to, NULL, kb);
}
/* the whole of the run is taken back; returns how many KB it needs on the drive that is full, *drive */
static DWORD rm_back(char *drive)
{
    rm_ent *e, *n; DWORD need = 0;
    g_full = 0; *drive = 0;
    for (e = g_rm; e; e = e->next) if (e->kind == RM_WANT) *drive = e->f[0];         /* (the first that did not fit: the list has the newest in front) */
    for (e = g_rm; e; e = e->next) if (e->kind != RM_PUT && (e->f[0] | 32) == (*drive | 32)) need += e->kb;
    for (e = g_rm; e; e = n) {                                /* (the newest first) */
        n = e->next;
        if (e->kind == RM_PUT && rm_there(e->b)) {
            char m[MAX_PATH];
            SetFileAttributesA(e->f, FILE_ATTRIBUTE_NORMAL);
            if (DeleteFileA(e->f) || !rm_there(e->f)) {
                if (MoveFileA(e->b, e->f)) { rexl_mark83(e->b, "TR", m, MAX_PATH); if (m[0]) DeleteFileA(m); ldr_trace("REXLDR: no room - the original is back", e->f, 0, 0); }
                else ldr_trace("REXLDR: no room - the original could not be put back", e->f, GetLastError(), 0);
            } else ldr_trace("REXLDR: no room - in use, stays prepared", e->f, GetLastError(), 0);
        } else if (e->kind == RM_NEW && rm_there(e->f)) {
            SetFileAttributesA(e->f, FILE_ATTRIBUTE_NORMAL);
            ldr_trace(DeleteFileA(e->f) ? "REXLDR: no room - deleted again" : "REXLDR: no room - could not be deleted", e->f, e->kb, 0);
        }
        free(e);
    }
    g_rm = NULL;
    return need;
}

static BOOL copy_file(const char *from, const char *to, BOOL keep)
{
    int was = rm_there(to); DWORD kb = rm_kb(from), e; BOOL r;
    if (was && keep) { SetLastError(ERROR_FILE_EXISTS); return FALSE; }
    if (!kb) return CopyFileA(from, to, keep);                /* (not there: the system's own error) */
    if (g_full || !rm_fits(to, kb)) { rm_want(to, kb, was); SetLastError(ERROR_DISK_FULL); return FALSE; }
    r = CopyFileA(from, to, keep);
    if (r) { if (!was) rm_add(RM_NEW, to, NULL, kb); to_disk(to); return r; }
    e = GetLastError();
    if (rm_noroom(e)) { if (!was) DeleteFileA(to); rm_want(to, kb, was); }
    SetLastError(e);
    return FALSE;
}
#define CopyFileA copy_file
#endif
