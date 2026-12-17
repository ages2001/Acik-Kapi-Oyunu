/* stress test for REXSHIM's SRW lock / condition variable / InitOnce emulation */
#include <windows.h>
#include <stdio.h>
typedef struct { void *Ptr; } W;
static HMODULE sh;
static void (WINAPI *AX)(W*), (WINAPI *RX)(W*), (WINAPI *AS)(W*), (WINAPI *RS)(W*);
static BOOLEAN (WINAPI *TX)(W*), (WINAPI *TS)(W*);
static BOOL (WINAPI *SLS)(W*, W*, DWORD, ULONG), (WINAPI *SLC)(W*, CRITICAL_SECTION*, DWORD);
static void (WINAPI *WK)(W*), (WINAPI *WA)(W*);
static BOOL (WINAPI *IOE)(W*, BOOL (WINAPI *)(W*, void*, void**), void*, void**);
#define G(v, n) *(FARPROC*)&v = GetProcAddress(sh, n); if (!v) { printf("missing %s\n", n); return 2; }
static W lk, cv, once; static volatile LONG q, produced, consumed, stop, inx, ins, bad, onceruns;
static W lk2; static long shared_ctr;
static CRITICAL_SECTION cs; static W cv2; static volatile LONG tok, got;
static DWORD WINAPI prod(void *a) { int i; (void)a;
    for (i = 0; i < 20000; i++) { AX(&lk); q++; produced++; if (i & 1) WK(&cv); else WA(&cv); RX(&lk); if ((i & 63) == 0) Sleep(0); }
    return 0; }
static DWORD WINAPI cons(void *a) { (void)a;
    for (;;) { AX(&lk); while (q == 0 && !stop) SLS(&cv, &lk, (GetTickCount() & 3) ? INFINITE : 1, 0);
        if (q == 0 && stop) { RX(&lk); return 0; } q--; consumed++; RX(&lk); } }
static DWORD WINAPI rw(void *a) { int i, id = (int)(INT_PTR)a;
    for (i = 0; i < 30000; i++) {
        if ((i + id) % 5 == 0) { AX(&lk2); if (InterlockedIncrement((LONG*)&inx) != 1 || ins) bad++; shared_ctr++; InterlockedDecrement((LONG*)&inx); RX(&lk2); }
        else if ((i + id) % 7 == 0) { if (TX(&lk2)) { if (InterlockedIncrement((LONG*)&inx) != 1 || ins) bad++; shared_ctr++; InterlockedDecrement((LONG*)&inx); RX(&lk2); } }
        else { AS(&lk2); InterlockedIncrement((LONG*)&ins); if (inx) bad++; InterlockedDecrement((LONG*)&ins); RS(&lk2); }
    } return 0; }
static BOOL WINAPI oncefn(W *o, void *p, void **c) { (void)o; (void)p; InterlockedIncrement((LONG*)&onceruns); Sleep(5); *c = (void*)0x1230; return TRUE; }
static DWORD WINAPI oncer(void *a) { void *c = 0; (void)a; if (!IOE(&once, oncefn, 0, &c) || c != (void*)0x1230) bad++; return 0; }
/* the lost-wake-up pattern: a thread that notifies and then waits on the same variable */
static DWORD WINAPI pinger(void *a) { int i; (void)a;
    for (i = 0; i < 20000; i++) { EnterCriticalSection(&cs); tok++; WA(&cv2); while (tok != 0) SLC(&cv2, &cs, INFINITE); LeaveCriticalSection(&cs); }
    return 0; }
static DWORD WINAPI ponger(void *a) { int i; (void)a;
    for (i = 0; i < 20000; i++) { EnterCriticalSection(&cs); while (tok == 0) SLC(&cv2, &cs, INFINITE); tok = 0; got++; WA(&cv2); LeaveCriticalSection(&cs); }
    return 0; }
int main(int argc, char **argv) {
    HANDLE h[16]; int i, n; DWORD t0 = GetTickCount(), r;
    sh = LoadLibraryA(argc > 1 ? argv[1] : "REXSHIM.DLL"); if (!sh) { printf("no shim\n"); return 2; }
    G(AX, "AcquireSRWLockExclusive") G(RX, "ReleaseSRWLockExclusive") G(AS, "AcquireSRWLockShared") G(RS, "ReleaseSRWLockShared")
    G(TX, "TryAcquireSRWLockExclusive") G(TS, "TryAcquireSRWLockShared") G(SLS, "SleepConditionVariableSRW") G(SLC, "SleepConditionVariableCS")
    G(WK, "WakeConditionVariable") G(WA, "WakeAllConditionVariable") G(IOE, "InitOnceExecuteOnce")
    InitializeCriticalSection(&cs);
    n = 0; for (i = 0; i < 3; i++) h[n++] = CreateThread(0, 0, prod, 0, 0, &r);
    { HANDLE c[4]; for (i = 0; i < 4; i++) c[i] = CreateThread(0, 0, cons, 0, 0, &r);
      if (WaitForMultipleObjects(n, h, TRUE, 120000) != WAIT_OBJECT_0) { printf("FAIL producers hung\n"); return 1; }
      AX(&lk); stop = 1; WA(&cv); RX(&lk);
      if (WaitForMultipleObjects(4, c, TRUE, 60000) != WAIT_OBJECT_0) { printf("FAIL consumers hung produced=%ld consumed=%ld q=%ld\n", produced, consumed, q); return 1; } }
    printf("queue: produced=%ld consumed=%ld left=%ld\n", produced, consumed, q); if (produced != 60000 || consumed != produced) bad++;
    n = 0; for (i = 0; i < 6; i++) h[n++] = CreateThread(0, 0, rw, (void*)(INT_PTR)i, 0, &r);
    if (WaitForMultipleObjects(n, h, TRUE, 120000) != WAIT_OBJECT_0) { printf("FAIL rw hung\n"); return 1; }
    printf("rw: exclusive sections=%ld word=%p\n", shared_ctr, lk2.Ptr); if (lk2.Ptr) bad++;
    n = 0; for (i = 0; i < 8; i++) h[n++] = CreateThread(0, 0, oncer, 0, 0, &r);
    if (WaitForMultipleObjects(n, h, TRUE, 60000) != WAIT_OBJECT_0) { printf("FAIL once hung\n"); return 1; }
    printf("once: runs=%ld\n", onceruns); if (onceruns != 1) bad++;
    h[0] = CreateThread(0, 0, pinger, 0, 0, &r); h[1] = CreateThread(0, 0, ponger, 0, 0, &r);
    if (WaitForMultipleObjects(2, h, TRUE, 120000) != WAIT_OBJECT_0) { printf("FAIL ping-pong hung at %ld\n", got); return 1; }
    printf("ping-pong: %ld\n", got); if (got != 20000) bad++;
    printf("%s (%lu ms, bad=%ld)\n", bad ? "FAIL" : "PASS", GetTickCount() - t0, bad);
    return bad ? 1 : 0; }
