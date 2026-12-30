/*
 * shimapi62.c - RetroExtender shim, batch 62: programs started with an
 *               attribute list (STARTUPINFOEX)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * exports: InitializeProcThreadAttributeList UpdateProcThreadAttribute
 *          DeleteProcThreadAttributeList CreateProcessAsUserW
 *          RexAttrBefore RexAttrAfter (REXCORE's CreateProcessA/W)
 *
 * 41 programs of the corpus use the list.  What it asks for used to be left
 * out in silence; the one that matters most is the handle list: a build tool
 * or a script host starts several children at once, each with pipes of its
 * own, and names the handles each child may have.  With plain inheritance a
 * child also gets the writing ends of the other pipes, and whoever reads
 * them waits for an end that does not come before the last child is gone.
 *
 * The systems before Vista hand every inheritable handle down.  So the child
 * is created suspended, the handles it must not have are closed in it
 * (DuplicateHandle with DUPLICATE_CLOSE_SOURCE: a child has them under the
 * values of its parent), and then it may run.  This process's own handles
 * are left alone; other threads may be waiting on them.
 *
 *   PARENT_PROCESS     handles come from that process (put under the same
 *                      values), and REX's own list of parents names it.  The
 *                      token stays this process's: another user's fails.
 *   JOB_LIST           the child is in the jobs before it runs
 *   GROUP_AFFINITY, IDEAL_PROCESSOR    set on its first thread
 *   MACHINE_TYPE       what the system can run, or an error
 *   MITIGATION_POLICY, CHILD_PROCESS_POLICY ...   hardening these systems do
 *                      not have: taken, as Windows 7 takes them for a
 *                      program it cannot help with it
 *   PSEUDOCONSOLE      the program is started in it (shimapi369.c)
 *   SECURITY_CAPABILITIES (AppContainer), PROTECTION_LEVEL
 *                      ERROR_NOT_SUPPORTED, what a system without them says
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "attrlist.h"

BOOL WINAPI rex_GetHandleInformation(HANDLE h, LPDWORD f); DWORD WINAPI rex_GetProcessId(HANDLE h);
BOOL WINAPI rex_AssignProcessToJobObject(HANDLE job, HANDLE proc); DWORD WINAPI rex_SetThreadIdealProcessor(HANDLE t, DWORD n);
DWORD_PTR WINAPI rex_SetThreadAffinityMask(HANDLE h, DWORD_PTR m);
LONG WINAPI rex_NtQuerySystemInformation(int cls, PVOID buf, ULONG len, PULONG ret);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define EXT62 0x00080000UL                                      /* EXTENDED_STARTUPINFO_PRESENT */
static int nt62(void) { return !(GetVersion() & 0x80000000UL); }
static int old62(void) { return !nt62() || LOBYTE(LOWORD(GetVersion())) < 6; }

/* ---- the list ------------------------------------------------------------ */
typedef BOOL (WINAPI *INIT62)(void *, DWORD, DWORD, PSIZE_T);
typedef BOOL (WINAPI *UPD62)(void *, DWORD, DWORD_PTR, PVOID, SIZE_T, PVOID, PSIZE_T);
typedef void (WINAPI *DEL62)(void *);
#define SYS62(T, n) T f = old62() ? (T)NULL : (T)rexl_proc("KERNEL32.DLL", n)

REXAPI BOOL WINAPI rex_InitializeProcThreadAttributeList(void *list, DWORD count, DWORD flags, PSIZE_T size)
{
    SIZE_T need = RXAL_HEAD + count * sizeof(RXAL_ITEM), has; RXAL *l = (RXAL *)list; SYS62(INIT62, "InitializeProcThreadAttributeList");
    if (f) return f(list, count, flags, size);
    if (!size || flags || count > 27) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }          /* (as many as there are attributes) */
    has = *size; *size = need;
    if (!l || has < need) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    l->mask = l->count = 0; l->size = count; l->unk = 0;
    return TRUE;
}
/* is an attribute of this number and size known? */
static DWORD check62(DWORD_PTR attr, SIZE_T n)
{
    int ok;
    switch (attr) {
    case 0x00020016UL:                                                          /* PSEUDOCONSOLE: the value is the console itself (shimapi369.c) */
    case 0x00020000UL: ok = n == sizeof(HANDLE); break;                         /* PARENT_PROCESS */
    case 0x00020002UL:                                                          /* HANDLE_LIST */
    case 0x0002000DUL: ok = n && n % sizeof(HANDLE) == 0; break;                /* JOB_LIST */
    case 0x00030003UL: ok = n == sizeof(DWORD_PTR) + 4 * sizeof(WORD); break;   /* GROUP_AFFINITY */
    case 0x00020004UL:                                                          /* PREFERRED_NODE */
    case 0x00020019UL: ok = n == sizeof(WORD); break;                           /* MACHINE_TYPE */
    case 0x00030005UL: ok = n == 4; break;                                      /* IDEAL_PROCESSOR: PROCESSOR_NUMBER */
    case 0x00020007UL: ok = n == 4 || n == 8 || n == 16 || n == 24; break;      /* MITIGATION_POLICY */
    case 0x00020018UL: ok = n == 8 || n == 16; break;                           /* MITIGATION_AUDIT_POLICY */
    case 0x0002000EUL: ok = n == 4 || n == 8; break;                            /* CHILD_PROCESS_POLICY */
    case 0x0002000FUL:                                                          /* ALL_APPLICATION_PACKAGES_POLICY */
    case 0x00020012UL:                                                          /* DESKTOP_APP_POLICY */
    case 0x0002001AUL:                                                          /* COMPONENT_FILTER */
    case 0x00060001UL: ok = n == 4; break;                                      /* EXTENDED_FLAGS */
    default: return ERROR_NOT_SUPPORTED;
    }
    return ok ? 0 : ERROR_BAD_LENGTH;
}
REXAPI BOOL WINAPI rex_UpdateProcThreadAttribute(void *list, DWORD flags, DWORD_PTR attr, PVOID value, SIZE_T size, PVOID prev, PSIZE_T retsz)
{
    RXAL *l = (RXAL *)list; DWORD e, bit = 1UL << (attr & 31); SYS62(UPD62, "UpdateProcThreadAttribute");
    if (f) return f(list, flags, attr, value, size, prev, retsz);
    if (!l || flags) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (l->count >= l->size) { SetLastError(ERROR_GEN_FAILURE); return FALSE; }
    if ((e = check62(attr, size)) != 0) { rexsh_trace("UpdateProcThreadAttribute refused", NULL, (DWORD)attr, e); SetLastError(e); return FALSE; }
    if (l->mask & bit) { SetLastError(698L /* ERROR_OBJECT_NAME_EXISTS */); return FALSE; }
    l->mask |= bit;
    l->a[l->count].attr = attr; l->a[l->count].size = size; l->a[l->count].value = value;
    l->count++;
    return TRUE;
}
REXAPI void WINAPI rex_DeleteProcThreadAttributeList(void *list)
{
    SYS62(DEL62, "DeleteProcThreadAttributeList");
    if (f) f(list);
}

/* ---- handles that processes hand down ------------------------------------ */
typedef struct { HANDLE *h; DWORD n, cap; } HS62;
static int add62(HS62 *s, HANDLE h)
{
    if (s->n == s->cap) {
        DWORD c = s->cap ? s->cap * 2 : 32; HANDLE *p = (HANDLE *)HeapAlloc(GetProcessHeap(), 0, c * sizeof(HANDLE));
        if (!p) return 0;
        if (s->h) { memcpy(p, s->h, s->n * sizeof(HANDLE)); HeapFree(GetProcessHeap(), 0, s->h); }
        s->h = p; s->cap = c;
    }
    s->h[s->n++] = h;
    return 1;
}
static void drop62(HS62 *s) { if (s->h) HeapFree(GetProcessHeap(), 0, s->h); s->h = NULL; s->n = s->cap = 0; }
static int in62(const HANDLE *h, DWORD n, HANDLE x) { DWORD i; for (i = 0; i < n; i++) if (h[i] == x) return 1; return 0; }
typedef struct { ULONG pid; BYTE type, attr; WORD h; PVOID obj; ULONG access; } SH62;              /* SystemHandleInformation */
/* the inheritable handles of a process, but for the ones in keep: 0 = cannot be told */
static int heirs62(DWORD pid, const HANDLE *keep, DWORD nkeep, HS62 *out)
{
    ULONG size = 0x10000UL, got, i, n; BYTE *b; LONG st; SH62 *e;
    if (!nt62()) {                                               /* Windows 9x: this process's own, one after the other */
        DWORD fl, miss = 0; ULONG_PTR v;
        for (v = 4; v < 0x10000UL && miss < 1024; v += 4) {
            if (!rex_GetHandleInformation((HANDLE)v, &fl)) { miss++; continue; }
            miss = 0;
            if ((fl & HANDLE_FLAG_INHERIT) && !in62(keep, nkeep, (HANDLE)v)) add62(out, (HANDLE)v);
        }
        return 1;
    }
    for (;;) {
        if (!(b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, size))) return 0;
        got = 0; st = rex_NtQuerySystemInformation(16, b, size, &got);
        if (st >= 0) break;
        HeapFree(GetProcessHeap(), 0, b);
        if ((ULONG)st != 0xC0000004UL || size >= 0x4000000UL) return 0;
        size = got > size ? got + 0x4000UL : size * 2;
    }
    n = *(ULONG *)b; e = (SH62 *)(b + sizeof(ULONG_PTR));
    for (i = 0; i < n; i++)
        if (e[i].pid == pid && (e[i].attr & 2 /* OBJ_INHERIT */) && !in62(keep, nkeep, (HANDLE)(ULONG_PTR)e[i].h)) add62(out, (HANDLE)(ULONG_PTR)e[i].h);
    HeapFree(GetProcessHeap(), 0, b);
    return 1;
}
static void shut62(HANDLE proc, HANDLE h)                       /* close a handle in another process */
{
    HANDLE x = NULL;
    if (DuplicateHandle(proc, h, GetCurrentProcess(), &x, 0, FALSE, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE) && x) CloseHandle(x);
}

/* What a child knows by its number.  Its parameters carry the handle of the
 * parent's current directory (the systems before Vista hand it down, marked
 * with 3 in its low bits) and the standard handles.  Closed in the child, such
 * a value is free again and goes to the next object: NTDLL's first section had
 * its semaphore there, NTDLL took it for the directory, saw that it is none and
 * closed it, and the next DLL sat where the semaphore had been - Chrome's child
 * processes ended with an error the first time two threads had to wait
 * (measured on NT 3.1, src/test/semtst.c).  So the parameters forget what is
 * closed; without the handle NTDLL opens the directory by its name.
 * all: nothing was handed down, but other handles come under their old values. */
static void forget62(HANDLE proc, HS62 *shut, int all)
{
    typedef LONG (WINAPI *P)(HANDLE, int, PVOID, ULONG, PULONG); P q;
#ifdef _WIN64
    enum { PARM62 = 0x20, IN62 = 0x20, OUT62 = 0x28, ERR62 = 0x30, DIR62 = 0x48, LEN62 = 0x50 };
#else
    enum { PARM62 = 0x10, IN62 = 0x18, OUT62 = 0x1C, ERR62 = 0x20, DIR62 = 0x2C, LEN62 = 0x30 };
#endif
    static const BYTE at[4] = { DIR62, IN62, OUT62, ERR62 };
    ULONG_PTR b[6], none = 0; BYTE *pp = NULL, v[LEN62]; SIZE_T n; ULONG got; DWORD i, k; HANDLE h;
    if (!nt62() || !(shut->n || all)) return;
    q = (P)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess");
    if (q && q(proc, 0 /* ProcessBasicInformation */, b, sizeof b, &got) >= 0 && b[1]
        && ReadProcessMemory(proc, (BYTE *)b[1] + PARM62, &pp, sizeof pp, &n) && pp && ReadProcessMemory(proc, pp, v, sizeof v, &n)
        && ((DWORD *)v)[1] >= LEN62 && ((DWORD *)v)[1] <= ((DWORD *)v)[0]) {              /* (the head: room, length) */
        for (i = 0; i < 4; i++) {
            h = *(HANDLE *)(v + at[i]);
            if (!h || (i && ((ULONG_PTR)h & 3) == 3)) continue;                         /* a console's stays */
            if (!i) h = (HANDLE)((ULONG_PTR)h & ~(ULONG_PTR)3);
            if (!(in62(shut->h, shut->n, h) || (all && !i)) || WriteProcessMemory(proc, pp + at[i], &none, sizeof none, &n)) continue;
            for (k = 0; k < shut->n; k++) if (shut->h[k] == h) shut->h[k] = NULL;       /* cannot be taken out: then it stays open */
        }
        return;
    }
    rexsh_trace("CreateProcess: the child's parameters cannot be read", NULL, (DWORD)(ULONG_PTR)pp, GetLastError());
}

/* ---- before and after CreateProcess --------------------------------------- */
typedef struct { ULONG_PTR mask; WORD group, res[3]; } GA62;
typedef struct {
    HANDLE parent; DWORD ppid;                                  /* another parent, with the rights to copy its handles */
    HS62 shut, give, jobs;                                      /* to be closed in the child, to be put there, its jobs */
    int aff, ideal; GA62 ga; BYTE ip[4];
} ST62;
static void end62(ST62 *s)
{
    if (!s) return;
    if (s->parent) CloseHandle(s->parent);
    drop62(&s->shut); drop62(&s->give); drop62(&s->jobs);
    HeapFree(GetProcessHeap(), 0, s);
}
static int own62(HANDLE h) { return h == GetCurrentProcess(); }
/* What the list of a STARTUPINFOEX asks for.  FALSE: CreateProcess fails with
 * the error set.  *state is NULL where nothing is to be done; otherwise the
 * child is created suspended, with *inh, and RexAttrAfter follows. */
REXAPI BOOL WINAPI rex_RexAttrBefore(const void *si, BOOL *inh, void **state)
{
    const STARTUPINFOA *s = (const STARTUPINFOA *)si; const RXAL *l; ST62 *t; DWORD i, k, e = 0, fl; const HANDLE *keep = NULL; DWORD nkeep = 0;
    *state = NULL;
    if (!s || s->cb < sizeof(STARTUPINFOA) + sizeof(PVOID)) return TRUE;
    l = *(const RXAL * const *)((const BYTE *)si + sizeof(STARTUPINFOA));
    if (!l || !l->count) return TRUE;
    if (!(t = (ST62 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t))) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    for (i = 0; !e && i < l->count && i < l->size; i++) {
        const RXAL_ITEM *a = &l->a[i];
        if (!a->value) continue;
        switch (a->attr) {
        case 0x00020000UL: {
            HANDLE p = *(HANDLE *)a->value, d = NULL;
            if (own62(p)) break;
            if (!DuplicateHandle(GetCurrentProcess(), p, GetCurrentProcess(), &d, PROCESS_DUP_HANDLE | PROCESS_QUERY_INFORMATION, FALSE, 0)) {
                DWORD pid; HANDLE z = NULL;
                /* a handle that may only create children: the process is opened anew by its number */
                if (!DuplicateHandle(GetCurrentProcess(), p, GetCurrentProcess(), &z, 0, FALSE, DUPLICATE_SAME_ACCESS)) { e = ERROR_INVALID_HANDLE; break; }
                pid = rex_GetProcessId(z); CloseHandle(z);
                if (pid) d = OpenProcess(PROCESS_DUP_HANDLE | PROCESS_QUERY_INFORMATION, FALSE, pid);
                if (!d) { e = ERROR_ACCESS_DENIED; break; }
            }
            t->ppid = rex_GetProcessId(d);
            if (t->ppid == GetCurrentProcessId() || !t->ppid) { CloseHandle(d); t->ppid = 0; } else t->parent = d;
            break; }
        case 0x00020002UL: keep = (const HANDLE *)a->value; nkeep = (DWORD)(a->size / sizeof(HANDLE)); break;
        case 0x0002000DUL: for (k = 0; k < a->size / sizeof(HANDLE); k++) if (!add62(&t->jobs, ((HANDLE *)a->value)[k])) e = ERROR_NOT_ENOUGH_MEMORY; break;
        case 0x00030003UL: memcpy(&t->ga, a->value, sizeof t->ga); t->aff = 1; if (t->ga.group || !t->ga.mask) e = ERROR_INVALID_PARAMETER; break;
        case 0x00030005UL: memcpy(t->ip, a->value, 4); t->ideal = 1; if (t->ip[0] || t->ip[1]) e = ERROR_INVALID_PARAMETER; break;
        case 0x00020019UL: {
            WORD m = *(WORD *)a->value;
            if (m != 0x014C && !(sizeof(void *) == 8 && m == 0x8664)) e = ERROR_NOT_SUPPORTED;
            break; }
        default: break;                                         /* (see the head of this file) */
        }
    }
    if (!e && keep && !t->parent)                               /* every handle of the list must be there, and inheritable */
        for (i = 0; i < nkeep; i++) {
            if (((ULONG_PTR)keep[i] & 3) == 3) continue;        /* a console's: not one of the kernel's, handed down by itself */
            if (!rex_GetHandleInformation(keep[i], &fl)) { if (GetLastError() == ERROR_INVALID_HANDLE) e = ERROR_INVALID_PARAMETER; }
            else if (!(fl & HANDLE_FLAG_INHERIT)) e = ERROR_INVALID_PARAMETER;
        }
    if (!e && *inh && t->parent) {
        HS62 all; memset(&all, 0, sizeof all);
        if (heirs62(t->ppid, NULL, 0, &all)) for (i = 0; i < all.n; i++) if (!keep || in62(keep, nkeep, all.h[i])) add62(&t->give, all.h[i]);
        drop62(&all); *inh = FALSE;
    } else if (!e && *inh && keep) heirs62(GetCurrentProcessId(), keep, nkeep, &t->shut);
    if (e) { rexsh_trace("CreateProcess: the attribute list", NULL, l->mask, e); end62(t); SetLastError(e); return FALSE; }
    if (!t->shut.n && !t->jobs.n && !t->parent && !t->aff && !t->ideal) { end62(t); return TRUE; }
    *state = t;
    return TRUE;
}
/* The parent's handles in the child, under the values they have there.  Which
 * value a new handle gets is the system's business (NT 3.1's tables fill up
 * from the top of each piece), so handles are made until every wanted value has
 * come; what then sits there is taken out and the right one put in, which gets
 * the value just freed.  The others are closed at the end. */
static void give62(ST62 *t, HANDLE child)
{
    HS62 more; DWORD i, k, left = t->give.n; HANDLE top = NULL, x, y; memset(&more, 0, sizeof more);
    for (i = 0; i < t->give.n; i++) if (t->give.h[i] > top) top = t->give.h[i];
    for (k = 0; left && k < 8192; k++) {
        x = y = NULL;
        if (!DuplicateHandle(t->parent, t->give.h[0], child, &x, 0, TRUE, DUPLICATE_SAME_ACCESS)) break;
        if (in62(t->give.h, t->give.n, x)) {
            shut62(child, x);
            if (DuplicateHandle(t->parent, x, child, &y, 0, TRUE, DUPLICATE_SAME_ACCESS)) { if (y == x) left--; else if (!add62(&more, y)) break; }
        } else if (!add62(&more, x)) break;
        if ((ULONG_PTR)x > (ULONG_PTR)top + 0x1000) break;      /* the table has grown past it: the value is taken */
    }
    for (i = 0; i < more.n; i++) shut62(child, more.h[i]);
    if (left) rexsh_trace("CreateProcess: handles of the other parent whose values are taken", NULL, left, t->give.n);
    drop62(&more);
}
/* After CreateProcess (ok: its result).  *ppid gets another parent's number. */
REXAPI BOOL WINAPI rex_RexAttrAfter(void *state, BOOL ok, LPPROCESS_INFORMATION pi, DWORD flags, DWORD *ppid)
{
    ST62 *t = (ST62 *)state; DWORD i, e = GetLastError();
    if (ppid) *ppid = 0;
    if (!t) return ok;
    if (ok && pi && pi->hProcess) {
        forget62(pi->hProcess, &t->shut, t->parent != NULL);
        for (i = 0; i < t->shut.n; i++) if (t->shut.h[i]) shut62(pi->hProcess, t->shut.h[i]);
        if (t->parent) { give62(t, pi->hProcess); if (ppid) *ppid = t->ppid; }
        if (t->aff && !rex_SetThreadAffinityMask(pi->hThread, t->ga.mask)) { ok = FALSE; e = ERROR_INVALID_PARAMETER; }
        if (t->ideal) rex_SetThreadIdealProcessor(pi->hThread, t->ip[2]);
        for (i = 0; ok && i < t->jobs.n; i++) if (!rex_AssignProcessToJobObject(t->jobs.h[i], pi->hProcess)) { ok = FALSE; e = GetLastError(); }
        if (!ok) { TerminateProcess(pi->hProcess, e); CloseHandle(pi->hThread); CloseHandle(pi->hProcess); memset(pi, 0, sizeof *pi); }
        else if (!(flags & CREATE_SUSPENDED)) ResumeThread(pi->hThread);
    }
    end62(t);
    SetLastError(e);
    return ok;
}

/* ---- CreateProcessAsUserW -------------------------------------------------- */
void *WINAPI rex_RexLineBefore(LPCWSTR cmd); void WINAPI rex_RexLineAfter(void *st, BOOL ok, HANDLE child);
HANDLE rexsh_low_use(HANDLE t, HANDLE *mine); void rexsh_low_done(HANDLE mine);       /* shimapi463.c */
typedef BOOL (WINAPI *CPU62)(HANDLE, LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
typedef BOOL (WINAPI *CPW62)(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
REXAPI BOOL WINAPI rex_CreateProcessAsUserW(HANDLE tok, LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh,
                                           DWORD fl, LPVOID env, LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    CPU62 u = NULL; CPW62 w = NULL; HMODULE c; STARTUPINFOW plain; void *st = NULL; DWORD how = fl; BOOL ok;
    if (tok && nt62()) u = (CPU62)rexl_proc("ADVAPI32.DLL", "CreateProcessAsUserW");      /* another user's: the system's own (NT 3.51 and later) */
    if (!u) {   /* no token, or none the system could use: as the program's own child -
                 * through REXCORE's CreateProcess, which prepares the program and
                 * knows RetroExtender's stand-ins for system tools.  ReactOS's
                 * msi.dll starts "<system>\\msiexec.exe -Embedding" with this function
                 * and no token, and waits for it without looking at the result
                 * (measured on NT 3.1: Office 2007's installation stood still) */
        c = GetModuleHandleA("REXCORE.DLL"); w = c ? (CPW62)GetProcAddress(c, "CreateProcessW") : NULL;
        if (w) return w(app, cmd, pa, ta, inh, fl, env, dir, si, pi);                     /* (the list is its business) */
        w = nt62() ? (CPW62)rexl_proc("KERNEL32.DLL", "CreateProcessW") : (CPW62)rexl_proc("REXUNI.DLL", "CreateProcessW");
        if (!w) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    }
    if ((fl & EXT62) && old62() && si) {
        if (!rex_RexAttrBefore(si, &inh, &st)) return FALSE;
        memcpy(&plain, si, sizeof plain); plain.cb = sizeof plain; si = &plain;
        how = (fl & ~EXT62) | (st ? CREATE_SUSPENDED : 0);
    }
    if (u) { void *ln; HANDLE mine, use = rexsh_low_use(tok, &mine); if (!use && mine) return st ? rex_RexAttrAfter(st, FALSE, pi, fl, NULL) : FALSE; ln = rex_RexLineBefore(cmd); ok = u(use, app, cmd, pa, ta, inh, how, env, dir, si, pi); rexsh_low_done(mine); if (ln) rex_RexLineAfter(ln, ok && pi, pi ? pi->hProcess : NULL); }        /* shimapi461.c */
    else ok = w(app, cmd, pa, ta, inh, how, env, dir, si, pi);
    return st ? rex_RexAttrAfter(st, ok, pi, fl, NULL) : ok;
}
