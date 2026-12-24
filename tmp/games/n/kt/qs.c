/* qs.c: GetQueueStatus with bits the system may not know, while a message waits */
#include <windows.h>
#include <stdio.h>
int main(void)
{
    static const UINT f[] = { 0xFF, 0x1FF, 0x4FF, 0x5FF, 0x1CFF, 0xFF }; int i; MSG m; FILE *o = fopen("D:\\QS.TXT", "w"); DWORD r;
    PeekMessageA(&m, 0, 0, 0, PM_NOREMOVE);
    for (i = 0; i < 6; i++) { PostThreadMessageA(GetCurrentThreadId(), WM_APP, 0, 0); SetLastError(0); r = GetQueueStatus(f[i]); fprintf(o, "GetQueueStatus(%x) = %08lx, err %lu\n", f[i], r, GetLastError()); while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) ; }
    fclose(o); return 0;
}
