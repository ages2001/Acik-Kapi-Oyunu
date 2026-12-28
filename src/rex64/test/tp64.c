/* RetroExtender - REX64: thread pools, fibres, list of services, sound: do they work for x64 programs?   TP64
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#define _WIN32_WINNT 0x0602
#include <windows.h>
#include <mmsystem.h>
typedef unsigned long long u64; typedef unsigned char u8;
void *memset(void *d, int v, size_t n) { char *p = d; while (n--) *p++ = v; return d; }
static int all, bad;
static void say(const char *f, ...) { char b[400]; DWORD w; va_list v; va_start(v, f); wvsprintfA(b, f, v); va_end(v); WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), b, lstrlenA(b), &w, 0); }
static void ck(const char *n, int ok, int v) { all++; if (!ok) bad++; say("%-52s %s %x\r\n", n, ok ? "right" : "WRONG", v); }
static volatile LONG n1, n2, tid2, order[8], no; static HANDLE ev, gate;
static void CALLBACK simple(PTP_CALLBACK_INSTANCE i, void *c) { InterlockedIncrement(&n1); SetEventWhenCallbackReturns(i, c); }
static void CALLBACK work(PTP_CALLBACK_INSTANCE i, void *c, PTP_WORK w) { InterlockedIncrement(&n1); if (GetCurrentThreadId() != (DWORD)tid2) InterlockedExchange(&n2, 1); tid2 = GetCurrentThreadId(); }
static void CALLBACK slow(PTP_CALLBACK_INSTANCE i, void *c, PTP_WORK w) { InterlockedIncrement(&n1); WaitForSingleObject(gate, 10000); InterlockedIncrement(&n2); }
static void CALLBACK tick(PTP_CALLBACK_INSTANCE i, void *c, PTP_TIMER t) { InterlockedIncrement(&n1); }
static void CALLBACK waited(PTP_CALLBACK_INSTANCE i, void *c, PTP_WAIT w, TP_WAIT_RESULT r) { n2 = r; InterlockedIncrement(&n1); }
static void CALLBACK iodone(PTP_CALLBACK_INSTANCE i, void *c, void *o, ULONG e, ULONG_PTR n, PTP_IO io) { n2 = (LONG)n; if (!e) InterlockedIncrement(&n1); SetEvent(ev); }
static void CALLBACK gone(void *o, void *c) { InterlockedIncrement((LONG*)c); }
static void *fa, *fb; static DWORD fls;
static double deep(int n) { volatile char b[4000]; b[0] = (char)n; return n ? deep(n - 1) + b[0] * 0.5 : 0; }
static void CALLBACK fiber(void *p) { for (;;) { order[no++] = (LONG)(u64)p; if (GetFiberData() != p) order[7] = 99; if (!FlsGetValue(fls)) FlsSetValue(fls, p); else if (FlsGetValue(fls) != p) order[7] = 98; if (deep(60) < 1) order[7] = 97; SwitchToFiber(fa); } }
static void CALLBACK wave(HWAVEOUT h, UINT m, DWORD_PTR inst, DWORD_PTR a, DWORD_PTR b) { if (m == WOM_DONE && inst == 0x1122334455667788ull && (((WAVEHDR*)a)->dwFlags & WHDR_DONE)) { InterlockedIncrement(&n1); SetEvent(ev); } }
void start(void)
{
    int i; FILETIME ft; LARGE_INTEGER t; PTP_WORK w; PTP_TIMER tm; PTP_WAIT wt; PTP_POOL pool; PTP_CLEANUP_GROUP g; TP_CALLBACK_ENVIRON env; LONG c = 0; DWORD t0; ev = CreateEventA(0, 0, 0, 0); gate = CreateEventA(0, 1, 0, 0);
    ck("TrySubmitThreadpoolCallback, event at its end", TrySubmitThreadpoolCallback(simple, ev, 0) && WaitForSingleObject(ev, 10000) == 0 && n1 == 1, n1);
    n1 = 0; w = CreateThreadpoolWork(work, 0, 0); for (i = 0; i < 1000; i++) SubmitThreadpoolWork(w); WaitForThreadpoolWorkCallbacks(w, 0); ck("work: 1000 times", n1 == 1000, n1); CloseThreadpoolWork(w);
    n1 = n2 = 0; w = CreateThreadpoolWork(slow, 0, 0); for (i = 0; i < 12; i++) SubmitThreadpoolWork(w); for (i = 0; i < 100 && n1 < 12; i++) Sleep(100); ck("twelve that wait run beside each other", n1 == 12 && !n2, n1); SetEvent(gate); WaitForThreadpoolWorkCallbacks(w, 0); ck("... all end", n2 == 12, n2); CloseThreadpoolWork(w);
    n1 = 0; tm = CreateThreadpoolTimer(tick, 0, 0); t.QuadPart = -500000; ft.dwLowDateTime = t.LowPart; ft.dwHighDateTime = t.HighPart; SetThreadpoolTimer(tm, &ft, 50, 0); Sleep(1000); ck("timer: every 50 ms for a second", n1 >= 5 && n1 <= 22, n1); ck("... it is set", IsThreadpoolTimerSet(tm), 0); SetThreadpoolTimer(tm, 0, 0, 0); WaitForThreadpoolTimerCallbacks(tm, 1); i = n1; Sleep(300); ck("... and stops", n1 == i && !IsThreadpoolTimerSet(tm), n1); CloseThreadpoolTimer(tm);
    n1 = 0; n2 = -1; wt = CreateThreadpoolWait(waited, 0, 0); ResetEvent(gate); SetThreadpoolWait(wt, gate, 0); Sleep(100); i = n1; SetEvent(gate); Sleep(500); ck("wait: for an event", !i && n1 == 1 && n2 == WAIT_OBJECT_0, n1); ResetEvent(gate); t.QuadPart = -1000000; ft.dwLowDateTime = t.LowPart; ft.dwHighDateTime = t.HighPart; SetThreadpoolWait(wt, gate, &ft); Sleep(600); ck("... with a limit", n1 == 2 && n2 == WAIT_TIMEOUT, n2); WaitForThreadpoolWaitCallbacks(wt, 1); CloseThreadpoolWait(wt);
    { char nm[300]; HANDLE f; OVERLAPPED ov; PTP_IO io; DWORD k; GetTempPathA(250, nm); lstrcatA(nm, "REXTP64.TMP"); f = CreateFileA(nm, GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_DELETE_ON_CLOSE, 0); ZeroMemory(&ov, sizeof ov); n1 = n2 = 0;
      io = CreateThreadpoolIo(f, iodone, 0, 0); if (io) { StartThreadpoolIo(io); if (!WriteFile(f, "twelve bytes", 12, &k, &ov) && GetLastError() != ERROR_IO_PENDING) CancelThreadpoolIo(io); WaitForSingleObject(ev, 5000); WaitForThreadpoolIoCallbacks(io, 0); CloseThreadpoolIo(io); } ck("file: 12 bytes written", io && n1 == 1 && n2 == 12, n2); CloseHandle(f); }
    pool = CreateThreadpool(0); SetThreadpoolThreadMaximum(pool, 1); SetThreadpoolThreadMinimum(pool, 1); g = CreateThreadpoolCleanupGroup(); InitializeThreadpoolEnvironment(&env); SetThreadpoolCallbackPool(&env, pool); SetThreadpoolCallbackCleanupGroup(&env, g, gone); n1 = n2 = 0; ResetEvent(gate); w = CreateThreadpoolWork(slow, 0, &env); SubmitThreadpoolWork(w); Sleep(300); for (i = 0; i < 3; i++) CreateThreadpoolWork(work, 0, &env); { PTP_WORK x = CreateThreadpoolWork(work, 0, &env); SubmitThreadpoolWork(x); } Sleep(200); i = n1; SetEvent(gate); CloseThreadpoolCleanupGroupMembers(g, 1, &c); ck("own pool of one thread, group: the waiting one taken back", i == 1 && n2 == 1 && c == 1, c); CloseThreadpoolCleanupGroup(g); CloseThreadpool(pool);
    /* fibres */
    fls = FlsAlloc(0); FlsSetValue(fls, (void*)7); fa = ConvertThreadToFiber((void*)5); ck("ConvertThreadToFiber", fa && IsThreadAFiber() && GetCurrentFiber() == fa && GetFiberData() == (void*)5, 0); fb = CreateFiber(0, fiber, (void*)1); { void *f2 = CreateFiber(0, fiber, (void*)2); int k;
      for (k = 0; k < 2; k++) { SwitchToFiber(fb); SwitchToFiber(f2); } ck("two fibres in turn, stacks that grow", no == 4 && order[0] == 1 && order[1] == 2 && order[2] == 1 && order[3] == 2, no); ck("... each with its own data", !order[7] && FlsGetValue(fls) == (void*)7, order[7]); DeleteFiber(f2); } DeleteFiber(fb); ck("ConvertFiberToThread", ConvertFiberToThread() && !IsThreadAFiber(), 0);
    /* services */
    { SC_HANDLE m = OpenSCManagerA(0, 0, SC_MANAGER_ENUMERATE_SERVICE); DWORD need = 0, k = 0, res = 0; static u8 b[200000]; ENUM_SERVICE_STATUSW *e = (void*)b; BOOL r = EnumServicesStatusW(m, SERVICE_WIN32 | SERVICE_DRIVER, SERVICE_STATE_ALL, e, 100, &need, &k, &res); ck("EnumServicesStatus: how much room", !r && GetLastError() == ERROR_MORE_DATA && need > 1000, need); res = 0;
      r = EnumServicesStatusW(m, SERVICE_WIN32 | SERVICE_DRIVER, SERVICE_STATE_ALL, e, sizeof b, &need, &k, &res); ck("EnumServicesStatus: the list", r && k > 10 && e[k - 1].lpServiceName > (LPWSTR)b && e[k - 1].lpServiceName[0] > 32 && e[k - 1].ServiceStatus.dwCurrentState, k); if (r) say("  %d services, the first is %S (%S)\r\n", k, e[0].lpServiceName, e[0].lpDisplayName); CloseServiceHandle(m); }
    /* sound */
    { WAVEFORMATEX f; HWAVEOUT h = 0; static WAVEHDR hd[2]; static short s[22050]; MMRESULT r; WAVEOUTCAPSA cp; int k, j; say("  %d sound devices\r\n", waveOutGetNumDevs()); if (waveOutGetNumDevs()) {
        r = waveOutGetDevCapsA(0, &cp, sizeof cp); ck("waveOutGetDevCaps", !r && cp.szPname[0], r); say("  %s\r\n", cp.szPname); ZeroMemory(&f, sizeof f); f.wFormatTag = 1; f.nChannels = 1; f.nSamplesPerSec = 22050; f.wBitsPerSample = 16; f.nBlockAlign = 2; f.nAvgBytesPerSec = 44100; for (j = 0; j < 22050; j++) s[j] = (short)((j / 25 & 1) ? 6000 : -6000);
        n1 = 0; r = waveOutOpen(&h, WAVE_MAPPER, &f, (DWORD_PTR)wave, 0x1122334455667788ull, CALLBACK_FUNCTION); ck("waveOutOpen", !r && h, r); if (!r) { for (k = 0; k < 2; k++) { hd[k].lpData = (char*)s; hd[k].dwBufferLength = 22050; hd[k].dwUser = 0xABCDEF0123456789ull + k; r |= waveOutPrepareHeader(h, &hd[k], sizeof hd[k]); } ck("waveOutPrepareHeader", !r && (hd[0].dwFlags & WHDR_PREPARED), hd[0].dwFlags); t0 = GetTickCount();
        for (k = 0; k < 2; k++) r |= waveOutWrite(h, &hd[k], sizeof hd[k]); for (j = 0; j < 80 && n1 < 2; j++) WaitForSingleObject(ev, 100); ck("waveOutWrite: both played, callback, 64-bit data", !r && n1 == 2 && hd[1].dwUser == 0xABCDEF0123456789ull + 1, n1); t0 = GetTickCount() - t0; ck("... in about a second", t0 > 600 && t0 < 4000, t0); for (k = 0; k < 2; k++) r |= waveOutUnprepareHeader(h, &hd[k], sizeof hd[k]); ck("waveOutUnprepareHeader, waveOutClose", !r && !waveOutClose(h), r); } } }
    say("%d tests, %d wrong\r\n", all, bad); ExitProcess(bad);
}
