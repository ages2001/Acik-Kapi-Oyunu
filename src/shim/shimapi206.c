/*
 * shimapi206.c - RetroExtender shim, batch 206: the native file and registry
 * functions as programs of Windows 7 and later call them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Rust's standard library, Go and the MSYS2 / Cygwin programs open files through
 * NTDLL.DLL.  What an older system does otherwise:
 *
 *   names      "\??\C:\x" is Windows NT 4.0's; Windows NT 3.x has "\DosDevices\"
 *              only (its NTDLL and KERNEL32 use nothing else), "\GLOBAL??\" is
 *              XP's.  Long names on FAT drives of NT 3.1: as everywhere in REX.
 *   options    FILE_OPEN_REPARSE_POINT, FILE_OPEN_NO_RECALL and later bits are
 *              refused by a file system that does not know them (0xC000000D);
 *              without reparse points they say nothing and are left out.
 *   pipes      a pipe without a name (opened relative to "\??\PIPE\", its other
 *              end relative to the first) came with Windows 7: every program
 *              Rust's std::process::Command starts with a pipe wants one.  It
 *              gets a name of its own here.
 *
 *   ntdll      NtCreateFile NtOpenFile NtCreateNamedPipeFile NtDeleteFile
 *              NtQueryAttributesFile NtQueryFullAttributesFile NtOpenKeyEx
 *              NtOpenProcessTokenEx NtOpenThreadTokenEx NtPowerInformation
 *              NtQueryTimerResolution NtSetTimerResolution
 *              RtlDosPathNameToNtPathName_U_WithStatus RtlDowncaseUnicodeString
 *              RtlFormatCurrentUserKeyPath
 *              RtlGetNtVersionNumbers RtlVerifyVersionInfo RtlGetCurrentPeb
 *              RtlNtStatusToDosErrorNoTeb RtlGetDeviceFamilyInfoEnum
 *              RtlIsMultiSessionSku RtlTryEnterCriticalSection
 *              RtlInitializeConditionVariable RtlWake(All)ConditionVariable
 *              RtlSleepConditionVariableCS RtlSleepConditionVariableSRW
 *              RtlAddAccessAllowedAceEx RtlAddAccessDeniedAceEx
 *   Windows 95 / 98 (their NTDLL has forty functions): NtClose NtReadFile
 *              NtDuplicateObject NtQueryValueKey NtSetValueKey NtQueryKey
 *              NtQuerySystemTime NtDelayExecution, and the file functions above
 *              on top of KERNEL32
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

typedef struct { USHORT n, max; WCHAR *s; } US206;                                   /* UNICODE_STRING */
typedef struct { ULONG len; HANDLE root; US206 *name; ULONG attr; PVOID sd, sqos; } OA206;   /* OBJECT_ATTRIBUTES */
typedef struct { LONG Status; ULONG_PTR Information; } IOSB206;

#define S_OK206        ((LONG)0)
#define S_NOTIMPL206   ((LONG)0xC0000002UL)
#define S_CLASS206     ((LONG)0xC0000003UL)
#define S_LENGTH206    ((LONG)0xC0000004UL)
#define S_HANDLE206    ((LONG)0xC0000008UL)
#define S_PARAM206     ((LONG)0xC000000DUL)
#define S_NOFILE206    ((LONG)0xC000000FUL)
#define S_NOMEM206     ((LONG)0xC0000017UL)
#define S_DENIED206    ((LONG)0xC0000022UL)
#define S_SMALL206     ((LONG)0xC0000023UL)
#define S_BADNAME206   ((LONG)0xC0000033UL)
#define S_NONAME206    ((LONG)0xC0000034UL)
#define S_EXISTS206    ((LONG)0xC0000035UL)
#define S_NOPATH206    ((LONG)0xC000003AUL)
#define S_SHARE206     ((LONG)0xC0000043UL)
#define S_NOTSUPP206   ((LONG)0xC00000BBUL)
#define S_OVERFLOW206  ((LONG)0x80000005UL)

const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);            /* shimapi90.c */
DWORD WINAPI rex_GetFinalPathNameByHandleW(HANDLE h, LPWSTR buf, DWORD cch, DWORD flags);    /* shimapi32.c */
ULONG WINAPI rex_RtlNtStatusToDosError(LONG st);
LONG WINAPI rex_RtlGetVersion(OSVERSIONINFOW *vi);                                   /* shimapi10.c */
BOOL WINAPI rex_VerifyVersionInfoW(OSVERSIONINFOW *want, DWORD type, ULONGLONG mask);
LONG WINAPI rex_CallNtPowerInformation(int level, PVOID in, ULONG inlen, PVOID out, ULONG outlen);   /* shimapi35.c */
BOOL WINAPI rex_SleepConditionVariableCS(PVOID cv, CRITICAL_SECTION *cs, DWORD ms);  /* shimapi2.c */
BOOL WINAPI rex_SleepConditionVariableSRW(PVOID cv, PVOID srw, DWORD ms, ULONG fl);
void WINAPI rex_WakeConditionVariable(PVOID cv);
void WINAPI rex_WakeAllConditionVariable(PVOID cv);
BOOL WINAPI rex_TryEnterCriticalSection(CRITICAL_SECTION *cs);

static int os206(void)                                                               /* 0x30A NT 3.1, 0x332 3.51, 0x400, 0x500, 0x501; 0 Windows 9x */
{
    DWORD v = GetVersion();
    return v & 0x80000000UL ? 0 : LOBYTE(LOWORD(v)) << 8 | HIBYTE(LOWORD(v));
}
static FARPROC nt206(const char *fn) { return os206() ? rexl_proc("NTDLL.DLL", fn) : NULL; }
static LONG st206(DWORD e)                                                           /* error -> status, for Windows 9x */
{
    static const struct { DWORD e; LONG st; } T[] = {
        { ERROR_FILE_NOT_FOUND, S_NONAME206 }, { ERROR_PATH_NOT_FOUND, S_NOPATH206 }, { ERROR_ACCESS_DENIED, S_DENIED206 },
        { ERROR_INVALID_HANDLE, S_HANDLE206 }, { ERROR_NOT_ENOUGH_MEMORY, S_NOMEM206 }, { ERROR_SHARING_VIOLATION, S_SHARE206 },
        { ERROR_LOCK_VIOLATION, (LONG)0xC0000054UL }, { ERROR_HANDLE_EOF, (LONG)0xC0000011UL }, { ERROR_BROKEN_PIPE, (LONG)0xC000014BUL },
        { ERROR_NO_DATA, (LONG)0xC00000B1UL }, { ERROR_DISK_FULL, (LONG)0xC000007FUL }, { ERROR_FILE_EXISTS, S_EXISTS206 },
        { ERROR_ALREADY_EXISTS, S_EXISTS206 }, { ERROR_INVALID_NAME, S_BADNAME206 }, { ERROR_BAD_PATHNAME, S_BADNAME206 },
        { ERROR_INVALID_PARAMETER, S_PARAM206 }, { ERROR_NOT_READY, (LONG)0xC00000A3UL }, { ERROR_WRITE_PROTECT, (LONG)0xC00000A2UL },
        { ERROR_NOT_SUPPORTED, S_NOTSUPP206 }, { ERROR_CALL_NOT_IMPLEMENTED, S_NOTIMPL206 }, { ERROR_MORE_DATA, S_OVERFLOW206 }, { 0, 0 } };
    int i;
    for (i = 0; T[i].e; i++) if (T[i].e == e) return T[i].st;
    return (LONG)0xC0000001UL;                                                       /* STATUS_UNSUCCESSFUL */
}
static int wpre206(const WCHAR *s, int n, const char *pre)                           /* does it begin so?  -> letters of pre */
{
    int i;
    for (i = 0; pre[i]; i++) {
        WCHAR c;
        if (i >= n) return 0;
        c = s[i]; if (c >= 'a' && c <= 'z') c = (WCHAR)(c - 32);
        if (c != (WCHAR)(pre[i] >= 'a' && pre[i] <= 'z' ? pre[i] - 32 : pre[i])) return 0;
    }
    return i;
}

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
/* ---- names and attributes as this system takes them --------------------------------- */
typedef struct { OA206 oa; US206 name; WCHAR *mem; } FIX206;
static const OA206 *fix206(const OA206 *in, FIX206 *x, int create)
{
    int v = os206(), n, k, a; const WCHAR *s; WCHAR *o;
    x->mem = NULL;
    if (!in || in->len < sizeof *in) return in;
    x->oa = *in;
    x->oa.attr &= v < 0x400 ? 0x1F2UL : v < 0x500 ? 0x3F2UL : 0x7F2UL;               /* (OBJ_DONT_REPARSE 0x1000, OBJ_KERNEL_HANDLE 0x200 ...) */
    if (!in->name || !in->name->s || in->root) return &x->oa;
    s = in->name->s; n = in->name->n / 2;
    k = wpre206(s, n, "\\??\\"); if (!k) k = wpre206(s, n, "\\GLOBAL??\\"); a = k; if (!k) k = wpre206(s, n, "\\DosDevices\\");
    if (!k || (v >= 0x500 && a != 10)) return &x->oa;
    o = x->mem = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (size_t)(n + 300) * sizeof(WCHAR));
    if (!o) return &x->oa;
    lstrcpyW(o, v < 0x400 ? L"\\DosDevices\\" : L"\\??\\"); a = lstrlenW(o);
    memcpy(o + a, s + k, (size_t)(n - k) * sizeof(WCHAR)); o[a + n - k] = 0;
    if (v < 0x332 && o[a] && o[a + 1] == ':' && o[a + 2] == '\\') {                   /* a long name on an 8.3 drive */
        WCHAR b[MAX_PATH + 8]; const WCHAR *r = n - k < MAX_PATH ? rexsh_lfn(o + a, b, MAX_PATH, create) : o + a;
        if (r != o + a && lstrlenW(r) < n - k + 280) memmove(o + a, r, ((size_t)lstrlenW(r) + 1) * sizeof(WCHAR));
    }
    x->name.s = o; x->name.n = (USHORT)(lstrlenW(o) * 2); x->name.max = (USHORT)(x->name.n + 2);
    x->oa.name = &x->name;
    return &x->oa;
}
static void unfix206(FIX206 *x) { if (x->mem) HeapFree(GetProcessHeap(), 0, x->mem); }
static ULONG opts206(ULONG o)
{
    int v = os206();
    if (v < 0x500) return o & 0x0000FFFFUL;                                          /* (0x200000 reparse point, 0x400000 no recall ...) */
    return o & ~0x00070000UL;                                                        /* (oplock, exclusive, session: Windows 7 / 8) */
}

/* the ends of nameless pipes: which name has the end this handle is of */
#define NPIPE206 128
static struct { HANDLE h; DWORD num; } g_np206[NPIPE206];
static LONG g_npn206;
static void npname206(DWORD num, WCHAR *w)
{
    char a[80]; int i;
    wsprintfA(a, "%s\\PIPE\\RexAnon.%08lX.%08lX", os206() < 0x400 ? "\\DosDevices" : "\\??", (unsigned long)GetCurrentProcessId(), (unsigned long)num);
    for (i = 0; (w[i] = (WCHAR)(BYTE)a[i]) != 0; i++) ;
}
static int npof206(const OA206 *oa, WCHAR *w)
{
    int i;
    if (!oa || oa->len < sizeof *oa || !oa->root || (oa->name && oa->name->n)) return 0;
    for (i = 0; i < NPIPE206; i++) if (g_np206[i].h == oa->root && g_np206[i].num) { npname206(g_np206[i].num, w); return 1; }
    return 0;
}

/* ---- Windows 9x: the file functions on top of KERNEL32 ------------------------------ */
static LONG path9x206(const OA206 *oa, char *out, int cap)                           /* the name as a DOS path */
{
    WCHAR w[MAX_PATH * 2]; int n = 0, k; const WCHAR *s; int len;
    if (!oa || oa->len < sizeof *oa) return S_PARAM206;
    s = oa->name ? oa->name->s : NULL; len = s ? oa->name->n / 2 : 0;
    if (oa->root) {
        DWORD r = rex_GetFinalPathNameByHandleW(oa->root, w, MAX_PATH, 0);
        if (!r || r >= MAX_PATH) return S_HANDLE206;
        k = wpre206(w, (int)r, "\\\\?\\"); memmove(w, w + k, (r - (DWORD)k + 1) * sizeof(WCHAR)); n = (int)r - k;
        if (len && n && w[n - 1] != '\\') w[n++] = '\\';
    } else {
        k = wpre206(s, len, "\\??\\"); if (!k) k = wpre206(s, len, "\\DosDevices\\"); if (!k) k = wpre206(s, len, "\\GLOBAL??\\");
        if (!k) return len ? S_NOPATH206 : S_BADNAME206;
        s += k; len -= k;
        if ((k = wpre206(s, len, "UNC\\")) != 0) { s += k - 1; len -= k - 1; w[n++] = '\\'; }
    }
    if (n + len >= MAX_PATH) return S_BADNAME206;
    memcpy(w + n, s, (size_t)len * sizeof(WCHAR)); w[n + len] = 0;
    return WideCharToMultiByte(CP_ACP, 0, w, -1, out, cap, NULL, NULL) ? S_OK206 : S_BADNAME206;
}
static LONG create9x206(HANDLE *h, DWORD acc, const OA206 *oa, IOSB206 *io, ULONG attr, ULONG share, ULONG disp, ULONG op)
{
    static const BYTE D[6] = { CREATE_ALWAYS, OPEN_EXISTING, CREATE_NEW, OPEN_ALWAYS, TRUNCATE_EXISTING, CREATE_ALWAYS };
    char p[MAX_PATH * 2]; LONG st; DWORD w32 = 0, fl = attr & 0xFF, was; SECURITY_ATTRIBUTES sa; HANDLE f;
    if (h) *h = NULL;
    st = path9x206(oa, p, sizeof p); if (st < 0) return st;
    if (disp > 5) return S_PARAM206;
    was = GetFileAttributesA(p);
    if (op & 1) {                                                                    /* FILE_DIRECTORY_FILE */
        if (was != 0xFFFFFFFFUL && !(was & FILE_ATTRIBUTE_DIRECTORY)) return disp == 2 ? S_EXISTS206 : (LONG)0xC0000103UL;   /* STATUS_NOT_A_DIRECTORY */
        if (was != 0xFFFFFFFFUL && disp == 2) return S_EXISTS206;
        if (was == 0xFFFFFFFFUL) {
            if (disp != 2 && disp != 3) return st206(ERROR_FILE_NOT_FOUND);
            if (!CreateDirectoryA(p, NULL)) return st206(GetLastError());
        }
        fl |= FILE_FLAG_BACKUP_SEMANTICS;
        disp = 1;
    } else if (was != 0xFFFFFFFFUL && (was & FILE_ATTRIBUTE_DIRECTORY)) {
        if (op & 0x40) return (LONG)0xC00000BAUL;                                    /* FILE_NON_DIRECTORY_FILE: STATUS_FILE_IS_A_DIRECTORY */
        fl |= FILE_FLAG_BACKUP_SEMANTICS;
    }
    if (acc & (GENERIC_READ | FILE_READ_DATA | FILE_EXECUTE | GENERIC_EXECUTE | GENERIC_ALL | MAXIMUM_ALLOWED)) w32 |= GENERIC_READ;
    if (acc & (GENERIC_WRITE | FILE_WRITE_DATA | FILE_APPEND_DATA | GENERIC_ALL)) w32 |= GENERIC_WRITE;
    if (op & 0x02) fl |= FILE_FLAG_WRITE_THROUGH;
    if (op & 0x04) fl |= FILE_FLAG_SEQUENTIAL_SCAN;
    if (op & 0x08) fl |= FILE_FLAG_NO_BUFFERING;
    if (op & 0x800) fl |= FILE_FLAG_RANDOM_ACCESS;
    if (op & 0x1000) fl |= FILE_FLAG_DELETE_ON_CLOSE;
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = (oa->attr & 2) != 0;
    f = CreateFileA(p, w32, share & 3, &sa, D[disp], fl, NULL);
    if (f == INVALID_HANDLE_VALUE) return st206(GetLastError());
    *h = f;
    if (io) { io->Status = 0; io->Information = was == 0xFFFFFFFFUL ? 2 : disp == 0 ? 0 : disp >= 4 ? 3 : 1; }   /* created, superseded, overwritten, opened */
    return S_OK206;
}

/* ---- NtCreateFile NtOpenFile NtDeleteFile -------------------------------------------- */
/* (an open that touches no data takes no part in sharing: see CreateFileW, shimapi26.c) */
static ULONG share206(DWORD acc, ULONG share, ULONG disp, ULONG op)
{ return !(acc & 0xF2010027UL) && (disp == 1 || disp == 3) && !(op & 0x1000) && share < 7 && LOBYTE(LOWORD(GetVersion())) < 4 ? 7 : share; }
typedef LONG (WINAPI *PCF)(HANDLE *, DWORD, const OA206 *, IOSB206 *, PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);
typedef LONG (WINAPI *POF)(HANDLE *, DWORD, const OA206 *, IOSB206 *, ULONG, ULONG);
static LONG attrs206(const OA206 *oa, BYTE *b, BYTE *s);
int rexsh_afd_open(const WCHAR *name, int len, HANDLE *h, LONG *st);
/* a device opened by its native name goes into the trace, with the status */
static LONG dev206(const OA206 *oa, LONG st, DWORD acc)
{
    char t[80]; int i, n, c = 0; const WCHAR *s;
    if (!oa || oa->len < sizeof *oa || !oa->name || !(s = oa->name->s) || oa->root) return st;
    n = oa->name->n / 2; for (i = 0; i < n; i++) c += s[i] == ':' && i + 2 < n;
    if (c) return st;                                                                /* (a path on a drive) */
    for (i = 0; i < n && i < 79; i++) t[i] = (char)(s[i] < 128 ? s[i] : '?');
    t[i] = 0; rexsh_trace("device opened by its native name", t, (DWORD)st, acc);
    return st;
}
REXAPI LONG WINAPI rex_NtCreateFile(HANDLE *h, DWORD acc, const OA206 *oa, IOSB206 *io, PLARGE_INTEGER alloc, ULONG attr, ULONG share,
                                    ULONG disp, ULONG op, PVOID ea, ULONG eal)
{
    PCF f = (PCF)nt206("NtCreateFile"); FIX206 x; LONG st; WCHAR w[80]; OA206 o; US206 u;
    if (oa && oa->name && h && rexsh_afd_open(oa->name->s, oa->name->n / 2, h, &st)) { if (io) { *(ULONG_PTR *)io = (ULONG_PTR)st; ((ULONG_PTR *)io)[1] = 1; } return st; }      /* \Device\Afd where there is none (shimapi264.c) */
    if (!f) return create9x206(h, acc, oa, io, attr, share, disp, op);
    if (npof206(oa, w)) {                                                            /* the other end of a nameless pipe */
        o = *oa; u.s = w; u.n = (USHORT)(lstrlenW(w) * 2); u.max = (USHORT)(u.n + 2); o.root = NULL; o.name = &u; o.attr |= 0x40;
        oa = &o;
    }
    oa = fix206(oa, &x, disp != 1 && disp != 4);
    if ((op & 0x1000 /* FILE_DELETE_ON_CLOSE */) && disp != 2 && LOBYTE(LOWORD(GetVersion())) < 4) {                      /* NT 3.1 deletes a read-only file so; later systems do not */
        LARGE_INTEGER b[5];
        if (attrs206(oa, (BYTE *)b, NULL) >= 0 && (*(DWORD *)&b[4] & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_DIRECTORY)) == FILE_ATTRIBUTE_READONLY) { unfix206(&x); return (LONG)0xC0000121L; }   /* STATUS_CANNOT_DELETE */
    }
    st = dev206(oa, f(h, acc, oa, io, alloc, attr, share206(acc, share, disp, op), disp, opts206(op), ea, eal), acc);
    unfix206(&x);
    return st;
}
/* ---- the links of disks ----
 * From Windows 2000 on "\\Device\\Harddisk0\\Partition0" is a link, to the disk's device ("\\Device\\Harddisk0\\DR0"), and the other
 * partitions are links to volumes.  On Windows NT 3.x and 4.0 these names are the devices themselves: "wrong type of object",
 * and a program that looks for disks that way finds none (AOMEI Partition Assistant: "Sorry, no disks found", NT 3.1).  Here
 * such a name leads to itself, which is where the device is; the whole disk's leads to the name of later systems, "...\\DR0",
 * where that is there: REXK makes it, a link to the device, when it starts a driver bound to it (disk_links, rexkx.c). */
#define LINKS206 64
static struct { HANDLE h; WCHAR n[48]; } g_link206[LINKS206]; static LONG g_linkn206;
static int disk206(const WCHAR *s, int n)                                            /* \Device\HarddiskN\PartitionM ? */
{
    int k = wpre206(s, n, "\\Device\\Harddisk"), i = k;
    if (!k) return 0;
    while (i < n && s[i] >= '0' && s[i] <= '9') i++;
    if (i == k) return 0;
    k = wpre206(s + i, n - i, "\\Partition"); if (!k) return 0;
    k += i; i = k; while (i < n && s[i] >= '0' && s[i] <= '9') i++;
    return i > k && i == n && n < 48;
}
static int dr206(const WCHAR *s, int n, WCHAR *out)                                  /* \\Device\\HarddiskN\\Partition0 -> ...\\DRN, if that is there */
{
    typedef LONG (WINAPI *P)(HANDLE *, DWORD, const OA206 *); P op = (P)nt206("NtOpenSymbolicLinkObject"); US206 a; OA206 o; HANDLE h; int i, k, d;
    if (n < 12 || s[n - 1] != '0' || s[n - 2] == '0' || (s[n - 2] >= '1' && s[n - 2] <= '9') || !op || n >= 44) return 0;
    k = wpre206(s, n, "\\Device\\Harddisk"); for (i = k; s[i] >= '0' && s[i] <= '9'; i++) ;
    d = i - k; memcpy(out, s, (size_t)i * sizeof(WCHAR)); out[i++] = '\\'; out[i++] = 'D'; out[i++] = 'R'; memcpy(out + i, s + k, (size_t)d * sizeof(WCHAR)); i += d; out[i] = 0;
    a.s = out; a.n = (USHORT)(i * 2); a.max = (USHORT)(a.n + 2);
    memset(&o, 0, sizeof o); o.len = sizeof o; o.name = &a; o.attr = 0x40;
    if (op(&h, 1 /* SYMBOLIC_LINK_QUERY */, &o) < 0) return 0;                          /* (nobody made it: no driver bound to REXK runs) */
    CloseHandle(h);
    return 1;
}
REXAPI LONG WINAPI rex_NtOpenSymbolicLinkObject(HANDLE *h, DWORD acc, const OA206 *oa)
{
    typedef LONG (WINAPI *P)(HANDLE *, DWORD, const OA206 *); P f = (P)nt206("NtOpenSymbolicLinkObject"); FIX206 x; LONG st; const OA206 *o; HANDLE e; int i, n;
    if (!f) return S_NOTIMPL206;
    o = fix206(oa, &x, 0); st = f(h, acc, o);
    if (st == (LONG)0xC0000024UL /* STATUS_OBJECT_TYPE_MISMATCH */ && os206() < 0x500 && h && o && !o->root && o->name && o->name->s && disk206(o->name->s, n = o->name->n / 2) &&
        (e = CreateEventA(NULL, TRUE, FALSE, NULL)) != NULL) {                       /* (a handle of its own, that can be closed) */
        for (i = 0; i < LINKS206 && g_link206[i].h != e; i++) ;
        if (i == LINKS206) i = (int)((DWORD)InterlockedIncrement(&g_linkn206) % LINKS206);
        g_link206[i].h = NULL; if (!dr206(o->name->s, n, g_link206[i].n)) { memcpy(g_link206[i].n, o->name->s, (size_t)n * sizeof(WCHAR)); g_link206[i].n[n] = 0; }
        g_link206[i].h = e;
        *h = e; st = 0;
    }
    unfix206(&x);
    return st;
}
REXAPI LONG WINAPI rex_NtQuerySymbolicLinkObject(HANDLE h, US206 *to, ULONG *ret)
{
    typedef LONG (WINAPI *P)(HANDLE, US206 *, ULONG *); P f = (P)nt206("NtQuerySymbolicLinkObject"); LONG st; int i, n;
    if (!f) return S_NOTIMPL206;
    st = f(h, to, ret); if (st != (LONG)0xC0000024UL || !h || !to) return st;
    for (i = 0; i < LINKS206 && g_link206[i].h != h; i++) ;
    if (i == LINKS206) return st;
    n = lstrlenW(g_link206[i].n) * 2; if (ret) *ret = (ULONG)n + 2;
    if (!to->s || to->max < n) return S_SMALL206;
    memcpy(to->s, g_link206[i].n, (size_t)n); to->n = (USHORT)n; if (to->max >= n + 2) to->s[n / 2] = 0;
    return 0;
}
/* The directory of drive letters: "\\??" and, from Windows XP on, "\\GLOBAL??"; Windows NT 3.x has "\\DosDevices" and no other (AOMEI
 * Partition Assistant, NT 3.1: "*:" for every drive).  A directory that is not there is not made up. */
REXAPI LONG WINAPI rex_NtOpenDirectoryObject(HANDLE *h, DWORD acc, const OA206 *oa)
{
    typedef LONG (WINAPI *P)(HANDLE *, DWORD, const OA206 *); P f = (P)nt206("NtOpenDirectoryObject"); FIX206 x; LONG st; const OA206 *o; int n, v = os206(), k; US206 a;
    if (!f) { if (h) *h = NULL; return S_NOTIMPL206; }
    o = fix206(oa, &x, 0);
    if (o == &x.oa && v < 0x501 && !o->root && o->name && o->name->s) {
        n = o->name->n / 2; if (n > 1 && o->name->s[n - 1] == '\\') n--;
        k = wpre206(o->name->s, n, "\\??"); if (k != n) k = wpre206(o->name->s, n, "\\GLOBAL??"); if (k != n) k = v < 0x400 ? 0 : wpre206(o->name->s, n, "\\DosDevices");
        if (k == n) { a.s = (WCHAR *)(v < 0x400 ? L"\\DosDevices" : L"\\??"); a.n = (USHORT)(lstrlenW(a.s) * 2); a.max = (USHORT)(a.n + 2); x.oa.name = &a; }
    }
    st = f(h, acc, o); unfix206(&x);
    return st;
}
REXAPI LONG WINAPI rex_NtOpenFile(HANDLE *h, DWORD acc, const OA206 *oa, IOSB206 *io, ULONG share, ULONG op)
{
    POF f = (POF)nt206("NtOpenFile"); FIX206 x; LONG st; WCHAR w[80]; OA206 o; US206 u;
    if (!f) return create9x206(h, acc, oa, io, 0, share, 1, op);
    if (npof206(oa, w)) {
        o = *oa; u.s = w; u.n = (USHORT)(lstrlenW(w) * 2); u.max = (USHORT)(u.n + 2); o.root = NULL; o.name = &u; o.attr |= 0x40;
        oa = &o;
    }
    oa = fix206(oa, &x, 0);
    st = dev206(oa, f(h, acc, oa, io, share206(acc, share, 1, op), opts206(op)), acc);
    unfix206(&x);
    return st;
}
REXAPI LONG WINAPI rex_NtDeleteFile(const OA206 *oa)
{   /* (Windows NT 3.1 has no system service for it: open for deletion, mark, close) */
    typedef LONG (WINAPI *P)(const OA206 *); typedef LONG (WINAPI *PS)(HANDLE, IOSB206 *, PVOID, ULONG, int);
    P f = (P)nt206("NtDeleteFile"); FIX206 x; LONG st; char p[MAX_PATH * 2]; HANDLE h; IOSB206 io;
    if (!os206()) {
        st = path9x206(oa, p, sizeof p); if (st < 0) return st;
        return DeleteFileA(p) || RemoveDirectoryA(p) ? S_OK206 : st206(GetLastError());
    }
    oa = fix206(oa, &x, 0);
    if (f) st = f(oa);
    else {
        POF o = (POF)nt206("NtOpenFile"); PS s = (PS)nt206("NtSetInformationFile"); BYTE yes = 1;
        st = o ? o(&h, DELETE, oa, &io, 7, 0) : S_NOTIMPL206;
        if (st >= 0) { st = s ? s(h, &io, &yes, 1, 13) : S_NOTIMPL206; CloseHandle(h); }     /* FileDispositionInformation */
    }
    unfix206(&x);
    return st;
}

/* ---- NtCreateNamedPipeFile -------------------------------------------------------------- */
typedef LONG (WINAPI *PNP)(HANDLE *, DWORD, const OA206 *, IOSB206 *, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, PLARGE_INTEGER);
REXAPI LONG WINAPI rex_NtCreateNamedPipeFile(HANDLE *h, DWORD acc, const OA206 *oa, IOSB206 *io, ULONG share, ULONG disp, ULONG op, ULONG type,
                                             ULONG rd, ULONG compl, ULONG maxi, ULONG in, ULONG out, PLARGE_INTEGER to)
{
    PNP f = (PNP)nt206("NtCreateNamedPipeFile"); FIX206 x; LONG st; WCHAR w[80]; OA206 o; US206 u; DWORD num = 0; LARGE_INTEGER t; int i;
    if (!f) { if (h) *h = NULL; return S_NOTSUPP206; }                               /* (Windows 95 / 98 are clients of named pipes only) */
    if (oa && oa->len >= sizeof *oa && oa->root && !(oa->name && oa->name->n)) {
        num = (DWORD)rexl_add(&g_npn206, 1); npname206(num, w);
        o = *oa; u.s = w; u.n = (USHORT)(lstrlenW(w) * 2); u.max = (USHORT)(u.n + 2); o.root = NULL; o.name = &u; o.attr |= 0x40;
        oa = &o;
    }
    if (!to) { t.QuadPart = -500000; to = &t; }                                      /* 50 ms, as CreateNamedPipe gives it: not optional before Windows 7 */
    oa = fix206(oa, &x, 0);
    st = f(h, acc, oa, io, share, disp, opts206(op), type & 1, rd & 1, compl & 1, maxi, in, out, to);
    unfix206(&x);
    if (st >= 0 && num) {
        for (i = 0; i < NPIPE206; i++) if (g_np206[i].h == *h) g_np206[i].num = 0;   /* (the number belonged to a pipe closed since) */
        i = (int)(num % NPIPE206);
        g_np206[i].num = 0; g_np206[i].h = *h; g_np206[i].num = num;
    }
    return st;
}

/* ---- attributes of a file by its name ----------------------------------------------------- */
static LONG attrs206(const OA206 *oa, BYTE *basic, BYTE *std)                        /* 40 and 24 bytes */
{
    typedef LONG (WINAPI *PQ)(HANDLE, IOSB206 *, PVOID, ULONG, int);
    HANDLE h = NULL; IOSB206 io; LONG st; PQ q = (PQ)nt206("NtQueryInformationFile");
    if (!os206()) {
        WIN32_FIND_DATAA fd; char p[MAX_PATH * 2]; HANDLE s; DWORD a;
        st = path9x206(oa, p, sizeof p); if (st < 0) return st;
        a = GetFileAttributesA(p); if (a == 0xFFFFFFFFUL) return st206(GetLastError());
        memset(basic, 0, 40); if (std) memset(std, 0, 24);
        s = FindFirstFileA(p, &fd);
        if (s != INVALID_HANDLE_VALUE) {
            FindClose(s);
            memcpy(basic, &fd.ftCreationTime, 8); memcpy(basic + 8, &fd.ftLastAccessTime, 8);
            memcpy(basic + 16, &fd.ftLastWriteTime, 8); memcpy(basic + 24, &fd.ftLastWriteTime, 8);
            if (std) { *(DWORD *)(std + 8) = fd.nFileSizeLow; *(DWORD *)(std + 12) = fd.nFileSizeHigh; }
        }
        *(DWORD *)(basic + 32) = a;
        if (std) *(ULONGLONG *)std = (*(ULONGLONG *)(std + 8) + 4095) & ~(ULONGLONG)4095;
        return S_OK206;
    }
    st = rex_NtOpenFile(&h, FILE_READ_ATTRIBUTES | SYNCHRONIZE, oa, &io, 7, 0x20 | 0x200000);
    if (st < 0) return st;
    st = q ? q(h, &io, basic, 40, 4) : S_NOTIMPL206;
    if (st >= 0 && std) st = q(h, &io, std, 24, 5);
    CloseHandle(h);
    return st;
}
REXAPI LONG WINAPI rex_NtQueryAttributesFile(const OA206 *oa, PVOID out)
{
    typedef LONG (WINAPI *P)(const OA206 *, PVOID); P f = (P)nt206("NtQueryAttributesFile"); FIX206 x; LONG st; LARGE_INTEGER b[5];
    if (f) { oa = fix206(oa, &x, 0); st = f(oa, out); unfix206(&x); return st; }
    st = attrs206(oa, (BYTE *)b, NULL);
    if (st >= 0) memcpy(out, b, 40);
    return st;
}
REXAPI LONG WINAPI rex_NtQueryFullAttributesFile(const OA206 *oa, PVOID out)
{
    typedef LONG (WINAPI *P)(const OA206 *, PVOID); P f = (P)nt206("NtQueryFullAttributesFile"); FIX206 x; LONG st; LARGE_INTEGER b[5], s[3];
    if (f) { oa = fix206(oa, &x, 0); st = f(oa, out); unfix206(&x); return st; }
    st = attrs206(oa, (BYTE *)b, (BYTE *)s);
    if (st < 0) return st;
    memcpy(out, b, 32); memcpy((BYTE *)out + 32, s, 16);                             /* times; allocation, end of file */
    ((DWORD *)out)[12] = *(DWORD *)&b[4]; ((DWORD *)out)[13] = 0;
    return S_OK206;
}

/* ---- keys ------------------------------------------------------------------------------------ */
REXAPI LONG WINAPI rex_NtOpenKeyEx(HANDLE *h, DWORD acc, const OA206 *oa, ULONG op)
{
    typedef LONG (WINAPI *P)(HANDLE *, DWORD, const OA206 *, ULONG); typedef LONG (WINAPI *PO)(HANDLE *, DWORD, const OA206 *);
    P f = (P)nt206("NtOpenKeyEx"); PO o = (PO)nt206("NtOpenKey"); OA206 a;
    if (f) return f(h, acc, oa, op);
    if (op & ~0xCUL) return S_PARAM206;                                              /* REG_OPTION_BACKUP_RESTORE 4, _OPEN_LINK 8 */
    if (!o) return S_NOTIMPL206;
    if ((op & 8) && oa) { a = *oa; a.attr |= 0x100; oa = &a; }                       /* OBJ_OPENLINK */
    return o(h, acc & ~0x300UL, oa);                                                 /* (KEY_WOW64_32KEY / _64KEY: XP x64) */
}
/* "\REGISTRY\USER\S-1-5-21-...": the caller frees it with RtlFreeUnicodeString */
REXAPI LONG WINAPI rex_RtlFormatCurrentUserKeyPath(US206 *out)
{
    typedef LONG (WINAPI *P)(US206 *); typedef LONG (WINAPI *PT)(HANDLE, DWORD, HANDLE *);
    typedef LONG (WINAPI *PTT)(HANDLE, DWORD, BOOLEAN, HANDLE *); typedef LONG (WINAPI *PQ)(HANDLE, int, PVOID, ULONG, PULONG);
    typedef LONG (WINAPI *PS)(US206 *, PSID, BOOLEAN); P f = (P)nt206("RtlFormatCurrentUserKeyPath");
    PTT tt; PT pt; PQ q; PS s; HANDLE t = NULL; BYTE b[256]; ULONG n; LONG st; WCHAR w[200]; US206 u; static const WCHAR pre[] = L"\\REGISTRY\\USER\\";
    if (f) return f(out);
    tt = (PTT)nt206("NtOpenThreadToken"); pt = (PT)nt206("NtOpenProcessToken"); q = (PQ)nt206("NtQueryInformationToken"); s = (PS)nt206("RtlConvertSidToUnicodeString");
    if (!tt || !pt || !q || !s) return S_NOTIMPL206;
    st = tt(GetCurrentThread(), TOKEN_QUERY, TRUE, &t);
    if (st < 0) st = pt(GetCurrentProcess(), TOKEN_QUERY, &t);
    if (st < 0) return st;
    st = q(t, 1 /* TokenUser */, b, sizeof b, &n);
    CloseHandle(t);
    if (st < 0) return st;
    u.s = w; u.n = 0; u.max = sizeof w;
    st = s(&u, *(PSID *)b, FALSE);
    if (st < 0) return st;
    n = sizeof pre - 2;
    out->max = (USHORT)(n + u.n + 2); out->n = (USHORT)(n + u.n);
    out->s = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, out->max);
    if (!out->s) return S_NOMEM206;
    memcpy(out->s, pre, n); memcpy((BYTE *)out->s + n, w, u.n); out->s[out->n / 2] = 0;
    return S_OK206;
}
/* a key's values and numbers from ADVAPI32: Windows 9x only (its handles are no NT handles) */
static LONG kv206(int cls, const US206 *name, DWORD type, const BYTE *data, DWORD cb, BYTE *out, ULONG len, PULONG ret, LONG st)
{
    DWORD nn = name ? name->n : 0, head = cls == 0 ? 12 : cls == 1 ? 20 : 12, need, at = 0;
    if (cls == 0) need = head + nn;                                                  /* KeyValueBasicInformation */
    else if (cls == 1) { at = (head + nn + 3) & ~3UL; need = at + cb; }               /* ...Full...: name, then the data */
    else need = head + cb;                                                           /* ...Partial... */
    if (ret) *ret = need;
    if (len < head) return S_SMALL206;
    ((DWORD *)out)[0] = 0; ((DWORD *)out)[1] = type;
    if (cls == 0) ((DWORD *)out)[2] = nn;
    else if (cls == 1) { ((DWORD *)out)[2] = at; ((DWORD *)out)[3] = cb; ((DWORD *)out)[4] = nn; }
    else ((DWORD *)out)[2] = cb;
    if (len < need || st == ERROR_MORE_DATA) return S_OVERFLOW206;
    if (cls != 2 && nn) memcpy(out + head, name->s, nn);
    if (cls != 0 && cb) memcpy(out + (cls == 1 ? at : head), data, cb);
    return S_OK206;
}
typedef LONG (WINAPI *PQVW)(HKEY, LPCWSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
LONG WINAPI rex_RegQueryValueExW(HKEY k, LPCWSTR v, LPDWORD res, LPDWORD type, LPBYTE d, LPDWORD cb);
static LONG qv206(HKEY k, const WCHAR *name, DWORD *type, BYTE *d, DWORD *cb)         /* the value as UTF-16, through the ANSI function */
{
    char a[260]; LONG r; DWORD n; BYTE *t;
    if (!WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL)) return ERROR_INVALID_PARAMETER;
    n = 0; r = RegQueryValueExA(k, a, NULL, type, NULL, &n);
    if (r) return r;
    if (*type != REG_SZ && *type != REG_EXPAND_SZ && *type != REG_MULTI_SZ) return RegQueryValueExA(k, a, NULL, type, d, cb);
    t = (BYTE *)HeapAlloc(GetProcessHeap(), 0, n + 2); if (!t) return ERROR_NOT_ENOUGH_MEMORY;
    r = RegQueryValueExA(k, a, NULL, type, t, &n);
    if (!r) {
        int c = n ? MultiByteToWideChar(CP_ACP, 0, (char *)t, (int)n, NULL, 0) : 0;
        if (d && *cb >= (DWORD)c * 2) { if (c) MultiByteToWideChar(CP_ACP, 0, (char *)t, (int)n, (WCHAR *)d, c); }
        else if (d) r = ERROR_MORE_DATA;
        *cb = (DWORD)c * 2;
    }
    HeapFree(GetProcessHeap(), 0, t);
    return r;
}
REXAPI LONG WINAPI rex_NtQueryValueKey(HANDLE k, const US206 *name, int cls, PVOID out, ULONG len, PULONG ret)
{
    typedef LONG (WINAPI *P)(HANDLE, const US206 *, int, PVOID, ULONG, PULONG); P f = (P)nt206("NtQueryValueKey");
    WCHAR w[260]; DWORD type = 0, cb = 0; LONG r; BYTE *d; int n = name ? name->n / 2 : 0;
    if (f) return f(k, name, cls, out, len, ret);
    if (os206()) return S_NOTIMPL206;
    if (cls < 0 || cls > 2) return S_PARAM206;
    if (n > 255) return S_BADNAME206;
    if (n) memcpy(w, name->s, (size_t)n * 2);
    w[n] = 0;
    r = qv206((HKEY)k, w, &type, NULL, &cb);
    if (r) return st206((DWORD)r);
    d = (BYTE *)HeapAlloc(GetProcessHeap(), 0, cb + 2); if (!d) return S_NOMEM206;
    r = qv206((HKEY)k, w, &type, d, &cb);
    r = r ? st206((DWORD)r) : kv206(cls, name, type, d, cb, (BYTE *)out, len, ret, 0);
    HeapFree(GetProcessHeap(), 0, d);
    return r;
}
REXAPI LONG WINAPI rex_NtSetValueKey(HANDLE k, const US206 *name, ULONG ti, ULONG type, PVOID data, ULONG cb)
{
    typedef LONG (WINAPI *P)(HANDLE, const US206 *, ULONG, ULONG, PVOID, ULONG); P f = (P)nt206("NtSetValueKey");
    char a[260]; WCHAR w[260]; LONG r; int n = name ? name->n / 2 : 0;
    if (f) return f(k, name, ti, type, data, cb);
    if (os206()) return S_NOTIMPL206;
    if (n > 255) return S_BADNAME206;
    if (n) memcpy(w, name->s, (size_t)n * 2);
    w[n] = 0;
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL)) return S_BADNAME206;
    if (cb && (type == REG_SZ || type == REG_EXPAND_SZ || type == REG_MULTI_SZ)) {
        int c = WideCharToMultiByte(CP_ACP, 0, (WCHAR *)data, (int)(cb / 2), NULL, 0, NULL, NULL); char *t = (char *)HeapAlloc(GetProcessHeap(), 0, (size_t)c + 1);
        if (!t) return S_NOMEM206;
        WideCharToMultiByte(CP_ACP, 0, (WCHAR *)data, (int)(cb / 2), t, c, NULL, NULL);
        r = RegSetValueExA((HKEY)k, a, 0, type, (BYTE *)t, (DWORD)c);
        HeapFree(GetProcessHeap(), 0, t);
    } else r = RegSetValueExA((HKEY)k, a, 0, type, (BYTE *)data, cb);
    return r ? st206((DWORD)r) : S_OK206;
}
REXAPI LONG WINAPI rex_NtQueryKey(HANDLE k, int cls, PVOID out, ULONG len, PULONG ret)
{
    typedef LONG (WINAPI *P)(HANDLE, int, PVOID, ULONG, PULONG); P f = (P)nt206("NtQueryKey"); DWORD *o = (DWORD *)out, sk, mk, vn, mv, md; LONG r;
    if (f) return f(k, cls, out, len, ret);
    if (os206()) return S_NOTIMPL206;
    if (cls != 2) return cls >= 0 && cls <= 3 ? S_NOTSUPP206 : S_PARAM206;            /* (Windows 9x does not tell a key's name) */
    r = RegQueryInfoKeyA((HKEY)k, NULL, NULL, NULL, &sk, &mk, NULL, &vn, &mv, &md, NULL, NULL);
    if (r) return st206((DWORD)r);
    if (ret) *ret = 44;                                                              /* KeyFullInformation without the class string */
    if (len < 44) return S_SMALL206;
    memset(o, 0, 44);
    o[3] = 44; o[5] = sk; o[6] = mk * 2; o[8] = vn; o[9] = mv * 2; o[10] = md * 2;
    return S_OK206;
}

/* ---- handles, reading, waiting: Windows 9x --------------------------------------------------- */
void rexsh_mask_closed(HANDLE h);                                                    /* shimapi220.c */
REXAPI LONG WINAPI rex_NtClose(HANDLE h)
{
    typedef LONG (WINAPI *P)(HANDLE); P f = (P)nt206("NtClose");
    rexsh_mask_closed(h);
    if (f) return f(h);
    return CloseHandle(h) ? S_OK206 : S_HANDLE206;
}
LONG WINAPI rexsh_ntread9x(HANDLE, HANDLE, PVOID, PVOID, PVOID, PVOID, ULONG, PLARGE_INTEGER, PULONG);         /* shimapi242.c */
REXAPI LONG WINAPI rex_NtReadFile(HANDLE h, HANDLE ev, PVOID apc, PVOID ctx, IOSB206 *io, PVOID buf, ULONG len, PLARGE_INTEGER off, PULONG key)
{
    typedef LONG (WINAPI *P)(HANDLE, HANDLE, PVOID, PVOID, IOSB206 *, PVOID, ULONG, PLARGE_INTEGER, PULONG); P f = (P)nt206("NtReadFile");
    if (f) return f(h, ev, apc, ctx, io, buf, len, off, key);
    return rexsh_ntread9x(h, ev, apc, ctx, io, buf, len, off, key);
}
DWORD rexsh_duprights222(HANDLE sp, HANDLE h, DWORD acc, DWORD opt);           /* shimapi222.c: rights since Vista */
int rexsh_syskey(HANDLE sp, HANDLE h);                                              /* shimapi222.c */
REXAPI LONG WINAPI rex_NtDuplicateObject(HANDLE sp, HANDLE sh, HANDLE tp, HANDLE *th, DWORD acc, ULONG attr, ULONG op)
{
    typedef LONG (WINAPI *P)(HANDLE, HANDLE, HANDLE, HANDLE *, DWORD, ULONG, ULONG); P f = (P)nt206("NtDuplicateObject"); HANDLE x = NULL;
    if (rexsh_syskey(sp, sh)) return (LONG)0xC0000022L;                            /* STATUS_ACCESS_DENIED: shimapi222.c says why */
    acc = rexsh_duprights222(sp, sh, acc, op);
    if (f) return f(sp, sh, tp, th, acc, attr, op);
    if (!DuplicateHandle(sp, sh, tp, &x, acc, (attr & 2) != 0, op & 3)) return st206(GetLastError());
    if (th) *th = x;
    return S_OK206;
}
REXAPI LONG WINAPI rex_NtQuerySystemTime(PLARGE_INTEGER t)
{
    typedef LONG (WINAPI *P)(PLARGE_INTEGER); P f = (P)nt206("NtQuerySystemTime"); SYSTEMTIME s; FILETIME ft;
    if (f) return f(t);
    GetSystemTime(&s); SystemTimeToFileTime(&s, &ft);
    t->LowPart = ft.dwLowDateTime; t->HighPart = (LONG)ft.dwHighDateTime;
    return S_OK206;
}
/* a time to wait as milliseconds: none = for ever, negative = from now, positive = a date */
static DWORD ms206(const LARGE_INTEGER *t)
{
    LONGLONG d;
    if (!t) return INFINITE;
    d = t->QuadPart;
    if (d > 0) { LARGE_INTEGER n; rex_NtQuerySystemTime(&n); d = n.QuadPart - d; if (d > 0) d = 0; }
    d = (-d + 9999) / 10000;
    return d >= 0x7FFFFFFF ? 0x7FFFFFFFUL : (DWORD)d;
}
void rexsh_apc_ready(void);                                                          /* shimapi217.c: calls queued for this thread on NT 3.x */
REXAPI LONG WINAPI rex_NtDelayExecution(BOOLEAN alert, const LARGE_INTEGER *t)
{
    typedef LONG (WINAPI *P)(BOOLEAN, const LARGE_INTEGER *); P f = (P)nt206("NtDelayExecution");
    if (f) { if (alert) rexsh_apc_ready(); return f(alert, t); }
    return SleepEx(ms206(t), alert) ? 0xC0 : S_OK206;                                /* STATUS_USER_APC */
}

/* ---- tokens ------------------------------------------------------------------------------------- */
static LONG tokattr206(LONG st, HANDLE *t, ULONG attr)
{
    typedef LONG (WINAPI *P)(HANDLE, HANDLE, HANDLE, HANDLE *, DWORD, ULONG, ULONG); P d; HANDLE x = NULL;
    if (st < 0 || !(attr & 2)) return st;
    d = (P)nt206("NtDuplicateObject");                                               /* OBJ_INHERIT: the same handle, inheritable */
    if (!d) return st;
    st = d(GetCurrentProcess(), *t, GetCurrentProcess(), &x, 0, 2, 1 | 2);
    if (st >= 0) *t = x;
    return st;
}
DWORD rexsh_token_rights(DWORD acc);                                                 /* shimapi64.c */
REXAPI LONG WINAPI rex_NtOpenProcessTokenEx(HANDLE p, DWORD acc, ULONG attr, HANDLE *t)
{
    typedef LONG (WINAPI *PX)(HANDLE, DWORD, ULONG, HANDLE *); typedef LONG (WINAPI *P)(HANDLE, DWORD, HANDLE *);
    PX f = (PX)nt206("NtOpenProcessTokenEx"); P o = (P)nt206("NtOpenProcessToken");
    if (f) return f(p, acc, attr, t);
    return o ? tokattr206(o(p, rexsh_token_rights(acc), t), t, attr) : S_NOTIMPL206;
}
REXAPI LONG WINAPI rex_NtOpenThreadTokenEx(HANDLE th, DWORD acc, BOOLEAN self, ULONG attr, HANDLE *t)
{
    typedef LONG (WINAPI *PX)(HANDLE, DWORD, BOOLEAN, ULONG, HANDLE *); typedef LONG (WINAPI *P)(HANDLE, DWORD, BOOLEAN, HANDLE *);
    PX f = (PX)nt206("NtOpenThreadTokenEx"); P o = (P)nt206("NtOpenThreadToken");
    if (f) return f(th, acc, self, attr, t);
    return o ? tokattr206(o(th, rexsh_token_rights(acc), self, t), t, attr) : S_NOTIMPL206;
}

/* ---- power, clock --------------------------------------------------------------------------------- */
REXAPI LONG WINAPI rex_NtPowerInformation(int level, PVOID in, ULONG inlen, PVOID out, ULONG outlen)
{
    typedef LONG (WINAPI *P)(int, PVOID, ULONG, PVOID, ULONG); P f = (P)nt206("NtPowerInformation");
    return f ? f(level, in, inlen, out, outlen) : rex_CallNtPowerInformation(level, in, inlen, out, outlen);
}
/* the length of a clock tick, in 100 ns: how far the system's time goes in one step */
static ULONG tick206(void)
{
    static ULONG t; LARGE_INTEGER a, b, c; ULONG best = 0; int i;
    if (t) return t;
    for (i = 0; i < 3; i++) {                                                        /* (three times: a thread can be put aside for a whole tick) */
        rex_NtQuerySystemTime(&a);
        do rex_NtQuerySystemTime(&b); while (b.QuadPart == a.QuadPart);
        do rex_NtQuerySystemTime(&c); while (c.QuadPart == b.QuadPart);
        if (c.QuadPart > b.QuadPart && (!best || (ULONG)(c.QuadPart - b.QuadPart) < best)) best = (ULONG)(c.QuadPart - b.QuadPart);
    }
    return t = best ? best : 156250;
}
static LONG g_tres206;
REXAPI LONG WINAPI rex_NtQueryTimerResolution(PULONG coarse, PULONG fine, PULONG now)
{   /* Windows NT 3.1 has one rate */
    typedef LONG (WINAPI *P)(PULONG, PULONG, PULONG); P f = (P)nt206("NtQueryTimerResolution");
    if (f) return f(coarse, fine, now);
    if (!coarse || !fine || !now) return (LONG)0xC0000005UL;
    *coarse = *fine = *now = tick206();
    return S_OK206;
}
REXAPI LONG WINAPI rex_NtSetTimerResolution(ULONG want, BOOLEAN set, PULONG now)
{   /* the caller is told the rate he gets */
    typedef LONG (WINAPI *P)(ULONG, BOOLEAN, PULONG); P f = (P)nt206("NtSetTimerResolution");
    if (f) return f(want, set, now);
    if (!now) return (LONG)0xC0000005UL;
    *now = tick206();
    if (set) { g_tres206 = 1; return S_OK206; }
    if (!g_tres206) return (LONG)0xC0000245UL;                                       /* STATUS_TIMER_RESOLUTION_NOT_SET */
    g_tres206 = 0;
    return S_OK206;
}

/* ---- strings and paths ------------------------------------------------------------------------------- */
WCHAR WINAPI rex_RtlDowncaseUnicodeChar(WCHAR c);                                    /* shimapi181.c */
REXAPI LONG WINAPI rex_RtlDowncaseUnicodeString(US206 *d, const US206 *s, BOOLEAN alloc)
{
    typedef LONG (WINAPI *P)(US206 *, const US206 *, BOOLEAN); P f = (P)nt206("RtlDowncaseUnicodeString"); int i;
    if (f) return f(d, s, alloc);
    if (alloc) {
        d->max = s->n; d->s = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, s->n ? s->n : 2);
        if (!d->s) return S_NOMEM206;
    } else if (s->n > d->max) return S_OVERFLOW206;
    for (i = 0; i < s->n / 2; i++) d->s[i] = rex_RtlDowncaseUnicodeChar(s->s[i]);
    d->n = s->n;
    return S_OK206;
}
REXAPI LONG WINAPI rex_RtlDosPathNameToNtPathName_U_WithStatus(const WCHAR *dos, US206 *nt, WCHAR **part, PVOID rel)
{
    typedef LONG (WINAPI *P)(const WCHAR *, US206 *, WCHAR **, PVOID); typedef BOOLEAN (WINAPI *PO)(const WCHAR *, US206 *, WCHAR **, PVOID);
    P f = (P)nt206("RtlDosPathNameToNtPathName_U_WithStatus"); PO o = (PO)nt206("RtlDosPathNameToNtPathName_U");
    if (f) return f(dos, nt, part, rel);
    if (!o) return S_NOTIMPL206;
    if (!dos || !*dos) return S_BADNAME206;
    return o(dos, nt, part, rel) ? S_OK206 : S_BADNAME206;
}

/* ---- version, machine ----------------------------------------------------------------------------------- */
REXAPI void WINAPI rex_RtlGetNtVersionNumbers(DWORD *maj, DWORD *min, DWORD *bld)
{
    OSVERSIONINFOW v;
    memset(&v, 0, sizeof v); v.dwOSVersionInfoSize = sizeof v; rex_RtlGetVersion(&v);
    if (maj) *maj = v.dwMajorVersion;
    if (min) *min = v.dwMinorVersion;
    if (bld) *bld = (v.dwBuildNumber & 0xFFFF) | 0xF0000000UL;                       /* a "free" build */
}
REXAPI LONG WINAPI rex_RtlVerifyVersionInfo(OSVERSIONINFOW *want, DWORD type, ULONGLONG mask)
{
    if (rex_VerifyVersionInfoW(want, type, mask)) return S_OK206;
    return GetLastError() == ERROR_OLD_WIN_VERSION ? (LONG)0xC0000059UL : S_PARAM206; /* STATUS_REVISION_MISMATCH */
}
REXAPI ULONG WINAPI rex_RtlNtStatusToDosErrorNoTeb(LONG st) { return rex_RtlNtStatusToDosError(st); }
REXAPI PVOID WINAPI rex_RtlGetCurrentPeb(void)
{
    typedef PVOID (WINAPI *P)(void); typedef LONG (WINAPI *PQ)(HANDLE, int, PVOID, ULONG, PULONG); P f = (P)nt206("RtlGetCurrentPeb"); PQ q; DWORD_PTR b[6]; ULONG n;
    if (f) return f();
    q = (PQ)nt206("NtQueryInformationProcess"); memset(b, 0, sizeof b);
    return q && q(GetCurrentProcess(), 0, b, sizeof b, &n) >= 0 ? (PVOID)b[1] : NULL; /* ProcessBasicInformation: status, PEB */
}
REXAPI void WINAPI rex_RtlGetDeviceFamilyInfoEnum(ULONGLONG *uap, DWORD *family, DWORD *form)
{
    typedef void (WINAPI *P)(ULONGLONG *, DWORD *, DWORD *); P f = (P)nt206("RtlGetDeviceFamilyInfoEnum"); OSVERSIONINFOW v;
    if (f) { f(uap, family, form); return; }
    memset(&v, 0, sizeof v); v.dwOSVersionInfoSize = sizeof v; rex_RtlGetVersion(&v);
    if (uap) *uap = (ULONGLONG)v.dwMajorVersion << 48 | (ULONGLONG)v.dwMinorVersion << 32 | (ULONGLONG)(v.dwBuildNumber & 0xFFFF) << 16;
    if (family) *family = 3;                                                         /* DEVICEFAMILYINFOENUM_DESKTOP */
    if (form) *form = 3;                                                             /* DEVICEFAMILYDEVICEFORM_DESKTOP */
}
REXAPI BOOLEAN WINAPI rex_RtlIsMultiSessionSku(void)
{
    typedef BOOLEAN (WINAPI *P)(void); P f = (P)nt206("RtlIsMultiSessionSku");
    return (BOOLEAN)(f ? f() : FALSE);
}

/* ---- locks under their native names ----------------------------------------------------------------------- */
REXAPI BOOLEAN WINAPI rex_RtlTryEnterCriticalSection(CRITICAL_SECTION *cs) { return (BOOLEAN)(rex_TryEnterCriticalSection(cs) != 0); }
REXAPI void WINAPI rex_RtlInitializeConditionVariable(PVOID *cv) { *cv = NULL; }
REXAPI void WINAPI rex_RtlWakeConditionVariable(PVOID cv) { rex_WakeConditionVariable(cv); }
REXAPI void WINAPI rex_RtlWakeAllConditionVariable(PVOID cv) { rex_WakeAllConditionVariable(cv); }
REXAPI LONG WINAPI rex_RtlSleepConditionVariableCS(PVOID cv, CRITICAL_SECTION *cs, const LARGE_INTEGER *t)
{ return rex_SleepConditionVariableCS(cv, cs, ms206(t)) ? S_OK206 : 0x102; }                  /* STATUS_TIMEOUT */
REXAPI LONG WINAPI rex_RtlSleepConditionVariableSRW(PVOID cv, PVOID l, const LARGE_INTEGER *t, ULONG fl)
{ return rex_SleepConditionVariableSRW(cv, l, ms206(t), fl) ? S_OK206 : GetLastError() == ERROR_INVALID_PARAMETER ? S_PARAM206 : 0x102; }

/* ---- access control entries with flags -------------------------------------------------------------------- */
BOOL WINAPI rex_AddAccessAllowedAceEx(PACL a, DWORD rev, DWORD fl, DWORD mask, PSID sid);
BOOL WINAPI rex_AddAccessDeniedAceEx(PACL a, DWORD rev, DWORD fl, DWORD mask, PSID sid);
static LONG acest206(BOOL ok)
{
    if (ok) return S_OK206;
    switch (GetLastError()) {
    case ERROR_ALLOTTED_SPACE_EXCEEDED: return (LONG)0xC0000099UL;
    case ERROR_INVALID_ACL: return (LONG)0xC0000077UL;
    case ERROR_INVALID_SID: return (LONG)0xC0000078UL;
    case ERROR_REVISION_MISMATCH: case ERROR_UNKNOWN_REVISION: return (LONG)0xC0000059UL;
    }
    return S_PARAM206;
}
REXAPI LONG WINAPI rex_RtlAddAccessAllowedAceEx(PACL a, DWORD rev, DWORD fl, DWORD mask, PSID sid) { return acest206(rex_AddAccessAllowedAceEx(a, rev, fl, mask, sid)); }
REXAPI LONG WINAPI rex_RtlAddAccessDeniedAceEx(PACL a, DWORD rev, DWORD fl, DWORD mask, PSID sid) { return acest206(rex_AddAccessDeniedAceEx(a, rev, fl, mask, sid)); }

