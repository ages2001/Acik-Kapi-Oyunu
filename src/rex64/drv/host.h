/*
 * RetroExtender - REX64DRV.EXE: the driver host: x64 drivers of x64 programs
 * run outside the kernel of 32-bit Windows (docs/REX64.md, "Drivers of x64
 * programs").
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#ifndef HOST_H
#define HOST_H
#define NTDDI_VERSION NTDDI_WIN7
#include <stdarg.h>
#include <ddk/ntddk.h>
typedef unsigned long long u64; typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
#include "../r64dev.h"
#include "../sys/r64sys.h"

/* KERNEL32, ADVAPI32 of the 64-bit side (ntddk.h and windows.h do not go together) */
#define W32(r, n, ...) __declspec(dllimport) r __stdcall n(__VA_ARGS__)
#define INVALID ((HANDLE)-1)
typedef struct { u32 n; void *sd; int inherit; } SECATTR;
W32(void*, HeapAlloc, HANDLE, u32, u64); W32(int, HeapFree, HANDLE, u32, void*); W32(u64, HeapSize, HANDLE, u32, void*); W32(HANDLE, GetProcessHeap, void);
W32(void*, VirtualAlloc, void*, u64, u32, u32); W32(int, VirtualFree, void*, u64, u32); W32(int, VirtualProtect, void*, u64, u32, u32*); W32(u64, VirtualQuery, void*, void*, u64);
W32(HANDLE, CreateFileW, const WCHAR*, u32, u32, void*, u32, u32, HANDLE); W32(int, ReadFile, HANDLE, void*, u32, u32*, void*); W32(int, WriteFile, HANDLE, const void*, u32, u32*, void*); W32(int, CloseHandle, HANDLE); W32(u32, GetFileSize, HANDLE, u32*); W32(u32, SetFilePointer, HANDLE, int, int*, u32); W32(u32, GetFileType, HANDLE); W32(int, SetEndOfFile, HANDLE); W32(int, FlushFileBuffers, HANDLE); W32(int, DeleteFileW, const WCHAR*); W32(int, CreateDirectoryW, const WCHAR*, void*);
W32(HANDLE, CreateNamedPipeW, const WCHAR*, u32, u32, u32, u32, u32, u32, SECATTR*); W32(int, ConnectNamedPipe, HANDLE, void*); W32(int, DisconnectNamedPipe, HANDLE); W32(int, PeekNamedPipe, HANDLE, void*, u32, u32*, u32*, u32*); W32(int, WaitNamedPipeW, const WCHAR*, u32);
W32(HANDLE, CreateThread, void*, u64, u32 (__stdcall*)(void*), void*, u32, u32*); W32(void, ExitThread, u32); W32(void, ExitProcess, u32); W32(u32, GetCurrentThreadId, void); W32(u32, GetCurrentProcessId, void); W32(HANDLE, GetCurrentThread, void); W32(HANDLE, GetCurrentProcess, void); W32(u64, SetThreadAffinityMask, HANDLE, u64); W32(int, SetThreadPriority, HANDLE, int);
W32(HANDLE, CreateEventW, void*, int, int, const WCHAR*); W32(int, SetEvent, HANDLE); W32(int, ResetEvent, HANDLE); W32(u32, WaitForSingleObject, HANDLE, u32); W32(void, Sleep, u32); W32(HANDLE, OpenProcess, u32, int, u32); W32(HANDLE, OpenThread, u32, int, u32); W32(int, DuplicateHandle, HANDLE, HANDLE, HANDLE, HANDLE*, u32, int, u32);
W32(u32, GetLastError, void); W32(void, SetLastError, u32); W32(u32, GetTickCount, void); W32(int, QueryPerformanceCounter, LARGE_INTEGER*); W32(int, QueryPerformanceFrequency, LARGE_INTEGER*); W32(void, GetSystemTimeAsFileTime, LARGE_INTEGER*); W32(int, FileTimeToLocalFileTime, const LARGE_INTEGER*, LARGE_INTEGER*);
W32(void, InitializeCriticalSection, void*); W32(void, EnterCriticalSection, void*); W32(void, LeaveCriticalSection, void*); W32(WCHAR*, GetCommandLineW, void); W32(u32, GetEnvironmentVariableW, const WCHAR*, WCHAR*, u32); W32(u32, GetWindowsDirectoryW, WCHAR*, u32); W32(int, IsBadReadPtr, const void*, u64); W32(int, ReadProcessMemory, HANDLE, const void*, void*, u64, u64*); W32(int, WriteProcessMemory, HANDLE, void*, const void*, u64, u64*); W32(HANDLE, HeapCreate, u32, u64, u64); W32(u64, VirtualQueryEx, HANDLE, const void*, void*, u64);
W32(u32, TlsAlloc, void); W32(void*, TlsGetValue, u32); W32(int, TlsSetValue, u32, void*); W32(int, MultiByteToWideChar, u32, u32, const char*, int, WCHAR*, int); W32(int, WideCharToMultiByte, u32, u32, const WCHAR*, int, char*, int, const char*, int*); W32(void*, GetProcAddress, void*, const char*); W32(void*, GetModuleHandleW, const WCHAR*);
W32(int, OpenProcessToken, HANDLE, u32, HANDLE*); W32(int, GetTokenInformation, HANDLE, int, void*, u32, u32*); W32(int, LookupPrivilegeValueW, const WCHAR*, const WCHAR*, LUID*); W32(int, AdjustTokenPrivileges, HANDLE, int, void*, u32, void*, void*);
W32(int, RegOpenKeyExW, HANDLE, const WCHAR*, u32, u32, HANDLE*); W32(int, RegCreateKeyExW, HANDLE, const WCHAR*, u32, WCHAR*, u32, u32, void*, HANDLE*, u32*); W32(int, RegQueryValueExW, HANDLE, const WCHAR*, u32*, u32*, void*, u32*); W32(int, RegSetValueExW, HANDLE, const WCHAR*, u32, u32, const void*, u32); W32(int, RegDeleteValueW, HANDLE, const WCHAR*); W32(int, RegCloseKey, HANDLE); W32(int, RegEnumKeyW, HANDLE, u32, WCHAR*, u32); W32(int, RegEnumValueW, HANDLE, u32, WCHAR*, u32*, u32*, u32*, void*, u32*); W32(int, RegDeleteKeyW, HANDLE, const WCHAR*); W32(int, RegFlushKey, HANDLE);
W32(u64, RexTrace, const char*, u64); W32(u64, RexPriv, void*);
W32(void*, RtlAddVectoredExceptionHandler, u32, void*); W32(u8, RtlAddFunctionTable, void*, u32, u64);

/* what a driver asks for by name: a table made of all K(...) functions */
typedef struct { const char *n; void *f; } KSYM;
/* (each by itself: the names may be macros of the headers) */
#define KT(n, f) static const KSYM e_##n __attribute__((section(".ktab$m"), used)) = { #n, (void*)(f) }
#define K(r, n, ...) static r NTAPI k_##n(__VA_ARGS__); static const KSYM e_##n __attribute__((section(".ktab$m"), used)) = { #n, (void*)k_##n }; static r NTAPI k_##n(__VA_ARGS__)
#define KA(n, o) static const KSYM e_##n __attribute__((section(".ktab$m"), used)) = { #n, (void*)k_##o }                                  /* another name of the same function */
#define KV(n, v) static const KSYM e_##n __attribute__((section(".ktab$m"), used)) = { #n, (void*)&(v) }                                 /* a variable: drivers import its address */

/* a thread of the host */
/* (hclient, cp: the program whose memory is reached, host.c: caller()) */
typedef struct HT { u8 kthread[0x800]; u32 tid; u32 irql; u32 pid, ctid; u64 aff; int noirq; LONG done; struct HT *next; HANDLE hclient; u32 cp; int inreq; } HT;
HT *ht(void); void call_in(u32 pid); void call_out(void); int call_pause(void); int caller(u64 a, void *b, u64 n, int w); int readable(const void *p, u64 n);
void say(const char *f, ...); void *zalloc(u64 n); void zfree(void *p); void *ksym(const char *n); int kfmt(void *d, u32 n, int wide, const void *f, int widef, va_list v);
u32 pv(R64PRIV *q); extern u32 ncpus; extern u8 *img; extern u32 img_size; extern WCHAR svc[]; extern DRIVER_OBJECT *drv;
u32 wl(const WCHAR *s); int wieq(const WCHAR *a, const WCHAR *b, u32 n);
void rundown(u32 st, const char *why); void setcpu(u32 n); u64 g64(u32 o); void sg32(u32 o, u32 v); void sg64(u32 o, u64 v);
/* device memory: addresses that fault, and each access is done by REX64.SYS */
typedef struct WINMM { struct WINMM *next; u64 va, phys; u64 size; int copy; } MMW; extern MMW *mmws; MMW *mm_find(u64 va);
LONG NTAPI trap(EXCEPTION_POINTERS *e); NTSTATUS err_nt(u32 e);
LONG dev_serve(void); int links_add(const WCHAR *name, u32 n, DEVICE_OBJECT *d); void links_del(const WCHAR *name, u32 n);
extern volatile LONG stopping;
#endif
