p='src/core/rexcore.c'; s=open(p).read()
s=s.replace('''HANDLE WINAPI rexc_CreateThread(LPSECURITY_ATTRIBUTES sa,''','''/* Threads on their way (Windows NT 3.x).  A thread that is ended before its
 * first own instruction stays in the list of the Windows server process: it is
 * told of a new thread by the one that makes it, and of its end only by the
 * thread itself.  The console window such a process was in stays open, with
 * nobody in it (measured on NT 3.1, probe src/test/endtst.c).  So the end of
 * the process (REXSHIM's ExitProcess asks here) lets no thread make another
 * any more, and waits a moment for those that have been made: they have come
 * when the DLLs are told of them. */
static LONG g_thmade, g_thcame; static DWORD g_thend;
void WINAPI RexThreadsEnd(void)
{
    int i;
    g_thend = GetCurrentThreadId();
    for (i = 0; i < 20 && g_thmade - g_thcame > 0; i++) Sleep(i ? 1 : 0);
}
static int thread_made(void)
{
    if (!nt3x()) return 0;
    InterlockedIncrement(&g_thmade);
    if (g_thend && g_thend != GetCurrentThreadId()) { InterlockedDecrement(&g_thmade); for (;;) Sleep(1000); }      /* (it is ended any moment) */
    return 1;
}
HANDLE WINAPI rexc_CreateThread(LPSECURITY_ATTRIBUTES sa,''',1)
s=s.replace('''    if ((GetVersion() & 0x80000000UL) && st < 0x20000UL) st = 0x20000UL;
    return real(sa, st, fn, p, fl, id ? id : &tid);
''','''    if ((GetVersion() & 0x80000000UL) && st < 0x20000UL) st = 0x20000UL;
    { int own = thread_made(); HANDLE h = real(sa, st, fn, p, fl, id ? id : &tid); if (own && !h) InterlockedDecrement(&g_thmade); return h; }
''')
s=s.replace('''    } else if (reason == DLL_THREAD_ATTACH) {
#ifndef _WIN64
        tls_thread_attach();
''','''    } else if (reason == DLL_THREAD_ATTACH) {
        InterlockedIncrement(&g_thcame);
#ifndef _WIN64
        tls_thread_attach();
''')
i=s.index('#include "rexstart.h"\nBOOL WINAPI DllMain'); s=s[:i]+'static LONG g_thcame;\n'+s[i:]
s=s.replace("static LONG g_thmade, g_thcame; static DWORD g_thend;","static LONG g_thmade; static DWORD g_thend;                 /* (g_thcame: DllMain) */")
open(p,'w').write(s)
p='src/core/exports.txt'; s=open(p).read(); s=s.replace("RexStarted      RexStarted\n","RexStarted      RexStarted\nRexThreadsEnd   RexThreadsEnd\n"); open(p,'w').write(s)
p='src/shim/shimapi370.c'; s=open(p).read()
s=s.replace('''        if (term) {
''','''        if (term) {
            typedef void (WINAPI *TE)(void); HMODULE m = GetModuleHandleA("REXCORE.DLL"); TE te = m ? (TE)GetProcAddress(m, "RexThreadsEnd") : NULL;
            if (te) te();                                  /* no more new threads; those on their way arrive */
''')
open(p,'w').write(s)
