/*
 * rxrpcss.c - RXRPCSS.DLL: the running object table for systems without OLE32
 * by ages2001
 *
 * OLE's running object table is one list for all programs: a document that is
 * open in one program is found there by another one that has a link to it
 * (CreateFileMoniker, GetRunningObjectTable, BindMoniker, GetObject).  On
 * Windows it is kept by the service RpcSs.  Windows NT 3.1 has none of it, and
 * REX's OLE32.DLL (ReactOS's) then answers every Register with an error: Word
 * 2007 says "This document could not be registered.  It will not be possible
 * to create links from other documents to this document." for each document.
 *
 * This DLL has the server part of Wine 11.0 (programs/rpcss: irotp.c, epmp.c;
 * LGPL 2.1 or later, tools/mkwine.sh rxrpcss) with a start of its own: no
 * service, but an ordinary process of the user,
 *
 *     REXRUND.EXE rxrpcss.dll,RpcssMain
 *
 * which REXSHIM starts when OLE32 or RPCRT4 ask for the service "RpcSs"
 * (shimapi360.c).  The event RexRpcssReady tells that it can be asked; there
 * is one such process at most (mutex RexRpcssOne), and it ends when the table
 * has been empty for five minutes.  What a program leaves in the table when it
 * ends without a word is taken out as in Windows (context handle rundown).
 */
#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "irotp.c"
#include "epm.h"
#undef WINE_DEFAULT_DEBUG_CHANNEL
#define WINE_DEFAULT_DEBUG_CHANNEL(x)

static RPC_STATUS serve(const WCHAR *seq, const WCHAR *end)
{
    return RpcServerUseProtseqEpW((unsigned short *)seq, RPC_C_PROTSEQ_MAX_REQS_DEFAULT, (unsigned short *)end, NULL);
}
void CALLBACK RpcssMain(HWND w, HINSTANCE hi, LPSTR args, int show)
{
    HANDLE one = CreateMutexA(NULL, FALSE, "RexRpcssOne"), ready; int quiet = 0; LONG last = 0; RPC_STATUS s;
    (void)hi; (void)args; (void)show;
    if (one && GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(one); return; }
    ready = CreateEventA(NULL, TRUE, FALSE, "RexRpcssReady");
    if ((s = RpcServerRegisterIf(Irot_v0_2_s_ifspec, NULL, NULL)) == RPC_S_OK && (s = serve(L"ncalrpc", L"irot")) == RPC_S_OK) {
        /* (the endpoint mapper: a system may have one of its own under these names) */
        if (RpcServerRegisterIf(epm_v3_0_s_ifspec, NULL, NULL) == RPC_S_OK) { serve(L"ncalrpc", L"epmapper"); serve(L"ncacn_np", L"\\pipe\\epmapper"); }
        s = RpcServerListen(1, RPC_C_LISTEN_MAX_CALLS_DEFAULT, TRUE);
    }
    if (s != RPC_S_OK) { ERR("the running object table cannot be served: %ld\n", s); return; }
    SetEvent(ready);
    /* The window that REXRUND made answers messages while the table is kept:
     * without it Windows NT asked at every shutdown "RunDLL cannot respond to
     * the End Task request" and waited for an answer.  WM_CLOSE ends the server. */
    while (quiet < 30 && (!w || IsWindow(w))) {
        DWORD t0 = GetTickCount(), d; MSG m;
        while ((d = GetTickCount() - t0) < 10000 && (!w || IsWindow(w))) {
            MsgWaitForMultipleObjects(0, NULL, FALSE, 10000 - d, QS_ALLINPUT);
            while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        }
        EnterCriticalSection(&csRunningObjectTable);
        quiet = list_empty(&RunningObjectTable) && last_cookie == last ? quiet + 1 : 0; last = last_cookie;
        LeaveCriticalSection(&csRunningObjectTable);
    }
    ResetEvent(ready);
    RpcMgmtStopServerListening(NULL);
    RpcServerUnregisterIf(Irot_v0_2_s_ifspec, NULL, TRUE);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r) { (void)h; (void)why; (void)r; return TRUE; }
