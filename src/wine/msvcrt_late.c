/*
 * msvcrt_late.c - what Wine's MSVCRT.DLL has only as a name, or finds at the
 *                 first call
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * USER32 and ADVAPI32 are not loaded with the runtime (a console program or a
 * service needs neither): the message box of abort() and rand_s() find their
 * functions when they are called.
 *
 * The rest are functions of Microsoft's MSVCRT.DLL old programs import and
 * Wine lists as stubs: ports, the system time as a struct tm, single-byte
 * Japanese character classes, comparing by a number of characters, a line
 * from the console as wide characters, the case map of the code page.
 */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <conio.h>
#include <time.h>
#include <mbctype.h>
#include <mbstring.h>
#include <windef.h>
#include <winbase.h>
#include <winuser.h>
#include <wincon.h>
#include <stdio.h>

/* ---- found at the first call ---- */
static FARPROC late(HMODULE *m, const char *dll, const char *name) { if (!*m) *m = LoadLibraryA(dll); return *m ? GetProcAddress(*m, name) : NULL; }
static HMODULE user, adv;
HWND WINAPI GetActiveWindow(void)
{ static HWND (WINAPI *f)(void); if (!f) f = (void *)late(&user, "user32.dll", "GetActiveWindow"); return f ? f() : NULL; }
INT WINAPI MessageBoxIndirectW(LPMSGBOXPARAMSW p)
{ static INT (WINAPI *f)(LPMSGBOXPARAMSW); if (!f) f = (void *)late(&user, "user32.dll", "MessageBoxIndirectW"); return f ? f(p) : 0; }
BOOLEAN WINAPI SystemFunction036(void *b, ULONG n)          /* RtlGenRandom */
{ static BOOLEAN (WINAPI *f)(void *, ULONG); if (!f) f = (void *)late(&adv, "advapi32.dll", "SystemFunction036"); return f ? f(b, n) : FALSE; }
int WINAPIV wsprintfA(LPSTR b, LPCSTR f, ...)               /* (Wine's trace lines, wdbg.c) */
{ va_list a; int r; va_start(a, f); r = _vsnprintf(b, 1024, f, a); va_end(a); return r; }

/* ---- _fileinfo: hand open files on to child processes in the "old" way; nobody looks at it but _spawn ---- */
int MSVCRT__fileinfo = 0;
int * CDECL __p__fileinfo(void) { return &MSVCRT__fileinfo; }
int CDECL _get_fileinfo(int *v) { if (!v) return EINVAL; *v = MSVCRT__fileinfo; return 0; }
int CDECL _set_fileinfo(int v) { MSVCRT__fileinfo = v; return 0; }
int CDECL _get_winver(unsigned int *v) { DWORD x = GetVersion(); if (!v) return EINVAL; *v = (LOBYTE(LOWORD(x)) << 8) | HIBYTE(LOWORD(x)); return 0; }

/* ---- multibyte characters ---- */
extern unsigned char MSVCRT__mbcasemap[];
unsigned char * CDECL __p__mbcasemap(void) { return MSVCRT__mbcasemap; }
#define KC(c, f) (__p__mbctype()[((c) & 0xFF) + 1] & (f))    /* _MS: a kana letter in one byte, _MP: its punctuation */
int CDECL _ismbbkalnum(unsigned int c) { return KC(c, _MS); }
int CDECL _ismbbkprint(unsigned int c) { return KC(c, _MS | _MP); }
int CDECL _ismbbkpunct(unsigned int c) { return KC(c, _MP); }
int CDECL _ismbbalnum(unsigned int c) { return isalnum(c & 0xFF) || KC(c, _MS); }
int CDECL _ismbbalpha(unsigned int c) { return isalpha(c & 0xFF) || KC(c, _MS); }
int CDECL _ismbbgraph(unsigned int c) { return isgraph(c & 0xFF) || KC(c, _MS | _MP); }
int CDECL _ismbbprint(unsigned int c) { return isprint(c & 0xFF) || KC(c, _MS | _MP); }
int CDECL _ismbbpunct(unsigned int c) { return ispunct(c & 0xFF) || KC(c, _MP); }
static int sgn(size_t a, size_t b) { return a < b ? -1 : a > b; }
int CDECL _mbsncoll(const unsigned char *a, const unsigned char *b, size_t n)          /* n characters, not bytes */
{ size_t x, y; int r; if (!n) return 0; x = _mbsnbcnt(a, n); y = _mbsnbcnt(b, n); r = _mbsnbcoll(a, b, x < y ? x : y); return r ? r : sgn(x, y); }
int CDECL _mbsnicoll(const unsigned char *a, const unsigned char *b, size_t n)
{ size_t x, y; int r; if (!n) return 0; x = _mbsnbcnt(a, n); y = _mbsnbcnt(b, n); r = _mbsnbicoll(a, b, x < y ? x : y); return r ? r : sgn(x, y); }

/* ---- the system's clock as a struct tm ---- */
unsigned int CDECL _getsystime(struct tm *t)
{
    static const short days[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 }; SYSTEMTIME s;
    GetLocalTime(&s);
    t->tm_sec = s.wSecond; t->tm_min = s.wMinute; t->tm_hour = s.wHour; t->tm_mday = s.wDay; t->tm_mon = s.wMonth - 1; t->tm_year = s.wYear - 1900; t->tm_wday = s.wDayOfWeek;
    t->tm_yday = days[s.wMonth - 1] + s.wDay - 1 + (s.wMonth > 2 && !(s.wYear & 3) && (s.wYear % 100 || !(s.wYear % 400)));
    t->tm_isdst = -1;
    return s.wMilliseconds;
}
unsigned int CDECL _setsystime(struct tm *t, unsigned int ms)
{
    SYSTEMTIME s;
    memset(&s, 0, sizeof s);
    s.wSecond = t->tm_sec; s.wMinute = t->tm_min; s.wHour = t->tm_hour; s.wDay = t->tm_mday; s.wMonth = t->tm_mon + 1; s.wYear = t->tm_year + 1900; s.wMilliseconds = ms;
    return SetLocalTime(&s) ? 0 : GetLastError();
}

/* ---- a line from the console: str[0] its room, str[1] what came, the text behind them ---- */
wchar_t * CDECL _cgetws(wchar_t *str)
{
    HANDLE h; DWORD mode = 0, got = 0; wchar_t *b = str + 2; BOOL ok;
    str[1] = 0;
    h = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    GetConsoleMode(h, &mode);
    SetConsoleMode(h, ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT);
    ok = ReadConsoleW(h, b, str[0], &got, NULL);
    SetConsoleMode(h, mode);
    CloseHandle(h);
    if (!ok) return NULL;
    while (got && (b[got - 1] == '\n' || b[got - 1] == '\r')) got--;
    if (got >= str[0]) got = str[0] ? str[0] - 1 : 0;
    b[got] = 0; str[1] = (wchar_t)got;
    return b;
}

/* ---- small ends ---- */
size_t CDECL _heapused(size_t *used, size_t *committed) { if (used) *used = 0; if (committed) *committed = 0; return 0; }   /* as in Microsoft's since Windows NT 4.0 */
#ifdef __i386__
int CDECL _inp(unsigned short p) { unsigned char v; __asm__ volatile("inb %w1,%b0" : "=a"(v) : "d"(p)); return v; }        /* (a program may not: the exception is Windows' own) */
unsigned short CDECL _inpw(unsigned short p) { unsigned short v; __asm__ volatile("inw %w1,%w0" : "=a"(v) : "d"(p)); return v; }
unsigned long CDECL _inpd(unsigned short p) { unsigned long v; __asm__ volatile("inl %w1,%0" : "=a"(v) : "d"(p)); return v; }
int CDECL _outp(unsigned short p, int v) { __asm__ volatile("outb %b0,%w1" : : "a"(v), "d"(p)); return v; }
unsigned short CDECL _outpw(unsigned short p, unsigned short v) { __asm__ volatile("outw %w0,%w1" : : "a"(v), "d"(p)); return v; }
unsigned long CDECL _outpd(unsigned short p, unsigned long v) { __asm__ volatile("outl %0,%w1" : : "a"(v), "d"(p)); return v; }
#endif
/* a destructor called while an exception unwinds (Visual C++ .NET) */
typedef void (__thiscall *DTOR)(void *);
void __stdcall __CxxCallUnwindDtor(DTOR d, void *obj) { d(obj); }
void __stdcall __CxxCallUnwindVecDtor(void (__stdcall *vec)(void *, size_t, int, DTOR), void *arr, size_t size, int n, DTOR d) { vec(arr, size, n, d); }
