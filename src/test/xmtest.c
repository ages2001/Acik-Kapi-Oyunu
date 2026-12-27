/* xmtest.c - an unmasked SSE division by zero: does the program get its exception, or does the system stop?
 * RetroExtender - a project of the Retro Driver Consortium; initial development by ages2001.  GPL-2.0. */
#include <windows.h>
static float a[8] = {1,1,1,1,0,0,0,0}; static DWORD mx = 0x1F80 & ~0x200; static char *pa = (char *)a, *pm = (char *)&mx;
static unsigned char code8[] = { 0x8B,0x44,0x24,0x04, 0x0F,0xAE,0x10, 0x8B,0x44,0x24,0x08, 0x0F,0x10,0x00, 0x0F,0x10,0x48,0x10, 0x0F,0x5E,0xC1, 0xC3 };   /* ldmxcsr [arg1]; movups xmm0,[arg2]; movups xmm1,[arg2+16]; divps xmm0,xmm1; ret */
typedef void (__cdecl *SSE)(void *mx, void *a);
static void done(DWORD code)
{
    char b[160]; HANDLE h; DWORD n;
    wsprintfA(b, "exception code %08lX (0 = none)\r\n", code);
    h = CreateFileA("C:\\XMTEST.TXT", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, b, lstrlenA(b), &n, NULL); CloseHandle(h); }
    MessageBoxA(NULL, b, "XMTEST", MB_OK); ExitProcess(0);
}
static LONG WINAPI filt(EXCEPTION_POINTERS *p) { done(p->ExceptionRecord->ExceptionCode); return 1; }
int WINAPI WinMain(HINSTANCE i, HINSTANCE p, LPSTR c, int s)
{
    if (*c != 'q') MessageBoxA(NULL, "An SSE division by zero comes next.", "XMTEST", MB_OK);
    SetUnhandledExceptionFilter((LPTOP_LEVEL_EXCEPTION_FILTER)filt);
    ((SSE)code8)(pm, pa);
    done(0); return 0;
}
