/*
 * shimapi193.c - RetroExtender shim: what the Chromium family still lacked
 * by ages2001
 *
 * Found with the imports and delay imports of Chrome 159, a Chromium snapshot
 * (1780040) and Supermium 150, all 32-bit.
 *
 *   ws2_32     GetAddrInfoExW, FreeAddrInfoExW, GetAddrInfoExCancel: DNS and
 *              hosts names over GetAddrInfoW, at once or in a thread of its
 *              own (event or completion routine).  A name service provider of
 *              one's own (credentials, blobs) is not there.
 *   propsys    InitPropVariantFromStringVector
 *   user32     IsWindowArranged: no window is "snapped" before Windows 10
 *   dwrite     DWriteCreateFactory for DLLs that are bound to DWRITE.DLL when
 *              they are loaded (Chrome's); who loads it by name gets REXDW.DLL
 *              itself (REXCORE, include/rexdlls.h)
 *   userenv    EnterCriticalPolicySection, LeaveCriticalPolicySection: a real
 *              lock between the programs that ask
 *   uiautomationcore  UiaDisconnectProvider (no client holds one)
 *
 * and entry points of parts of Windows that are not there at all.  A program
 * loads their DLLs when it needs them and Chromium ends itself when one is
 * missing, so they are there and say so, each in its own way:
 *
 *   wevtapi    the event log of Vista        ERROR_EVT_CHANNEL_NOT_FOUND
 *   ndfapi     network diagnostics           E_NOTIMPL
 *   tbs        the TPM                       TBS_E_TPM_NOT_FOUND
 *   powrprof   power plans                   ERROR_FILE_NOT_FOUND
 *   d3d12      Direct3D 12                   DXGI_ERROR_UNSUPPORTED
 *   dcomp      DirectComposition             DXGI_ERROR_UNSUPPORTED
 *   winusb     USB devices without a driver  ERROR_NOT_SUPPORTED
 *   bthprops   Bluetooth                     no radio (ERROR_NO_MORE_ITEMS)
 *   esent      the ESE database engine       JET_errDisabledFunctionality
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                    /* shimapi11.c */
void WINAPI rex_CoTaskMemFree(LPVOID p);

/* ---- ws2_32: names, with a thread ------------------------------------------ */
typedef struct AI193 { int flags, family, socktype, protocol; SIZE_T addrlen; WCHAR *canon; void *addr; struct AI193 *next; } AI193;          /* ADDRINFOW */
typedef struct AIX193 { int flags, family, socktype, protocol; SIZE_T addrlen; WCHAR *canon; void *addr; void *blob; SIZE_T bloblen; GUID *prov; struct AIX193 *next; } AIX193;       /* ADDRINFOEXW */
typedef void (CALLBACK *DONE193)(DWORD err, DWORD bytes, LPOVERLAPPED ov);
int WINAPI rex_GetAddrInfoW(const WCHAR *node, const WCHAR *service, const AI193 *hints, AI193 **res);                /* shimapi31.c */
void WINAPI rex_FreeAddrInfoW(AI193 *ai);
#define E_CANCELLED193  10111                                   /* WSA_E_CANCELLED */
#define PENDING193      997                                     /* WSA_IO_PENDING */
typedef struct JOB193 { struct JOB193 *next; WCHAR *node, *svc; AI193 hints; int hashints, cancelled; AIX193 **res; LPOVERLAPPED ov; DONE193 done; DWORD wait; } JOB193;
static CRITICAL_SECTION cs193; static LONG cs193i; static JOB193 *jobs193;
static void lock193(void) { rexl_cs_once(&cs193i, &cs193); EnterCriticalSection(&cs193); }
#define unlock193() LeaveCriticalSection(&cs193)
static WCHAR *dup193(const WCHAR *s)
{
    int n = 0; WCHAR *d;
    if (!s) return NULL;
    while (s[n]) n++;
    d = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR));
    if (d) memcpy(d, s, (n + 1) * sizeof(WCHAR));
    return d;
}
static void free193(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
REXAPI void WINAPI rex_FreeAddrInfoExW(AIX193 *a) { while (a) { AIX193 *n = a->next; free193(a->canon); free193(a->addr); free193(a); a = n; } }
static int look193(const WCHAR *node, const WCHAR *svc, const AI193 *hints, AIX193 **res)
{
    AI193 *l = NULL, *q; AIX193 *head = NULL, **t = &head, *x; int e = rex_GetAddrInfoW(node, svc, hints, &l);
    *res = NULL;
    if (e) return e;
    for (q = l; q; q = q->next) {
        x = (AIX193 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *x);
        if (x) {
            x->flags = q->flags; x->family = q->family; x->socktype = q->socktype; x->protocol = q->protocol; x->addrlen = q->addrlen; x->canon = dup193(q->canon);
            if (q->addr && (x->addr = HeapAlloc(GetProcessHeap(), 0, q->addrlen)) != NULL) memcpy(x->addr, q->addr, q->addrlen);
        }
        if (!x || (q->addr && !x->addr)) { if (x) { free193(x->canon); free193(x); } rex_FreeAddrInfoExW(head); rex_FreeAddrInfoW(l); return 8; }      /* WSA_NOT_ENOUGH_MEMORY */
        *t = x; t = &x->next;
    }
    rex_FreeAddrInfoW(l);
    *res = head;
    return 0;
}
static void end193(JOB193 *j) { free193(j->node); free193(j->svc); free193(j); }
/* the answer, unless GetAddrInfoExCancel gave it already */
static void tell193(JOB193 *j, int e, AIX193 *r)
{
    JOB193 **p; int late;
    lock193();
    for (p = &jobs193; *p && *p != j; p = &(*p)->next) ;
    if (*p) *p = j->next;
    late = j->cancelled;
    if (!late) { if (j->res) *j->res = r; if (j->ov) j->ov->Internal = (ULONG_PTR)e; }
    unlock193();
    if (late) { rex_FreeAddrInfoExW(r); return; }
    if (j->done) j->done((DWORD)e, 0, j->ov);
    else if (j->ov && j->ov->hEvent) SetEvent(j->ov->hEvent);
}
static DWORD WINAPI run193(LPVOID p)
{
    JOB193 *j = (JOB193 *)p; AIX193 *r = NULL; int e = look193(j->node, j->svc, j->hashints ? &j->hints : NULL, &r);
    tell193(j, e, r); end193(j);
    return 0;
}
REXAPI int WINAPI rex_GetAddrInfoExW(const WCHAR *node, const WCHAR *svc, DWORD space, GUID *prov, const AIX193 *hints, AIX193 **res, void *tmo, LPOVERLAPPED ov, DONE193 done, HANDLE *cancel)
{
    typedef int (WINAPI *P)(const WCHAR *, const WCHAR *, DWORD, GUID *, const AIX193 *, AIX193 **, void *, LPOVERLAPPED, DONE193, HANDLE *);
    static P h; static int asked; HMODULE m; JOB193 *j; HANDLE t; DWORD id; AI193 hi; int e;
    if (!asked) { m = GetModuleHandleA("WS2_32.DLL"); if (m) h = (P)GetProcAddress(m, "GetAddrInfoExW"); asked = 1; }
    if (h) return h(node, svc, space, prov, hints, res, tmo, ov, done, cancel);
    if (cancel) *cancel = NULL;
    if (!res) return 10022;                                     /* WSAEINVAL */
    *res = NULL;
    if (prov || (space && space != 12 /* NS_DNS */)) return 10022;
    memset(&hi, 0, sizeof hi);
    if (hints) { if (hints->blob) return 10022; hi.flags = hints->flags & 0xFFFF; hi.family = hints->family; hi.socktype = hints->socktype; hi.protocol = hints->protocol; }
    if (!ov && !done) return look193(node, svc, hints ? &hi : NULL, res);
    if (!ov) return 10022;
    j = (JOB193 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *j);
    if (!j) return 8;
    j->node = dup193(node); j->svc = dup193(svc); j->hints = hi; j->hashints = hints != NULL; j->res = res; j->ov = ov; j->done = done;
    if ((node && !j->node) || (svc && !j->svc)) { end193(j); return 8; }
    ov->Internal = PENDING193; ov->InternalHigh = 0;
    if (!done && ov->hEvent) ResetEvent(ov->hEvent);
    lock193(); j->next = jobs193; jobs193 = j; if (cancel) *cancel = (HANDLE)j; unlock193();
    t = CreateThread(NULL, 0, run193, j, 0, &id);
    if (!t) {
        JOB193 **p; e = (int)GetLastError();
        lock193(); for (p = &jobs193; *p && *p != j; p = &(*p)->next) ; if (*p) *p = j->next; if (cancel) *cancel = NULL; unlock193();
        end193(j); return e ? e : 8;
    }
    CloseHandle(t);
    return PENDING193;
}
/* the question is given up: its answer comes now, WSA_E_CANCELLED.  (The thread
 * goes on to its end by itself - gethostbyname cannot be stopped.) */
REXAPI int WINAPI rex_GetAddrInfoExCancel(HANDLE *cancel)
{
    typedef int (WINAPI *P)(HANDLE *);
    HMODULE m = GetModuleHandleA("WS2_32.DLL"); P h = m ? (P)GetProcAddress(m, "GetAddrInfoExCancel") : NULL; JOB193 *j; DONE193 done = NULL; LPOVERLAPPED ov = NULL; int hit = 0;
    if (h) return h(cancel);
    if (!cancel || !*cancel) return 6;                          /* WSA_INVALID_HANDLE */
    lock193();
    for (j = jobs193; j && (HANDLE)j != *cancel; j = j->next) ;
    if (j && !j->cancelled) { j->cancelled = hit = 1; done = j->done; ov = j->ov; ov->Internal = E_CANCELLED193; }
    *cancel = NULL;
    unlock193();
    if (!hit) return 6;
    if (done) done(E_CANCELLED193, 0, ov); else if (ov->hEvent) SetEvent(ov->hEvent);
    return 0;
}

/* ---- propsys ------------------------------------------------------------------ */
typedef struct { WORD vt, r1, r2, r3; ULONG n; void *p; } PVV193;                       /* PROPVARIANT with a CALPWSTR */
REXAPI HRESULT WINAPI rex_InitPropVariantFromStringVector(const WCHAR *const *s, ULONG n, PVV193 *v)
{
    typedef HRESULT (WINAPI *P)(const WCHAR *const *, ULONG, PVV193 *);
    HMODULE m = GetModuleHandleA("PROPSYS.DLL"); P h = m ? (P)GetProcAddress(m, "InitPropVariantFromStringVector") : NULL; WCHAR **a; ULONG i; int k;
    if (h) return h(s, n, v);
    if (!v) return E_INVALIDARG;
    memset(v, 0, 8 + sizeof(ULONG_PTR) + sizeof(void *));
    if (n && !s) return E_INVALIDARG;
    a = (WCHAR **)rex_CoTaskMemAlloc((n ? n : 1) * sizeof *a);
    if (!a) return E_OUTOFMEMORY;
    for (i = 0; i < n; i++) {
        for (k = 0; s[i] && s[i][k]; k++) ;
        a[i] = (WCHAR *)rex_CoTaskMemAlloc((SIZE_T)(k + 1) * sizeof(WCHAR));
        if (!a[i]) { while (i--) rex_CoTaskMemFree(a[i]); rex_CoTaskMemFree(a); return E_OUTOFMEMORY; }
        memcpy(a[i], s[i] ? s[i] : L"", (SIZE_T)k * sizeof(WCHAR)); a[i][k] = 0;
    }
    v->vt = 0x101F;                                             /* VT_VECTOR | VT_LPWSTR */
    v->n = n; v->p = a;
    return S_OK;
}

/* ---- dwrite ------------------------------------------------------------------------ */
REXAPI HRESULT WINAPI rex_DWriteCreateFactory(int type, const GUID *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(int, const GUID *, void **); typedef HMODULE (WINAPI *PN)(LPCSTR); static P f; static int asked; HMODULE m, c; PN need;
    if (!asked) {
        m = GetModuleHandleA("DWRITE.DLL");
        if (!m) m = GetModuleHandleA("REXDW.DLL");
        if (!m && (c = GetModuleHandleA("REXCORE.DLL")) != NULL && (need = (PN)GetProcAddress(c, "RexNeedDll")) != NULL) m = need("DWRITE.DLL");
        if (m) f = (P)GetProcAddress(m, "DWriteCreateFactory");
        asked = 1;
        rexsh_trace("DWriteCreateFactory", m ? "" : "no DirectWrite", (DWORD)(ULONG_PTR)m, f != NULL);
    }
    if (f) return f(type, iid, out);
    if (out) *out = NULL;
    return (HRESULT)0x80004001L;                                /* E_NOTIMPL */
}

/* ---- user32, uiautomationcore, userenv ------------------------------------------ */
REXAPI BOOL WINAPI rex_IsWindowArranged(HWND w)
{
    typedef BOOL (WINAPI *P)(HWND); P h = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "IsWindowArranged");
    if (h) return h(w);
    if (!IsWindow(w)) SetLastError(ERROR_INVALID_WINDOW_HANDLE);
    return FALSE;
}
REXAPI HRESULT WINAPI rex_UiaDisconnectProvider(void *p) { return p ? S_OK : E_INVALIDARG; }
REXAPI HANDLE WINAPI rex_EnterCriticalPolicySection(BOOL machine)
{
    HANDLE h = CreateMutexA(NULL, FALSE, machine ? "RexMachinePolicy" : "RexUserPolicy");
    if (h) WaitForSingleObject(h, INFINITE);
    return h;
}
REXAPI BOOL WINAPI rex_LeaveCriticalPolicySection(HANDLE h) { BOOL r; if (!h) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; } r = ReleaseMutex(h); return CloseHandle(h) && r; }

/* ---- parts of Windows that are not there ------------------------------------------ */
#define U193 (void)
static BOOL no193(DWORD e) { SetLastError(e); return FALSE; }
#define EVT193 15007                                            /* ERROR_EVT_CHANNEL_NOT_FOUND */
REXAPI HANDLE WINAPI rex_EvtQuery(HANDLE s, LPCWSTR path, LPCWSTR q, DWORD fl) { U193 s; U193 path; U193 q; U193 fl; no193(EVT193); return NULL; }
REXAPI HANDLE WINAPI rex_EvtCreateRenderContext(DWORD n, LPCWSTR *paths, DWORD fl) { U193 n; U193 paths; U193 fl; no193(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
REXAPI BOOL WINAPI rex_EvtNext(HANDLE rs, DWORD n, HANDLE *ev, DWORD tmo, DWORD fl, DWORD *got) { U193 rs; U193 n; U193 ev; U193 tmo; U193 fl; if (got) *got = 0; return no193(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_EvtRender(HANDLE c, HANDLE f, DWORD fl, DWORD cb, void *buf, DWORD *used, DWORD *props) { U193 c; U193 f; U193 fl; U193 cb; U193 buf; if (used) *used = 0; if (props) *props = 0; return no193(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_EvtClose(HANDLE h) { U193 h; return no193(ERROR_INVALID_HANDLE); }

REXAPI HRESULT WINAPI rex_NdfCreateWebIncident(LPCWSTR url, HANDLE *h) { U193 url; if (h) *h = NULL; return E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_NdfExecuteDiagnosis(HANDLE h, HWND w) { U193 h; U193 w; return E_NOTIMPL; }
REXAPI HRESULT WINAPI rex_NdfCloseIncident(HANDLE h) { U193 h; return E_NOTIMPL; }

#define NOTPM193 0x8028400FUL                                   /* TBS_E_TPM_NOT_FOUND */
REXAPI DWORD WINAPI rex_Tbsi_GetDeviceInfo(DWORD cb, void *info) { U193 cb; U193 info; return NOTPM193; }
REXAPI DWORD WINAPI rex_Tbsi_Context_Create(const void *p, HANDLE *c) { U193 p; if (c) *c = NULL; return NOTPM193; }
REXAPI DWORD WINAPI rex_Tbsip_Context_Close(HANDLE c) { U193 c; return 0x80284004UL; }                                  /* TBS_E_INVALID_CONTEXT */
REXAPI DWORD WINAPI rex_Tbsip_Submit_Command(HANDLE c, DWORD loc, DWORD prio, const BYTE *in, DWORD n, BYTE *out, DWORD *m) { U193 c; U193 loc; U193 prio; U193 in; U193 n; U193 out; U193 m; return 0x80284004UL; }

REXAPI DWORD WINAPI rex_PowerGetActiveScheme(HKEY k, GUID **g) { U193 k; if (g) *g = NULL; return ERROR_FILE_NOT_FOUND; }
REXAPI DWORD WINAPI rex_PowerReadACValue(HKEY k, const GUID *s, const GUID *sub, const GUID *set, DWORD *t, BYTE *b, DWORD *n) { U193 k; U193 s; U193 sub; U193 set; U193 t; U193 b; U193 n; return ERROR_FILE_NOT_FOUND; }
REXAPI DWORD WINAPI rex_PowerReadDCValue(HKEY k, const GUID *s, const GUID *sub, const GUID *set, DWORD *t, BYTE *b, DWORD *n) { return rex_PowerReadACValue(k, s, sub, set, t, b, n); }

#define UNSUP193 ((HRESULT)0x887A0004L)                         /* DXGI_ERROR_UNSUPPORTED */
REXAPI HRESULT WINAPI rex_D3D12CreateDevice(void *ad, int level, const GUID *iid, void **out) { U193 ad; U193 level; U193 iid; if (out) *out = NULL; return UNSUP193; }
REXAPI HRESULT WINAPI rex_DCompositionCreateDevice(void *dx, const GUID *iid, void **out) { U193 dx; U193 iid; if (out) *out = NULL; return UNSUP193; }
REXAPI HRESULT WINAPI rex_DCompositionCreateDevice2(void *dx, const GUID *iid, void **out) { U193 dx; U193 iid; if (out) *out = NULL; return UNSUP193; }
REXAPI HRESULT WINAPI rex_DCompositionCreateSurfaceHandle(DWORD acc, void *sa, HANDLE *h) { U193 acc; U193 sa; if (h) *h = NULL; return UNSUP193; }

REXAPI BOOL WINAPI rex_WinUsb_Initialize(HANDLE d, HANDLE *h) { U193 d; if (h) *h = NULL; return no193(ERROR_NOT_SUPPORTED); }
REXAPI BOOL WINAPI rex_WinUsb_Free(HANDLE h) { U193 h; return no193(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_WinUsb_GetAssociatedInterface(HANDLE h, UCHAR i, HANDLE *o) { U193 h; U193 i; if (o) *o = NULL; return no193(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_WinUsb_GetOverlappedResult(HANDLE h, LPOVERLAPPED ov, DWORD *n, BOOL wait) { U193 h; U193 ov; U193 wait; if (n) *n = 0; return no193(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_WinUsb_ReadPipe(HANDLE h, UCHAR p, BYTE *b, DWORD n, DWORD *got, LPOVERLAPPED ov) { U193 h; U193 p; U193 b; U193 n; U193 ov; if (got) *got = 0; return no193(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_WinUsb_WritePipe(HANDLE h, UCHAR p, BYTE *b, DWORD n, DWORD *got, LPOVERLAPPED ov) { U193 h; U193 p; U193 b; U193 n; U193 ov; if (got) *got = 0; return no193(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_WinUsb_ResetPipe(HANDLE h, UCHAR p) { U193 h; U193 p; return no193(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_WinUsb_SetCurrentAlternateSetting(HANDLE h, UCHAR s) { U193 h; U193 s; return no193(ERROR_INVALID_HANDLE); }
typedef struct { BYTE type, req; WORD val, idx, len; } SETUP193;                                  /* WINUSB_SETUP_PACKET, by value */
REXAPI BOOL WINAPI rex_WinUsb_ControlTransfer(HANDLE h, SETUP193 s, BYTE *b, DWORD n, DWORD *got, LPOVERLAPPED ov) { U193 h; U193 s; U193 b; U193 n; U193 ov; if (got) *got = 0; return no193(ERROR_INVALID_HANDLE); }

#define NOBT193 ERROR_NO_MORE_ITEMS
REXAPI HANDLE WINAPI rex_BluetoothFindFirstRadio(const void *p, HANDLE *r) { U193 p; if (r) *r = NULL; no193(NOBT193); return NULL; }
REXAPI BOOL WINAPI rex_BluetoothFindRadioClose(HANDLE f) { U193 f; return no193(ERROR_INVALID_HANDLE); }
REXAPI HANDLE WINAPI rex_BluetoothFindFirstDevice(const void *p, void *i) { U193 p; U193 i; no193(NOBT193); return NULL; }
REXAPI BOOL WINAPI rex_BluetoothFindNextDevice(HANDLE f, void *i) { U193 f; U193 i; return no193(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_BluetoothFindDeviceClose(HANDLE f) { U193 f; return no193(ERROR_INVALID_HANDLE); }
REXAPI DWORD WINAPI rex_BluetoothGetRadioInfo(HANDLE r, void *i) { U193 r; U193 i; return ERROR_INVALID_HANDLE; }
REXAPI BOOL WINAPI rex_BluetoothIsConnectable(HANDLE r) { U193 r; return FALSE; }
REXAPI BOOL WINAPI rex_BluetoothEnableDiscovery(HANDLE r, BOOL on) { U193 r; U193 on; return FALSE; }
REXAPI BOOL WINAPI rex_BluetoothEnableIncomingConnections(HANDLE r, BOOL on) { U193 r; U193 on; return FALSE; }
REXAPI DWORD WINAPI rex_BluetoothSdpGetElementData(BYTE *s, ULONG n, void *d) { U193 s; U193 n; U193 d; return ERROR_NOT_SUPPORTED; }
REXAPI DWORD WINAPI rex_BluetoothSdpGetContainerElementData(BYTE *s, ULONG n, void **e, void *d) { U193 s; U193 n; U193 e; U193 d; return ERROR_NOT_SUPPORTED; }
REXAPI DWORD WINAPI rex_BluetoothSdpGetAttributeValue(BYTE *s, ULONG n, USHORT a, void *d) { U193 s; U193 n; U193 a; U193 d; return ERROR_NOT_SUPPORTED; }

#define NOJET193 (-112L)                                        /* JET_errDisabledFunctionality */
REXAPI long WINAPI rex_JetCreateInstanceW(ULONG_PTR *i, LPCWSTR n) { U193 n; if (i) *i = 0; return NOJET193; }
REXAPI long WINAPI rex_JetSetSystemParameterW(ULONG_PTR *i, ULONG_PTR s, ULONG p, ULONG_PTR l, LPCWSTR v) { U193 i; U193 s; U193 p; U193 l; U193 v; return NOJET193; }
REXAPI long WINAPI rex_JetInit(ULONG_PTR *i) { U193 i; return NOJET193; }
REXAPI long WINAPI rex_JetTerm(ULONG_PTR i) { U193 i; return NOJET193; }
REXAPI long WINAPI rex_JetBeginSessionW(ULONG_PTR i, ULONG_PTR *s, LPCWSTR u, LPCWSTR p) { U193 i; U193 u; U193 p; if (s) *s = 0; return NOJET193; }
REXAPI long WINAPI rex_JetAttachDatabase2W(ULONG_PTR s, LPCWSTR f, ULONG m, ULONG g) { U193 s; U193 f; U193 m; U193 g; return NOJET193; }
REXAPI long WINAPI rex_JetOpenDatabaseW(ULONG_PTR s, LPCWSTR f, LPCWSTR c, ULONG *d, ULONG g) { U193 s; U193 f; U193 c; U193 g; if (d) *d = 0; return NOJET193; }
REXAPI long WINAPI rex_JetOpenTableW(ULONG_PTR s, ULONG d, LPCWSTR n, const void *p, ULONG c, ULONG g, ULONG_PTR *t) { U193 s; U193 d; U193 n; U193 p; U193 c; U193 g; if (t) *t = 0; return NOJET193; }
REXAPI long WINAPI rex_JetCloseTable(ULONG_PTR s, ULONG_PTR t) { U193 s; U193 t; return NOJET193; }
REXAPI long WINAPI rex_JetGetTableColumnInfoW(ULONG_PTR s, ULONG_PTR t, LPCWSTR n, void *r, ULONG c, ULONG l) { U193 s; U193 t; U193 n; U193 r; U193 c; U193 l; return NOJET193; }
REXAPI long WINAPI rex_JetMove(ULONG_PTR s, ULONG_PTR t, long r, ULONG g) { U193 s; U193 t; U193 r; U193 g; return NOJET193; }
REXAPI long WINAPI rex_JetRetrieveColumn(ULONG_PTR s, ULONG_PTR t, ULONG c, void *d, ULONG n, ULONG *a, ULONG g, void *i) { U193 s; U193 t; U193 c; U193 d; U193 n; U193 a; U193 g; U193 i; return NOJET193; }
