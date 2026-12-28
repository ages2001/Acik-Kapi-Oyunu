/* rexsimd.h - WINSIMD, the driver that switches SSE and AVX on, started now
 * RetroExtender - a project of the Retro Driver Consortium
 * Initial development by ages2001.  GNU GPL version 2.
 *
 * Windows NT 3.1 - 4.0 leave the processor's SSE instructions off.  WINSIMD
 * is installed by Setup and loaded by the next start of Windows - and until
 * then every program built with SSE2 (nearly all of today's) ended at once
 * with an illegal instruction, C000001D, mostly without a word (reported by
 * several testers: "it just does nothing").  Windows can start the driver
 * while it runs; the service manager also starts it some time after the
 * logon, so a program in the Startup group may be quicker than it.
 *
 *  0: nothing to do (another system, no WINSIMD, or it is running)
 *  1: it was started now     2: it is there and could not be started */
#ifndef REXSIMD_H
#define REXSIMD_H
static int rex_simd_start(void)
{
    typedef SC_HANDLE (WINAPI *P_OM)(LPCSTR, LPCSTR, DWORD); typedef SC_HANDLE (WINAPI *P_OS)(SC_HANDLE, LPCSTR, DWORD);
    typedef BOOL (WINAPI *P_ST)(SC_HANDLE, DWORD, LPCSTR *); typedef BOOL (WINAPI *P_QS)(SC_HANDLE, LPSERVICE_STATUS); typedef BOOL (WINAPI *P_CL)(SC_HANDLE);
    DWORD v = GetVersion(); HMODULE a; P_OM om; P_OS os; P_ST st; P_QS qs; P_CL cl; SC_HANDLE m, s; SERVICE_STATUS ss; int r = 0, i;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5 || (a = LoadLibraryA("ADVAPI32.DLL")) == NULL) return 0;
    om = (P_OM)GetProcAddress(a, "OpenSCManagerA"); os = (P_OS)GetProcAddress(a, "OpenServiceA"); st = (P_ST)GetProcAddress(a, "StartServiceA");
    qs = (P_QS)GetProcAddress(a, "QueryServiceStatus"); cl = (P_CL)GetProcAddress(a, "CloseServiceHandle");
    if (om && os && st && qs && cl && (m = om(NULL, NULL, 1 /* SC_MANAGER_CONNECT */)) != NULL) {
        s = os(m, "winsimd", 0x0004 /* SERVICE_QUERY_STATUS */);
        if (s) {
            if (qs(s, &ss) && ss.dwCurrentState != SERVICE_RUNNING) {
                SC_HANDLE w = os(m, "winsimd", 0x0004 | 0x0010 /* SERVICE_START */);
                r = 2;
                if (w) {
                    if (ss.dwCurrentState == SERVICE_STOPPED) st(w, 0, NULL);
                    for (i = 0; i < 50; i++) {
                        if (!qs(w, &ss) || ss.dwCurrentState == SERVICE_STOPPED) break;
                        if (ss.dwCurrentState == SERVICE_RUNNING) { r = 1; break; }
                        Sleep(100);
                    }
                    cl(w);
                }
            }
            cl(s);
        }
        cl(m);
    }
    FreeLibrary(a);
    return r;
}
#endif
