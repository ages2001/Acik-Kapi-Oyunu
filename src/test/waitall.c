/*
 * waitall.c - what a wait for ALL objects gives back
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   WAITALL [FILE]
 *
 * WaitForMultipleObjects(n, h, TRUE, ...) when the thread really has to wait: for each object that is signalled as the last one, the
 * return value.  Later systems give WAIT_OBJECT_0 every time; "somewhere from 0 to n-1" is what the documentation promises.
 * Then a wait for one of them, an ended wait (258) and an abandoned mutex (128 and up), which must stay as they are.
 */
#include <windows.h>
#include <stdio.h>
static HANDLE h[3]; static int last;
static DWORD WINAPI set(LPVOID p) { int i; (void)p; Sleep(100); for (i = 0; i < 3; i++) if (i != last) SetEvent(h[i]); Sleep(100); SetEvent(h[last]); return 0; }
static DWORD WINAPI own(LPVOID p) { WaitForSingleObject((HANDLE)p, INFINITE); return 0; }
int main(int c, char **v)
{
    FILE *o = c > 1 ? fopen(v[1], "a") : stdout; DWORD id, r, w = GetVersion(); HANDLE t, m[2]; int i;
    if (!o) return 2;
    fprintf(o, "WAITALL on %lu.%lu\n", w & 255, (w >> 8) & 255);
    for (i = 0; i < 3; i++) h[i] = CreateEvent(NULL, TRUE, FALSE, NULL);
    for (last = 0; last < 3; last++) {
        for (i = 0; i < 3; i++) ResetEvent(h[i]);
        t = CreateThread(NULL, 0, set, NULL, 0, &id); r = WaitForMultipleObjects(3, h, TRUE, 5000); CloseHandle(t);
        fprintf(o, "all of 3, object %d last: %lu\n", last, r);
    }
    fprintf(o, "all of 3, signalled before: %lu\n", WaitForMultipleObjects(3, h, TRUE, 5000));
    ResetEvent(h[0]); fprintf(o, "one of 3, number 1 set: %lu\n", WaitForMultipleObjects(3, h, FALSE, 5000));
    fprintf(o, "all of 3, one missing: %lu\n", WaitForMultipleObjects(3, h, TRUE, 100));
    m[0] = h[1]; m[1] = CreateMutex(NULL, FALSE, NULL); t = CreateThread(NULL, 0, own, m[1], 0, &id); WaitForSingleObject(t, INFINITE);
    fprintf(o, "all of 2, number 1 an abandoned mutex: %lu\n", WaitForMultipleObjects(2, m, TRUE, 5000));
    if (o != stdout) fclose(o);
    return 0;
}
