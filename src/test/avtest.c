/* avtest.c - an access violation that is handled must not end the program: with or without REXSHIM (n/s), in the main or another thread (m/t),
 * by IsBadReadPtr or by a window call of NT 3.51 (b/w): AVTEST smb, stb, smw, stw - exit code 0; 80h was the fault of dispatch229 (shimapi229.c)
 * by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
static void say(const char *f, int v) { char b[200]; DWORD w; wsprintfA(b, f, v); WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), b, lstrlenA(b), &w, 0); }
static char k; static volatile int cnt; static BOOL CALLBACK en(HWND w, LPARAM l) { DWORD p = 0; GetWindowThreadProcessId(w, &p); cnt++; return TRUE; }
static BOOL CALLBACK en0(HWND w, LPARAM l) { cnt++; return TRUE; }
static DWORD WINAPI th(void *x) { int i; for (i = 0; i < 20; i++) { if (k == 'b') { cnt += IsBadReadPtr((void*)1, 4); } else if (k == 'e') EnumWindows(en0, 0); else EnumWindows(en, 0); Sleep(50); } return 0; }
void start(void) { int i; DWORD id, t; const char *c = GetCommandLineA(); char shim, thr; while (*c) c++; k = c[-1]; thr = c[-2]; shim = c[-3];
 say("shim %c", shim); say(" thread %c", thr); say(" kind %c:", k); if (shim == 's') LoadLibraryA("C:\\REXAPPS\\REX\\REXSHIM.DLL"); say(" loaded", 0);
 if (thr == 't') CreateThread(0, 0, th, 0, 0, &id); else th(0); for (i = 0; i < 3; i++) { Sleep(400); say(" %d", cnt); } say(" end\r\n", 0); ExitProcess(0); }
