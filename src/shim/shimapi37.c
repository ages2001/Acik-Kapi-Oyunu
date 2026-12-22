/*
 * shimapi37.c - RetroExtender shim: the rest of the DLLs Chromium / Electron
 *               delay-load that the old systems lack
 * by ages2001
 *
 * A delay-loaded function that cannot be found ends a Chromium program (its
 * delay-load hook crashes on purpose).  Every function of these DLLs that
 * Electron 44 names is therefore exported, answering as the system answers
 * when the facility is there but has nothing to offer, or failing with the
 * documented error where the facility itself is missing:
 *
 *   UIAutomationCore  no UI Automation client can exist here: the Raise*
 *       functions and UiaDisconnectAllProviders succeed with nobody to tell,
 *       UiaReturnRawElementProvider answers 0 (no provider for the message),
 *       UiaHostProviderFromHwnd E_NOTIMPL, the two reserved values are
 *       sentinel objects of their own (compared by pointer, as clients do);
 *   WTSAPI32  WTSQuerySessionInformation for the local console session
 *       (session id, user, domain, state, station name, client name, protocol
 *       type 0 = console), WTSFreeMemory;
 *   DBGHELP  UnDecorateSymbolName: the name back unchanged, which is what
 *       dbghelp gives for a name it cannot undecorate;
 *   PDH  PdhOpenQuery / PdhAdd(English)Counter / PdhCollectQueryData /
 *       PdhGetFormattedCounterValue / PdhRemoveCounter / PdhCloseQuery for
 *       "\Processor(_Total)\% Processor Time" (and "% Idle Time") from
 *       NtQuerySystemInformation(SystemProcessorPerformanceInformation);
 *       other counters PDH_CSTATUS_NO_OBJECT, a value before two samples
 *       PDH_INVALID_DATA - as PDH does;
 *   PROPSYS  InitPropVariantFromCLSID, VariantCompare;
 *   SECUR32  AcquireCredentialsHandleW: SEC_E_SECPKG_NOT_FOUND (no
 *       security packages);
 *   DHCPCSVC  DhcpCApiInitialize: ERROR_NOT_SUPPORTED (no DHCP client API);
 *   OLE32  RoGetAgileReference (Windows 8.1): E_NOTIMPL;
 *   CRYPTUI  CryptUIDlgViewCertificateW: the certificate's subject, issuer,
 *       validity and serial number in a task dialog (shimapi34.c);
 *   MF / MFPLAT / MFREADWRITE  the factories that need Direct3D 11 or
 *       codecs (DXGI device manager, sources, readers, presentation and
 *       stream descriptors, events) answer E_NOTIMPL; MFGetSystemTime and
 *       MFFrameRateToAverageTimePerFrame computed; the platform itself
 *       (startup, attributes, media types, samples, buffers, enumeration)
 *       is shimapi45.c;
 *   MMDEVAPI  ActivateAudioInterfaceAsync (Windows 8): E_NOTIMPL;
 *   WINTRUST  the catalog functions: ERROR_NOT_SUPPORTED (no catalog
 *       database before Windows 2000).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                            /* shimapi11.c */

static FARPROC host37(const char *dll, const char *fn)
{   /* the system's export, never REXSHIM's own */
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi;
    if (!m) m = LoadLibraryA(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define HOST37(dll, fn, ret, args) typedef ret (WINAPI *P37) args; P37 h = (P37)host37(dll, #fn)

/* ======================================================================== */
/*  UIAutomationCore                                                        */
/* ======================================================================== */
typedef struct { const void *vt; } RX_SENT;
static HRESULT STDMETHODCALLTYPE sent_QI(RX_SENT *s, REFIID r, void **pp)
{
    static const GUID unk = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    if (!pp) return E_POINTER;
    if (!memcmp(r, &unk, sizeof unk)) { *pp = s; return S_OK; }
    *pp = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE sent_ref(RX_SENT *s) { (void)s; return 1; }      /* static objects */
static const void *g_sentvt[] = { (void *)sent_QI, (void *)sent_ref, (void *)sent_ref };
static RX_SENT g_notsup = { g_sentvt }, g_mixed = { g_sentvt };

REXAPI HRESULT WINAPI rex_UiaGetReservedNotSupportedValue(IUnknown **p)
{
    HOST37("UIAUTOMATIONCORE.DLL", UiaGetReservedNotSupportedValue, HRESULT, (IUnknown **));
    if (h) return h(p);
    if (!p) return E_INVALIDARG;
    *p = (IUnknown *)&g_notsup;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_UiaGetReservedMixedAttributeValue(IUnknown **p)
{
    HOST37("UIAUTOMATIONCORE.DLL", UiaGetReservedMixedAttributeValue, HRESULT, (IUnknown **));
    if (h) return h(p);
    if (!p) return E_INVALIDARG;
    *p = (IUnknown *)&g_mixed;
    return S_OK;
}
REXAPI LRESULT WINAPI rex_UiaReturnRawElementProvider(HWND w, WPARAM wp, LPARAM lp, void *el)
{
    HOST37("UIAUTOMATIONCORE.DLL", UiaReturnRawElementProvider, LRESULT, (HWND, WPARAM, LPARAM, void *));
    if (h) return h(w, wp, lp, el);
    return 0;
}
REXAPI HRESULT WINAPI rex_UiaHostProviderFromHwnd(HWND w, void **pp)
{
    HOST37("UIAUTOMATIONCORE.DLL", UiaHostProviderFromHwnd, HRESULT, (HWND, void **));
    if (h) return h(w, pp);
    if (pp) *pp = NULL;
    return E_NOTIMPL;
}
REXAPI HRESULT WINAPI rex_UiaRaiseAutomationEvent(void *p, int id)
{
    HOST37("UIAUTOMATIONCORE.DLL", UiaRaiseAutomationEvent, HRESULT, (void *, int));
    if (h) return h(p, id);
    return p ? S_OK : E_INVALIDARG;
}
/* the two VARIANTs are passed by value: 16 bytes each on x86 */
typedef struct { DWORD d[4]; } RX_VAR16;
REXAPI HRESULT WINAPI rex_UiaRaiseAutomationPropertyChangedEvent(void *p, int id, RX_VAR16 o, RX_VAR16 n)
{
    HOST37("UIAUTOMATIONCORE.DLL", UiaRaiseAutomationPropertyChangedEvent, HRESULT, (void *, int, RX_VAR16, RX_VAR16));
    if (h) return h(p, id, o, n);
    return p ? S_OK : E_INVALIDARG;
}
REXAPI HRESULT WINAPI rex_UiaRaiseStructureChangedEvent(void *p, int t, int *rid, int n)
{
    HOST37("UIAUTOMATIONCORE.DLL", UiaRaiseStructureChangedEvent, HRESULT, (void *, int, int *, int));
    if (h) return h(p, t, rid, n);
    return p ? S_OK : E_INVALIDARG;
}
REXAPI HRESULT WINAPI rex_UiaDisconnectAllProviders(void)
{
    HOST37("UIAUTOMATIONCORE.DLL", UiaDisconnectAllProviders, HRESULT, (void));
    if (h) return h();
    return S_OK;
}

/* ======================================================================== */
/*  WTSAPI32                                                                */
/* ======================================================================== */
static BOOL wts_put(LPVOID *buf, DWORD *len, const void *p, DWORD n)
{
    void *m = LocalAlloc(LMEM_FIXED, n ? n : 1);
    if (!m) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    if (n) memcpy(m, p, n);
    *buf = m; if (len) *len = n;
    return TRUE;
}
static BOOL wts_query(HANDLE srv, DWORD sid, int cls, LPVOID *buf, DWORD *len, int wide)
{
    WCHAR w[256]; char a[256]; DWORD n;
    if (!buf) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *buf = NULL; if (len) *len = 0;
    if (srv != NULL) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }     /* WTS_CURRENT_SERVER_HANDLE */
    if (sid != 0 && sid != 0xFFFFFFFFUL) { SetLastError(ERROR_FILE_NOT_FOUND); return FALSE; }   /* only the console session */
    switch (cls) {
    case 4: { DWORD v = 0; return wts_put(buf, len, &v, sizeof v); }          /* WTSSessionId */
    case 8: { DWORD v = 0; return wts_put(buf, len, &v, sizeof v); }          /* WTSConnectState: WTSActive */
    case 16: { USHORT v = 0; return wts_put(buf, len, &v, sizeof v); }        /* WTSClientProtocolType: console */
    case 5:                                                                   /* WTSUserName */
        n = 256; if (!GetUserNameA(a, &n)) a[0] = 0;
        break;
    case 7:                                                                   /* WTSDomainName */
        n = 256; if (!GetComputerNameA(a, &n)) a[0] = 0;
        break;
    case 6: lstrcpyA(a, "Console"); break;                                    /* WTSWinStationName */
    case 10: case 0: case 1: case 2: case 3: a[0] = 0; break;                 /* client name, program, directory */
    default: SetLastError(ERROR_NOT_SUPPORTED); return FALSE;
    }
    if (!wide) return wts_put(buf, len, a, (DWORD)lstrlenA(a) + 1);
    n = (DWORD)MultiByteToWideChar(CP_ACP, 0, a, -1, w, 256);
    return wts_put(buf, len, w, n * sizeof(WCHAR));
}
REXAPI BOOL WINAPI rex_WTSQuerySessionInformationW(HANDLE srv, DWORD sid, int cls, LPWSTR *buf, DWORD *len)
{
    HOST37("WTSAPI32.DLL", WTSQuerySessionInformationW, BOOL, (HANDLE, DWORD, int, LPWSTR *, DWORD *));
    if (h) return h(srv, sid, cls, buf, len);
    return wts_query(srv, sid, cls, (LPVOID *)buf, len, 1);
}
REXAPI BOOL WINAPI rex_WTSQuerySessionInformationA(HANDLE srv, DWORD sid, int cls, LPSTR *buf, DWORD *len)
{
    HOST37("WTSAPI32.DLL", WTSQuerySessionInformationA, BOOL, (HANDLE, DWORD, int, LPSTR *, DWORD *));
    if (h) return h(srv, sid, cls, buf, len);
    return wts_query(srv, sid, cls, (LPVOID *)buf, len, 0);
}
REXAPI void WINAPI rex_WTSFreeMemory(PVOID p)
{
    HOST37("WTSAPI32.DLL", WTSFreeMemory, void, (PVOID));
    if (h) { h(p); return; }
    if (p) LocalFree((HLOCAL)p);
}

/* ======================================================================== */
/*  DBGHELP                                                                 */
/* ======================================================================== */
REXAPI DWORD WINAPI rex_UnDecorateSymbolName(LPCSTR name, LPSTR out, DWORD n, DWORD flags)
{
    HOST37("DBGHELP.DLL", UnDecorateSymbolName, DWORD, (LPCSTR, LPSTR, DWORD, DWORD));
    DWORD L;
    if (h) return h(name, out, n, flags);
    if (!name || !out || !n) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    L = (DWORD)lstrlenA(name);
    if (L >= n) L = n - 1;
    memcpy(out, name, L); out[L] = 0;
    return L;
}

/* ======================================================================== */
/*  PDH: the processor time counters                                        */
/* ======================================================================== */
#define PDH_CSTATUS_VALID_DATA_    0x00000000UL
#define PDH_CSTATUS_NEW_DATA_      0x00000001UL
#define PDH_CSTATUS_NO_OBJECT_     0xC0000BB8UL
#define PDH_CSTATUS_NO_COUNTER_    0xC0000BB9UL
#define PDH_INVALID_HANDLE_        0xC0000BBCUL
#define PDH_INVALID_ARGUMENT_      0xC0000BBDUL
#define PDH_INVALID_DATA_          0xC0000BC6UL
#define PDH_CSTATUS_BAD_COUNTERNAME_ 0xC0000BC0UL
#define PDH_NO_DATA_               0x800007D5UL

typedef struct rx_pc { DWORD magic; struct rx_pq *q; int kind; struct rx_pc *next; } RX_PC;
typedef struct rx_pq { DWORD magic; RX_PC *ctr; int nsamp; ULONGLONG idle[2], total[2]; } RX_PQ;
#define PQ_MAGIC 0x51484450UL   /* 'PDHQ' */
#define PC_MAGIC 0x43484450UL   /* 'PDHC' */

static int cpu_times37(ULONGLONG *idle, ULONGLONG *total)
{
    typedef LONG (WINAPI *P)(ULONG, PVOID, ULONG, PULONG);
    typedef BOOL (WINAPI *PG)(FILETIME *, FILETIME *, FILETIME *);
    P q = (P)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation");
    PG g = (PG)host37("KERNEL32.DLL", "GetSystemTimes");
    SYSTEM_INFO si; BYTE buf[64 * 48]; ULONG got = 0, n, i, stride;
    if (g) {
        FILETIME fi, fk, fu;
        if (!g(&fi, &fk, &fu)) return 0;
        *idle = ((ULONGLONG)fi.dwHighDateTime << 32) | fi.dwLowDateTime;
        *total = (((ULONGLONG)fk.dwHighDateTime << 32) | fk.dwLowDateTime) + (((ULONGLONG)fu.dwHighDateTime << 32) | fu.dwLowDateTime);
        return 1;                                       /* kernel time includes the idle time */
    }
    if (!q || (GetVersion() & 0x80000000UL)) return 0;
    GetSystemInfo(&si);
    n = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
    if (n > 64) n = 64;
    if (q(8 /* SystemProcessorPerformanceInformation */, buf, sizeof buf, &got) < 0 || got < 24) return 0;
    stride = got / n;                                   /* the record has grown over the versions */
    if (stride < 24) return 0;
    *idle = *total = 0;
    for (i = 0; i < n; i++) {
        LARGE_INTEGER *r = (LARGE_INTEGER *)(buf + i * stride);   /* IdleTime, KernelTime, UserTime */
        *idle += (ULONGLONG)r[0].QuadPart;
        *total += (ULONGLONG)r[1].QuadPart + (ULONGLONG)r[2].QuadPart;
    }
    return 1;
}
REXAPI LONG WINAPI rex_PdhOpenQueryW(LPCWSTR src, DWORD_PTR user, HANDLE *out)
{
    HOST37("PDH.DLL", PdhOpenQueryW, LONG, (LPCWSTR, DWORD_PTR, HANDLE *));
    RX_PQ *q;
    if (h) return h(src, user, out);
    (void)user;
    if (!out) return (LONG)PDH_INVALID_ARGUMENT_;
    if (src && *src) return (LONG)PDH_INVALID_ARGUMENT_;                   /* log files: not here */
    q = (RX_PQ *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *q);
    if (!q) return (LONG)ERROR_NOT_ENOUGH_MEMORY;
    q->magic = PQ_MAGIC;
    *out = (HANDLE)q;
    return 0;
}
REXAPI LONG WINAPI rex_PdhOpenQueryA(LPCSTR src, DWORD_PTR user, HANDLE *out)
{
    HOST37("PDH.DLL", PdhOpenQueryA, LONG, (LPCSTR, DWORD_PTR, HANDLE *));
    if (h) return h(src, user, out);
    if (src && *src) return (LONG)PDH_INVALID_ARGUMENT_;
    return rex_PdhOpenQueryW(NULL, user, out);
}
static RX_PQ *pq37(HANDLE h) { RX_PQ *q = (RX_PQ *)h; return (q && !IsBadReadPtr(q, sizeof *q) && q->magic == PQ_MAGIC) ? q : NULL; }
static RX_PC *pc37(HANDLE h) { RX_PC *c = (RX_PC *)h; return (c && !IsBadReadPtr(c, sizeof *c) && c->magic == PC_MAGIC) ? c : NULL; }
static int wieq37(LPCWSTR a, const char *b)
{
    for (; *a && *b; a++, b++) {
        WCHAR x = *a; char y = *b;
        if (x >= 'A' && x <= 'Z') x = (WCHAR)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
        if (x != (WCHAR)y) return 0;
    }
    return !*a && !*b;
}
static LONG addctr37(HANDLE hq, LPCWSTR path, HANDLE *out)
{
    RX_PQ *q = pq37(hq); RX_PC *c; int kind;
    if (!q) return (LONG)PDH_INVALID_HANDLE_;
    if (!path || !out) return (LONG)PDH_INVALID_ARGUMENT_;
    if (wieq37(path, "\\Processor(_Total)\\% Processor Time") ||
        wieq37(path, "\\Processor Information(_Total)\\% Processor Time") ||
        wieq37(path, "\\Processor Information(_Total)\\% Processor Utility")) kind = 1;
    else if (wieq37(path, "\\Processor(_Total)\\% Idle Time") ||
             wieq37(path, "\\Processor Information(_Total)\\% Idle Time")) kind = 2;
    else return (LONG)PDH_CSTATUS_NO_OBJECT_;
    {
        ULONGLONG i, t;
        if (!cpu_times37(&i, &t)) return (LONG)PDH_CSTATUS_NO_OBJECT_;
    }
    c = (RX_PC *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *c);
    if (!c) return (LONG)ERROR_NOT_ENOUGH_MEMORY;
    c->magic = PC_MAGIC; c->q = q; c->kind = kind; c->next = q->ctr; q->ctr = c;
    *out = (HANDLE)c;
    return 0;
}
REXAPI LONG WINAPI rex_PdhAddCounterW(HANDLE q, LPCWSTR path, DWORD_PTR user, HANDLE *out)
{
    HOST37("PDH.DLL", PdhAddCounterW, LONG, (HANDLE, LPCWSTR, DWORD_PTR, HANDLE *));
    if (h) return h(q, path, user, out);
    return addctr37(q, path, out);
}
REXAPI LONG WINAPI rex_PdhAddEnglishCounterW(HANDLE q, LPCWSTR path, DWORD_PTR user, HANDLE *out)
{
    HOST37("PDH.DLL", PdhAddEnglishCounterW, LONG, (HANDLE, LPCWSTR, DWORD_PTR, HANDLE *));
    if (h) return h(q, path, user, out);
    return addctr37(q, path, out);
}
REXAPI LONG WINAPI rex_PdhAddCounterA(HANDLE q, LPCSTR path, DWORD_PTR user, HANDLE *out)
{
    HOST37("PDH.DLL", PdhAddCounterA, LONG, (HANDLE, LPCSTR, DWORD_PTR, HANDLE *));
    WCHAR w[256];
    if (h) return h(q, path, user, out);
    if (!path) return (LONG)PDH_INVALID_ARGUMENT_;
    MultiByteToWideChar(CP_ACP, 0, path, -1, w, 256);
    return addctr37(q, w, out);
}
REXAPI LONG WINAPI rex_PdhAddEnglishCounterA(HANDLE q, LPCSTR path, DWORD_PTR user, HANDLE *out)
{
    HOST37("PDH.DLL", PdhAddEnglishCounterA, LONG, (HANDLE, LPCSTR, DWORD_PTR, HANDLE *));
    if (h) return h(q, path, user, out);
    return rex_PdhAddCounterA(q, path, user, out);
}
REXAPI LONG WINAPI rex_PdhCollectQueryData(HANDLE hq)
{
    HOST37("PDH.DLL", PdhCollectQueryData, LONG, (HANDLE));
    RX_PQ *q; ULONGLONG i, t;
    if (h) return h(hq);
    q = pq37(hq);
    if (!q) return (LONG)PDH_INVALID_HANDLE_;
    if (!q->ctr) return (LONG)PDH_NO_DATA_;
    if (!cpu_times37(&i, &t)) return (LONG)PDH_NO_DATA_;
    q->idle[0] = q->idle[1]; q->total[0] = q->total[1];
    q->idle[1] = i; q->total[1] = t;
    if (q->nsamp < 2) q->nsamp++;
    return 0;
}
/* PDH_FMT_COUNTERVALUE: CStatus, then the value 8-aligned */
REXAPI LONG WINAPI rex_PdhGetFormattedCounterValue(HANDLE hc, DWORD fmt, LPDWORD type, BYTE *val)
{
    HOST37("PDH.DLL", PdhGetFormattedCounterValue, LONG, (HANDLE, DWORD, LPDWORD, BYTE *));
    RX_PC *c; RX_PQ *q; double v; ULONGLONG di, dt;
    if (h) return h(hc, fmt, type, val);
    c = pc37(hc);
    if (!c) return (LONG)PDH_INVALID_HANDLE_;
    if (!val) return (LONG)PDH_INVALID_ARGUMENT_;
    q = c->q;
    if (type) *type = 0x20020500UL;                     /* PERF_100NSEC_TIMER_INV */
    memset(val, 0, 16);
    if (q->nsamp < 2 || q->total[1] <= q->total[0]) {
        *(DWORD *)val = 0xC0000BBAUL;                  /* PDH_CSTATUS_INVALID_DATA */
        return (LONG)PDH_INVALID_DATA_;
    }
    di = q->idle[1] - q->idle[0]; dt = q->total[1] - q->total[0];
    if (di > dt) di = dt;
    v = 100.0 * (double)(c->kind == 2 ? di : dt - di) / (double)dt;
    if (!(fmt & 0x1000) && v > 100.0) v = 100.0;        /* PDH_FMT_NOCAP100 */
    *(DWORD *)val = PDH_CSTATUS_VALID_DATA_;
    if (fmt & 0x200) *(double *)(val + 8) = v;          /* PDH_FMT_DOUBLE */
    else if (fmt & 0x400) *(LONGLONG *)(val + 8) = (LONGLONG)(v + 0.5);   /* PDH_FMT_LARGE */
    else if (fmt & 0x100) *(LONG *)(val + 8) = (LONG)(v + 0.5);           /* PDH_FMT_LONG */
    else return (LONG)PDH_INVALID_ARGUMENT_;
    return 0;
}
REXAPI LONG WINAPI rex_PdhRemoveCounter(HANDLE hc)
{
    HOST37("PDH.DLL", PdhRemoveCounter, LONG, (HANDLE));
    RX_PC *c, **pp;
    if (h) return h(hc);
    c = pc37(hc);
    if (!c) return (LONG)PDH_INVALID_HANDLE_;
    for (pp = &c->q->ctr; *pp && *pp != c; pp = &(*pp)->next) ;
    if (*pp) *pp = c->next;
    c->magic = 0;
    HeapFree(GetProcessHeap(), 0, c);
    return 0;
}
REXAPI LONG WINAPI rex_PdhCloseQuery(HANDLE hq)
{
    HOST37("PDH.DLL", PdhCloseQuery, LONG, (HANDLE));
    RX_PQ *q; RX_PC *c, *n;
    if (h) return h(hq);
    q = pq37(hq);
    if (!q) return (LONG)PDH_INVALID_HANDLE_;
    for (c = q->ctr; c; c = n) { n = c->next; c->magic = 0; HeapFree(GetProcessHeap(), 0, c); }
    q->magic = 0;
    HeapFree(GetProcessHeap(), 0, q);
    return 0;
}

/* ======================================================================== */
/*  PROPSYS                                                                 */
/* ======================================================================== */
REXAPI HRESULT WINAPI rex_InitPropVariantFromCLSID(REFCLSID id, BYTE *pv)
{
    HOST37("PROPSYS.DLL", InitPropVariantFromCLSID, HRESULT, (REFCLSID, BYTE *));
    GUID *g;
    if (h) return h(id, pv);
    if (!id || !pv) return E_INVALIDARG;
    g = (GUID *)rex_CoTaskMemAlloc(sizeof(GUID));
    memset(pv, 0, 16);
    if (!g) return E_OUTOFMEMORY;
    *g = *id;
    *(WORD *)pv = 72;                                   /* VT_CLSID */
    *(GUID **)(pv + 8) = g;
    return S_OK;
}
/* VariantCompare: -1 / 0 / 1 for the usual scalar and string types, empty
 * variants first; values of different types are ordered by type */
REXAPI int WINAPI rex_VariantCompare(const BYTE *a, const BYTE *b)
{
    HOST37("PROPSYS.DLL", VariantCompare, int, (const BYTE *, const BYTE *));
    WORD ta, tb;
    if (h) return h(a, b);
    ta = *(const WORD *)a; tb = *(const WORD *)b;
    if (ta != tb) return ta < tb ? -1 : 1;
    switch (ta) {
    case 0: case 1: return 0;                           /* VT_EMPTY, VT_NULL */
    case 2: { SHORT x = *(const SHORT *)(a + 8), y = *(const SHORT *)(b + 8); return x < y ? -1 : x > y; }
    case 18: { USHORT x = *(const USHORT *)(a + 8), y = *(const USHORT *)(b + 8); return x < y ? -1 : x > y; }
    case 3: case 22: { LONG x = *(const LONG *)(a + 8), y = *(const LONG *)(b + 8); return x < y ? -1 : x > y; }
    case 19: case 23: { ULONG x = *(const ULONG *)(a + 8), y = *(const ULONG *)(b + 8); return x < y ? -1 : x > y; }
    case 20: { LONGLONG x = *(const LONGLONG *)(a + 8), y = *(const LONGLONG *)(b + 8); return x < y ? -1 : x > y; }
    case 21: { ULONGLONG x = *(const ULONGLONG *)(a + 8), y = *(const ULONGLONG *)(b + 8); return x < y ? -1 : x > y; }
    case 4: { float x = *(const float *)(a + 8), y = *(const float *)(b + 8); return x < y ? -1 : x > y; }
    case 5: case 7: { double x = *(const double *)(a + 8), y = *(const double *)(b + 8); return x < y ? -1 : x > y; }
    case 11: { SHORT x = *(const SHORT *)(a + 8) != 0, y = *(const SHORT *)(b + 8) != 0; return x < y ? -1 : x > y; }
    case 8: case 31: {                                  /* VT_BSTR, VT_LPWSTR */
        LPCWSTR x = *(LPCWSTR const *)(a + 8), y = *(LPCWSTR const *)(b + 8); int r;
        if (!x || !y) return x == y ? 0 : (!x ? -1 : 1);
        r = lstrcmpiW(x, y);
        return r < 0 ? -1 : r > 0;
    }
    case 30: {                                          /* VT_LPSTR */
        LPCSTR x = *(LPCSTR const *)(a + 8), y = *(LPCSTR const *)(b + 8); int r;
        if (!x || !y) return x == y ? 0 : (!x ? -1 : 1);
        r = lstrcmpiA(x, y);
        return r < 0 ? -1 : r > 0;
    }
    case 72: {                                          /* VT_CLSID */
        const GUID *x = *(const GUID * const *)(a + 8), *y = *(const GUID * const *)(b + 8); int r;
        if (!x || !y) return x == y ? 0 : (!x ? -1 : 1);
        r = memcmp(x, y, sizeof(GUID));
        return r < 0 ? -1 : r > 0;
    }
    }
    { int r = memcmp(a + 8, b + 8, 8); return r < 0 ? -1 : r > 0; }
}

/* ======================================================================== */
/*  SECUR32, DHCPCSVC, OLE32                                                */
/* ======================================================================== */
REXAPI LONG WINAPI rex_AcquireCredentialsHandleW(LPWSTR pr, LPWSTR pkg, ULONG use, PVOID luid, PVOID auth,
                                                  PVOID getkey, PVOID arg, PVOID cred, PVOID exp)
{
    HOST37("SECUR32.DLL", AcquireCredentialsHandleW, LONG, (LPWSTR, LPWSTR, ULONG, PVOID, PVOID, PVOID, PVOID, PVOID, PVOID));
    if (h) return h(pr, pkg, use, luid, auth, getkey, arg, cred, exp);
    return (LONG)0x80090305L;                           /* SEC_E_SECPKG_NOT_FOUND */
}
REXAPI DWORD WINAPI rex_DhcpCApiInitialize(LPDWORD ver)
{
    HOST37("DHCPCSVC.DLL", DhcpCApiInitialize, DWORD, (LPDWORD));
    if (h) return h(ver);
    if (ver) *ver = 0;
    return ERROR_NOT_SUPPORTED;
}
REXAPI HRESULT WINAPI rex_RoGetAgileReference(int opts, REFIID riid, IUnknown *unk, void **out)
{
    HOST37("OLE32.DLL", RoGetAgileReference, HRESULT, (int, REFIID, IUnknown *, void **));
    if (h) return h(opts, riid, unk, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}

/* ======================================================================== */
/*  CRYPTUI: the certificate in a task dialog                               */
/* ======================================================================== */
HRESULT WINAPI rex_TaskDialog(HWND owner, HINSTANCE hi, LPCWSTR title, LPCWSTR instr, LPCWSTR content,
                              DWORD buttons, LPCWSTR icon, int *pButton);                 /* shimapi34.c */
typedef DWORD (WINAPI *P_GNSW)(const void *, DWORD, DWORD, void *, LPWSTR, DWORD);
static void ft37(const FILETIME *f, WCHAR *out, int n)
{
    SYSTEMTIME st; char a[64];
    if (!FileTimeToSystemTime(f, &st)) { out[0] = 0; return; }
    wsprintfA(a, "%04u-%02u-%02u %02u:%02u UTC", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
    MultiByteToWideChar(CP_ACP, 0, a, -1, out, n);
}
DWORD WINAPI rex_CertGetNameStringW(PVOID c, DWORD t, DWORD f, PVOID p, LPWSTR out, DWORD n);      /* shimapi10.c */
REXAPI BOOL WINAPI rex_CryptUIDlgViewCertificateW(const BYTE *info, BOOL *changed)
{
    HOST37("CRYPTUI.DLL", CryptUIDlgViewCertificateW, BOOL, (const BYTE *, BOOL *));
    /* CRYPTUI_VIEWCERTIFICATE_STRUCTW: dwSize, hwndParent, dwFlags, szTitle, pCertContext */
    const CERT_CONTEXT *cc; HWND owner; LPCWSTR title;
    P_GNSW gns; WCHAR subj[256], iss[256], from[64], to[64], body[1400], serial[100]; DWORD i; int k = 0;
    if (h) return h(info, changed);
    if (changed) *changed = FALSE;
    if (!info) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    owner = *(HWND *)(info + 4);
    title = *(LPCWSTR *)(info + 12);
    cc = *(const CERT_CONTEXT **)(info + 16);
    if (!cc || !cc->pCertInfo) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    gns = (P_GNSW)rex_CertGetNameStringW;
    { P_GNSW hg = (P_GNSW)host37("CRYPT32.DLL", "CertGetNameStringW"); if (hg) gns = hg; }
    subj[0] = iss[0] = 0;
    if (gns) {
        gns(cc, 4 /* CERT_NAME_SIMPLE_DISPLAY_TYPE */, 0, NULL, subj, 256);
        gns(cc, 4, 1 /* CERT_NAME_ISSUER_FLAG */, NULL, iss, 256);
    }
    ft37(&cc->pCertInfo->NotBefore, from, 64);
    ft37(&cc->pCertInfo->NotAfter, to, 64);
    for (i = cc->pCertInfo->SerialNumber.cbData; i > 0 && k < 96; i--) {   /* stored least significant byte first */
        static const char hx[] = "0123456789ABCDEF";
        BYTE b = cc->pCertInfo->SerialNumber.pbData[i - 1];
        serial[k++] = (WCHAR)hx[b >> 4]; serial[k++] = (WCHAR)hx[b & 15];
    }
    serial[k] = 0;
    {
        static const WCHAR f1[] = L"Issued to: ", f2[] = L"\nIssued by: ", f3[] = L"\nValid from: ", f4[] = L"\nValid to: ", f5[] = L"\nSerial number: ";
        const WCHAR *parts[10]; int p, n = 0;
        parts[0] = f1; parts[1] = subj; parts[2] = f2; parts[3] = iss; parts[4] = f3; parts[5] = from;
        parts[6] = f4; parts[7] = to; parts[8] = f5; parts[9] = serial;
        for (p = 0; p < 10; p++) {
            int L = lstrlenW(parts[p]);
            if (n + L >= 1399) L = 1399 - n;
            memcpy(body + n, parts[p], L * sizeof(WCHAR)); n += L;
        }
        body[n] = 0;
    }
    rex_TaskDialog(owner, NULL, title ? title : L"Certificate", L"Certificate Information", body,
                   0x20 /* TDCBF_CLOSE_BUTTON */, (LPCWSTR)(ULONG_PTR)(WORD)-3, NULL);
    return TRUE;
}

/* ======================================================================== */
/*  Media Foundation: not present                                           */
/* ======================================================================== */
/* MFStartup, MFShutdown, MFCreateAttributes / MediaType / Sample / buffers,
 * MFTEnumEx, MFEnumDeviceSources and the wave format conversions: shimapi45.c */
REXAPI LONGLONG WINAPI rex_MFGetSystemTime(void)
{
    HOST37("MFPLAT.DLL", MFGetSystemTime, LONGLONG, (void));
    LARGE_INTEGER f, c;
    if (h) return h();
    if (QueryPerformanceFrequency(&f) && f.QuadPart && QueryPerformanceCounter(&c))
        return (LONGLONG)((double)c.QuadPart * 1e7 / (double)f.QuadPart);   /* 100-ns units */
    return (LONGLONG)GetTickCount() * 10000;
}
REXAPI HRESULT WINAPI rex_MFFrameRateToAverageTimePerFrame(UINT32 num, UINT32 den, UINT64 *out)
{
    HOST37("MFPLAT.DLL", MFFrameRateToAverageTimePerFrame, HRESULT, (UINT32, UINT32, UINT64 *));
    if (h) return h(num, den, out);
    if (!out) return E_POINTER;
    *out = num ? (UINT64)(((ULONGLONG)den * 10000000ULL + num / 2) / num) : 0;
    return S_OK;
}
/* the factories: E_NOTIMPL, their output pointer cleared */
#define MF_NA(dll, name, decl, args, outp) \
REXAPI HRESULT WINAPI rex_##name decl \
{ \
    HOST37(dll, name, HRESULT, decl); \
    if (h) return h args; \
    outp; \
    return E_NOTIMPL; \
}
#define Z(p) if (p) *(void **)(p) = NULL
MF_NA("MFPLAT.DLL", MFCreateEventQueue, (void *a), (a), Z(a))
MF_NA("MFPLAT.DLL", MFCreateAsyncResult, (void *a, void *b, void *c, void *d), (a, b, c, d), Z(d))
MF_NA("MFPLAT.DLL", MFCreateMediaBufferWrapper, (void *a, DWORD b, DWORD c, void *d), (a, b, c, d), Z(d))
MF_NA("MFPLAT.DLL", MFCreatePresentationDescriptor, (DWORD a, void *b, void *c), (a, b, c), Z(c))
MF_NA("MFPLAT.DLL", MFSerializeAttributesToStream, (void *a, DWORD b, void *c), (a, b, c), (void)0)
MF_NA("MFPLAT.DLL", MFCreateDXGIDeviceManager, (UINT *a, void *b), (a, b), Z(b))
MF_NA("MFPLAT.DLL", MFLockDXGIDeviceManager, (UINT *a, void *b), (a, b), Z(b))
MF_NA("MFPLAT.DLL", MFUnlockDXGIDeviceManager, (void), (), (void)0)
MF_NA("MFPLAT.DLL", MFCreateStreamDescriptor, (DWORD a, DWORD b, void *c, void *d), (a, b, c, d), Z(d))
MF_NA("MFPLAT.DLL", MFCreateDXGISurfaceBuffer, (REFIID a, void *b, UINT c, BOOL d, void *e), (a, b, c, d, e), Z(e))
MF_NA("MFPLAT.DLL", MFCreateMediaEvent, (DWORD a, const GUID *b, HRESULT c, const void *d, void *e), (a, b, c, d, e), Z(e))
MF_NA("MF.DLL", MFCreateDeviceSource, (void *a, void *b), (a, b), Z(b))
MF_NA("MFREADWRITE.DLL", MFCreateSourceReaderFromMediaSource, (void *a, void *b, void *c), (a, b, c), Z(c))
#undef Z

/* MMDevAPI (ordinal 17, Windows 8): no audio endpoints to activate here */
MF_NA("MMDEVAPI.DLL", ActivateAudioInterfaceAsync, (LPCWSTR a, REFIID b, void *c, void *d, void *e), (a, b, c, d, e), if (e) *(void **)e = NULL)

/* ======================================================================== */
/*  WINTRUST: catalogs                                                      */
/* ======================================================================== */
#define CAT_NA(name, decl, args, zero) \
REXAPI BOOL WINAPI rex_##name decl \
{ \
    HOST37("WINTRUST.DLL", name, BOOL, decl); \
    if (h) return h args; \
    zero; \
    SetLastError(ERROR_NOT_SUPPORTED); \
    return FALSE; \
}
CAT_NA(CryptCATAdminAcquireContext, (HANDLE *a, const GUID *b, DWORD c), (a, b, c), if (a) *a = NULL)
CAT_NA(CryptCATAdminReleaseContext, (HANDLE a, DWORD b), (a, b), (void)0)
CAT_NA(CryptCATAdminReleaseCatalogContext, (HANDLE a, HANDLE b, DWORD c), (a, b, c), (void)0)
CAT_NA(CryptCATAdminCalcHashFromFileHandle, (HANDLE a, DWORD *b, BYTE *c, DWORD d), (a, b, c, d), (void)0)
CAT_NA(CryptCATCatalogInfoFromContext, (HANDLE a, void *b, DWORD c), (a, b, c), (void)0)
REXAPI HANDLE WINAPI rex_CryptCATAdminEnumCatalogFromHash(HANDLE a, BYTE *b, DWORD c, DWORD d, HANDLE *e)
{
    HOST37("WINTRUST.DLL", CryptCATAdminEnumCatalogFromHash, HANDLE, (HANDLE, BYTE *, DWORD, DWORD, HANDLE *));
    if (h) return h(a, b, c, d, e);
    SetLastError(ERROR_NOT_FOUND);
    return NULL;
}

/* ======================================================================== */
/*  KERNEL32 (Windows 8.1): DiscardVirtualMemory, Offer / Reclaim            */
/* ======================================================================== */
/* the pages stay committed, their contents may go: MEM_RESET where the system
 * has it, else decommitted and committed again with the protection each
 * had (zero-filled, which a discard allows) */
REXAPI DWORD WINAPI rex_DiscardVirtualMemory(PVOID a, SIZE_T n)
{
    HOST37("KERNEL32.DLL", DiscardVirtualMemory, DWORD, (PVOID, SIZE_T));
    BYTE *p, *end; MEMORY_BASIC_INFORMATION mi; SYSTEM_INFO si;
    if (h) return h(a, n);
    if (!a || !n) return ERROR_INVALID_PARAMETER;
    if (VirtualAlloc(a, n, 0x00080000UL /* MEM_RESET */, PAGE_NOACCESS)) return ERROR_SUCCESS;
    GetSystemInfo(&si);
    p = (BYTE *)((ULONG_PTR)a & ~(ULONG_PTR)(si.dwPageSize - 1));
    end = (BYTE *)a + n;
    while (p < end) {
        BYTE *re; SIZE_T len;
        if (!VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT) return ERROR_INVALID_ADDRESS;
        re = (BYTE *)mi.BaseAddress + mi.RegionSize;
        len = (SIZE_T)((re < end ? re : end) - p);
        len = (len + si.dwPageSize - 1) & ~(SIZE_T)(si.dwPageSize - 1);
        if (!VirtualFree(p, len, MEM_DECOMMIT) || !VirtualAlloc(p, len, MEM_COMMIT, mi.Protect)) return GetLastError();
        p += len;
    }
    return ERROR_SUCCESS;
}
/* an offer lets the system take the pages; keeping them is allowed, so the
 * contents are simply kept and a reclaim finds them intact */
REXAPI DWORD WINAPI rex_OfferVirtualMemory(PVOID a, SIZE_T n, int prio)
{
    HOST37("KERNEL32.DLL", OfferVirtualMemory, DWORD, (PVOID, SIZE_T, int));
    MEMORY_BASIC_INFORMATION mi;
    if (h) return h(a, n, prio);
    if (!a || !n || !VirtualQuery(a, &mi, sizeof mi) || mi.State != MEM_COMMIT) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}
REXAPI DWORD WINAPI rex_ReclaimVirtualMemory(const void *a, SIZE_T n)
{
    HOST37("KERNEL32.DLL", ReclaimVirtualMemory, DWORD, (const void *, SIZE_T));
    MEMORY_BASIC_INFORMATION mi;
    if (h) return h(a, n);
    if (!a || !n || !VirtualQuery(a, &mi, sizeof mi) || mi.State != MEM_COMMIT) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}
