#define STANDALONE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "wine/test.h"
HINSTANCE instance; BOOL localized;
DWORD msg_wait_for_events_( const char *file, int line, DWORD count, HANDLE *events, DWORD timeout )
{
    DWORD ret, end = GetTickCount() + min( timeout, 5000 ), t = timeout; MSG msg;
    while ((ret = MsgWaitForMultipleObjects( count, events, FALSE, t, QS_ALLINPUT )) <= count)
    {
        while (PeekMessageA( &msg, NULL, 0, 0, PM_REMOVE )) { TranslateMessage( &msg ); DispatchMessageA( &msg ); }
        if (ret < count) return ret;
        if (timeout >= INFINITE) continue;
        if (GetTickCount() >= end) return WAIT_TIMEOUT;
        t = end - GetTickCount();
    }
    return ret;
}
extern void func_dinput(void), func_device8(void);
const struct test winetest_testlist[] = { { "dinput", func_dinput }, { "device8", func_device8 }, { 0, 0 } };
static char *bufs(void) { static char b[32][400]; static int k; return b[k++ & 31]; }
const char *debugstr_guid( const GUID *g ) { char *b = bufs(); if (!g) return "(null)"; wsprintfA( b, "{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7] ); return b; }
const char *debugstr_a( const char *s ) { return s ? s : "(null)"; }
const char *debugstr_w( const WCHAR *w ) { char *b = bufs(); if (!w) return "(null)"; WideCharToMultiByte( CP_ACP, 0, w, -1, b, 390, 0, 0 ); return b; }
#include <stdio.h>
static LONG WINAPI flt(EXCEPTION_POINTERS *e)
{
    DWORD *s = (DWORD *)e->ContextRecord->Esp; int i, n = 0; HMODULE me = GetModuleHandleA(0);
    printf("CRASH code %08lx at %08lx, addresses on the stack:", e->ExceptionRecord->ExceptionCode, e->ContextRecord->Eip);
    for (i = 0; i < 400 && n < 12; i++) if (s[i] > (DWORD)me + 0x1000 && s[i] < (DWORD)me + 0x30000) { printf(" %08lx", s[i]); n++; }
    printf("\n"); fflush(stdout); ExitProcess(99);
}
static void __attribute__((constructor)) ini(void) { SetUnhandledExceptionFilter(flt); }
