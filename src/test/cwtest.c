/*
 * cwtest.c - RetroExtender probe: creating a window by its class atom
 * by ages2001
 *
 * CWTEST output-file
 *
 * Registers window classes with RegisterClassW, RegisterClassExW,
 * RegisterClassA and RegisterClassExA and creates a window of each, once by
 * the class name and once by the atom the registration returned
 * (MAKEINTATOM).  Prints the atom, the window handle and the last error of
 * each attempt.  Process Explorer 17 creates its main window by the atom
 * RegisterClassExW gave it; on Windows NT 3.51 that failed with
 * ERROR_CANNOT_FIND_WND_CLASS (1407): its class had no hInstance, which
 * later Windows replace with the program's module.
 */
#include <windows.h>
#include <stdio.h>

typedef ATOM (WINAPI *P_RCXW)(const WNDCLASSEXW *);
typedef ATOM (WINAPI *P_RCXA)(const WNDCLASSEXA *);
static P_RCXW rcxw; static P_RCXA rcxa;     /* not in NT 3.1 */
static ATOM RegExW(const WNDCLASSEXW *c) { if (rcxw) return rcxw(c); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
static ATOM RegExA(const WNDCLASSEXA *c) { if (rcxa) return rcxa(c); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcW(h, m, w, l); }
static LRESULT CALLBACK proca(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }

static void try_w(FILE *o, const char *how, ATOM a, const WCHAR *name)
{
    HWND h;
    SetLastError(0);
    h = CreateWindowExW(0, name, L"x", WS_OVERLAPPED, 0, 0, 50, 50, NULL, NULL, GetModuleHandleA(NULL), NULL);
    fprintf(o, "%-28s by name: hwnd=%p err=%lu\n", how, (void *)h, GetLastError());
    if (h) DestroyWindow(h);
    SetLastError(0);
    h = CreateWindowExW(0, (LPCWSTR)(ULONG_PTR)a, L"x", WS_OVERLAPPED, 0, 0, 50, 50, NULL, NULL, GetModuleHandleA(NULL), NULL);
    fprintf(o, "%-28s by atom %u: hwnd=%p err=%lu\n", how, a, (void *)h, GetLastError());
    if (h) DestroyWindow(h);
    SetLastError(0);
    h = CreateWindowExA(0, (LPCSTR)(ULONG_PTR)a, "x", WS_OVERLAPPED, 0, 0, 50, 50, NULL, NULL, GetModuleHandleA(NULL), NULL);
    fprintf(o, "%-28s by atom (A) %u: hwnd=%p err=%lu\n", how, a, (void *)h, GetLastError());
    if (h) DestroyWindow(h);
}

int main(int argc, char **argv)
{
    FILE *o; WNDCLASSW w; WNDCLASSEXW x; WNDCLASSA wa; WNDCLASSEXA xa; ATOM a; WCHAR fa[64]; UINT n;
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(o, "CWTEST version %08lx\n", GetVersion());
    rcxw = (P_RCXW)GetProcAddress(GetModuleHandleA("USER32.DLL"), "RegisterClassExW");
    rcxa = (P_RCXA)GetProcAddress(GetModuleHandleA("USER32.DLL"), "RegisterClassExA");
    ZeroMemory(&w, sizeof w); w.lpfnWndProc = proc; w.hInstance = GetModuleHandleA(NULL); w.lpszClassName = L"CwTestW";
    a = RegisterClassW(&w); fprintf(o, "RegisterClassW atom=%u err=%lu\n", a, GetLastError()); try_w(o, "RegisterClassW", a, L"CwTestW");
    ZeroMemory(&x, sizeof x); x.cbSize = sizeof x; x.lpfnWndProc = proc; x.hInstance = GetModuleHandleA(NULL); x.lpszClassName = L"CwTestExW";
    a = RegExW(&x); fprintf(o, "RegisterClassExW atom=%u err=%lu\n", a, GetLastError()); try_w(o, "RegisterClassExW", a, L"CwTestExW");
    n = GlobalGetAtomNameW(a, fa, 64); fprintf(o, "GlobalGetAtomNameW(atom) n=%u\n", n);
    ZeroMemory(&wa, sizeof wa); wa.lpfnWndProc = proca; wa.hInstance = GetModuleHandleA(NULL); wa.lpszClassName = "CwTestA";
    a = RegisterClassA(&wa); fprintf(o, "RegisterClassA atom=%u err=%lu\n", a, GetLastError()); try_w(o, "RegisterClassA", a, L"CwTestA");
    ZeroMemory(&xa, sizeof xa); xa.cbSize = sizeof xa; xa.lpfnWndProc = proca; xa.hInstance = GetModuleHandleA(NULL); xa.lpszClassName = "CwTestExA";
    a = RegExA(&xa); fprintf(o, "RegisterClassExA atom=%u err=%lu\n", a, GetLastError()); try_w(o, "RegisterClassExA", a, L"CwTestExA");
    /* no hInstance in the class: later Windows take the program's module */
    ZeroMemory(&x, sizeof x); x.cbSize = sizeof x; x.lpfnWndProc = proc; x.lpszClassName = L"CwTestNoInst";
    a = RegExW(&x); fprintf(o, "RegisterClassExW hInstance=NULL atom=%u err=%lu\n", a, GetLastError()); try_w(o, "RegisterClassExW no inst", a, L"CwTestNoInst");
    { WNDCLASSW g; BOOL ok = GetClassInfoW(GetModuleHandleA(NULL), L"CwTestNoInst", &g); fprintf(o, "GetClassInfoW(exe) ok=%d inst=%p\n", ok, ok ? (void *)g.hInstance : NULL);
      ok = GetClassInfoW(NULL, L"CwTestNoInst", &g); fprintf(o, "GetClassInfoW(NULL) ok=%d inst=%p\n", ok, ok ? (void *)g.hInstance : NULL); }
    fclose(o);
    return 0;
}
