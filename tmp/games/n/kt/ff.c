/* ff.c: FindNextFile / FindClose with handles that are none */
#include <windows.h>
#include <stdio.h>
int main(void)
{
    WIN32_FIND_DATAA a; WIN32_FIND_DATAW w; FILE *o = fopen("D:\\FF.TXT", "w"); HANDLE h; BOOL r; int i; static const HANDLE v[4] = { INVALID_HANDLE_VALUE, 0, (HANDLE)4, (HANDLE)0x12345678 };
    h = FindFirstFileA("D:\\NOTHERE\\*.XYZ", &a); fprintf(o, "first %p err %lu\n", h, GetLastError());
    for (i = 0; i < 4; i++) {
        SetLastError(0); r = FindNextFileA(v[i], &a); fprintf(o, "FindNextFileA %p: %d err %lu\n", v[i], r, GetLastError()); fflush(o);
        SetLastError(0); r = FindNextFileW(v[i], &w); fprintf(o, "FindNextFileW %p: %d err %lu\n", v[i], r, GetLastError()); fflush(o);
        SetLastError(0); r = FindClose(v[i]); fprintf(o, "FindClose %p: %d err %lu\n", v[i], r, GetLastError()); fflush(o);
    }
    h = FindFirstFileA("D:\\*.*", &a); r = FindNextFileA(h, &a); fprintf(o, "a true one: %d", r); r = FindClose(h); fprintf(o, " %d\n", r); fclose(o); return 0;
}
