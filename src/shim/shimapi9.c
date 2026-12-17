/*
 * shimapi9.c - RetroExtender missing-API implementations, batch 9
 * by ages2001
 *
 * The Windows 7 surface of Firefox 115 ESR (the last Firefox with a GDI font
 * back-end) and of programs built like it, for Windows 2000 / XP:
 *
 *   kernel32  CancelIoEx CancelSynchronousIo CompareStringOrdinal
 *             CreateMemoryResourceNotification QueryMemoryResourceNotification
 *             Initialize/Update/DeleteProcThreadAttributeList EnumSystemLocalesEx
 *             GetProductInfo GetThreadGroupAffinity GetThreadId IsProcessInJob
 *             QueryFullProcessImageNameW QueryUnbiasedInterruptTime
 *             SetThreadStackGuarantee Wer(Un)RegisterRuntimeExceptionModule
 *             GetSystemTimePreciseAsFileTime Set/GetThreadDescription
 *   ntdll     Rtl* aliases (SRW locks, run-once, last error, QPC),
 *             RtlDuplicateUnicodeString, keyed events (Nt*KeyedEvent, which
 *             Rust's std falls back to without WaitOnAddress)
 *   advapi32  Cred* (no credential manager: "not found"), Event* (ETW: no-op),
 *             RegGetValueW RegSetKeyValueW RegDeleteKeyValueW RegDeleteTreeW
 *             RegCreateKeyTransactedW
 *   bcrypt    RNG + SHA-1/256/384/512 + MD5 hashing (whole DLL, own code)
 *   crypt32   CryptBinaryToStringA/W (base64 / hex)
 *   shell32   SHGetKnownFolderPath (FOLDERID -> CSIDL) and Win7 shell stubs
 *   user32    touch / gesture / display-config / power-notify stubs,
 *             SetProcessDPIAware, GetLayeredWindowAttributes
 *   others    CoGetApartmentType SetOaNoCache, avrt, iphlpapi Vista calls,
 *             d3d11/dxgi factories (unsupported -> callers fall back), ktmw32,
 *             propsys, WinRT string/activation (E_NOTIMPL), dwmapi/uxtheme
 *             extras, MiniDumpWriteDump
 *
 * Every function either does the real work with older APIs or reports the
 * documented "not available" result that the callers already handle.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
typedef LONG RXSTATUS;
#define RX_OK              ((RXSTATUS)0)
#define RX_TIMEOUT         ((RXSTATUS)0x00000102L)
#define RX_NOT_SUPPORTED   ((RXSTATUS)0xC00000BBL)
#define RX_INVALID_PARAM   ((RXSTATUS)0xC000000DL)
#define RX_NO_MEMORY       ((RXSTATUS)0xC0000017L)
#define RX_BUFFER_SMALL    ((RXSTATUS)0xC0000023L)
#define RX_NOT_FOUND       ((RXSTATUS)0xC0000225L)
#define RX_E_NOTIMPL       ((HRESULT)0x80004001L)
#define RX_E_FAIL          ((HRESULT)0x80004005L)
#define RX_E_INVALIDARG    ((HRESULT)0x80070057L)
#define RX_DXGI_UNSUPPORTED ((HRESULT)0x887A0004L)

static FARPROC proc9(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}

static void wcpy9(WCHAR *d, const WCHAR *s, int n)
{
    int i;
    if (n <= 0) return;
    for (i = 0; i < n - 1 && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}
#undef lstrcpynW
#define lstrcpynW(d, s, n) wcpy9((d), (s), (n))

/* NT 3.1 has no GetSystemTimeAsFileTime */
static void now9(FILETIME *ft)
{
    SYSTEMTIME st;
    GetSystemTime(&st);
    SystemTimeToFileTime(&st, ft);
}

static int is_nt(void) { return (GetVersion() & 0x80000000UL) == 0; }

/* ======================================================================== */
/*  kernel32                                                                */
/* ======================================================================== */
int rexsh_p9_cancel(HANDLE h, LPOVERLAPPED ov, int anythread);
int rexsh_p9_known(HANDLE h);
int rexsh_rdc_cancel(HANDLE h);                         /* shimapi42.c */
REXAPI BOOL WINAPI rex_CancelIoEx(HANDLE h, LPOVERLAPPED ov)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P f = (P)proc9("KERNEL32.DLL", "CancelIo");
    if (rexsh_rdc_cancel(h)) return TRUE;            /* a directory watch of REXSHIM's (shimapi42.c) */
    if (!is_nt()) {                                  /* a named pipe of ours (shimapi30.c) */
        if (rexsh_p9_cancel(h, ov, 1)) return TRUE;
        if (rexsh_p9_known(h)) { SetLastError(ERROR_NOT_FOUND); return FALSE; }
    }
    if (!f) { SetLastError(ERROR_NOT_FOUND); return FALSE; }
    return f(h);           /* cancels the calling thread's I/O on that handle */
}

REXAPI BOOL WINAPI rex_CancelSynchronousIo(HANDLE thread)
{
    (void)thread;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

static WCHAR up9(WCHAR c)
{
    if (c >= 'a' && c <= 'z') return (WCHAR)(c - 32);
    if (c >= 0x80 && is_nt()) {
        WCHAR b[2]; b[0] = c; b[1] = 0;
        CharUpperBuffW(b, 1);
        return b[0];
    }
    return c;
}

REXAPI int WINAPI rex_CompareStringOrdinal(LPCWSTR a, int na, LPCWSTR b, int nb, BOOL icase)
{
    int i;
    if (!a || !b) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (na < 0) na = lstrlenW(a);
    if (nb < 0) nb = lstrlenW(b);
    for (i = 0; i < na && i < nb; i++) {
        WCHAR x = a[i], y = b[i];
        if (icase) { x = up9(x); y = up9(y); }
        if (x != y) return x < y ? CSTR_LESS_THAN : CSTR_GREATER_THAN;
    }
    if (na == nb) return CSTR_EQUAL;
    return na < nb ? CSTR_LESS_THAN : CSTR_GREATER_THAN;
}

/* low-memory notification that is never signalled (an event nobody sets) */
REXAPI HANDLE WINAPI rex_CreateMemoryResourceNotification(int type)
{
    (void)type;
    return CreateEventA(NULL, TRUE, FALSE, NULL);
}

REXAPI BOOL WINAPI rex_QueryMemoryResourceNotification(HANDLE h, PBOOL state)
{
    (void)h;
    if (!state) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *state = FALSE;
    return TRUE;
}

/* ---- PROC_THREAD_ATTRIBUTE_LIST ----------------------------------------- */
typedef struct { DWORD_PTR attr; SIZE_T size; PVOID value; } RX_PTA;
typedef struct { DWORD flags, count, used, pad; RX_PTA a[1]; } RX_PTAL;

REXAPI BOOL WINAPI rex_InitializeProcThreadAttributeList(void *list, DWORD count, DWORD flags, PSIZE_T size)
{
    SIZE_T need = sizeof(RX_PTAL) + (count ? count - 1 : 0) * sizeof(RX_PTA);
    if (!size || flags) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!list || *size < need) {
        *size = need;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    memset(list, 0, need);
    ((RX_PTAL *)list)->count = count;
    return TRUE;
}

REXAPI BOOL WINAPI rex_UpdateProcThreadAttribute(void *list, DWORD flags, DWORD_PTR attr,
                                                 PVOID value, SIZE_T size, PVOID prev, PSIZE_T retsz)
{
    RX_PTAL *l = (RX_PTAL *)list;
    (void)prev; (void)retsz;
    if (!l || flags) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (l->used >= l->count) { SetLastError(ERROR_GEN_FAILURE); return FALSE; }
    l->a[l->used].attr = attr; l->a[l->used].size = size; l->a[l->used].value = value;
    l->used++;
    return TRUE;
}

REXAPI void WINAPI rex_DeleteProcThreadAttributeList(void *list) { (void)list; }

/* ---- locales by name ------------------------------------------------------ */
typedef BOOL (CALLBACK *RX_LOCEX)(LPWSTR, DWORD, LPARAM);
int WINAPI rex_LCIDToLocaleName(LCID lcid, LPWSTR out, int cch, DWORD flags);
static RX_LOCEX g_lex_fn; static LPARAM g_lex_lp; static int g_lex_stop;
static CRITICAL_SECTION g_lex_cs; static LONG g_lex_init;

static BOOL CALLBACK lex_cb(LPSTR s)
{
    WCHAR name[96]; LCID id = 0; const char *p = s;
    if (g_lex_stop) return FALSE;
    while (*p) {
        int c = *p++, v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) break;
        id = id * 16 + (LCID)v;
    }
    if (rex_LCIDToLocaleName(id, name, 96, 0) > 0)
        if (!g_lex_fn(name, 0x1 /* LOCALE_WINDOWS */, g_lex_lp)) g_lex_stop = 1;
    return !g_lex_stop;
}

REXAPI BOOL WINAPI rex_EnumSystemLocalesEx(RX_LOCEX fn, DWORD flags, LPARAM lp, LPVOID res)
{
    BOOL r;
    typedef BOOL (WINAPI *PE)(LOCALE_ENUMPROCA, DWORD);
    PE en = (PE)proc9("KERNEL32.DLL", "EnumSystemLocalesA");
    (void)flags; (void)res;
    if (!en) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    rexl_cs_once(&g_lex_init, &g_lex_cs);
    EnterCriticalSection(&g_lex_cs);
    g_lex_fn = fn; g_lex_lp = lp; g_lex_stop = 0;
    r = en(lex_cb, LCID_INSTALLED);
    LeaveCriticalSection(&g_lex_cs);
    return r;
}

int rexsh_product_info(DWORD *type);       /* shimapi10.c: edition of the compatibility mode */
REXAPI BOOL WINAPI rex_GetProductInfo(DWORD a, DWORD b, DWORD c, DWORD d, PDWORD type)
{
    DWORD t = 0;
    (void)a; (void)b; (void)c; (void)d;
    if (!type) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    rexsh_product_info(&t);       /* PRODUCT_UNDEFINED unless a mode names an edition */
    *type = t;
    return TRUE;
}

typedef struct { KAFFINITY Mask; WORD Group; WORD Reserved[3]; } RX_GROUP_AFFINITY;
REXAPI BOOL WINAPI rex_GetThreadGroupAffinity(HANDLE t, RX_GROUP_AFFINITY *ga)
{
    DWORD_PTR pm = 1, sm = 1;
    typedef BOOL (WINAPI *P)(HANDLE, PDWORD_PTR, PDWORD_PTR);
    P f = (P)proc9("KERNEL32.DLL", "GetProcessAffinityMask");
    (void)t;
    if (!ga) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (f) f(GetCurrentProcess(), &pm, &sm);
    memset(ga, 0, sizeof *ga);
    ga->Mask = (KAFFINITY)pm;
    return TRUE;
}

REXAPI DWORD WINAPI rex_GetThreadId(HANDLE t)
{
    typedef LONG (WINAPI *P)(HANDLE, int, PVOID, ULONG, PULONG);
    struct { LONG exitst; PVOID teb; ULONG_PTR pid, tid; KAFFINITY aff; LONG pri, bpri; } tbi;
    P f;
    if (t == GetCurrentThread()) return GetCurrentThreadId();
    f = (P)proc9("NTDLL.DLL", "NtQueryInformationThread");
    if (!f || f(t, 0 /* ThreadBasicInformation */, &tbi, sizeof tbi, NULL) < 0) {
        SetLastError(ERROR_INVALID_HANDLE);
        return 0;
    }
    return (DWORD)tbi.tid;
}

/* IsProcessInJob: shimapi40.c */

DWORD rexps_module_name(HANDLE p, HMODULE m, WCHAR *buf, DWORD n, int base_only);       /* shimapi29.c */
void  rexps_counts(DWORD *nproc, DWORD *nthr);
REXAPI BOOL WINAPI rex_QueryFullProcessImageNameW(HANDLE p, DWORD flags, LPWSTR buf, PDWORD size)
{
    typedef DWORD (WINAPI *P)(HANDLE, HMODULE, LPWSTR, DWORD);
    P f; DWORD n;
    (void)flags;
    if (!buf || !size || !*size) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (p == GetCurrentProcess() || p == (HANDLE)(LONG_PTR)-1)
        n = GetModuleFileNameW(NULL, buf, *size);
    else {
        f = (P)proc9("PSAPI.DLL", "GetModuleFileNameExW");
        n = f ? f(p, NULL, buf, *size) : rexps_module_name(p, NULL, buf, *size, 0);
    }
    if (!n) return FALSE;
    if (n >= *size) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    *size = n;
    return TRUE;
}


/* interrupt time from KUSER_SHARED_DATA (NT): 100 ns units since boot */
REXAPI BOOL WINAPI rex_QueryUnbiasedInterruptTime(PULONGLONG t)
{
    if (!t) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (is_nt()) {
        volatile LONG *ks = (volatile LONG *)0x7FFE0008;   /* Low, High1, High2 */
        LONG hi, lo;
        do { hi = ks[1]; lo = ks[0]; } while (hi != ks[2]);
        *t = ((ULONGLONG)(ULONG)hi << 32) | (ULONG)lo;
    } else {
        *t = (ULONGLONG)GetTickCount() * 10000u;
    }
    return TRUE;
}

REXAPI BOOL WINAPI rex_SetThreadStackGuarantee(PULONG sz)
{
    if (sz) *sz = 0;
    return TRUE;
}

REXAPI HRESULT WINAPI rex_WerRegisterRuntimeExceptionModule(PCWSTR dll, PVOID ctx)
{ (void)dll; (void)ctx; return S_OK; }
REXAPI HRESULT WINAPI rex_WerUnregisterRuntimeExceptionModule(PCWSTR dll, PVOID ctx)
{ (void)dll; (void)ctx; return S_OK; }

REXAPI void WINAPI rex_GetSystemTimePreciseAsFileTime(LPFILETIME ft)
{
    typedef void (WINAPI *P)(LPFILETIME);
    P f = (P)proc9("KERNEL32.DLL", "GetSystemTimeAsFileTime");
    if (f) f(ft); else now9(ft);
}
REXAPI HRESULT WINAPI rex_SetThreadDescription(HANDLE t, PCWSTR d) { (void)t; (void)d; return S_OK; }
REXAPI HRESULT WINAPI rex_GetThreadDescription(HANDLE t, PWSTR *d)
{ (void)t; if (d) *d = NULL; return RX_E_NOTIMPL; }

/* ======================================================================== */
/*  ntdll                                                                   */
/* ======================================================================== */
REXAPI ULONG WINAPI rex_RtlGetLastWin32Error(void) { return GetLastError(); }
REXAPI void WINAPI rex_RtlSetLastWin32Error(ULONG e) { SetLastError(e); }
REXAPI BOOLEAN WINAPI rex_RtlQueryPerformanceCounter(LARGE_INTEGER *c)
{ return (BOOLEAN)(QueryPerformanceCounter(c) ? 1 : 0); }
REXAPI BOOLEAN WINAPI rex_RtlQueryPerformanceFrequency(LARGE_INTEGER *f)
{ return (BOOLEAN)(QueryPerformanceFrequency(f) ? 1 : 0); }

typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } RX_USTR;
REXAPI RXSTATUS WINAPI rex_RtlDuplicateUnicodeString(ULONG flags, const RX_USTR *src, RX_USTR *dst)
{
    /* flags: 1 = NULL-terminate, 2 = allocate even for an empty string */
    USHORT len;
    if (!dst || flags > 3 || (src && (src->Length & 1))) return RX_INVALID_PARAM;
    len = src ? src->Length : 0;
    if (!len && !(flags & 2)) { dst->Length = dst->MaximumLength = 0; dst->Buffer = NULL; return RX_OK; }
    dst->MaximumLength = (USHORT)(len + ((flags & 1) ? sizeof(WCHAR) : 0));
    dst->Buffer = (PWSTR)HeapAlloc(GetProcessHeap(), 0, dst->MaximumLength ? dst->MaximumLength : 2);
    if (!dst->Buffer) return RX_NO_MEMORY;
    if (len) memcpy(dst->Buffer, src->Buffer, len);
    if (flags & 1) dst->Buffer[len / 2] = 0;
    dst->Length = len;
    return RX_OK;
}

/* ---- keyed events -----------------------------------------------------------
 * NtReleaseKeyedEvent(key) blocks until a waiter on key takes the release,
 * NtWaitForKeyedEvent(key) blocks until a release for key arrives.  One
 * process-wide table, a CRITICAL_SECTION and a per-wait event. */
typedef struct rx_kwait { PVOID key; HANDLE ev; int done; int release; struct rx_kwait *next; } RX_KW;
static RX_KW *g_kw; static CRITICAL_SECTION g_kcs; static LONG g_kinit;
#define RX_KEYED_HANDLE ((HANDLE)(LONG_PTR)0x52455858)   /* "REXX" */

static void klock(void)
{
    rexl_cs_once(&g_kinit, &g_kcs);
    EnterCriticalSection(&g_kcs);
}

static DWORD ms_from_timeout(const LARGE_INTEGER *t)
{
    LONGLONG v;
    if (!t) return INFINITE;
    v = t->QuadPart;
    if (v < 0) return (DWORD)((-v) / 10000);
    {   /* absolute */
        FILETIME now; LONGLONG n;
        now9(&now);
        n = ((LONGLONG)now.dwHighDateTime << 32) | now.dwLowDateTime;
        return v > n ? (DWORD)((v - n) / 10000) : 0;
    }
}

REXAPI RXSTATUS WINAPI rex_NtCreateKeyedEvent(PHANDLE h, DWORD access, PVOID attr, ULONG flags)
{
    (void)access; (void)attr; (void)flags;
    if (!h) return RX_INVALID_PARAM;
    *h = RX_KEYED_HANDLE;
    return RX_OK;
}

/* side: 0 = wait, 1 = release */
static RXSTATUS keyed(PVOID key, const LARGE_INTEGER *timeout, int side)
{
    RX_KW me, **pp, *w;
    DWORD r;
    klock();
    for (pp = &g_kw; (w = *pp) != NULL; pp = &w->next)
        if (w->key == key && w->release != side && !w->done) {
            *pp = w->next;           /* pair with the opposite side */
            w->done = 1;
            SetEvent(w->ev);
            LeaveCriticalSection(&g_kcs);
            return RX_OK;
        }
    me.key = key; me.done = 0; me.release = side; me.next = NULL;
    me.ev = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!me.ev) { LeaveCriticalSection(&g_kcs); return RX_NO_MEMORY; }
    for (pp = &g_kw; *pp; pp = &(*pp)->next) ;      /* FIFO */
    *pp = &me;
    LeaveCriticalSection(&g_kcs);
    r = WaitForSingleObject(me.ev, ms_from_timeout(timeout));
    if (r != WAIT_OBJECT_0) {
        klock();
        if (!me.done) {                               /* still queued: withdraw */
            for (pp = &g_kw; *pp; pp = &(*pp)->next)
                if (*pp == &me) { *pp = me.next; break; }
            LeaveCriticalSection(&g_kcs);
            CloseHandle(me.ev);
            return RX_TIMEOUT;
        }
        LeaveCriticalSection(&g_kcs);
        WaitForSingleObject(me.ev, INFINITE);         /* paired meanwhile */
    }
    CloseHandle(me.ev);
    return RX_OK;
}

REXAPI RXSTATUS WINAPI rex_NtWaitForKeyedEvent(HANDLE h, PVOID key, BOOLEAN alertable, const LARGE_INTEGER *t)
{ (void)h; (void)alertable; return keyed(key, t, 0); }
REXAPI RXSTATUS WINAPI rex_NtReleaseKeyedEvent(HANDLE h, PVOID key, BOOLEAN alertable, const LARGE_INTEGER *t)
{ (void)h; (void)alertable; return keyed(key, t, 1); }

/* ======================================================================== */
/*  advapi32                                                                */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_CredReadA(LPCSTR t, DWORD type, DWORD f, PVOID *c)
{ (void)t; (void)type; (void)f; if (c) *c = NULL; SetLastError(ERROR_NOT_FOUND); return FALSE; }
REXAPI BOOL WINAPI rex_CredReadW(LPCWSTR t, DWORD type, DWORD f, PVOID *c)
{ (void)t; (void)type; (void)f; if (c) *c = NULL; SetLastError(ERROR_NOT_FOUND); return FALSE; }
REXAPI BOOL WINAPI rex_CredWriteA(PVOID c, DWORD f)
{ (void)c; (void)f; SetLastError(ERROR_NO_SUCH_LOGON_SESSION); return FALSE; }
REXAPI BOOL WINAPI rex_CredWriteW(PVOID c, DWORD f)
{ (void)c; (void)f; SetLastError(ERROR_NO_SUCH_LOGON_SESSION); return FALSE; }
REXAPI BOOL WINAPI rex_CredDeleteA(LPCSTR t, DWORD type, DWORD f)
{ (void)t; (void)type; (void)f; SetLastError(ERROR_NOT_FOUND); return FALSE; }
REXAPI BOOL WINAPI rex_CredDeleteW(LPCWSTR t, DWORD type, DWORD f)
{ (void)t; (void)type; (void)f; SetLastError(ERROR_NOT_FOUND); return FALSE; }
REXAPI BOOL WINAPI rex_CredEnumerateW(LPCWSTR fl, DWORD f, DWORD *n, PVOID **c)
{ (void)fl; (void)f; if (n) *n = 0; if (c) *c = NULL; SetLastError(ERROR_NOT_FOUND); return FALSE; }
REXAPI void WINAPI rex_CredFree(PVOID p) { (void)p; }

/* ETW: providers register fine and nobody listens */
/* ETW providers: registered with a handle of their own (never 0: Chromium
 * treats a 0 handle as a failed registration); no trace session exists here,
 * so a provider is never enabled and its events go nowhere, as on Windows
 * with no session listening. */
static LONG g_etw_next;
REXAPI ULONG WINAPI rex_EventRegister(const GUID *g, PVOID cb, PVOID ctx, ULONGLONG *h)
{
    (void)cb; (void)ctx;
    if (!g || !h) return ERROR_INVALID_PARAMETER;
    *h = (ULONGLONG)(0x52580000UL + (ULONG)InterlockedIncrement(&g_etw_next));
    return ERROR_SUCCESS;
}
REXAPI ULONG WINAPI rex_EventUnregister(ULONGLONG h) { (void)h; return ERROR_SUCCESS; }
REXAPI ULONG WINAPI rex_EventWrite(ULONGLONG h, const void *d, ULONG n, void *data)
{ (void)h; (void)d; (void)n; (void)data; return ERROR_SUCCESS; }
REXAPI ULONG WINAPI rex_EventWriteTransfer(ULONGLONG h, const void *d, const GUID *a, const GUID *r, ULONG n, void *data)
{ (void)h; (void)d; (void)a; (void)r; (void)n; (void)data; return ERROR_SUCCESS; }
REXAPI BOOLEAN WINAPI rex_EventEnabled(ULONGLONG h, const void *d) { (void)h; (void)d; return FALSE; }
REXAPI BOOLEAN WINAPI rex_EventProviderEnabled(ULONGLONG h, UCHAR l, ULONGLONG k)
{ (void)h; (void)l; (void)k; return FALSE; }
/* provider information (Windows 8): the classes Windows 8 knows are taken -
 * traits and the descriptor type describe events nobody here collects */
REXAPI ULONG WINAPI rex_EventSetInformation(ULONGLONG h, int c, PVOID i, ULONG n)
{
    if (!h) return ERROR_INVALID_HANDLE;
    if (c < 0 || c > 3) return ERROR_NOT_SUPPORTED;     /* BinaryTrackInfo, SetReserved1, SetTraits, UseDescriptorType */
    if (n && !i) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

/* ---- registry helpers --------------------------------------------------- */
#define RRF_RT_REG_NONE_  0x01
#define RRF_RT_REG_SZ_    0x02
#define RRF_RT_REG_EXPAND_SZ_ 0x04
#define RRF_RT_REG_BINARY_ 0x08
#define RRF_RT_REG_DWORD_ 0x10
#define RRF_RT_REG_MULTI_SZ_ 0x20
#define RRF_RT_REG_QWORD_ 0x40
#define RRF_NOEXPAND_     0x10000000
#define RRF_ZEROONFAILURE_ 0x20000000

static DWORD rrf_bit(DWORD type)
{
    switch (type) {
    case REG_NONE: return RRF_RT_REG_NONE_;
    case REG_SZ: return RRF_RT_REG_SZ_;
    case REG_EXPAND_SZ: return RRF_RT_REG_EXPAND_SZ_;
    case REG_BINARY: return RRF_RT_REG_BINARY_;
    case REG_DWORD: return RRF_RT_REG_DWORD_;
    case REG_MULTI_SZ: return RRF_RT_REG_MULTI_SZ_;
    case 11 /* REG_QWORD */: return RRF_RT_REG_QWORD_;
    }
    return 0;
}

REXAPI LONG WINAPI rex_RegGetValueW(HKEY key, LPCWSTR sub, LPCWSTR val, DWORD flags,
                                    LPDWORD ptype, PVOID data, LPDWORD pcb)
{
    HKEY k = key; LONG r; DWORD type = 0, cb, cap = pcb ? *pcb : 0;
    if ((data && !pcb)) return ERROR_INVALID_PARAMETER;
    if (sub && *sub) {
        r = RegOpenKeyExW(key, sub, 0, KEY_QUERY_VALUE, &k);
        if (r != ERROR_SUCCESS) return r;
    }
    cb = cap;
    r = RegQueryValueExW(k, val, NULL, &type, (LPBYTE)data, data ? &cb : &cb);
    if (r == ERROR_SUCCESS || r == ERROR_MORE_DATA) {
        DWORD allowed = flags & 0x0000FFFF;
        DWORD bit = rrf_bit(type);
        /* REG_EXPAND_SZ is returned expanded as REG_SZ unless RRF_NOEXPAND */
        if (type == REG_EXPAND_SZ && !(flags & RRF_NOEXPAND_)) bit = RRF_RT_REG_SZ_;
        if (allowed && allowed != 0xFFFF && !(allowed & bit)) r = ERROR_UNSUPPORTED_TYPE;
    }
    if (r == ERROR_SUCCESS && data && type == REG_EXPAND_SZ && !(flags & RRF_NOEXPAND_)) {
        WCHAR tmp[2048]; DWORD n;
        lstrcpynW(tmp, (LPCWSTR)data, 2048);
        n = ExpandEnvironmentStringsW(tmp, (LPWSTR)data, cap / sizeof(WCHAR));
        if (n * sizeof(WCHAR) > cap) r = ERROR_MORE_DATA;
        cb = n * sizeof(WCHAR);
        type = REG_SZ;
    }
    if (r == ERROR_SUCCESS && data && (type == REG_SZ || type == REG_EXPAND_SZ || type == REG_MULTI_SZ)) {
        /* guarantee termination, as RegGetValue does */
        DWORD wc = cb / sizeof(WCHAR);
        if (wc == 0 || ((LPWSTR)data)[wc - 1] != 0) {
            if ((wc + 1) * sizeof(WCHAR) > cap) r = ERROR_MORE_DATA;
            else { ((LPWSTR)data)[wc] = 0; cb += sizeof(WCHAR); }
        }
    }
    if (r != ERROR_SUCCESS && data && (flags & RRF_ZEROONFAILURE_) && cap) memset(data, 0, cap);
    if (ptype) *ptype = type;
    if (pcb) *pcb = cb;
    if (k != key) RegCloseKey(k);
    return r;
}


REXAPI LONG WINAPI rex_RegSetKeyValueW(HKEY key, LPCWSTR sub, LPCWSTR val, DWORD type, LPCVOID data, DWORD cb)
{
    HKEY k = key; LONG r;
    if (sub && *sub) {
        r = RegCreateKeyExW(key, sub, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL);
        if (r != ERROR_SUCCESS) return r;
    }
    r = RegSetValueExW(k, val, 0, type, (const BYTE *)data, cb);
    if (k != key) RegCloseKey(k);
    return r;
}

REXAPI LONG WINAPI rex_RegDeleteKeyValueW(HKEY key, LPCWSTR sub, LPCWSTR val)
{
    HKEY k = key; LONG r;
    if (sub && *sub) {
        r = RegOpenKeyExW(key, sub, 0, KEY_SET_VALUE, &k);
        if (r != ERROR_SUCCESS) return r;
    }
    r = RegDeleteValueW(k, val);
    if (k != key) RegCloseKey(k);
    return r;
}

static LONG del_tree(HKEY parent, LPCWSTR sub, int depth)
{
    HKEY k; LONG r; WCHAR name[256]; DWORD n;
    if (depth > 64) return ERROR_INVALID_PARAMETER;
    r = RegOpenKeyExW(parent, sub, 0, KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE | KEY_SET_VALUE | DELETE, &k);
    if (r != ERROR_SUCCESS) return r;
    for (;;) {
        n = 256;
        if (RegEnumKeyExW(k, 0, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        r = del_tree(k, name, depth + 1);
        if (r != ERROR_SUCCESS) { RegCloseKey(k); return r; }
    }
    RegCloseKey(k);
    return RegDeleteKeyW(parent, sub);
}

REXAPI LONG WINAPI rex_RegDeleteTreeW(HKEY key, LPCWSTR sub)
{
    if (sub && *sub) return del_tree(key, sub, 0);
    {   /* no subkey: empty the key itself (subkeys and values) */
        WCHAR name[256]; DWORD n; LONG r;
        for (;;) {
            n = 256;
            if (RegEnumKeyExW(key, 0, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
            if ((r = del_tree(key, name, 1)) != ERROR_SUCCESS) return r;
        }
        for (;;) {
            n = 256;
            if (RegEnumValueW(key, 0, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
            if ((r = RegDeleteValueW(key, name)) != ERROR_SUCCESS) return r;
        }
    }
    return ERROR_SUCCESS;
}

REXAPI LONG WINAPI rex_RegDeleteTreeA(HKEY key, LPCSTR sub)
{
    WCHAR w[512];
    if (!sub) return rex_RegDeleteTreeW(key, NULL);
    MultiByteToWideChar(CP_ACP, 0, sub, -1, w, 512);
    return rex_RegDeleteTreeW(key, w);
}

/* no Kernel Transaction Manager: the operation simply is not transacted */
REXAPI LONG WINAPI rex_RegCreateKeyTransactedW(HKEY key, LPCWSTR sub, DWORD res, LPWSTR cls, DWORD opt,
                                               REGSAM sam, LPSECURITY_ATTRIBUTES sa, PHKEY out,
                                               LPDWORD disp, HANDLE tx, PVOID ext)
{
    (void)tx; (void)ext;
    return RegCreateKeyExW(key, sub, res, cls, opt, sam, sa, out, disp);
}

REXAPI LONG WINAPI rex_RegOpenKeyTransactedW(HKEY key, LPCWSTR sub, DWORD opt, REGSAM sam, PHKEY out,
                                             HANDLE tx, PVOID ext)
{
    (void)tx; (void)ext;
    return RegOpenKeyExW(key, sub, opt, sam, out);
}

REXAPI LONG WINAPI rex_RegDeleteKeyTransactedW(HKEY key, LPCWSTR sub, REGSAM sam, DWORD res,
                                               HANDLE tx, PVOID ext)
{
    (void)sam; (void)res; (void)tx; (void)ext;
    return RegDeleteKeyW(key, sub);
}

/* ktmw32: no transactions on this system */
REXAPI HANDLE WINAPI rex_CreateTransaction(PVOID sa, LPGUID uow, DWORD opt, DWORD iso, DWORD isof,
                                           DWORD timeout, LPWSTR desc)
{
    (void)sa; (void)uow; (void)opt; (void)iso; (void)isof; (void)timeout; (void)desc;
    SetLastError(ERROR_NOT_SUPPORTED);
    return INVALID_HANDLE_VALUE;
}
REXAPI BOOL WINAPI rex_CommitTransaction(HANDLE t) { (void)t; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
REXAPI BOOL WINAPI rex_RollbackTransaction(HANDLE t) { (void)t; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }

/* ======================================================================== */
/*  crypt32: CryptBinaryToString                                            */
/* ======================================================================== */
#define CRYPT_STRING_BASE64HEADER_ 0x0
#define CRYPT_STRING_BASE64_       0x1
#define CRYPT_STRING_BINARY_       0x2
#define CRYPT_STRING_BASE64REQUESTHEADER_ 0x3
#define CRYPT_STRING_HEX_          0x4
#define CRYPT_STRING_HEXASCII_     0x5
#define CRYPT_STRING_BASE64X509CRLHEADER_ 0x9
#define CRYPT_STRING_HEXADDR_      0xa
#define CRYPT_STRING_HEXASCIIADDR_ 0xb
#define CRYPT_STRING_HEXRAW_       0xc
#define CRYPT_STRING_NOCRLF_       0x40000000
#define CRYPT_STRING_NOCR_         0x80000000

/* produces the text into out (if room) as WCHAR or char; returns the length
 * without terminator, or -1 for an unsupported format */
static int b2s(const BYTE *p, DWORD n, DWORD flags, void *out, DWORD cap, int wide)
{
    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    static const char hx[] = "0123456789abcdef";
    DWORD fmt = flags & 0xFFFF, i; int len = 0, col = 0;
    int nocrlf = (flags & CRYPT_STRING_NOCRLF_) != 0, nocr = (flags & CRYPT_STRING_NOCR_) != 0;
    const char *hdr = NULL, *ftr = NULL;
#define PUTC(c) do { if (out && (DWORD)len < cap) { if (wide) ((WCHAR *)out)[len] = (WCHAR)(unsigned char)(c); \
                     else ((char *)out)[len] = (char)(c); } len++; } while (0)
#define PUTNL() do { if (!nocrlf) { if (!nocr) PUTC('\r'); PUTC('\n'); } } while (0)
#define PUTS(s) do { const char *q_ = (s); while (*q_) { PUTC(*q_); q_++; } } while (0)
    switch (fmt) {
    case CRYPT_STRING_BASE64HEADER_:
        hdr = "-----BEGIN CERTIFICATE-----"; ftr = "-----END CERTIFICATE-----"; break;
    case CRYPT_STRING_BASE64REQUESTHEADER_:
        hdr = "-----BEGIN NEW CERTIFICATE REQUEST-----"; ftr = "-----END NEW CERTIFICATE REQUEST-----"; break;
    case CRYPT_STRING_BASE64X509CRLHEADER_:
        hdr = "-----BEGIN X509 CRL-----"; ftr = "-----END X509 CRL-----"; break;
    case CRYPT_STRING_BASE64_: case CRYPT_STRING_HEX_: case CRYPT_STRING_HEXRAW_:
    case CRYPT_STRING_HEXASCII_: case CRYPT_STRING_HEXADDR_: case CRYPT_STRING_HEXASCIIADDR_:
    case CRYPT_STRING_BINARY_:
        break;
    default:
        return -1;
    }
    if (fmt == CRYPT_STRING_BINARY_) {
        for (i = 0; i < n; i++) PUTC(p[i]);
        return len;
    }
    if (fmt == CRYPT_STRING_HEXRAW_) {
        for (i = 0; i < n; i++) { PUTC(hx[p[i] >> 4]); PUTC(hx[p[i] & 15]); }
        PUTNL();
        return len;
    }
    if (fmt != CRYPT_STRING_BASE64_ && fmt != CRYPT_STRING_BASE64HEADER_ &&
        fmt != CRYPT_STRING_BASE64REQUESTHEADER_ && fmt != CRYPT_STRING_BASE64X509CRLHEADER_) {
        /* HEX family: 16 bytes per line, "xx xx ... " */
        for (i = 0; i < n; i++) {
            if (i % 16 == 0 && (fmt == CRYPT_STRING_HEXADDR_ || fmt == CRYPT_STRING_HEXASCIIADDR_)) {
                PUTC(hx[(i >> 12) & 15]); PUTC(hx[(i >> 8) & 15]); PUTC(hx[(i >> 4) & 15]); PUTC(hx[i & 15]);
                PUTC(' '); PUTC(' '); PUTC(' '); PUTC(' ');
            }
            PUTC(hx[p[i] >> 4]); PUTC(hx[p[i] & 15]);
            if (i % 16 == 7) { PUTC(' '); PUTC(' '); }
            else if (i % 16 != 15 && i + 1 < n) PUTC(' ');
            if (i % 16 == 15 || i + 1 == n) {
                if (fmt == CRYPT_STRING_HEXASCII_ || fmt == CRYPT_STRING_HEXASCIIADDR_) {
                    DWORD s = i - i % 16, j;
                    PUTC(' '); PUTC(' ');
                    for (j = s; j <= i; j++) PUTC(p[j] >= 0x20 && p[j] < 0x7f ? p[j] : '.');
                }
                PUTNL();
            }
        }
        return len;
    }
    if (hdr) { PUTS(hdr); PUTNL(); }
    for (i = 0; i < n; i += 3) {
        DWORD v = (DWORD)p[i] << 16;
        if (i + 1 < n) v |= (DWORD)p[i + 1] << 8;
        if (i + 2 < n) v |= p[i + 2];
        PUTC(b64[(v >> 18) & 63]); PUTC(b64[(v >> 12) & 63]);
        PUTC(i + 1 < n ? b64[(v >> 6) & 63] : '=');
        PUTC(i + 2 < n ? b64[v & 63] : '=');
        col += 4;
        if (col == 64 && i + 3 < n) { PUTNL(); col = 0; }
    }
    PUTNL();
    if (ftr) { PUTS(ftr); PUTNL(); }
#undef PUTC
#undef PUTNL
#undef PUTS
    return len;
}

static BOOL b2s_api(const BYTE *p, DWORD n, DWORD flags, void *out, DWORD *pcch, int wide)
{
    int len;
    if (!pcch || (!p && n)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    len = b2s(p, n, flags, NULL, 0, wide);
    if (len < 0) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!out) { *pcch = (DWORD)len + 1; return TRUE; }
    if (*pcch < (DWORD)len + 1) { *pcch = (DWORD)len + 1; SetLastError(ERROR_MORE_DATA); return FALSE; }
    b2s(p, n, flags, out, *pcch, wide);
    if (wide) ((WCHAR *)out)[len] = 0; else ((char *)out)[len] = 0;
    *pcch = (DWORD)len;
    return TRUE;
}

REXAPI BOOL WINAPI rex_CryptBinaryToStringW(const BYTE *p, DWORD n, DWORD flags, LPWSTR out, DWORD *pcch)
{ return b2s_api(p, n, flags, out, pcch, 1); }
REXAPI BOOL WINAPI rex_CryptBinaryToStringA(const BYTE *p, DWORD n, DWORD flags, LPSTR out, DWORD *pcch)
{ return b2s_api(p, n, flags, out, pcch, 0); }

/* ======================================================================== */
/*  bcrypt: RNG and hashes                                                  */
/* ======================================================================== */
#include "rexhash.h"

typedef struct { DWORD magic; int alg; DWORD flags; } RX_BALG;   /* alg: 0 RNG, else hash id */
typedef struct { DWORD magic; int alg; int hmac; RXH_CTX c; BYTE key[128]; DWORD klen; } RX_BHASH;
#define RX_ALG_MAGIC  0x41584552   /* "REXA" */
#define RX_HASH_MAGIC 0x48584552   /* "REXH" */
static RX_BALG g_sysrng = { RX_ALG_MAGIC, 0, 0 };

static int alg_from_name(LPCWSTR n)
{
    static const struct { const char *s; int id; } t[] = {
        { "RNG", 0 }, { "FIPS186DSARNG", 0 }, { "DUALECRNG", 0 },
        { "SHA1", RXH_SHA1 }, { "SHA256", RXH_SHA256 }, { "SHA384", RXH_SHA384 },
        { "SHA512", RXH_SHA512 }, { "MD5", RXH_MD5 } };
    int i, j;
    if (!n) return -1;
    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++) {
        for (j = 0; t[i].s[j] && n[j] && (WCHAR)up9(n[j]) == (WCHAR)t[i].s[j]; j++) ;
        if (!t[i].s[j] && !n[j]) return t[i].id;
    }
    return -1;
}

/*
 * Software random generator for systems without CryptoAPI (NT 3.1 / 3.5,
 * Windows 95 before OSR2): SHA-256 over a 32-byte key and a counter, the
 * key re-derived after every request (so earlier output cannot be
 * recomputed from a later state).  The key starts from a hash of what such
 * a system exposes that differs between machines, boots and moments - the
 * kernel's performance / time-of-day / process tables, memory status,
 * cursor, clocks, ids and addresses - plus timing jitter of the
 * performance counter; every request stirs in fresh counter and clock
 * readings.  This is the approach of pre-CryptoAPI software (and of the
 * kernel pools of the time); it is not a hardware or OS entropy source, which
 * these systems do not have.
 */
static CRITICAL_SECTION g_rng_cs;
static int g_rng_cs_ok = 0;
static BYTE g_rng_key[32];
static DWORD g_rng_ctr[2];
static int g_rng_seeded = 0;
void rexsh_rng_init(void) { InitializeCriticalSection(&g_rng_cs); g_rng_cs_ok = 1; }

static void rng_stir(RXH_CTX *c)
{
    LARGE_INTEGER q; DWORD t; SYSTEMTIME st; POINT pt; MEMORYSTATUS ms;
    DWORD ids[4]; int i;
    QueryPerformanceCounter(&q); rxh_update(c, (const BYTE *)&q, sizeof q);
    t = GetTickCount(); rxh_update(c, (const BYTE *)&t, sizeof t);
    GetSystemTime(&st); rxh_update(c, (const BYTE *)&st, sizeof st);
    if (GetCursorPos(&pt)) rxh_update(c, (const BYTE *)&pt, sizeof pt);
    ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms); rxh_update(c, (const BYTE *)&ms, sizeof ms);
    ids[0] = GetCurrentProcessId(); ids[1] = GetCurrentThreadId();
    ids[2] = (DWORD)(ULONG_PTR)&q; ids[3] = (DWORD)(ULONG_PTR)c;
    rxh_update(c, (const BYTE *)ids, sizeof ids);
    /* jitter: the counter's low bits around short, cache- and
     * interrupt-sensitive loops */
    for (i = 0; i < 24; i++) {
        LARGE_INTEGER a, b; volatile DWORD x = (DWORD)i; int k;
        QueryPerformanceCounter(&a);
        for (k = 0; k < 64 + i * 13; k++) x = x * 1103515245u + 12345u;
        QueryPerformanceCounter(&b);
        b.LowPart -= a.LowPart; b.LowPart ^= x;
        rxh_update(c, (const BYTE *)&b.LowPart, sizeof b.LowPart);
    }
}

static void rng_seed(RXH_CTX *c)
{
    typedef LONG (WINAPI *PQ)(ULONG, PVOID, ULONG, PULONG);
    PQ qs = (PQ)proc9("NTDLL.DLL", "NtQuerySystemInformation");
    char tmp[MAX_PATH]; DWORD n;
    LPSTR env;
    if (qs) {
        static const ULONG cls[] = { 2 /* performance */, 3 /* time of day */, 5 /* processes */ };
        int i;
        for (i = 0; i < 3; i++) {
            ULONG sz = cls[i] == 5 ? 0x20000 : 0x400, got = 0;
            BYTE *b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, sz);
            if (!b) continue;
            if (qs(cls[i], b, sz, &got) >= 0) rxh_update(c, b, got && got <= sz ? got : sz);
            HeapFree(GetProcessHeap(), 0, b);
        }
    }
    n = GetModuleFileNameA(NULL, tmp, sizeof tmp); rxh_update(c, (const BYTE *)tmp, n);
    n = GetCurrentDirectoryA(sizeof tmp, tmp); if (n < sizeof tmp) rxh_update(c, (const BYTE *)tmp, n);
    {   /* NT 3.1 exports GetEnvironmentStrings only (no A / Free) */
        typedef LPSTR (WINAPI *PG)(void);
        typedef BOOL (WINAPI *PF)(LPSTR);
        PG ge = (PG)proc9("KERNEL32.DLL", "GetEnvironmentStringsA");
        PF fe = (PF)proc9("KERNEL32.DLL", "FreeEnvironmentStringsA");
        if (!ge) ge = (PG)proc9("KERNEL32.DLL", "GetEnvironmentStrings");
        env = ge ? ge() : NULL;
        if (env) {
            DWORD L = 0;
            while (L < 32768 && (env[L] || env[L + 1])) L++;
            rxh_update(c, (const BYTE *)env, L);
            if (fe) fe(env);
        }
    }
    { DWORD vsn = 0, mc, fl; char vol[4] = "C:\\";
      GetWindowsDirectoryA(tmp, sizeof tmp); vol[0] = tmp[0];
      if (GetVolumeInformationA(vol, NULL, 0, &vsn, &mc, &fl, NULL, 0)) rxh_update(c, (const BYTE *)&vsn, sizeof vsn); }
    rng_stir(c);
}

BOOL rexsh_soft_random(BYTE *buf, ULONG n)
{
    RXH_CTX c; BYTE d[32];
    if (!buf && n) return FALSE;
    if (g_rng_cs_ok) EnterCriticalSection(&g_rng_cs);
    rxh_init(&c, RXH_SHA256);
    rxh_update(&c, g_rng_key, sizeof g_rng_key);
    if (!g_rng_seeded) rng_seed(&c);
    rng_stir(&c);
    rxh_final(&c, g_rng_key);
    g_rng_seeded = 1;
    while (n) {
        ULONG k = n < 32 ? n : 32;
        if (++g_rng_ctr[0] == 0) g_rng_ctr[1]++;
        rxh_init(&c, RXH_SHA256);
        rxh_update(&c, g_rng_key, sizeof g_rng_key);
        rxh_update(&c, (const BYTE *)"out", 3);
        rxh_update(&c, (const BYTE *)g_rng_ctr, sizeof g_rng_ctr);
        rxh_final(&c, d);
        memcpy(buf, d, k); buf += k; n -= k;
    }
    rxh_init(&c, RXH_SHA256);
    rxh_update(&c, g_rng_key, sizeof g_rng_key);
    rxh_update(&c, (const BYTE *)"key", 3);
    rxh_update(&c, (const BYTE *)g_rng_ctr, sizeof g_rng_ctr);
    rxh_final(&c, g_rng_key);
    memset(d, 0, sizeof d);
    if (g_rng_cs_ok) LeaveCriticalSection(&g_rng_cs);
    return TRUE;
}

static int sys_random(BYTE *buf, ULONG n)
{
    typedef BOOLEAN (WINAPI *PRG)(PVOID, ULONG);
    typedef BOOL (WINAPI *PAC)(ULONG_PTR *, LPCSTR, LPCSTR, DWORD, DWORD);
    typedef BOOL (WINAPI *PGR)(ULONG_PTR, DWORD, BYTE *);
    typedef BOOL (WINAPI *PRC)(ULONG_PTR, DWORD);
    PRG rg = (PRG)proc9("ADVAPI32.DLL", "SystemFunction036");
    PAC ac; PGR gr; PRC rc; ULONG_PTR prov = 0; BOOL ok = FALSE;
    if (rg && rg(buf, n)) return 1;
    ac = (PAC)proc9("ADVAPI32.DLL", "CryptAcquireContextA");
    gr = (PGR)proc9("ADVAPI32.DLL", "CryptGenRandom");
    rc = (PRC)proc9("ADVAPI32.DLL", "CryptReleaseContext");
    if (ac && gr && ac(&prov, NULL, NULL, 1 /* PROV_RSA_FULL */, 0xF0000000 /* VERIFYCONTEXT */)) {
        ok = gr(prov, n, buf);
        if (rc) rc(prov, 0);
    }
    if (!ok) ok = rexsh_soft_random(buf, n);     /* no CryptoAPI */
    return ok;
}

REXAPI RXSTATUS WINAPI rex_BCryptOpenAlgorithmProvider(PVOID *ph, LPCWSTR id, LPCWSTR impl, ULONG flags)
{
    RX_BALG *a; int alg = alg_from_name(id);
    (void)impl;
    if (!ph) return RX_INVALID_PARAM;
    if (alg < 0) return RX_NOT_FOUND;
    a = (RX_BALG *)HeapAlloc(GetProcessHeap(), 0, sizeof *a);
    if (!a) return RX_NO_MEMORY;
    a->magic = RX_ALG_MAGIC; a->alg = alg; a->flags = flags;
    *ph = a;
    return RX_OK;
}

REXAPI RXSTATUS WINAPI rex_BCryptCloseAlgorithmProvider(PVOID h, ULONG flags)
{
    RX_BALG *a = (RX_BALG *)h;
    (void)flags;
    if (!a || a->magic != RX_ALG_MAGIC) return RX_INVALID_PARAM;
    if (a != &g_sysrng) { a->magic = 0; HeapFree(GetProcessHeap(), 0, a); }
    return RX_OK;
}

REXAPI RXSTATUS WINAPI rex_BCryptGenRandom(PVOID h, PUCHAR buf, ULONG n, ULONG flags)
{
    RX_BALG *a = (RX_BALG *)h;
    if (!buf && n) return RX_INVALID_PARAM;
    if (!(flags & 2 /* USE_SYSTEM_PREFERRED_RNG */) && (!a || a->magic != RX_ALG_MAGIC || a->alg != 0))
        return RX_INVALID_PARAM;
    if (!n) return RX_OK;
    return sys_random(buf, n) ? RX_OK : RX_NOT_SUPPORTED;
}

static void hmac_pad(RX_BHASH *h, BYTE x)
{
    BYTE pad[128]; DWORD i, bs = rxh_block(h->alg);
    for (i = 0; i < bs; i++) pad[i] = (BYTE)((i < h->klen ? h->key[i] : 0) ^ x);
    rxh_update(&h->c, pad, bs);
}

REXAPI RXSTATUS WINAPI rex_BCryptCreateHash(PVOID halg, PVOID *ph, PUCHAR obj, ULONG cbobj,
                                            PUCHAR secret, ULONG cbsecret, ULONG flags)
{
    RX_BALG *a = (RX_BALG *)halg; RX_BHASH *h;
    (void)obj; (void)cbobj; (void)flags;
    if (!a || a->magic != RX_ALG_MAGIC || a->alg == 0 || !ph) return RX_INVALID_PARAM;
    h = (RX_BHASH *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *h);
    if (!h) return RX_NO_MEMORY;
    h->magic = RX_HASH_MAGIC; h->alg = a->alg;
    h->hmac = (a->flags & 8 /* BCRYPT_ALG_HANDLE_HMAC_FLAG */) != 0;
    if (h->hmac) {
        DWORD bs = rxh_block(h->alg);
        if (cbsecret > bs) {
            RXH_CTX k; rxh_init(&k, h->alg); rxh_update(&k, secret, cbsecret);
            rxh_final(&k, h->key); h->klen = rxh_size(h->alg);
        } else { if (cbsecret) memcpy(h->key, secret, cbsecret); h->klen = cbsecret; }
    }
    rxh_init(&h->c, h->alg);
    if (h->hmac) hmac_pad(h, 0x36);
    *ph = h;
    return RX_OK;
}

REXAPI RXSTATUS WINAPI rex_BCryptHashData(PVOID hh, PUCHAR p, ULONG n, ULONG flags)
{
    RX_BHASH *h = (RX_BHASH *)hh;
    (void)flags;
    if (!h || h->magic != RX_HASH_MAGIC || (!p && n)) return RX_INVALID_PARAM;
    rxh_update(&h->c, p, n);
    return RX_OK;
}

REXAPI RXSTATUS WINAPI rex_BCryptFinishHash(PVOID hh, PUCHAR out, ULONG n, ULONG flags)
{
    RX_BHASH *h = (RX_BHASH *)hh; BYTE d[64];
    (void)flags;
    if (!h || h->magic != RX_HASH_MAGIC || !out) return RX_INVALID_PARAM;
    if (n != rxh_size(h->alg)) return RX_INVALID_PARAM;
    rxh_final(&h->c, d);
    if (h->hmac) {
        rxh_init(&h->c, h->alg);
        hmac_pad(h, 0x5c);
        rxh_update(&h->c, d, n);
        rxh_final(&h->c, d);
    }
    memcpy(out, d, n);
    return RX_OK;
}

REXAPI RXSTATUS WINAPI rex_BCryptDestroyHash(PVOID hh)
{
    RX_BHASH *h = (RX_BHASH *)hh;
    if (!h || h->magic != RX_HASH_MAGIC) return RX_INVALID_PARAM;
    h->magic = 0;
    HeapFree(GetProcessHeap(), 0, h);
    return RX_OK;
}

REXAPI RXSTATUS WINAPI rex_BCryptHash(PVOID halg, PUCHAR secret, ULONG cbs, PUCHAR in, ULONG cbin,
                                      PUCHAR out, ULONG cbout)
{
    PVOID h; RXSTATUS s = rex_BCryptCreateHash(halg, &h, NULL, 0, secret, cbs, 0);
    if (s < 0) return s;
    s = rex_BCryptHashData(h, in, cbin, 0);
    if (s >= 0) s = rex_BCryptFinishHash(h, out, cbout, 0);
    rex_BCryptDestroyHash(h);
    return s;
}

/* BCryptGetProperty: the two properties hash users ask for */
REXAPI RXSTATUS WINAPI rex_BCryptGetProperty(PVOID obj, LPCWSTR prop, PUCHAR out, ULONG cb,
                                             ULONG *res, ULONG flags)
{
    static const WCHAR hl[] = { 'H','a','s','h','D','i','g','e','s','t','L','e','n','g','t','h',0 };
    static const WCHAR ol[] = { 'O','b','j','e','c','t','L','e','n','g','t','h',0 };
    static const WCHAR bl[] = { 'H','a','s','h','B','l','o','c','k','L','e','n','g','t','h',0 };
    int alg; DWORD v;
    (void)flags;
    if (!obj || !prop) return RX_INVALID_PARAM;
    if (((RX_BALG *)obj)->magic == RX_ALG_MAGIC) alg = ((RX_BALG *)obj)->alg;
    else if (((RX_BHASH *)obj)->magic == RX_HASH_MAGIC) alg = ((RX_BHASH *)obj)->alg;
    else return RX_INVALID_PARAM;
    if (!lstrcmpW(prop, hl) && alg) v = rxh_size(alg);
    else if (!lstrcmpW(prop, bl) && alg) v = rxh_block(alg);
    else if (!lstrcmpW(prop, ol)) v = 16;            /* we keep our own state */
    else return RX_NOT_SUPPORTED;
    if (res) *res = sizeof v;
    if (!out) return RX_OK;
    if (cb < sizeof v) return RX_BUFFER_SMALL;
    memcpy(out, &v, sizeof v);
    return RX_OK;
}

/* ======================================================================== */
/*  shell32                                                                 */
/* ======================================================================== */
typedef struct { DWORD d1; WORD d2, d3; BYTE d4[8]; } RX_GUID;
static const struct { RX_GUID g; int csidl; const char *suffix; } g_kf[] = {
    { { 0x3EB685DB, 0x65F9, 0x4CF6, { 0xA0,0x3A,0xE3,0xEF,0x65,0x72,0x9F,0x3D } }, 0x1a, NULL },  /* RoamingAppData */
    { { 0xF1B32785, 0x6FBA, 0x4FCF, { 0x9D,0x55,0x7B,0x8E,0x7F,0x15,0x70,0x91 } }, 0x1c, NULL },  /* LocalAppData */
    { { 0xA520A1A4, 0x1780, 0x4FF6, { 0xBD,0x18,0x16,0x73,0x43,0xC5,0xAF,0x16 } }, 0x1c, NULL },  /* LocalAppDataLow */
    { { 0xFDD39AD0, 0x238F, 0x46AF, { 0xAD,0xB4,0x6C,0x85,0x48,0x03,0x69,0xC7 } }, 0x05, NULL },  /* Documents */
    { { 0xB4BFCC3A, 0xDB2C, 0x424C, { 0xB0,0x29,0x7F,0xE9,0x9A,0x87,0xC6,0x41 } }, 0x10, NULL },  /* Desktop */
    { { 0x374DE290, 0x123F, 0x4565, { 0x91,0x64,0x39,0xC4,0x92,0x5E,0x46,0x7B } }, 0x05, "Downloads" }, /* Downloads */
    { { 0x62AB5D82, 0xFDC1, 0x4DC3, { 0xA9,0xDD,0x07,0x0D,0x1D,0x49,0x5D,0x97 } }, 0x23, NULL },  /* ProgramData */
    { { 0x905E63B6, 0xC1BF, 0x494E, { 0xB2,0x9C,0x65,0xB7,0x32,0xD3,0xD2,0x1A } }, 0x26, NULL },  /* ProgramFiles */
    { { 0x7C5A40EF, 0xA0FB, 0x4BFC, { 0x87,0x4A,0xC0,0xF2,0xE0,0xB9,0xFA,0x8E } }, 0x26, NULL },  /* ProgramFilesX86 */
    { { 0x6365D5A7, 0x0F0D, 0x45E5, { 0x87,0xF6,0x0D,0xA5,0x6B,0x6A,0x4F,0x7D } }, 0x2b, NULL },  /* ProgramFilesCommon */
    { { 0x1AC14E77, 0x02E7, 0x4E5D, { 0xB7,0x44,0x2E,0xB1,0xAE,0x51,0x98,0xB7 } }, 0x25, NULL },  /* System */
    { { 0xD65231B0, 0xB2F1, 0x4857, { 0xA4,0xCE,0xA8,0xE7,0xC6,0xEA,0x7D,0x27 } }, 0x25, NULL },  /* SystemX86 */
    { { 0xF38BF404, 0x1D43, 0x42F2, { 0x93,0x05,0x67,0xDE,0x0B,0x28,0xFC,0x23 } }, 0x24, NULL },  /* Windows */
    { { 0x5E6C858F, 0x0E22, 0x4760, { 0x9A,0xFE,0xEA,0x33,0x17,0xB6,0x71,0x73 } }, 0x28, NULL },  /* Profile */
    { { 0x33E28130, 0x4E1E, 0x4676, { 0x83,0x5A,0x98,0x39,0x5C,0x3B,0xC3,0xBB } }, 0x27, NULL },  /* Pictures */
    { { 0x4BD8D571, 0x6D19, 0x48D3, { 0xBE,0x97,0x42,0x22,0x20,0x08,0x0E,0x43 } }, 0x0d, NULL },  /* Music */
    { { 0x18989B1D, 0x99B5, 0x455B, { 0x84,0x1C,0xAB,0x7C,0x74,0xE4,0xDD,0xFC } }, 0x0e, NULL },  /* Videos */
    { { 0xA77F5D77, 0x2E2B, 0x44C3, { 0xA6,0xA2,0xAB,0xA6,0x01,0x05,0x4A,0x51 } }, 0x02, NULL },  /* Programs */
    { { 0x625B53C3, 0xAB48, 0x4EC1, { 0xBA,0x1F,0xA1,0xEF,0x41,0x46,0xFC,0x19 } }, 0x0b, NULL },  /* StartMenu */
    { { 0xB97D20BB, 0xF46A, 0x4C97, { 0xBA,0x10,0x5E,0x36,0x08,0x43,0x08,0x54 } }, 0x07, NULL },  /* Startup */
    { { 0xFD228CB7, 0xAE11, 0x4AE3, { 0x86,0x4C,0x16,0xF3,0x91,0x0A,0xB8,0xFE } }, 0x14, NULL },  /* Fonts */
    { { 0x1777F761, 0x68AD, 0x4D8A, { 0x87,0xBD,0x30,0xB7,0x59,0xFA,0x33,0xDD } }, 0x06, NULL },  /* Favorites */
    { { 0x352481E8, 0x33BE, 0x4251, { 0xBA,0x85,0x60,0x07,0xCA,0xED,0xCF,0x9D } }, 0x20, NULL },  /* InternetCache */
    { { 0x2B0F765D, 0xC0E9, 0x4171, { 0x90,0x8E,0x08,0xA6,0x11,0xB8,0x4F,0xF6 } }, 0x21, NULL },  /* Cookies */
    { { 0xD9DC8A3B, 0xB784, 0x432E, { 0xA7,0x81,0x5A,0x11,0x30,0xA7,0x59,0x63 } }, 0x22, NULL },  /* History */
    { { 0xA63293E8, 0x664E, 0x48DB, { 0xA0,0x79,0xDF,0x75,0x9E,0x05,0x09,0xF7 } }, 0x15, NULL },  /* Templates */
    { { 0x8983036C, 0x27C0, 0x404B, { 0x8F,0x08,0x10,0x2D,0x10,0xDC,0xFD,0x74 } }, 0x09, NULL },  /* SendTo */
    { { 0xAE50C081, 0xEBD2, 0x438A, { 0x86,0x55,0x8A,0x09,0x2E,0x34,0x98,0x7A } }, 0x08, NULL },  /* Recent */
    { { 0xC4AA340D, 0xF20F, 0x4863, { 0xAF,0xEF,0xF8,0x7E,0xF2,0xE6,0xBA,0x25 } }, 0x19, NULL },  /* PublicDesktop */
    { { 0xED4824AF, 0xDCE4, 0x45A8, { 0x81,0xE2,0xFC,0x79,0x65,0x08,0x36,0x34 } }, 0x2e, NULL },  /* PublicDocuments */
    { { 0x0139D44E, 0x6AFE, 0x49F2, { 0x86,0x90,0x3D,0xAF,0xCA,0xE6,0xFF,0xB8 } }, 0x17, NULL },  /* CommonPrograms */
    { { 0xA4115719, 0xD62E, 0x491D, { 0xAA,0x7C,0xE7,0x4B,0x8B,0xE3,0xB0,0x67 } }, 0x16, NULL },  /* CommonStartMenu */
    { { 0x82A5EA35, 0xD9CD, 0x47C5, { 0x96,0x29,0xE1,0x5D,0x2F,0x71,0x4E,0x6E } }, 0x18, NULL },  /* CommonStartup */
    { { 0x8AD10C31, 0x2ADB, 0x4296, { 0xA8,0xF7,0xE4,0x70,0x12,0x32,0xC9,0x72 } }, 0x38, NULL },  /* ResourceDir */
    { { 0x3D644C9B, 0x1FB8, 0x4F30, { 0x9B,0x45,0xF6,0x70,0x23,0x5F,0x79,0xC0 } }, 0x2f, NULL },  /* PublicGameTasks? -> CommonAdminTools */
};

int rexsh_folder_fallback(int csidl, int create, char *out);   /* shimapi10.c */
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                    /* shimapi11.c */

static int folder_path(int csidl, int create, WCHAR *out)
{
    char a[MAX_PATH];
    typedef HRESULT (WINAPI *PF)(HWND, int, HANDLE, DWORD, LPWSTR);
    typedef BOOL (WINAPI *PS)(HWND, LPWSTR, int, BOOL);
    PF f = (PF)proc9("SHELL32.DLL", "SHGetFolderPathW");
    PS s;
    if (create) csidl |= 0x8000;     /* CSIDL_FLAG_CREATE */
    if (!f) f = (PF)proc9("SHFOLDER.DLL", "SHGetFolderPathW");
    if (f && f(NULL, csidl, NULL, 0, out) == S_OK) return 1;
    s = (PS)proc9("SHELL32.DLL", "SHGetSpecialFolderPathW");
    if (s && s(NULL, out, csidl & 0xFF, create)) return 1;
    if ((csidl & 0xFF) == 0x28) {    /* CSIDL_PROFILE on systems without it */
        DWORD n = GetEnvironmentVariableW(L"USERPROFILE", out, MAX_PATH);
        if (n && n < MAX_PATH) return 1;
    }
    if (rexsh_folder_fallback(csidl, create, a)) {
        MultiByteToWideChar(CP_ACP, 0, a, -1, out, MAX_PATH);
        return 1;
    }
    return 0;
}

REXAPI HRESULT WINAPI rex_SHGetKnownFolderPath(const RX_GUID *id, DWORD flags, HANDLE tok, PWSTR *out)
{
    WCHAR path[MAX_PATH + 32]; int i, n, create = (flags & 0x8000) != 0;
    (void)tok;
    if (!out) return RX_E_INVALIDARG;
    *out = NULL;
    if (!id) return RX_E_INVALIDARG;
    for (i = 0; i < (int)(sizeof g_kf / sizeof g_kf[0]); i++)
        if (!memcmp(&g_kf[i].g, id, sizeof(RX_GUID))) break;
    if (i == (int)(sizeof g_kf / sizeof g_kf[0])) return (HRESULT)0x80070002L;  /* not found */
    if (!folder_path(g_kf[i].csidl, create && !g_kf[i].suffix, path)) return RX_E_FAIL;
    if (g_kf[i].suffix) {
        int L = lstrlenW(path); const char *s = g_kf[i].suffix;
        if (L && path[L - 1] != '\\') path[L++] = '\\';
        while (*s && L < MAX_PATH) path[L++] = (WCHAR)*s++;
        path[L] = 0;
        if (create) CreateDirectoryW(path, NULL);
    }
    n = lstrlenW(path);
    /* the caller frees with CoTaskMemFree: on a host without OLE32 (NT 3.1)
     * that is REXSHIM's own, so the block must come from its counterpart */
    if ((*out = (PWSTR)rex_CoTaskMemAlloc((n + 1) * sizeof(WCHAR))) == NULL) return (HRESULT)0x8007000EL;
    memcpy(*out, path, (n + 1) * sizeof(WCHAR));
    return S_OK;
}

REXAPI HRESULT WINAPI rex_SHGetKnownFolderIDList(const RX_GUID *id, DWORD flags, HANDLE tok, PVOID *pidl)
{ (void)id; (void)flags; (void)tok; if (pidl) *pidl = NULL; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_GetCurrentProcessExplicitAppUserModelID(PWSTR *id)
{ if (id) *id = NULL; return RX_E_FAIL; }
REXAPI HRESULT WINAPI rex_SetCurrentProcessExplicitAppUserModelID(PCWSTR id) { (void)id; return S_OK; }
/* SHCreateItemFromParsingName: shimapi16.c (IShellItem over a path) */
REXAPI HRESULT WINAPI rex_SHGetPropertyStoreForWindow(HWND h, REFIID r, void **v)
{ (void)h; (void)r; if (v) *v = NULL; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_SHGetStockIconInfo(int id, UINT f, PVOID info)
{ (void)id; (void)f; (void)info; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_SHOpenWithDialog(HWND h, const void *info)
{ (void)h; (void)info; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_SHQueryUserNotificationState(int *st)
{ if (st) *st = 5; /* QUNS_ACCEPTS_NOTIFICATIONS */ return S_OK; }

/* ======================================================================== */
/*  user32 / ole32 / oleaut32 / avrt / iphlpapi                             */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_SetProcessDPIAware(void) { return TRUE; }
REXAPI BOOL WINAPI rex_IsProcessDPIAware(void) { return FALSE; }
REXAPI BOOL WINAPI rex_GetLayeredWindowAttributes(HWND h, COLORREF *k, BYTE *a, DWORD *f)
{ (void)h; (void)k; (void)a; (void)f; SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
REXAPI BOOL WINAPI rex_RegisterTouchWindow(HWND h, ULONG f) { (void)h; (void)f; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
REXAPI BOOL WINAPI rex_UnregisterTouchWindow(HWND h) { (void)h; return TRUE; }
REXAPI BOOL WINAPI rex_GetTouchInputInfo(HANDLE h, UINT n, PVOID p, int cb)
{ (void)h; (void)n; (void)p; (void)cb; SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
REXAPI BOOL WINAPI rex_CloseTouchInputHandle(HANDLE h) { (void)h; return TRUE; }
REXAPI BOOL WINAPI rex_GetGestureInfo(HANDLE h, PVOID p) { (void)h; (void)p; SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
REXAPI BOOL WINAPI rex_CloseGestureInfoHandle(HANDLE h) { (void)h; return TRUE; }
REXAPI BOOL WINAPI rex_SetGestureConfig(HWND h, DWORD r, UINT n, PVOID p, UINT cb)
{ (void)h; (void)r; (void)n; (void)p; (void)cb; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
REXAPI LONG WINAPI rex_GetDisplayConfigBufferSizes(UINT32 f, UINT32 *np, UINT32 *nm)
{ (void)f; if (np) *np = 0; if (nm) *nm = 0; return ERROR_NOT_SUPPORTED; }
REXAPI LONG WINAPI rex_QueryDisplayConfig(UINT32 f, UINT32 *np, PVOID p, UINT32 *nm, PVOID m, PVOID t)
{ (void)f; (void)np; (void)p; (void)nm; (void)m; (void)t; return ERROR_NOT_SUPPORTED; }
REXAPI LONG WINAPI rex_DisplayConfigGetDeviceInfo(PVOID p) { (void)p; return ERROR_NOT_SUPPORTED; }
REXAPI PVOID WINAPI rex_RegisterPowerSettingNotification(HANDLE h, const GUID *g, DWORD f)
{ (void)h; (void)g; (void)f; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
REXAPI BOOL WINAPI rex_UnregisterPowerSettingNotification(PVOID h) { (void)h; return TRUE; }
REXAPI BOOL WINAPI rex_ChangeWindowMessageFilterEx(HWND h, UINT m, DWORD a, PVOID p)
{ (void)h; (void)m; (void)a; (void)p; return TRUE; }

/* COM apartment of the calling thread, probed with CoInitializeEx */
int rexsh_apt_get(void);   /* shimapi11.c */
REXAPI HRESULT WINAPI rex_CoGetApartmentType(int *type, int *qual)
{
    typedef HRESULT (WINAPI *PI)(LPVOID, DWORD);
    typedef void (WINAPI *PU)(void);
    PI ci = (PI)proc9("OLE32.DLL", "CoInitializeEx");
    PU cu = (PU)proc9("OLE32.DLL", "CoUninitialize");
    HRESULT h;
    if (!type || !qual) return RX_E_INVALIDARG;
    *type = -1; *qual = 0;
    {   /* initialised through REXSHIM's CoInitializeEx: its own record */
        int a = rexsh_apt_get();
        if (a) { *type = a == 2 ? 1 /* APTTYPE_MTA */ : 0 /* APTTYPE_STA */; return S_OK; }
    }
    if (!ci || !cu) return (HRESULT)0x800401F0L;             /* CO_E_NOTINITIALIZED */
    h = ci(NULL, 0 /* COINIT_MULTITHREADED */);
    if (h == (HRESULT)0x80010106L) { *type = 0; return S_OK; }   /* RPC_E_CHANGED_MODE: STA */
    if (h == S_FALSE) { cu(); *type = 1; return S_OK; }        /* already MTA */
    if (h == S_OK) { cu(); return (HRESULT)0x800401F0L; }      /* was not initialised */
    return h;
}

REXAPI void WINAPI rex_SetOaNoCache(void) { }

/* MMCSS (Vista): the scheduling class of a task such as "Audio" or "Pro
 * Audio".  Without the service the thread is given the priority the class
 * stands for - time-critical for the audio tasks, highest for the others -
 * and the handle remembers the old one for AvRevertMmThreadCharacteristics. */
typedef struct { DWORD magic; HANDLE thread; int old; } RX_MMCSS;
static HANDLE mmcss9(int audio, LPDWORD idx)
{
    RX_MMCSS *m;
    HANDLE th;
    if (!idx) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    m = (RX_MMCSS *)HeapAlloc(GetProcessHeap(), 0, sizeof *m);
    if (!m) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &th, 0, FALSE, DUPLICATE_SAME_ACCESS)) th = NULL;
    m->magic = 0x53534D4DUL; m->thread = th; m->old = GetThreadPriority(GetCurrentThread());
    SetThreadPriority(GetCurrentThread(), audio ? THREAD_PRIORITY_TIME_CRITICAL : THREAD_PRIORITY_HIGHEST);
    if (*idx == 0) *idx = 1;                                     /* the task index the caller keeps */
    return (HANDLE)m;
}
static int audiotask9(const char *t)
{
    return t && (!lstrcmpiA(t, "Audio") || !lstrcmpiA(t, "Pro Audio") || !lstrcmpiA(t, "Capture"));
}
REXAPI HANDLE WINAPI rex_AvSetMmThreadCharacteristicsA(LPCSTR task, LPDWORD idx)
{
    if (!task) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return mmcss9(audiotask9(task), idx);
}
REXAPI HANDLE WINAPI rex_AvSetMmThreadCharacteristicsW(LPCWSTR task, LPDWORD idx)
{
    char a[32]; int i;
    if (!task) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    for (i = 0; task[i] && i < 31; i++) a[i] = (char)(task[i] < 128 ? task[i] : '?');
    a[i] = 0;
    return mmcss9(audiotask9(a), idx);
}
REXAPI BOOL WINAPI rex_AvRevertMmThreadCharacteristics(HANDLE h)
{
    RX_MMCSS *m = (RX_MMCSS *)h;
    if (!m || m->magic != 0x53534D4DUL) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (m->thread) { SetThreadPriority(m->thread, m->old); CloseHandle(m->thread); }
    m->magic = 0;
    HeapFree(GetProcessHeap(), 0, m);
    return TRUE;
}
REXAPI BOOL WINAPI rex_AvSetMmThreadPriority(HANDLE h, int p)
{
    RX_MMCSS *m = (RX_MMCSS *)h;
    static const int map[5] = { THREAD_PRIORITY_LOWEST, THREAD_PRIORITY_BELOW_NORMAL, THREAD_PRIORITY_NORMAL, THREAD_PRIORITY_HIGHEST, THREAD_PRIORITY_TIME_CRITICAL };
    if (!m || m->magic != 0x53534D4DUL) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (p < -2 || p > 2) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }   /* AVRT_PRIORITY_VERYLOW .. CRITICAL */
    return m->thread ? SetThreadPriority(m->thread, map[p + 2]) : FALSE;
}

/* NotifyIpInterfaceChange & co.: shimapi43.c */
REXAPI void WINAPI rex_FreeMibTable(PVOID p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

/* ======================================================================== */
/*  d3d11 / dxgi / credui / propsys / WinRT / dwmapi / uxtheme / dbghelp    */
/* ======================================================================== */
REXAPI HRESULT WINAPI rex_D3D11CreateDevice(PVOID a, int t, HMODULE s, UINT f, const void *fl, UINT n,
                                            UINT sdk, void **dev, void *lvl, void **ctx)
{
    (void)a; (void)t; (void)s; (void)f; (void)fl; (void)n; (void)sdk; (void)lvl;
    if (dev) *dev = NULL;
    if (ctx) *ctx = NULL;
    return RX_DXGI_UNSUPPORTED;
}
REXAPI HRESULT WINAPI rex_CreateDXGIFactory(REFIID r, void **f) { (void)r; if (f) *f = NULL; return RX_DXGI_UNSUPPORTED; }
REXAPI HRESULT WINAPI rex_CreateDXGIFactory1(REFIID r, void **f) { (void)r; if (f) *f = NULL; return RX_DXGI_UNSUPPORTED; }

REXAPI DWORD WINAPI rex_CredUIPromptForWindowsCredentialsW(PVOID ui, DWORD err, ULONG *pkg, LPCVOID in,
                                                           ULONG cbin, LPVOID *out, ULONG *cbout,
                                                           BOOL *save, DWORD flags)
{
    (void)ui; (void)err; (void)pkg; (void)in; (void)cbin; (void)save; (void)flags;
    if (out) *out = NULL;
    if (cbout) *cbout = 0;
    return ERROR_NOT_SUPPORTED;
}

REXAPI HRESULT WINAPI rex_PSCreateMemoryPropertyStore(REFIID r, void **v)
{ (void)r; if (v) *v = NULL; return RX_E_NOTIMPL; }

/* PROPVARIANT: vt @0, value @8 */
REXAPI HRESULT WINAPI rex_PropVariantToString(const void *pv, PWSTR out, UINT cch)
{
    const BYTE *p = (const BYTE *)pv; USHORT vt; LPCWSTR s = NULL; WCHAR num[24];
    if (!pv || !out || !cch) return RX_E_INVALIDARG;
    vt = *(const USHORT *)p;
    if (vt == 31 /* VT_LPWSTR */ || vt == 8 /* VT_BSTR */) s = *(LPCWSTR const *)(p + 8);
    else if (vt == 0 /* VT_EMPTY */) s = L"";
    else if (vt == 3 || vt == 19 || vt == 2 || vt == 18) {   /* I4 UI4 I2 UI2 */
        long v = vt == 3 ? *(const long *)(p + 8) : vt == 19 ? (long)*(const unsigned long *)(p + 8)
               : vt == 2 ? *(const short *)(p + 8) : *(const unsigned short *)(p + 8);
        wsprintfW(num, L"%ld", v); s = num;
    }
    if (!s) return (HRESULT)0x80020005L;                /* DISP_E_TYPEMISMATCH */
    lstrcpynW(out, s, (int)cch);
    return lstrlenW(s) < (int)cch ? S_OK : (HRESULT)0x8007007AL;   /* STRSAFE truncation */
}

REXAPI HRESULT WINAPI rex_RoActivateInstance(PVOID cls, void **inst)
{ (void)cls; if (inst) *inst = NULL; return (HRESULT)0x80040154L; }   /* REGDB_E_CLASSNOTREG */
REXAPI HRESULT WINAPI rex_RoGetActivationFactory(PVOID cls, REFIID r, void **f)
{ (void)cls; (void)r; if (f) *f = NULL; return (HRESULT)0x80040154L; }
REXAPI HRESULT WINAPI rex_RoInitialize(int t) { (void)t; return RX_E_NOTIMPL; }
REXAPI void WINAPI rex_RoUninitialize(void) { }
REXAPI HRESULT WINAPI rex_WindowsCreateString(PCWSTR s, UINT32 n, PVOID *h)
{ (void)s; (void)n; if (h) *h = NULL; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_WindowsCreateStringReference(PCWSTR s, UINT32 n, PVOID hdr, PVOID *h)
{ (void)s; (void)n; (void)hdr; if (h) *h = NULL; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_WindowsDeleteString(PVOID h) { (void)h; return S_OK; }
REXAPI PCWSTR WINAPI rex_WindowsGetStringRawBuffer(PVOID h, UINT32 *n)
{ (void)h; if (n) *n = 0; return L""; }
REXAPI HRESULT WINAPI rex_WindowsCompareStringOrdinal(PVOID a, PVOID b, INT32 *r)
{ (void)a; (void)b; if (r) *r = 0; return S_OK; }   /* only NULL (empty) strings exist here */

REXAPI BOOL WINAPI rex_DwmDefWindowProc(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{ (void)h; (void)m; (void)w; (void)l; if (r) *r = 0; return FALSE; }
REXAPI HRESULT WINAPI rex_DwmFlush(void) { return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_DwmGetCompositionTimingInfo(HWND h, PVOID t) { (void)h; (void)t; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_DwmGetWindowAttribute(HWND h, DWORD a, PVOID v, DWORD cb)
{ (void)h; (void)a; (void)v; (void)cb; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_DwmInvalidateIconicBitmaps(HWND h) { (void)h; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_DwmSetIconicLivePreviewBitmap(HWND h, HBITMAP b, POINT *p, DWORD f)
{ (void)h; (void)b; (void)p; (void)f; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_DwmSetIconicThumbnail(HWND h, HBITMAP b, DWORD f)
{ (void)h; (void)b; (void)f; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_DwmGetColorizationColor(DWORD *c, BOOL *o)
{ if (c) *c = 0; if (o) *o = FALSE; return RX_E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_DwmEnableMMCSS(BOOL e) { (void)e; return S_OK; }

REXAPI BOOL WINAPI rex_BeginPanningFeedback(HWND h) { (void)h; return FALSE; }
REXAPI BOOL WINAPI rex_EndPanningFeedback(HWND h, BOOL a) { (void)h; (void)a; return FALSE; }
REXAPI BOOL WINAPI rex_UpdatePanningFeedback(HWND h, LONG x, LONG y, BOOL i)
{ (void)h; (void)x; (void)y; (void)i; return FALSE; }

REXAPI BOOL WINAPI rex_MiniDumpWriteDump(HANDLE p, DWORD pid, HANDLE f, int t, PVOID e, PVOID u, PVOID c)
{ (void)p; (void)pid; (void)f; (void)t; (void)e; (void)u; (void)c; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }

/* ======================================================================== */
/*  batch 9b: the rest of xul.dll's Vista/7 kernel32, ntdll, ws2_32 calls   */
/* ======================================================================== */
LCID WINAPI rex_LocaleNameToLCID(LPCWSTR name, DWORD flags);

static LCID lcid9(LPCWSTR name)
{
    LCID l;
    if (!name) return LOCALE_USER_DEFAULT;
    l = rex_LocaleNameToLCID(name, 0);
    return l ? l : LOCALE_USER_DEFAULT;
}

REXAPI int WINAPI rex_GetDateFormatEx(LPCWSTR loc, DWORD fl, const SYSTEMTIME *d, LPCWSTR fmt,
                                      LPWSTR out, int cch, LPCWSTR cal)
{ (void)cal; return GetDateFormatW(lcid9(loc), fl, d, fmt, out, cch); }
REXAPI int WINAPI rex_GetTimeFormatEx(LPCWSTR loc, DWORD fl, const SYSTEMTIME *t, LPCWSTR fmt,
                                      LPWSTR out, int cch)
{ return GetTimeFormatW(lcid9(loc), fl, t, fmt, out, cch); }
REXAPI int WINAPI rex_GetNumberFormatEx(LPCWSTR loc, DWORD fl, LPCWSTR v, const NUMBERFMTW *f,
                                        LPWSTR out, int cch)
{
    typedef int (WINAPI *P)(LCID, DWORD, LPCWSTR, const NUMBERFMTW *, LPWSTR, int);
    P g = (P)proc9("KERNEL32.DLL", "GetNumberFormatW");
    if (!g) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    return g(lcid9(loc), fl, v, f, out, cch);
}
REXAPI int WINAPI rex_GetCurrencyFormatEx(LPCWSTR loc, DWORD fl, LPCWSTR v, const CURRENCYFMTW *f,
                                          LPWSTR out, int cch)
{
    typedef int (WINAPI *P)(LCID, DWORD, LPCWSTR, const CURRENCYFMTW *, LPWSTR, int);
    P g = (P)proc9("KERNEL32.DLL", "GetCurrencyFormatW");
    if (!g) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    return g(lcid9(loc), fl, v, f, out, cch);
}

REXAPI int WINAPI rex_ResolveLocaleName(LPCWSTR name, LPWSTR out, int cch)
{
    LCID l = name ? rex_LocaleNameToLCID(name, 0) : GetUserDefaultLCID();
    if (!l) { if (out && cch) out[0] = 0; return 0; }
    return rex_LCIDToLocaleName(l, out, cch, 0);
}

/* GetUserPreferredUILanguages and the rest of the family: shimapi33.c */

/* DYNAMIC_TIME_ZONE_INFORMATION = TIME_ZONE_INFORMATION + key name[128] + flag */
REXAPI DWORD WINAPI rex_GetDynamicTimeZoneInformation(BYTE *d)
{
    DWORD r;
    if (!d) { SetLastError(ERROR_INVALID_PARAMETER); return (DWORD)-1; }
    memset(d, 0, sizeof(TIME_ZONE_INFORMATION) + 128 * sizeof(WCHAR) + 4);
    r = GetTimeZoneInformation((LPTIME_ZONE_INFORMATION)d);
    lstrcpynW((WCHAR *)(d + sizeof(TIME_ZONE_INFORMATION)), ((TIME_ZONE_INFORMATION *)d)->StandardName, 128);
    return r;
}

/* SYSTEM_LOGICAL_PROCESSOR_INFORMATION: mask, relationship, 16-byte union */
typedef struct { ULONG_PTR mask; int rel; BYTE u[16]; } RX_SLPI;
REXAPI BOOL WINAPI rex_GetLogicalProcessorInformation(RX_SLPI *buf, PDWORD len)
{
    SYSTEM_INFO si; DWORD n, need, i;
    if (!len) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    GetSystemInfo(&si);
    n = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
    if (n > 8 * sizeof(ULONG_PTR)) n = 8 * sizeof(ULONG_PTR);
    need = (n + 1) * sizeof(RX_SLPI);
    if (!buf || *len < need) { *len = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memset(buf, 0, need);
    for (i = 0; i < n; i++) { buf[i].mask = (ULONG_PTR)1 << i; buf[i].rel = 0; /* RelationProcessorCore */ }
    buf[n].mask = (n >= 8 * sizeof(ULONG_PTR)) ? ~(ULONG_PTR)0 : (((ULONG_PTR)1 << n) - 1);
    buf[n].rel = 3;                  /* RelationProcessorPackage */
    *len = need;
    return TRUE;
}

REXAPI DWORD WINAPI rex_GetProcessIdOfThread(HANDLE t)
{
    typedef LONG (WINAPI *P)(HANDLE, int, PVOID, ULONG, PULONG);
    struct { LONG exitst; PVOID teb; ULONG_PTR pid, tid; KAFFINITY aff; LONG pri, bpri; } tbi;
    P f;
    if (t == GetCurrentThread()) return GetCurrentProcessId();
    f = (P)proc9("NTDLL.DLL", "NtQueryInformationThread");
    if (!f || f(t, 0, &tbi, sizeof tbi, NULL) < 0) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return (DWORD)tbi.pid;
}

typedef struct { ULONG_PTR key; LPOVERLAPPED ov; ULONG_PTR internal; DWORD bytes; } RX_OVE;
BOOL WINAPI rex_GetQueuedCompletionStatus(HANDLE port, LPDWORD bytes, PULONG_PTR key, LPOVERLAPPED *ov, DWORD ms);  /* shimapi11.c */
REXAPI BOOL WINAPI rex_GetQueuedCompletionStatusEx(HANDLE port, RX_OVE *e, ULONG count, PULONG got,
                                                   DWORD ms, BOOL alertable)
{
    ULONG n = 0;
    typedef BOOL (WINAPI *PQ)(HANDLE, LPDWORD, PULONG_PTR, LPOVERLAPPED *, DWORD);
    PQ gq = (PQ)proc9("KERNEL32.DLL", "GetQueuedCompletionStatus");
    (void)alertable;
    /* NT 3.1 / 9x: REXSHIM's user-mode ports (Windows 95's KERNEL32 exports a GetQueuedCompletionStatus
     * that only fails with ERROR_NOT_SUPPORTED: libuv in Electron ended there at start-up) */
    if (!gq || (GetVersion() & 0x80000000UL)) gq = rex_GetQueuedCompletionStatus;
    if (!e || !count || !got) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    while (n < count) {
        DWORD bytes = 0; ULONG_PTR key = 0; LPOVERLAPPED ov = NULL; BOOL ok;
        ok = gq(port, &bytes, &key, &ov, n ? 0 : ms);
        if (!ok && !ov) break;                      /* timeout / port error */
        e[n].key = key; e[n].ov = ov; e[n].bytes = bytes;
        e[n].internal = ov ? ov->Internal : 0;
        n++;
    }
    *got = n;
    if (!n) { if (GetLastError() == ERROR_SUCCESS) SetLastError(WAIT_TIMEOUT); return FALSE; }
    return TRUE;
}

typedef struct { DWORD cb; SIZE_T CommitTotal, CommitLimit, CommitPeak, PhysicalTotal, PhysicalAvailable,
                 SystemCache, KernelTotal, KernelPaged, KernelNonpaged, PageSize;
                 DWORD HandleCount, ProcessCount, ThreadCount; } RX_PERFINFO;
REXAPI BOOL WINAPI rex_K32GetPerformanceInfo(RX_PERFINFO *pi, DWORD cb)
{
    typedef BOOL (WINAPI *P)(RX_PERFINFO *, DWORD);
    P f = (P)proc9("PSAPI.DLL", "GetPerformanceInfo");
    MEMORYSTATUS ms; SYSTEM_INFO si; SIZE_T pg;
    if (f && f(pi, cb)) return TRUE;
    if (!pi || cb < sizeof *pi) { SetLastError(ERROR_BAD_LENGTH); return FALSE; }
    memset(pi, 0, sizeof *pi);
    GetSystemInfo(&si); pg = si.dwPageSize ? si.dwPageSize : 4096;
    ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms);
    pi->cb = sizeof *pi; pi->PageSize = pg;
    pi->PhysicalTotal = ms.dwTotalPhys / pg; pi->PhysicalAvailable = ms.dwAvailPhys / pg;
    pi->CommitLimit = ms.dwTotalPageFile / pg;
    pi->CommitTotal = (ms.dwTotalPageFile - ms.dwAvailPageFile) / pg;
    pi->CommitPeak = pi->CommitTotal;
    rexps_counts(&pi->ProcessCount, &pi->ThreadCount);     /* counted from the process list; handles are not counted (0) */
    return TRUE;
}

REXAPI BOOL WINAPI rex_K32QueryWorkingSet(HANDLE p, PVOID b, DWORD cb)
{
    typedef BOOL (WINAPI *P)(HANDLE, PVOID, DWORD);
    P f = (P)proc9("PSAPI.DLL", "QueryWorkingSet");
    if (f) return f(p, b, cb);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

REXAPI BOOL WINAPI rex_K32QueryWorkingSetEx(HANDLE p, PVOID b, DWORD cb)
{
    typedef BOOL (WINAPI *P)(HANDLE, PVOID, DWORD);
    P f = (P)proc9("PSAPI.DLL", "QueryWorkingSetEx");
    if (f) return f(p, b, cb);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/* power requests -> SetThreadExecutionState (98 / 2000 and later) */
REXAPI HANDLE WINAPI rex_PowerCreateRequest(PVOID ctx)
{ (void)ctx; return CreateEventA(NULL, TRUE, FALSE, NULL); }
static void exec_state(DWORD f)
{
    typedef DWORD (WINAPI *P)(DWORD);
    P s = (P)proc9("KERNEL32.DLL", "SetThreadExecutionState");
    if (s) s(f);
}
REXAPI BOOL WINAPI rex_PowerSetRequest(HANDLE h, int type)
{
    (void)h;
    exec_state(0x80000000UL | (type == 0 ? 0x2 /* DISPLAY */ : 0x1 /* SYSTEM */));
    return TRUE;
}
REXAPI BOOL WINAPI rex_PowerClearRequest(HANDLE h, int type)
{ (void)h; (void)type; exec_state(0x80000000UL); return TRUE; }

/* "cycle" times: CPU time in 100 ns units (monotonic, proportional) */
/* the times through REXSHIM's own functions: on Windows 9x the system's are
 * stubs (shimapi24.c) */
BOOL WINAPI rex_GetProcessTimes(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME, LPFILETIME);
BOOL WINAPI rex_GetThreadTimes(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME, LPFILETIME);
REXAPI BOOL WINAPI rex_QueryProcessCycleTime(HANDLE p, ULONGLONG *c)
{
    FILETIME a, b, k, u;
    if (!c || !rex_GetProcessTimes(p, &a, &b, &k, &u)) return FALSE;
    *c = (((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime);
    return TRUE;
}
REXAPI BOOL WINAPI rex_QueryThreadCycleTime(HANDLE t, ULONGLONG *c)
{
    FILETIME a, b, k, u;
    if (!c || !rex_GetThreadTimes(t, &a, &b, &k, &u)) return FALSE;
    *c = (((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime);
    return TRUE;
}

REXAPI HRESULT WINAPI rex_RegisterApplicationRestart(PCWSTR cmd, DWORD f) { (void)cmd; (void)f; return S_OK; }
REXAPI HRESULT WINAPI rex_UnregisterApplicationRestart(void) { return S_OK; }
REXAPI HRESULT WINAPI rex_GetApplicationRestartSettings(HANDLE p, PWSTR cmd, PDWORD cch, PDWORD f)
{ (void)p; (void)cmd; (void)cch; (void)f; return (HRESULT)0x80070490L; }   /* not found */
REXAPI HRESULT WINAPI rex_RegisterApplicationRecoveryCallback(PVOID cb, PVOID p, DWORD i, DWORD f)
{ (void)cb; (void)p; (void)i; (void)f; return S_OK; }
REXAPI DWORD WINAPI rex_WTSGetActiveConsoleSessionId(void) { return 0; }

REXAPI RXSTATUS WINAPI rex_NtCancelIoFileEx(HANDLE h, PVOID iosb, PVOID out)
{
    typedef RXSTATUS (WINAPI *P)(HANDLE, PVOID);
    P f = (P)proc9("NTDLL.DLL", "NtCancelIoFile");
    (void)iosb;
    return f ? f(h, out) : RX_NOT_SUPPORTED;
}

/* ---- ws2_32 --------------------------------------------------------------- */
REXAPI int WINAPI rex_WSCGetProviderInfo(LPGUID id, int type, PBYTE info, size_t *sz, DWORD f, LPINT err)
{ (void)id; (void)type; (void)info; (void)sz; (void)f; if (err) *err = 10022; return -1; }

static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static int pton4(const char *s, BYTE *o)
{
    int n = 0, v = -1;
    for (;; s++) {
        if (*s >= '0' && *s <= '9') { v = (v < 0 ? 0 : v * 10) + (*s - '0'); if (v > 255) return 0; }
        else if ((*s == '.' || !*s) && v >= 0 && n < 4) { o[n++] = (BYTE)v; v = -1; if (!*s) break; }
        else return 0;
    }
    return n == 4;
}

static int pton6(const char *s, BYTE *o)
{
    WORD w[8]; int n = 0, gap = -1, i;
    if (s[0] == ':' && s[1] == ':') { gap = 0; s += 2; }
    while (*s) {
        int v = 0, d = 0;
        const char *st = s;
        while (hexv(*s) >= 0 && d < 5) { v = v * 16 + hexv(*s); s++; d++; }
        if (*s == '.' && n <= 6) {                          /* embedded IPv4 */
            BYTE b4[4];
            if (!pton4(st, b4)) return 0;
            w[n++] = (WORD)(b4[0] << 8 | b4[1]); w[n++] = (WORD)(b4[2] << 8 | b4[3]);
            break;
        }
        if (!d || d > 4 || n >= 8) return 0;
        w[n++] = (WORD)v;
        if (!*s) break;
        if (*s != ':') return 0;
        s++;
        if (*s == ':') { if (gap >= 0) return 0; gap = n; s++; if (!*s) break; }
    }
    if (gap < 0 && n != 8) return 0;
    if (gap >= 0 && n >= 8) return 0;
    memset(o, 0, 16);
    if (gap < 0) gap = n;
    for (i = 0; i < gap; i++) { o[2 * i] = (BYTE)(w[i] >> 8); o[2 * i + 1] = (BYTE)w[i]; }
    for (i = gap; i < n; i++) {
        int dst = 8 - (n - i);
        o[2 * dst] = (BYTE)(w[i] >> 8); o[2 * dst + 1] = (BYTE)w[i];
    }
    return 1;
}

REXAPI int WINAPI rex_inet_pton(int af, const char *src, void *dst)
{
    if (!src || !dst) return -1;
    if (af == 2) return pton4(src, (BYTE *)dst);
    if (af == 23) return pton6(src, (BYTE *)dst);
    return -1;                                  /* WSAEAFNOSUPPORT */
}

REXAPI const char *WINAPI rex_inet_ntop(int af, const void *src, char *dst, size_t n)
{
    char b[64]; const BYTE *p = (const BYTE *)src;
    if (!src || !dst) return NULL;
    if (af == 2) wsprintfA(b, "%u.%u.%u.%u", p[0], p[1], p[2], p[3]);
    else if (af == 23) {
        int i, best = -1, blen = 0, o = 0;
        for (i = 0; i < 8; ) {                 /* longest run of zero words */
            int j = i;
            while (j < 8 && !p[2 * j] && !p[2 * j + 1]) j++;
            if (j - i > blen && j - i > 1) { best = i; blen = j - i; }
            i = j == i ? i + 1 : j;
        }
        for (i = 0; i < 8; i++) {
            if (i == best) { b[o++] = ':'; if (i == 0) b[o++] = ':'; i += blen - 1; continue; }
            o += wsprintfA(b + o, "%x", (unsigned)(p[2 * i] << 8 | p[2 * i + 1]));
            if (i < 7) b[o++] = ':';
        }
        b[o] = 0;
    } else return NULL;
    if ((size_t)lstrlenA(b) + 1 > n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return NULL; }
    lstrcpyA(dst, b);
    return dst;
}

/* ======================================================================== */
/*  CryptoAPI where ADVAPI32 has none: a provider that hashes                */
/* ======================================================================== */
/* CryptoAPI came with Windows NT 4.0 and Windows 95 OSR2; NT 3.x and the
 * first Windows 95 have no Crypt* functions at all.  Programs use it far
 * more often for a digest than for keys - Firefox derives registry and
 * directory names from an MD5 of its install path and reported "Failed to
 * check for Maintenance Service Registry Key" at every start on NT 3.1.
 * On such a system CryptAcquireContext gives a provider that can hash (MD5,
 * SHA-1, SHA-256/384/512 - rexhash.h, tested against the standard vectors)
 * and produce random bytes.  It has no key containers: everything that
 * needs a key (CryptGenKey, CryptImportKey, signing, encryption) fails with
 * the provider's own error codes, and CryptAcquireContext refuses
 * CRYPT_NEWKEYSET / CRYPT_DELETEKEYSET.  Where the system has CryptoAPI
 * these functions are not used. */
#define RX_NTE_BAD_ALGID       ((DWORD)0x80090008L)
#define RX_NTE_BAD_HASH        ((DWORD)0x80090002L)
#define RX_NTE_BAD_HASH_STATE  ((DWORD)0x8009000CL)
#define RX_NTE_BAD_UID         ((DWORD)0x80090001L)
#define RX_NTE_BAD_KEY         ((DWORD)0x80090003L)
#define RX_NTE_BAD_TYPE        ((DWORD)0x8009000AL)
#define RX_NTE_BAD_FLAGS       ((DWORD)0x80090009L)
#define RX_NTE_BAD_KEYSET      ((DWORD)0x80090016L)
#define RX_NTE_PROV_TYPE       ((DWORD)0x80090017L)
typedef struct { DWORD magic; DWORD type; } RX_CPROV;
typedef struct { DWORD magic; DWORD algid; int done; RXH_CTX ctx; BYTE val[64]; } RX_CHASH;
#define RX_CPROV_MAGIC 0x56505852UL       /* 'RXPV' */
#define RX_CHASH_MAGIC 0x48435852UL       /* 'RXCH' */
static RX_CPROV *cprov(ULONG_PTR h)
{ RX_CPROV *p = (RX_CPROV *)h; return (p && !IsBadReadPtr(p, sizeof *p) && p->magic == RX_CPROV_MAGIC) ? p : NULL; }
static RX_CHASH *chash(ULONG_PTR h)
{ RX_CHASH *p = (RX_CHASH *)h; return (p && !IsBadWritePtr(p, sizeof *p) && p->magic == RX_CHASH_MAGIC) ? p : NULL; }
static BOOL cfail(DWORD e) { SetLastError(e); return FALSE; }

REXAPI BOOL WINAPI rex_CryptAcquireContextA(ULONG_PTR *h, LPCSTR cont, LPCSTR prov, DWORD type, DWORD flags)
{
    RX_CPROV *p;
    (void)cont; (void)prov;
    if (!h) return cfail(ERROR_INVALID_PARAMETER);
    *h = 0;
    if (type != 1 && type != 24 && type != 12 && type != 3 && type != 13)     /* RSA_FULL, RSA_AES, RSA_SCHANNEL, DSS, DSS_DH */
        return cfail(RX_NTE_PROV_TYPE);
    if (flags & (0x8 | 0x10)) return cfail(RX_NTE_BAD_KEYSET);                 /* CRYPT_NEWKEYSET, CRYPT_DELETEKEYSET: no containers */
    p = (RX_CPROV *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *p);
    if (!p) return cfail(ERROR_NOT_ENOUGH_MEMORY);
    p->magic = RX_CPROV_MAGIC; p->type = type;
    *h = (ULONG_PTR)p;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptReleaseContext(ULONG_PTR h, DWORD flags)
{
    RX_CPROV *p = cprov(h);
    (void)flags;
    if (!p) return cfail(ERROR_INVALID_PARAMETER);
    p->magic = 0; HeapFree(GetProcessHeap(), 0, p);
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptCreateHash(ULONG_PTR prov, DWORD algid, ULONG_PTR key, DWORD flags, ULONG_PTR *out)
{
    RX_CHASH *c; int alg;
    if (out) *out = 0;
    if (!cprov(prov)) return cfail(RX_NTE_BAD_UID);
    if (!out) return cfail(ERROR_INVALID_PARAMETER);
    if (flags) return cfail(RX_NTE_BAD_FLAGS);
    switch (algid) {
    case 0x8003: alg = RXH_MD5; break;    case 0x8004: alg = RXH_SHA1; break;
    case 0x800C: alg = RXH_SHA256; break; case 0x800D: alg = RXH_SHA384; break;
    case 0x800E: alg = RXH_SHA512; break;
    default: return cfail(RX_NTE_BAD_ALGID);
    }
    if (key) return cfail(RX_NTE_BAD_KEY);                /* keyed hashes need keys this provider has not */
    c = (RX_CHASH *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *c);
    if (!c) return cfail(ERROR_NOT_ENOUGH_MEMORY);
    c->magic = RX_CHASH_MAGIC; c->algid = algid;
    rxh_init(&c->ctx, alg);
    *out = (ULONG_PTR)c;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptDestroyHash(ULONG_PTR h)
{
    RX_CHASH *c = chash(h);
    if (!c) return cfail(RX_NTE_BAD_HASH);
    c->magic = 0; HeapFree(GetProcessHeap(), 0, c);
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptDuplicateHash(ULONG_PTR h, DWORD *res, DWORD flags, ULONG_PTR *out)
{
    RX_CHASH *c = chash(h), *d;
    (void)res; (void)flags;
    if (!c) return cfail(RX_NTE_BAD_HASH);
    if (!out) return cfail(ERROR_INVALID_PARAMETER);
    d = (RX_CHASH *)HeapAlloc(GetProcessHeap(), 0, sizeof *d);
    if (!d) return cfail(ERROR_NOT_ENOUGH_MEMORY);
    *d = *c; *out = (ULONG_PTR)d;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptHashData(ULONG_PTR h, const BYTE *data, DWORD n, DWORD flags)
{
    RX_CHASH *c = chash(h);
    if (!c) return cfail(RX_NTE_BAD_HASH);
    if (flags) return cfail(RX_NTE_BAD_FLAGS);
    if (c->done) return cfail(RX_NTE_BAD_HASH_STATE);     /* the value has been taken */
    if (n && !data) return cfail(ERROR_INVALID_PARAMETER);
    rxh_update(&c->ctx, data, n);
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptGetHashParam(ULONG_PTR h, DWORD param, BYTE *data, DWORD *n, DWORD flags)
{
    RX_CHASH *c = chash(h); DWORD size, need; DWORD v;
    (void)flags;
    if (!c) return cfail(RX_NTE_BAD_HASH);
    if (!n) return cfail(ERROR_INVALID_PARAMETER);
    size = rxh_size(c->ctx.alg);
    switch (param) {
    case 1: need = 4; v = c->algid; break;                /* HP_ALGID */
    case 4: need = 4; v = size; break;                    /* HP_HASHSIZE */
    case 2: need = size; v = 0; break;                    /* HP_HASHVAL */
    default: return cfail(RX_NTE_BAD_TYPE);
    }
    if (!data) { *n = need; return TRUE; }
    if (*n < need) { *n = need; return cfail(ERROR_MORE_DATA); }
    if (param == 2) {
        if (!c->done) { rxh_final(&c->ctx, c->val); c->done = 1; }
        memcpy(data, c->val, size);
    } else memcpy(data, &v, 4);
    *n = need;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptSetHashParam(ULONG_PTR h, DWORD param, const BYTE *data, DWORD flags)
{
    RX_CHASH *c = chash(h);
    (void)flags;
    if (!c) return cfail(RX_NTE_BAD_HASH);
    if (param != 2 || !data) return cfail(RX_NTE_BAD_TYPE);       /* HP_HASHVAL: a value computed elsewhere */
    memcpy(c->val, data, rxh_size(c->ctx.alg)); c->done = 1;
    return TRUE;
}
