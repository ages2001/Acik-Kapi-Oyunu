/*
 * shimapi430.c - RetroExtender shim, batch 430: an event source before the
 *                event log is there (Windows NT 3.x)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The service controller of Windows NT 3.x starts the services one group
 * after the other and waits for each.  A service of the group "Base" comes
 * before the event log; RegisterEventSource answers with error 1717 (RPC: the
 * interface is unknown) until that runs.  Measured on NT 3.51: IONUSB.EXE of
 * Inside Out Networks' USB drivers asks for its event source until it gets
 * one, before it says that it has started - the event log waits for the
 * service and the service for the event log, until the controller gives up.
 *
 * The caller gets a handle at once.  It becomes a real one when something is
 * reported with it and the event log is there; before that ReportEvent fails
 * with the system's own error, nothing is said to have been written.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"

#define REXAPI
#define MAGIC430 0x43304553UL
typedef struct SRC430 { DWORD magic; HANDLE real; struct SRC430 *next; WCHAR name[1]; } SRC430;       /* name: server, 0, source, 0 */
static SRC430 *g_430; static CRITICAL_SECTION cs430; static LONG cs430i;
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static void lock430(void) { rexl_cs_once(&cs430i, &cs430); EnterCriticalSection(&cs430); }
#define unlock430() LeaveCriticalSection(&cs430)

static int early430(DWORD e)                       /* the event log service does not listen yet */
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && (e == 1717 /* RPC_S_UNKNOWN_IF */ || e == 1722 /* RPC_S_SERVER_UNAVAILABLE */ || e == 1753 /* EPT_S_NOT_REGISTERED */);
}
static HANDLE make430(LPCWSTR srv, LPCWSTR src)
{
    int a = srv ? lstrlenW(srv) : 0, b = src ? lstrlenW(src) : 0; SRC430 *s = (SRC430 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s + (DWORD)(a + b + 2) * sizeof(WCHAR));
    if (!s) return NULL;
    s->magic = MAGIC430;
    if (a) memcpy(s->name, srv, (size_t)a * sizeof(WCHAR));
    if (b) memcpy(s->name + a + 1, src, (size_t)b * sizeof(WCHAR));
    lock430(); s->next = g_430; g_430 = s; unlock430();
    rexsh_trace("event source: the event log is not there yet, registered when it is", "", 0, 0);
    return (HANDLE)s;
}
static SRC430 *find430(HANDLE h) { SRC430 *s; lock430(); for (s = g_430; s && (HANDLE)s != h; s = s->next) ; unlock430(); return s; }
/* h as the system knows it; NULL: not to be had now (the last error says why) */
static HANDLE real430(HANDLE h)
{
    SRC430 *s = g_430 ? find430(h) : NULL;
    if (!s) return h;
    lock430();
    if (!s->real) s->real = RegisterEventSourceW(s->name[0] ? s->name : NULL, s->name + lstrlenW(s->name) + 1);
    h = s->real; unlock430();
    return h;
}
REXAPI HANDLE WINAPI rex_RegisterEventSourceW(LPCWSTR srv, LPCWSTR src)
{
    HANDLE h = RegisterEventSourceW(srv, src);
    if (!h && src && early430(GetLastError())) h = make430(srv, src);
    return h;
}
REXAPI HANDLE WINAPI rex_RegisterEventSourceA(LPCSTR srv, LPCSTR src)
{
    HANDLE h = RegisterEventSourceA(srv, src); WCHAR a[260], b[260];
    if (!h && src && early430(GetLastError())) {
        a[0] = 0;
        if ((!srv || MultiByteToWideChar(CP_ACP, 0, srv, -1, a, 260)) && MultiByteToWideChar(CP_ACP, 0, src, -1, b, 260)) h = make430(srv ? a : NULL, b);
    }
    return h;
}
REXAPI BOOL WINAPI rex_DeregisterEventSource(HANDLE h)
{
    SRC430 *s = g_430 ? find430(h) : NULL, **p; BOOL r = TRUE;
    if (!s) return DeregisterEventSource(h);
    lock430();
    for (p = &g_430; *p && *p != s; p = &(*p)->next) ;
    if (*p) *p = s->next;
    unlock430();
    if (s->real) r = DeregisterEventSource(s->real);
    s->magic = 0; HeapFree(GetProcessHeap(), 0, s);
    return r;
}
REXAPI BOOL WINAPI rex_ReportEventW(HANDLE h, WORD type, WORD cat, DWORD id, PSID sid, WORD n, DWORD cb, LPCWSTR *str, LPVOID data)
{
    h = real430(h);
    return h ? ReportEventW(h, type, cat, id, sid, n, cb, str, data) : FALSE;
}
REXAPI BOOL WINAPI rex_ReportEventA(HANDLE h, WORD type, WORD cat, DWORD id, PSID sid, WORD n, DWORD cb, LPCSTR *str, LPVOID data)
{
    h = real430(h);
    return h ? ReportEventA(h, type, cat, id, sid, n, cb, str, data) : FALSE;
}
