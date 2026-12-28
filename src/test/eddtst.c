/*
 * eddtst.c - EnumDisplayDevices as programs of today call it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Four arguments, the long structure.  Says whether the stack is where it was
 * and what came back.  EDDTST > file
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { DWORD cb; WCHAR name[32], str[128]; DWORD flags; WCHAR id[128], key[128]; } DW;
typedef struct { DWORD cb; char name[32], str[128]; DWORD flags; char id[128], key[128]; } DA;
typedef BOOL (WINAPI *EW)(LPCWSTR, DWORD, DW *, DWORD); typedef BOOL (WINAPI *EA)(LPCSTR, DWORD, DA *, DWORD);
static unsigned long esp_now(void);
#pragma aux esp_now = "mov eax,esp" value [eax];
int main(void)
{
    HMODULE u = LoadLibraryA("USER32.DLL"); EW w = (EW)GetProcAddress(u, "EnumDisplayDevicesW"); EA a = (EA)GetProcAddress(u, "EnumDisplayDevicesA");
    static DW d; static DA e; BOOL r; unsigned long s1, s2; int bad = 0, i;
    for (i = 0; i < 3; i++) {
        memset(&d, 0xCC, sizeof d); d.cb = sizeof d;
        s1 = esp_now(); r = w(NULL, i, &d, 0); s2 = esp_now();
        printf("W %d: %d, stack %ld, cb %lu", i, r, (long)(s2 - s1), d.cb); if (s1 != s2) bad++;
        if (r) { printf(", %ls | %ls | %lX | ID '%ls'", d.name, d.str, d.flags, d.id); if (d.cb != sizeof d || d.id[0] == 0xCCCC) bad++; } printf("\n");
        memset(&e, 0xCC, sizeof e); e.cb = sizeof e;
        s1 = esp_now(); r = a(NULL, i, &e, 0); s2 = esp_now();
        printf("A %d: %d, stack %ld, cb %lu", i, r, (long)(s2 - s1), e.cb); if (s1 != s2) bad++;
        if (r) printf(", %s | %s | %lX | ID '%s'", e.name, e.str, e.flags, e.id); printf("\n");
    }
    printf("%d wrong\n", bad); return bad;
}
