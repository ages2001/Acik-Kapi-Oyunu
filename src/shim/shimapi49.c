/*
 * shimapi49.c - RetroExtender shim: in-process COM activation for systems
 *               without OLE32 (Windows NT 3.1), and smaller gaps found by
 *               the import checks of the requested applications
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1 has no 32-bit OLE: REXSHIM is its OLE32.  Until now its
 * CoCreateInstance knew only the classes REXSHIM implements itself
 * (shimapi16.c); a class a program registers in HKEY_CLASSES_ROOT\CLSID
 * with an InprocServer32 DLL - its own plug-ins, a codec, a shell
 * extension that came with it - answered REGDB_E_CLASSNOTREG.  This batch
 * is the in-process half of the COM library, as OLE32 does it:
 *
 *   CoGetClassObject   the class objects registered by this process
 *                      (CoRegisterClassObject) first, then the registry:
 *                      CLSID\{...}\TreatAs, CLSID\{...}\InprocServer32
 *                      (default value, REG_EXPAND_SZ expanded), the DLL
 *                      loaded once per process, DllGetClassObject called;
 *   CoCreateInstance(Ex) through the class factory of CoGetClassObject
 *                      (shimapi11.c calls rexsh_com_create when the host
 *                      has no CoCreateInstance);
 *   CoRegisterClassObject / CoRevokeClassObject / CoSuspendClassObjects /
 *   CoResumeClassObjects / CoAddRefServerProcess / CoReleaseServerProcess,
 *   CoLoadLibrary / CoFreeLibrary / CoFreeAllLibraries /
 *   CoFreeUnusedLibraries(Ex) (DllCanUnloadNow asked, the DLL unloaded on
 *   S_OK), CoGetTreatAsClass, CoDosDateTimeToFileTime /
 *   CoFileTimeToDosDateTime.
 *
 * Every function first asks the system's OLE32: on NT 3.5 and later and on
 * Windows 95 with OLE it is used as it is, and this code runs only where a
 * function is absent (CoAddRefServerProcess and CoReleaseServerProcess came
 * with DCOM: Windows 95 without the DCOM update lacks them).  Out-of-process
 * servers (LocalServer32) need the RPC run time of OLE and are not started:
 * CLSCTX_LOCAL_SERVER alone answers REGDB_E_CLASSNOTREG as OLE32 does for a
 * class without a LocalServer32 key.
 *
 * The other functions:
 *   StrToInt64ExW / StrToInt64ExA  SHLWAPI 6 (Windows 2000's 5.0 lacks them)
 *   SHGetFileInfoA                 NT 3.1's SHELL32 has none (the W form is
 *                                  shimapi12.c; this one converts)
 *   CertNameToStrW / CertNameToStrA  an X.500 name (DER) as text: NT 3.1 and
 *                                  Windows 95 have no CRYPT32
 *   GetTraceEnableFlags / GetTraceEnableLevel (GetTraceLoggerHandle: shimapi10)
 *                                  event tracing (Windows 2000+): a provider
 *                                  that is never enabled gets no session
 *   _TrackMouseEvent               COMCTL32 4.70+: TrackMouseEvent (shimapi4)
 *   PathIsUNCW / PathIsUNCA        SHLWAPI path helper
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexclass.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c */
REXAPI int WINAPI rex_StringFromGUID2(REFGUID g, LPOLESTR s, int n);          /* shimapi11.c */
HRESULT WINAPI rex_RexCoCreateInstance(const GUID *clsid, const GUID *iid, void **out);   /* shimapi16.c */
HRESULT rexsh_net_class(REFCLSID c, REFIID i, void **o);                                      /* shimapi182.c: REXNET.DLL */
HRESULT rexsh_class_object(const GUID *clsid, const GUID *iid, void **out);                    /* shimapi280.c */

#define C49_NOTREG    ((HRESULT)0x80040154L)      /* REGDB_E_CLASSNOTREG      */
#define C49_DLLNF     ((HRESULT)0x800401F8L)      /* CO_E_DLLNOTFOUND         */
#define C49_ERRDLL    ((HRESULT)0x800401F9L)      /* CO_E_ERRORINDLL          */
#define C49_NOMATCH   ((HRESULT)0x800401F7L)      /* CO_E_OBJNOTREG           */
#define C49_INPROC    0x1                         /* CLSCTX_INPROC_SERVER     */
#define C49_HANDLER   0x2                         /* CLSCTX_INPROC_HANDLER    */
#define C49_MAXDLL    64
#define C49_MAXCLS    64

static const GUID iid49_unknown = { 0x00000000, 0x0000, 0x0000, { 0xC0,0,0,0,0,0,0,0x46 } };
static const GUID iid49_factory = { 0x00000001, 0x0000, 0x0000, { 0xC0,0,0,0,0,0,0,0x46 } };

static FARPROC host49(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = rexsh_host_lib(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

/* raw COM calls (no C++): slot n of the object's table */
typedef HRESULT (WINAPI *C49_QI)(void *, const GUID *, void **);
typedef ULONG (WINAPI *C49_REL)(void *);
typedef HRESULT (WINAPI *C49_CI)(void *, void *, const GUID *, void **);
static void **vt49(void *o) { return *(void ***)o; }
static HRESULT qi49(void *o, const GUID *i, void **out) { return ((C49_QI)vt49(o)[0])(o, i, out); }
static ULONG addref49(void *o) { return ((C49_REL)vt49(o)[1])(o); }
static ULONG rel49(void *o) { return ((C49_REL)vt49(o)[2])(o); }

static CRITICAL_SECTION cs49;
static volatile LONG cs49_state;
static LONG cs49_claim;
static void lock49(void)
{
    /* the first caller initialises; the claim is a separate flag, so a later
     * caller never turns an initialised state back (measured on NT 3.1: the
     * second COM call spun in Sleep(0) for ever - SHTEST's CoGetClassObject) */
    if (cs49_state != 2) {
        if (InterlockedExchange(&cs49_claim, 1) == 0) { InitializeCriticalSection(&cs49); cs49_state = 2; }
        else while (cs49_state != 2) Sleep(0);
    }
    EnterCriticalSection(&cs49);
}
static void unlock49(void) { LeaveCriticalSection(&cs49); }

/* ---- server DLLs loaded by the COM library ------------------------------ */
typedef struct { HMODULE m; int autofree; LONG refs; } C49_DLL;
static C49_DLL dll49[C49_MAXDLL];

/* the table holds one loader reference per DLL; a second load of the same
 * DLL gives its reference back.  refs counts CoLoadLibrary calls (a server
 * loaded for an activation has one, the COM library's own). */
static void keep49(HMODULE m, int autofree, int counted)
{
    int k, freeslot = -1, dup = 0;
    lock49();
    for (k = 0; k < C49_MAXDLL; k++) {
        if (dll49[k].m == m) { if (counted) dll49[k].refs++; if (autofree) dll49[k].autofree = 1; dup = 1; break; }
        if (!dll49[k].m && freeslot < 0) freeslot = k;
    }
    if (!dup && freeslot >= 0) { dll49[freeslot].m = m; dll49[freeslot].autofree = autofree; dll49[freeslot].refs = 1; }
    unlock49();
    if (dup) FreeLibrary(m);
}

REXAPI HINSTANCE WINAPI rex_CoLoadLibrary(LPOLESTR name, BOOL autofree)
{
    typedef HINSTANCE (WINAPI *P)(LPOLESTR, BOOL);
    P h = (P)host49("OLE32.DLL", "CoLoadLibrary");
    HMODULE m;
    if (h) return h(name, autofree);
    if (!name) return NULL;
    m = (GetVersion() & 0x80000000UL) ? NULL : LoadLibraryW(name);
    if (!m) {
        char a[MAX_PATH];
        if (!WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL)) return NULL;
        m = LoadLibraryA(a);
    }
    if (m) keep49(m, autofree, 1);
    return m;
}

REXAPI void WINAPI rex_CoFreeLibrary(HINSTANCE m)
{
    typedef void (WINAPI *P)(HINSTANCE);
    P h = (P)host49("OLE32.DLL", "CoFreeLibrary");
    int k, unload = 0;
    if (h) { h(m); return; }
    lock49();
    for (k = 0; k < C49_MAXDLL; k++)
        if (dll49[k].m == m) {
            if (--dll49[k].refs <= 0) { dll49[k].m = NULL; unload = 1; }
            break;
        }
    unlock49();
    if (unload) FreeLibrary(m);
}

static void unload49(int all)
{
    typedef HRESULT (WINAPI *CAN)(void);
    HMODULE drop[C49_MAXDLL];
    int k, n = 0;
    lock49();
    for (k = 0; k < C49_MAXDLL; k++) {
        CAN can;
        if (!dll49[k].m) continue;
        if (!all && !dll49[k].autofree) continue;
        can = (CAN)GetProcAddress(dll49[k].m, "DllCanUnloadNow");
        if (all || (can && can() == S_OK)) { drop[n++] = dll49[k].m; dll49[k].m = NULL; }
    }
    unlock49();
    for (k = 0; k < n; k++) FreeLibrary(drop[k]);
}

REXAPI void WINAPI rex_CoFreeUnusedLibraries(void)
{
    typedef void (WINAPI *P)(void);
    P h = (P)host49("OLE32.DLL", "CoFreeUnusedLibraries");
    if (h) { h(); return; }
    unload49(0);
}
REXAPI void WINAPI rex_CoFreeUnusedLibrariesEx(DWORD delay, DWORD res)
{
    typedef void (WINAPI *P)(DWORD, DWORD);
    P h = (P)host49("OLE32.DLL", "CoFreeUnusedLibrariesEx");
    if (h) { h(delay, res); return; }
    rex_CoFreeUnusedLibraries();
}
REXAPI void WINAPI rex_CoFreeAllLibraries(void)
{
    typedef void (WINAPI *P)(void);
    P h = (P)host49("OLE32.DLL", "CoFreeAllLibraries");
    if (h) { h(); return; }
    unload49(1);
}

/* ---- class objects registered by this process ----------------------------- */
typedef struct { GUID clsid; void *obj; DWORD ctx, flags, cookie; int suspended; } C49_CLS;
static C49_CLS cls49[C49_MAXCLS];
static DWORD cookie49;
static LONG server49;
static int suspend49;
static LONG here49;                          /* classes this process registered for itself, where the system's OLE32 keeps them */

REXAPI HRESULT WINAPI rex_CoRegisterClassObject(REFCLSID c, LPUNKNOWN o, DWORD ctx, DWORD flags, LPDWORD cookie)
{
    typedef HRESULT (WINAPI *P)(REFCLSID, LPUNKNOWN, DWORD, DWORD, LPDWORD);
    P h = (P)host49("OLE32.DLL", "CoRegisterClassObject");
    int k;
    if (h) { if (ctx & (C49_INPROC | C49_HANDLER)) InterlockedIncrement(&here49); return h(c, o, ctx, flags, cookie); }
    if (!c || !o || !cookie) return E_INVALIDARG;
    *cookie = 0;
    lock49();
    for (k = 0; k < C49_MAXCLS; k++)
        if (!cls49[k].obj) {
            cls49[k].clsid = *c; cls49[k].obj = o; cls49[k].ctx = ctx; cls49[k].flags = flags;
            cls49[k].cookie = ++cookie49;
            cls49[k].suspended = (flags & 4 /* REGCLS_SUSPENDED */) != 0;
            *cookie = cls49[k].cookie;
            break;
        }
    unlock49();
    if (k == C49_MAXCLS) return E_OUTOFMEMORY;
    addref49(o);
    return S_OK;
}

REXAPI HRESULT WINAPI rex_CoRevokeClassObject(DWORD cookie)
{
    typedef HRESULT (WINAPI *P)(DWORD);
    P h = (P)host49("OLE32.DLL", "CoRevokeClassObject");
    void *o = NULL; int k;
    if (h) return h(cookie);
    lock49();
    for (k = 0; k < C49_MAXCLS; k++)
        if (cls49[k].obj && cls49[k].cookie == cookie) { o = cls49[k].obj; cls49[k].obj = NULL; break; }
    unlock49();
    if (!o) return C49_NOMATCH;
    rel49(o);
    return S_OK;
}

REXAPI HRESULT WINAPI rex_CoSuspendClassObjects(void)
{
    typedef HRESULT (WINAPI *P)(void);
    P h = (P)host49("OLE32.DLL", "CoSuspendClassObjects");
    if (h) return h();
    suspend49 = 1;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_CoResumeClassObjects(void)
{
    typedef HRESULT (WINAPI *P)(void);
    P h = (P)host49("OLE32.DLL", "CoResumeClassObjects");
    int k;
    if (h) return h();
    lock49();
    for (k = 0; k < C49_MAXCLS; k++) cls49[k].suspended = 0;
    suspend49 = 0;
    unlock49();
    return S_OK;
}
REXAPI ULONG WINAPI rex_CoAddRefServerProcess(void)
{
    typedef ULONG (WINAPI *P)(void);
    P h = (P)host49("OLE32.DLL", "CoAddRefServerProcess");
    if (h) return h();
    return (ULONG)InterlockedIncrement(&server49);
}
REXAPI ULONG WINAPI rex_CoReleaseServerProcess(void)
{
    typedef ULONG (WINAPI *P)(void);
    P h = (P)host49("OLE32.DLL", "CoReleaseServerProcess");
    LONG n;
    if (h) return h();
    n = InterlockedDecrement(&server49);
    if (n <= 0) { server49 = 0; n = 0; suspend49 = 1; }   /* the last one: no new activations */
    return (ULONG)n;
}

/* ---- the registry -------------------------------------------------------- */
static void clsid49(const GUID *c, char *out)
{
    WCHAR w[40];
    rex_StringFromGUID2(c, w, 40);
    WideCharToMultiByte(CP_ACP, 0, w, -1, out, 40, NULL, NULL);
}
static int hexv49(int ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}
/* "{xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}" */
static int guid49(const char *s, GUID *g)
{
    static const int pos[16] = { 1, 3, 5, 7, 10, 12, 15, 17, 20, 22, 25, 27, 29, 31, 33, 35 };
    BYTE b[16]; int k;
    if (strlen(s) < 38 || s[0] != '{' || s[9] != '-' || s[14] != '-' || s[19] != '-' || s[24] != '-' || s[37] != '}') return 0;
    for (k = 0; k < 16; k++) {
        int hi = hexv49(s[pos[k]]), lo = hexv49(s[pos[k] + 1]);
        if (hi < 0 || lo < 0) return 0;
        b[k] = (BYTE)(hi * 16 + lo);
    }
    g->Data1 = ((DWORD)b[0] << 24) | ((DWORD)b[1] << 16) | ((DWORD)b[2] << 8) | b[3];
    g->Data2 = (WORD)((b[4] << 8) | b[5]);
    g->Data3 = (WORD)((b[6] << 8) | b[7]);
    memcpy(g->Data4, b + 8, 8);
    return 1;
}
/* the default value of HKCR\CLSID\{c}\sub, REG_EXPAND_SZ expanded */
static int regval49(const GUID *c, const char *sub, char *out, DWORD cap)
{
    char key[96], raw[MAX_PATH]; HKEY k; DWORD type = 0, n = sizeof raw; LONG r;
    clsid49(c, key + 6);
    memcpy(key, "CLSID\\", 6);
    if (sub) { strcat(key, "\\"); strcat(key, sub); }
    if (rexl_class_key(key, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    r = RegQueryValueExA(k, NULL, NULL, &type, (LPBYTE)raw, &n);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || n < 2) return 0;
    raw[sizeof raw - 1] = 0;
    if (type == REG_EXPAND_SZ) {
        DWORD m = ExpandEnvironmentStringsA(raw, out, cap);
        if (!m || m > cap) return 0;
    } else {
        if (strlen(raw) >= cap) return 0;
        strcpy(out, raw);
    }
    return out[0] != 0;
}

REXAPI HRESULT WINAPI rex_CoGetTreatAsClass(REFCLSID old, LPCLSID out)
{
    typedef HRESULT (WINAPI *P)(REFCLSID, LPCLSID);
    P h = (P)host49("OLE32.DLL", "CoGetTreatAsClass");
    char s[64];
    if (h) return h(old, out);
    if (!old || !out) return E_INVALIDARG;
    if (regval49(old, "TreatAs", s, sizeof s) && guid49(s, out)) return S_OK;
    *out = *old;
    return S_FALSE;
}

/* ---- activation ---------------------------------------------------------- */
int rexsh_class_server(const GUID *c, char *path, DWORD cap)              /* 1: path is the class' server in this process */
{
    if (!regval49(c, "InprocServer32", path, cap)) return 0;
    /* a quoted path keeps its quotes in some registrations */
    if (path[0] == '"') {
        char *e = strchr(path + 1, '"');
        if (e) *e = 0;
        memmove(path, path + 1, strlen(path + 1) + 1);
    }
    return 1;
}
HRESULT rexsh_class_from(const char *path, const GUID *c, const GUID *iid, void **out)
{
    typedef HRESULT (WINAPI *DGCO)(const GUID *, const GUID *, void **);
    HMODULE m; DGCO get; HRESULT hr;
    m = strchr(path, '\\') ? LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH) : NULL;       /* what the server needs lies beside it (OLE32 loads it so, too) */
    if (!m) m = LoadLibraryA(path);
    if (!m) {
        rexsh_trace("CoGetClassObject: InprocServer32 not loaded", path, GetLastError(), 0);
        return C49_DLLNF;
    }
    get = (DGCO)GetProcAddress(m, "DllGetClassObject");
    if (!get) { FreeLibrary(m); return C49_ERRDLL; }
    keep49(m, 1, 0);
    hr = get(c, iid, out);
    if (hr < 0) rexsh_trace("CoGetClassObject: DllGetClassObject failed", path, (DWORD)hr, 0);
    return hr;
}
static HRESULT inproc49(const GUID *c, const GUID *iid, void **out)
{
    char path[MAX_PATH];
    return rexsh_class_server(c, path, sizeof path) ? rexsh_class_from(path, c, iid, out) : C49_NOTREG;
}
int rexsh_html_class(const GUID *c, const GUID *iid, void **out, HRESULT *hr);      /* shimapi388.c: the web browser control */
int rexsh_html_own(void);

static int rx49(void) { return GetModuleHandleA("RXOLE32.DLL") != NULL; }          /* RetroExtender's OLE32 beside the program: it knows both itself */
/* The OLE32 of Windows NT 3.5 and 3.51 (its file does not even have the word) knows no "ThreadingModel": every object of a DLL
 * is made in the first apartment, and other threads get a proxy to it - or RPC_E_CANTCALLOUT_ININPUTSYNCCALL (measured: the
 * browser window of Java 8's set-up, a second thread; HTMLTEST -t).  A server that says how it can be used is made in the
 * thread that asks, as on every later Windows.  1: such a system and such a class, and this thread has an apartment. */
static int own49(const GUID *c)
{
    static int old = -1; static const GUID none = { 0 }; char key[96], v[32]; HKEY k; DWORD n = sizeof v, ty = 0; LONG r; void *u = NULL;
    typedef HRESULT (WINAPI *P)(REFCLSID, DWORD, LPVOID, REFIID, LPVOID *); P h;
    if (old < 0) { DWORD w = GetVersion(); old = !(w & 0x80000000UL) && LOBYTE(LOWORD(w)) == 3 && HIBYTE(LOWORD(w)) >= 50; }
    if (!old || rx49()) return 0;
    clsid49(c, key + 6); memcpy(key, "CLSID\\", 6); strcat(key, "\\InprocServer32");
    if (rexl_class_key(key, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    r = RegQueryValueExA(k, "ThreadingModel", NULL, &ty, (LPBYTE)v, &n); RegCloseKey(k);
    if (r != ERROR_SUCCESS || ty != REG_SZ || n < 5) return 0;
    h = (P)host49("OLE32.DLL", "CoGetClassObject");
    return h && h(&none, C49_INPROC, NULL, &iid49_factory, &u) != (HRESULT)0x800401F0L;                      /* CO_E_NOTINITIALIZED: the system's answer, then */
}
/* The OLE32 of Windows NT 3.5 and 3.51 asks the COM service for a class that is not registered, also when the caller wants one in
 * his own process and nothing else, and it asks in a thread of its own, for whose answer it waits.  Called from a DLL's DllMain
 * that is for ever: no thread starts before the DllMain has returned (measured: HHCTRL.OCX 4.73 registers itself while it is
 * loaded and wants the component categories' class - VMware 1.0's set-up stopped at "Copying help files", 100 %).  1: such a
 * system, such a request and no such class; *hr is the answer the service gives, without the service. */
static int none49(const GUID *c, DWORD ctx, const GUID *iid, void **out, HRESULT *hr)
{
    static const GUID cats = { 0x0002E005UL, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    static const char *const sub[] = { "\\InprocServer32", "\\InprocHandler32", "\\InprocServer", "\\TreatAs" };
    DWORD w = GetVersion(); char key[96]; HKEY k; int i;
    if ((w & 0x80000000UL) || LOBYTE(LOWORD(w)) != 3 || HIBYTE(LOWORD(w)) < 50 || rx49()) return 0;
    if (!(ctx & (C49_INPROC | C49_HANDLER)) || (ctx & 0x1F & ~(DWORD)(C49_INPROC | C49_HANDLER)) || here49) return 0;
    memcpy(key, "CLSID\\", 6);
    for (i = 0; i < 4; i++) {
        clsid49(c, key + 6); strcat(key, sub[i]);
        if (rexl_class_key(key, KEY_READ, &k) == ERROR_SUCCESS) { RegCloseKey(k); return 0; }
    }
    *hr = C49_NOTREG;
    if (iid && !memcmp(c, &cats, sizeof cats)) {      /* the DLL is often there and not registered */
        char p[MAX_PATH]; UINT n = GetSystemDirectoryA(p, MAX_PATH - 14);
        if (n) { lstrcpyA(p + n, "\\COMCAT.DLL"); if (GetFileAttributesA(p) != 0xFFFFFFFFUL) *hr = rexsh_class_from(p, c, iid, out); }
    }
    rexsh_trace("a class that is not registered: the COM service is not asked", key, (DWORD)*hr, 0);
    return 1;
}
void rexsh_ole_whose(void);                                              /* shimlook.c */
REXAPI HRESULT WINAPI rex_CoGetClassObject(REFCLSID c, DWORD ctx, LPVOID info, REFIID iid, LPVOID *out)
{
    typedef HRESULT (WINAPI *P)(REFCLSID, DWORD, LPVOID, REFIID, LPVOID *);
    P h = (rexsh_ole_whose(), (P)host49("OLE32.DLL", "CoGetClassObject"));
    GUID real; int k; void *o = NULL; HRESULT hr;
    if (h && c && iid && out && !info && (ctx & C49_INPROC) && rexsh_html_own() && (rex_CoGetTreatAsClass(c, &real), rexsh_html_class(&real, iid, out, &hr))) return hr;
    if (h && c && iid && out && !info && (ctx & C49_INPROC) && (rex_CoGetTreatAsClass(c, &real), own49(&real))) {
        *out = NULL; hr = inproc49(&real, iid, out);
        if (hr >= 0 || (hr != C49_NOTREG && hr != C49_DLLNF && hr != C49_ERRDLL)) return hr;
        *out = NULL;
    }
    if (h && c && iid && out && !info) { *out = NULL; if (none49(c, ctx, iid, out, &hr)) return hr; }
    if (h) {
        hr = h(c, ctx, info, iid, out);
        return hr == E_INVALIDARG && !info && (ctx & ~0xFUL) && (ctx & 0xFUL) ? h(c, ctx & 0xFUL, NULL, iid, out) : hr;      /* (OLE32 before DCOM, as in shimapi11.c) */
    }
    if (!c || !iid || !out) return E_INVALIDARG;
    *out = NULL;
    lock49();
    for (k = 0; k < C49_MAXCLS; k++)
        if (cls49[k].obj && !cls49[k].suspended && !suspend49 && !memcmp(&cls49[k].clsid, c, sizeof(GUID))) {
            o = cls49[k].obj; addref49(o); break;
        }
    unlock49();
    if (o) { hr = qi49(o, iid, out); rel49(o); return hr; }
    if (!(ctx & (C49_INPROC | C49_HANDLER))) return C49_NOTREG;
    rex_CoGetTreatAsClass(c, &real);
    hr = inproc49(&real, iid, out);
    /* URLMON's own classes (http:, file:, the URL moniker, ...) are in no registry of a system without URLMON */
    if (hr == C49_NOTREG) hr = rexsh_net_class(&real, iid, out);
    return hr == C49_NOTREG ? rexsh_class_object(&real, iid, out) : hr;                /* DirectX, DirectShow (shimapi280.c) */
}

int rexsh_com_here(const GUID *c)
{
    GUID real; void *f = NULL; HRESULT hr;
    if (!c) return 0;
    rex_CoGetTreatAsClass(c, &real);
    if (rexsh_html_own() && rexsh_html_class(&real, &iid49_factory, &f, &hr)) { rel49(f); return 1; }
    return own49(&real);
}
/* CoCreateInstance: 1: none49 has the answer (*hr) */
int rexsh_com_none(const GUID *c, void *outer, DWORD ctx, const GUID *iid, void **out, HRESULT *hr)
{
    void *f = NULL; GUID real;
    if (!c || !iid || !out) return 0;
    rex_CoGetTreatAsClass(c, &real);
    if (!none49(&real, ctx, &iid49_factory, &f, hr)) return 0;
    *out = NULL;
    if (*hr >= 0 && f) { *hr = ((C49_CI)vt49(f)[3])(f, outer, iid, out); rel49(f); }
    return 1;
}
/* CoCreateInstance where the system has no OLE32 (shimapi11.c) */
HRESULT rexsh_com_create(const GUID *c, void *outer, DWORD ctx, const GUID *iid, void **out)
{
    void *cf = NULL; HRESULT hr;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    hr = rex_CoGetClassObject(c, ctx ? ctx : C49_INPROC, NULL, &iid49_factory, &cf);
    if (hr < 0) return hr;
    hr = ((C49_CI)vt49(cf)[3])(cf, outer, iid, out);
    rel49(cf);
    if (hr < 0) *out = NULL;
    return hr;
}

typedef struct { const GUID *iid; void *itf; HRESULT hr; } C49_MQI;
HRESULT WINAPI rex_CoCreateInstance(REFCLSID c, LPUNKNOWN o, DWORD x, REFIID i, LPVOID *pv);      /* shimapi11.c */
REXAPI HRESULT WINAPI rex_CoCreateInstanceEx(REFCLSID c, LPUNKNOWN outer, DWORD ctx, LPVOID server, DWORD n, C49_MQI *res)
{
    typedef HRESULT (WINAPI *P)(REFCLSID, LPUNKNOWN, DWORD, LPVOID, DWORD, C49_MQI *);
    typedef HRESULT (WINAPI *CCI)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *);
    P h = (P)host49("OLE32.DLL", "CoCreateInstanceEx");
    CCI cci = (CCI)rex_CoCreateInstance;
    void *unk = NULL; HRESULT hr; DWORD k, got = 0;
    if (h && (server || !(ctx & C49_INPROC) || !rexsh_html_own() || !rexsh_com_here(c))) return h(c, outer, ctx, server, n, res);
    if (!n || !res) return E_INVALIDARG;
    if (server) return E_NOTIMPL;                      /* a remote machine: no DCOM here */
    for (k = 0; k < n; k++) { res[k].itf = NULL; res[k].hr = E_NOINTERFACE; }
    hr = cci ? cci(c, outer, ctx, &iid49_unknown, &unk) : rexsh_com_create(c, outer, ctx, &iid49_unknown, &unk);
    if (hr < 0) { for (k = 0; k < n; k++) res[k].hr = hr; return hr; }
    for (k = 0; k < n; k++) {
        res[k].hr = qi49(unk, res[k].iid, &res[k].itf);
        if (res[k].hr >= 0) got++; else res[k].itf = NULL;
    }
    rel49(unk);
    if (!got) return E_NOINTERFACE;
    return got == n ? S_OK : (HRESULT)0x00040012L;   /* CO_S_NOTALLINTERFACES */
}

REXAPI BOOL WINAPI rex_CoDosDateTimeToFileTime(WORD d, WORD t, FILETIME *ft)
{
    typedef BOOL (WINAPI *P)(WORD, WORD, FILETIME *);
    P h = (P)host49("OLE32.DLL", "CoDosDateTimeToFileTime");
    if (h) return h(d, t, ft);
    return DosDateTimeToFileTime(d, t, ft);
}
REXAPI BOOL WINAPI rex_CoFileTimeToDosDateTime(FILETIME *ft, LPWORD d, LPWORD t)
{
    typedef BOOL (WINAPI *P)(FILETIME *, LPWORD, LPWORD);
    P h = (P)host49("OLE32.DLL", "CoFileTimeToDosDateTime");
    if (h) return h(ft, d, t);
    return FileTimeToDosDateTime(ft, d, t);
}

/* ---- SHLWAPI ------------------------------------------------------------- */
#define S49_HEX  1                                     /* STIF_SUPPORT_HEX */
static BOOL strint49w(LPCWSTR s, DWORD fl, LONGLONG *out)
{
    ULONGLONG v = 0; int neg = 0, any = 0;
    if (!s || !out) return FALSE;
    while (*s == ' ' || *s == '\t' || *s == '\n') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    if ((fl & S49_HEX) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        for (;; s++) {
            int d = (*s < 0x80) ? hexv49((int)*s) : -1;
            if (d < 0) break;
            v = v * 16 + (ULONGLONG)d; any = 1;
        }
    } else
        for (; *s >= '0' && *s <= '9'; s++) { v = v * 10 + (ULONGLONG)(*s - '0'); any = 1; }
    *out = neg ? -(LONGLONG)v : (LONGLONG)v;
    if (!any) *out = 0;
    return any != 0;
}
REXAPI BOOL WINAPI rex_StrToInt64ExW(LPCWSTR s, DWORD fl, LONGLONG *out)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, DWORD, LONGLONG *);
    P h = (P)host49("SHLWAPI.DLL", "StrToInt64ExW");
    if (h) return h(s, fl, out);
    return strint49w(s, fl, out);
}
REXAPI BOOL WINAPI rex_StrToInt64ExA(LPCSTR s, DWORD fl, LONGLONG *out)
{
    typedef BOOL (WINAPI *P)(LPCSTR, DWORD, LONGLONG *);
    P h = (P)host49("SHLWAPI.DLL", "StrToInt64ExA");
    WCHAR w[80]; int k;
    if (h) return h(s, fl, out);
    if (!s || !out) return FALSE;
    for (k = 0; k < 79 && s[k]; k++) w[k] = (WCHAR)(unsigned char)s[k];
    w[k] = 0;
    return strint49w(w, fl, out);
}
REXAPI BOOL WINAPI rex_PathIsUNCW(LPCWSTR p)
{
    typedef BOOL (WINAPI *P)(LPCWSTR);
    P h = (P)host49("SHLWAPI.DLL", "PathIsUNCW");
    if (h) return h(p);
    if (!p || p[0] != '\\' || p[1] != '\\') return FALSE;
    if (p[2] == '?') return p[3] == '\\' && (p[4] == 'U' || p[4] == 'u') && (p[5] == 'N' || p[5] == 'n')
                            && (p[6] == 'C' || p[6] == 'c') && p[7] == '\\';
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathIsUNCA(LPCSTR p)
{
    typedef BOOL (WINAPI *P)(LPCSTR);
    P h = (P)host49("SHLWAPI.DLL", "PathIsUNCA");
    if (h) return h(p);
    if (!p || p[0] != '\\' || p[1] != '\\') return FALSE;
    if (p[2] == '?') return p[3] == '\\' && (p[4] == 'U' || p[4] == 'u') && (p[5] == 'N' || p[5] == 'n')
                            && (p[6] == 'C' || p[6] == 'c') && p[7] == '\\';
    return TRUE;
}

/* ---- SHELL32: SHGetFileInfoA over the W form ----------------------------- */
typedef struct { HICON hIcon; int iIcon; DWORD dwAttributes; WCHAR szDisplayName[MAX_PATH]; WCHAR szTypeName[80]; } S49_SFIW;
typedef struct { HICON hIcon; int iIcon; DWORD dwAttributes; CHAR szDisplayName[MAX_PATH]; CHAR szTypeName[80]; } S49_SFIA;
#define S49_PIDL      0x8                              /* SHGFI_PIDL               */
#define S49_ATTRSPEC  0x20000                          /* SHGFI_ATTR_SPECIFIED     */
REXAPI DWORD_PTR WINAPI rex_SHGetFileInfoW(LPCWSTR p, DWORD attr, S49_SFIW *sfi, UINT cb, UINT fl);   /* shimapi12.c */
HANDLE rexsh_il_mirror(HANDLE sys, int idx);                          /* shimapi241.c */
int rexsh_drive_root(LPCWSTR w, LPCSTR a, UINT fl);                   /* shimapi50.c */
REXAPI DWORD_PTR WINAPI rex_SHGetFileInfoA(LPCSTR p, DWORD attr, S49_SFIA *sfi, UINT cb, UINT fl)
{
    typedef DWORD_PTR (WINAPI *P)(LPCSTR, DWORD, S49_SFIA *, UINT, UINT);
    P h = (P)host49("SHELL32.DLL", "SHGetFileInfoA");
    S49_SFIW *w; WCHAR *wp = NULL; DWORD_PTR r;
    if (h) {
        r = h(p, attr, sfi, cb, p && rexsh_drive_root(NULL, p, fl) ? fl & ~0x10U : fl);
        if (r && (fl & 0x4000 /* SHGFI_SYSICONINDEX */)) r = (DWORD_PTR)rexsh_il_mirror((HANDLE)r, sfi ? sfi->iIcon : 0);
        return r;
    }
    w = (S49_SFIW *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *w + MAX_PATH * sizeof(WCHAR));
    if (!w) return 0;
    if (p && !(fl & S49_PIDL)) {
        wp = (WCHAR *)(w + 1);
        if (!MultiByteToWideChar(CP_ACP, 0, p, -1, wp, MAX_PATH)) { HeapFree(GetProcessHeap(), 0, w); return 0; }
    }
    if (sfi && (fl & S49_ATTRSPEC)) w->dwAttributes = sfi->dwAttributes;
    r = rex_SHGetFileInfoW((fl & S49_PIDL) ? (LPCWSTR)p : wp, attr, sfi ? w : NULL, sfi ? sizeof *w : 0, fl);
    if (sfi && cb >= sizeof *sfi) {
        sfi->hIcon = w->hIcon; sfi->iIcon = w->iIcon; sfi->dwAttributes = w->dwAttributes;
        WideCharToMultiByte(CP_ACP, 0, w->szDisplayName, -1, sfi->szDisplayName, MAX_PATH, NULL, NULL);
        WideCharToMultiByte(CP_ACP, 0, w->szTypeName, -1, sfi->szTypeName, 80, NULL, NULL);
    }
    HeapFree(GetProcessHeap(), 0, w);
    return r;
}

/* ---- COMCTL32 ------------------------------------------------------------ */
REXAPI BOOL WINAPI rex_TrackMouseEvent(LPVOID t);       /* shimapi4.c */
REXAPI BOOL WINAPI rex__TrackMouseEvent(LPVOID t)
{
    typedef BOOL (WINAPI *P)(LPVOID);
    P h = (P)host49("COMCTL32.DLL", "_TrackMouseEvent");
    if (h) return h(t);
    return rex_TrackMouseEvent(t);
}

/* ---- ADVAPI32 event tracing ---------------------------------------------- */
REXAPI ULONG WINAPI rex_GetTraceEnableFlags(ULONGLONG s)
{
    typedef ULONG (WINAPI *P)(ULONGLONG);
    P h = (P)host49("ADVAPI32.DLL", "GetTraceEnableFlags");
    if (h) return h(s);
    SetLastError(ERROR_INVALID_HANDLE);
    return 0;
}
REXAPI UCHAR WINAPI rex_GetTraceEnableLevel(ULONGLONG s)
{
    typedef UCHAR (WINAPI *P)(ULONGLONG);
    P h = (P)host49("ADVAPI32.DLL", "GetTraceEnableLevel");
    if (h) return h(s);
    SetLastError(ERROR_INVALID_HANDLE);
    return 0;
}

/* ---- CRYPT32: CertNameToStr ---------------------------------------------- */
#define N49_SIMPLE   1                                 /* CERT_SIMPLE_NAME_STR     */
#define N49_OID      2                                 /* CERT_OID_NAME_STR        */
#define N49_X500     3                                 /* CERT_X500_NAME_STR       */
#define N49_SEMI     0x40000000UL
#define N49_NOPLUS   0x20000000UL
#define N49_NOQUOTE  0x10000000UL
#define N49_CRLF     0x08000000UL
#define N49_COMMA    0x04000000UL
#define N49_REVERSE  0x02000000UL
typedef struct { DWORD cbData; BYTE *pbData; } N49_BLOB;

static const struct { const char *oid, *key; } key49[] = {
    { "2.5.4.3", "CN" }, { "2.5.4.4", "SN" }, { "2.5.4.5", "SERIALNUMBER" }, { "2.5.4.6", "C" },
    { "2.5.4.7", "L" }, { "2.5.4.8", "S" }, { "2.5.4.9", "STREET" }, { "2.5.4.10", "O" },
    { "2.5.4.11", "OU" }, { "2.5.4.12", "T" }, { "2.5.4.42", "G" }, { "2.5.4.43", "I" },
    { "2.5.4.17", "PostalCode" }, { "2.5.4.13", "Description" }, { "2.5.4.46", "dnQualifier" },
    { "1.2.840.113549.1.9.1", "E" }, { "0.9.2342.19200300.100.1.25", "DC" },
    { "0.9.2342.19200300.100.1.1", "UID" }, { NULL, NULL } };

/* one DER element at *p (< end): tag, content start, content length */
static int der49(const BYTE **p, const BYTE *end, BYTE *tag, const BYTE **c, DWORD *n)
{
    const BYTE *q = *p; DWORD len;
    if (end - q < 2) return 0;
    *tag = *q++;
    len = *q++;
    if (len & 0x80) {
        int k = (int)(len & 0x7F);
        if (k < 1 || k > 4 || end - q < k) return 0;
        for (len = 0; k > 0; k--) len = (len << 8) | *q++;
    }
    if ((DWORD)(end - q) < len) return 0;
    *c = q; *n = len; *p = q + len;
    return 1;
}
static void oid49(const BYTE *c, DWORD n, char *out, int cap)
{
    DWORD v = 0, k; int o;
    if (!n) { out[0] = 0; return; }
    o = wsprintfA(out, "%u.%u", (unsigned)(c[0] / 40), (unsigned)(c[0] % 40));
    for (k = 1; k < n && o < cap - 12; k++) {
        v = (v << 7) | (c[k] & 0x7F);
        if (!(c[k] & 0x80)) { o += wsprintfA(out + o, ".%lu", (unsigned long)v); v = 0; }
    }
}
/* the output: counts always, stores while there is room */
typedef struct { WCHAR *w; DWORD cap, n; } N49_OUT;
static void put49(N49_OUT *o, WCHAR ch)
{
    if (o->w && o->n + 1 < o->cap) o->w[o->n] = ch;
    o->n++;
}
static void puts49(N49_OUT *o, const char *s) { while (*s) put49(o, (WCHAR)(unsigned char)*s++); }

/* the attribute value as UTF-16 into v (cap chars); returns its length */
static int value49(BYTE tag, const BYTE *c, DWORD n, WCHAR *v, int cap)
{
    int k = 0; DWORD i;
    switch (tag) {
    case 0x0C:                                         /* UTF8String */
        k = MultiByteToWideChar(CP_UTF8, 0, (LPCSTR)c, (int)n, v, cap);
        if (k <= 0) {                                  /* NT 3.1 / 95 RTM have no CP_UTF8: decode here */
            for (i = 0, k = 0; i < n && k < cap; ) {
                DWORD u = c[i];
                if (u < 0x80) i++;
                else if ((u & 0xE0) == 0xC0 && i + 1 < n) { u = ((u & 0x1F) << 6) | (c[i + 1] & 0x3F); i += 2; }
                else if ((u & 0xF0) == 0xE0 && i + 2 < n) { u = ((u & 0x0F) << 12) | ((c[i + 1] & 0x3F) << 6) | (c[i + 2] & 0x3F); i += 3; }
                else { u = '?'; i++; while (i < n && (c[i] & 0xC0) == 0x80) i++; }
                v[k++] = (WCHAR)u;
            }
        }
        return k;
    case 0x1E:                                         /* BMPString: UCS-2 big-endian */
        for (i = 0; i + 1 < n && k < cap; i += 2) v[k++] = (WCHAR)((c[i] << 8) | c[i + 1]);
        return k;
    case 0x1C:                                         /* UniversalString: UCS-4 big-endian */
        for (i = 0; i + 3 < n && k < cap; i += 4) {
            DWORD u = ((DWORD)c[i] << 24) | ((DWORD)c[i + 1] << 16) | ((DWORD)c[i + 2] << 8) | c[i + 3];
            v[k++] = (WCHAR)(u > 0xFFFF ? '?' : u);
        }
        return k;
    case 0x12: case 0x13: case 0x14: case 0x16: case 0x1A: case 0x1B:
        /* Numeric, Printable, T61 (taken as Latin-1, as CryptoAPI does), IA5, Visible, General */
        for (i = 0; i < n && k < cap; i++) v[k++] = (WCHAR)c[i];
        return k;
    }
    return -1;                                         /* other types: shown as #hex */
}

static DWORD name2str49(const BYTE *der, DWORD len, DWORD type, WCHAR *out, DWORD cap)
{
    const BYTE *p = der, *end = der + len, *seq, *rdn[64];
    DWORD seqn, rdnn[64]; BYTE tag; int nr = 0, r;
    N49_OUT o; WCHAR *v; DWORD fmt = type & 0xFFFF;
    o.w = out; o.cap = cap; o.n = 0;
    v = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 1024 * sizeof(WCHAR));
    if (!v) return 0;
    if (der49(&p, end, &tag, &seq, &seqn) && tag == 0x30) {
        const BYTE *q = seq, *qe = seq + seqn, *c; DWORD n;
        while (q < qe && nr < 64 && der49(&q, qe, &tag, &c, &n)) {
            if (tag == 0x31) { rdn[nr] = c; rdnn[nr] = n; nr++; }
        }
    }
    for (r = 0; r < nr; r++) {
        int idx = (type & N49_REVERSE) ? nr - 1 - r : r, first = 1;
        const BYTE *a = rdn[idx], *ae = rdn[idx] + rdnn[idx], *c; DWORD n;
        if (r) {
            if (type & N49_SEMI) puts49(&o, "; ");
            else if (type & N49_CRLF) puts49(&o, "\r\n");
            else puts49(&o, ", ");
        }
        while (a < ae && der49(&a, ae, &tag, &c, &n)) {
            const BYTE *b = c, *be = c + n, *oc, *vc; DWORD on, vn; BYTE ot, vt;
            char oid[96]; int k, vl, quote = 0;
            if (tag != 0x30 || !der49(&b, be, &ot, &oc, &on) || ot != 0x06 || !der49(&b, be, &vt, &vc, &vn)) continue;
            if (!first) puts49(&o, (type & N49_NOPLUS) ? " " : " + ");
            first = 0;
            oid49(oc, on, oid, sizeof oid);
            if (fmt == N49_OID) { puts49(&o, oid); put49(&o, '='); }
            else if (fmt == N49_X500) {
                for (k = 0; key49[k].oid && strcmp(key49[k].oid, oid); k++) ;
                if (key49[k].oid) puts49(&o, key49[k].key); else { puts49(&o, "OID."); puts49(&o, oid); }
                put49(&o, '=');
            }
            vl = value49(vt, vc, vn, v, 1023);
            if (vl < 0) {                              /* the encoded value in hex */
                static const char hx[] = "0123456789ABCDEF";
                put49(&o, '#');                       /* tag, length and content, as CryptoAPI prints it */
                put49(&o, (WCHAR)hx[vt >> 4]); put49(&o, (WCHAR)hx[vt & 15]);
                if (vn < 0x80) { put49(&o, (WCHAR)hx[vn >> 4]); put49(&o, (WCHAR)hx[vn & 15]); }
                else {
                    int nb = vn > 0xFFFFFF ? 4 : vn > 0xFFFF ? 3 : vn > 0xFF ? 2 : 1, sh;
                    put49(&o, '8'); put49(&o, (WCHAR)hx[nb]);
                    for (sh = (nb - 1) * 8; sh >= 0; sh -= 8) {
                        BYTE x = (BYTE)(vn >> sh);
                        put49(&o, (WCHAR)hx[x >> 4]); put49(&o, (WCHAR)hx[x & 15]);
                    }
                }
                for (k = 0; k < (int)vn; k++) { put49(&o, (WCHAR)hx[vc[k] >> 4]); put49(&o, (WCHAR)hx[vc[k] & 15]); }
                continue;
            }
            if (!(type & N49_NOQUOTE) && fmt != N49_SIMPLE) {
                if (vl == 0 || v[0] == ' ' || v[vl - 1] == ' ') quote = 1;
                for (k = 0; k < vl && !quote; k++)
                    if (v[k] == ',' || v[k] == '+' || v[k] == '=' || v[k] == '"' || v[k] == '\n' ||
                        v[k] == '<' || v[k] == '>' || v[k] == '#' || v[k] == ';') quote = 1;
            }
            if (quote) put49(&o, '"');
            for (k = 0; k < vl; k++) { if (quote && v[k] == '"') put49(&o, '"'); put49(&o, v[k]); }
            if (quote) put49(&o, '"');
        }
    }
    HeapFree(GetProcessHeap(), 0, v);
    if (out && cap) out[o.n < cap ? o.n : cap - 1] = 0;
    return o.n + 1;
}

REXAPI DWORD WINAPI rex_CertNameToStrW(DWORD enc, N49_BLOB *name, DWORD type, LPWSTR out, DWORD cap)
{
    typedef DWORD (WINAPI *P)(DWORD, N49_BLOB *, DWORD, LPWSTR, DWORD);
    P h = (P)host49("CRYPT32.DLL", "CertNameToStrW");
    DWORD r;
    if (h) return h(enc, name, type, out, cap);
    if (!name || (!name->pbData && name->cbData)) { if (out && cap) out[0] = 0; return 1; }
    r = name2str49(name->pbData, name->cbData, type, out, cap);
    if (out && cap && r > cap) return cap;             /* truncated: what was stored, with its NUL */
    return r;
}
REXAPI DWORD WINAPI rex_CertNameToStrA(DWORD enc, N49_BLOB *name, DWORD type, LPSTR out, DWORD cap)
{
    typedef DWORD (WINAPI *P)(DWORD, N49_BLOB *, DWORD, LPSTR, DWORD);
    P h = (P)host49("CRYPT32.DLL", "CertNameToStrA");
    DWORD n; WCHAR *w; int a;
    if (h) return h(enc, name, type, out, cap);
    n = rex_CertNameToStrW(enc, name, type, NULL, 0);
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR));
    if (!w) return 0;
    rex_CertNameToStrW(enc, name, type, w, n);
    a = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL);
    if (out && cap) {
        if (!WideCharToMultiByte(CP_ACP, 0, w, -1, out, (int)cap, NULL, NULL)) { out[cap - 1] = 0; a = (int)cap; }
    }
    HeapFree(GetProcessHeap(), 0, w);
    return (DWORD)(a > 0 ? a : 1);
}
