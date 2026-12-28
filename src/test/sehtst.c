/*
 * sehtst.c - a caught exception of a program of Visual C++ 2005 and later
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SEHTST RUNTIME.DLL FILE: __try / __except frames as Visual C++ makes them (4: _except_handler4 with the
 * _except_handler4_common of that runtime; 3: built with /GS-, its _except_handler3): the name of a thread (406D1388), a read of a reserved page, a number
 * of its own, with "finally" inside; in the first thread and in threads with stacks of several sizes.
 * Built with clang for its frames: see tools or  clang --target=i686-pc-windows-msvc -O1 -fms-extensions -c
 */
#ifdef H3
extern int (__cdecl *com3)(void *, void *, void *, void *);
int __cdecl _except_handler3(void *r, void *f, void *c, void *d) { return com3(r, f, c, d); }
#else
typedef unsigned long DWORD; typedef void *HANDLE, *HMODULE, *LPVOID; typedef const char *LPCSTR; typedef unsigned long ULONG_PTR; typedef __builtin_va_list va_list;
#define WINAPI __stdcall
#define K __declspec(dllimport)
#define NULL ((void *)0)
#define va_start __builtin_va_start
#define va_end __builtin_va_end
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2
#define EXCEPTION_EXECUTE_HANDLER 1
typedef struct { DWORD ExceptionCode, ExceptionFlags; void *rec, *at; DWORD n, info[15]; } EXCEPTION_RECORD; typedef void CONTEXT;
struct _EXCEPTION_POINTERS { EXCEPTION_RECORD *ExceptionRecord; CONTEXT *c; };
unsigned long __cdecl _exception_code(void); void *__cdecl _exception_info(void);
#define GetExceptionCode _exception_code
#define GetExceptionInformation() ((struct _EXCEPTION_POINTERS *)_exception_info())
K void WINAPI ExitProcess(DWORD); K int WINAPI WriteFile(HANDLE, const void *, DWORD, DWORD *, void *); K int __cdecl wsprintfA(char *, LPCSTR, ...); K int WINAPI wvsprintfA(char *, LPCSTR, va_list);
K void WINAPI RaiseException(DWORD, DWORD, DWORD, const ULONG_PTR *); K char *WINAPI GetCommandLineA(void); K HANDLE WINAPI CreateFileA(LPCSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
K HMODULE WINAPI LoadLibraryA(LPCSTR); K void *WINAPI GetProcAddress(HMODULE, LPCSTR); K DWORD WINAPI GetLastError(void); K DWORD WINAPI GetModuleFileNameA(HMODULE, char *, DWORD);
K void *WINAPI VirtualAlloc(void *, DWORD, DWORD, DWORD); K HANDLE WINAPI CreateThread(void *, DWORD, DWORD (WINAPI *)(LPVOID), void *, DWORD, DWORD *); K DWORD WINAPI WaitForSingleObject(HANDLE, DWORD); K int WINAPI CloseHandle(HANDLE);
typedef int (__cdecl *COM4)(unsigned *, void (__fastcall *)(unsigned), EXCEPTION_RECORD *, void *, CONTEXT *, void *);
#ifdef OLD
DWORD WINAPI all3(LPVOID w);
#define all all3
#define KIND "3"
extern int bad, fin; void say(const char *f, ...);
#else
#define KIND "4"
static COM4 com4;
typedef int (__cdecl *COM3)(void *, void *, void *, void *); COM3 com3; DWORD WINAPI all3(LPVOID w); unsigned __security_cookie = 0x5AC3917Bu;
static int cookies; __attribute__((no_stack_protector, noinline)) static void wrongc(unsigned c) { cookies++; }
__attribute__((no_stack_protector)) void __fastcall __security_check_cookie(unsigned c) { if (c != __security_cookie) wrongc(c); }
__attribute__((no_stack_protector)) int __cdecl _except_handler4(EXCEPTION_RECORD *r, void *f, CONTEXT *c, void *d) { return com4(&__security_cookie, __security_check_cookie, r, f, c, d); }
int _fltused = 1; static HANDLE out; int bad; int fin;
void *__cdecl memset(void *d, int v, unsigned n) { char *p = d; while (n--) *p++ = (char)v; return d; }
void say(const char *f, ...) { char b[600]; DWORD n; va_list a; va_start(a, f); n = wvsprintfA(b, f, a); va_end(a); WriteFile(out, b, n, &n, NULL); }
#endif
#pragma pack(push, 8)
typedef struct { DWORD type; LPCSTR name; DWORD id, flags; } TN;
#pragma pack(pop)
__declspec(noinline) static int name(void) { volatile char buf[40]; TN t = { 0x1000, "a name", (DWORD)-1, 0 }; buf[0] = 1; __try { RaiseException(0x406D1388, 0, sizeof t / sizeof(DWORD), (ULONG_PTR *)&t); } __except (EXCEPTION_EXECUTE_HANDLER) { return 1; } return 2 + buf[0]; }
__declspec(noinline) static int readit(volatile int *p) { return *p | 4; }
static volatile int *volatile nothing;
__declspec(noinline) static int fault(void) { int r = 0; __try { r = readit(nothing ? nothing : (nothing = (volatile int *)VirtualAlloc(NULL, 0x1000, 0x2000 /* reserved only: at address 0 Windows 98 has something to read */, 4))); } __except (GetExceptionCode() == 0xC0000005 ? 1 : 0) { return 1; } return r; }
__declspec(noinline) static int own(void) { __try { __try { RaiseException(0xE0000001, 0, 0, NULL); } __finally { fin++; } } __except (GetExceptionInformation()->ExceptionRecord->ExceptionCode == 0xE0000001 ? 1 : 0) { return 1; } return 2; }
DWORD WINAPI all(LPVOID w)
{
    int a, b, c; fin = 0;
    say("%s, frames %s: ", w, KIND); a = name(); say("thread name %s, ", a == 1 ? "caught" : "NOT caught"); b = fault(); say("read of a reserved page %s, ", b == 1 ? "caught" : "NOT caught"); if (b != 1) say("(%d) ", b);
    c = own(); say("own number %s, finally %d time(s)\r\n", c == 1 ? "caught" : "NOT caught", fin); if (a != 1 || b != 1 || c != 1 || fin != 1) bad++;
    return 0;
}
#ifndef OLD
void __cdecl start(void)
{
    char *p = GetCommandLineA(), rt[260], fn[260]; int i, q; static const DWORD st[] = { 0, 0x10000, 0x40000, 0x100000, 0x800000 }; HMODULE m; char t[80];
    for (q = 0; *p && (q || *p != ' '); p++) if (*p == '"') q = !q; while (*p == ' ') p++;
    for (i = 0; *p && *p != ' '; p++) rt[i++] = *p; rt[i] = 0; while (*p == ' ') p++; for (i = 0; *p && *p != ' '; p++) fn[i++] = *p; fn[i] = 0;
    out = CreateFileA(fn[0] ? fn : "SEHTST.TXT", GENERIC_WRITE, 1, NULL, CREATE_ALWAYS, 0, NULL); m = LoadLibraryA(rt); com4 = (COM4)GetProcAddress(m, "_except_handler4_common");
    if (!com4) { say("%s: no _except_handler4_common, error %d\r\n", rt, GetLastError()); ExitProcess(1); }
    GetModuleFileNameA(m, rt, 260); say("%s\r\n", rt); wsprintfA(t, "_except_handler%d", 3) /* (sehtst.sh renames the word) */; com3 = (COM3)GetProcAddress(m, t); all("first thread"); if (com3) all3("first thread"); else say("no %s\r\n", t);
    for (i = 0; i < (com3 ? 10 : 5); i++) { DWORD id; HANDLE h; wsprintfA(t, "thread, stack %x", st[i % 5]); h = CreateThread(NULL, st[i % 5], i < 5 ? all : all3, t, st[i % 5] ? 0x10000 : 0, &id); if (!h) { say("no thread, error %d\r\n", GetLastError()); bad++; continue; } if (WaitForSingleObject(h, 20000)) { say("still there\r\n"); bad++; } CloseHandle(h); }
    say("%d wrong, %d cookies\r\n", bad, cookies); ExitProcess(bad);
}
#endif
#endif
