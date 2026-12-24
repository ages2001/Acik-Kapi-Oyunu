#include <windows.h>
#include <stdio.h>
static BOOL (WINAPI *g)(PULONG); static volatile int used; static BYTE *base, *lim; static FILE *o;
static int deep(int n) { volatile BYTE b[900]; b[0] = (BYTE)n; return n > 100000 ? 0 : deep(n + 1) + b[0]; }
static int flt(EXCEPTION_POINTERS *p) { volatile BYTE big[1500]; int i; if (p->ExceptionRecord->ExceptionCode != 0xC00000FDUL) return EXCEPTION_CONTINUE_SEARCH; for (i = 1499; i >= 0; i -= 100) big[i] = 1; used++; return EXCEPTION_EXECUTE_HANDLER; }
static DWORD WINAPI th(LPVOID p) { ULONG n = 4096; int r = 0; MEMORY_BASIC_INFORMATION mi; BYTE *teb; _asm { mov eax, fs:[18h] } _asm { mov teb, eax } lim = *(BYTE **)(teb + 8); VirtualQuery(&mi, &mi, sizeof mi); base = (BYTE *)mi.AllocationBase;
  if (!g(&n)) return GetLastError(); if (p) return 5; _try { r = deep(0); } _except (flt(GetExceptionInformation())) { r = 7777; } return (DWORD)r; }
int main(void)
{ static const DWORD s[][2] = {{0,0},{0x100000,0x10000},{0xFC000,0},{0x100000,0},{0x200000,0x10000},{0,0}}; int i, k; DWORD id, x; o = fopen("D:\\SGT.TXT", "w"); g = (void *)GetProcAddress(GetModuleHandleA("KERNEL32"), "SetThreadStackGuarantee"); fprintf(o, "%p\n", g); if (!g) { fclose(o); return 1; }
  for (i = 0; i < 6; i++) for (k = 0; k < 2; k++) { HANDLE t = CreateThread(NULL, s[i][0], th, (LPVOID)k, s[i][1], &id); if (!t) { fprintf(o, "size %lX flags %lX: no thread, %lu\n", s[i][0], s[i][1], GetLastError()); continue; } used = 0; WaitForSingleObject(t, 20000); GetExitCodeThread(t, &x); CloseHandle(t); fprintf(o, "size %lX flags %lX: result %lu, handler %d, stack limit %lX above its start\n", s[i][0], s[i][1], x, used, (DWORD)(lim - base)); fflush(o); }
  fclose(o); return 0; }
