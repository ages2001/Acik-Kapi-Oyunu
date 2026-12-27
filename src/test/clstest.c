/*
 * clstest.c - RetroExtender probe: window classes named by their atom
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CLSTEST output-file [REXSHIM.DLL]
 *
 * Registers a class and uses the atom it got as the class name with
 * GetClassInfo, CreateWindowEx and UnregisterClass, from USER32 or from the
 * DLL named.  UnregisterClass with an atom comes last and is written before
 * it is called: on NT 3.1 the call ends the program (c0000037, the USER
 * server's thread died - Office 2007's setup).
 */
#include <windows.h>
#include <stdio.h>

typedef BOOL (WINAPI *P_GCI)(HINSTANCE, LPCWSTR, WNDCLASSW *);
typedef BOOL (WINAPI *P_UC)(LPCWSTR, HINSTANCE);
typedef ATOM (WINAPI *P_RC)(const WNDCLASSW *);

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcW(h, m, w, l); }

int main(int argc, char **argv)
{
    HMODULE u = GetModuleHandleA("USER32.DLL"); HINSTANCE me = GetModuleHandleA(NULL); FILE *o; WNDCLASSW c, q; ATOM a; HWND h; char n[80]; BOOL r;
    P_GCI gci; P_UC uc; P_RC rc;
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    if (argc > 2) u = LoadLibraryA(argv[2]);
    gci = (P_GCI)GetProcAddress(u, "GetClassInfoW"); uc = (P_UC)GetProcAddress(u, "UnregisterClassW"); rc = (P_RC)GetProcAddress(u, "RegisterClassW");
    fprintf(o, "CLSTEST version %08lx %s\n", GetVersion(), argc > 2 ? argv[2] : "USER32");
    if (!gci || !uc || !rc) { fprintf(o, "missing: %p %p %p\n", (void *)gci, (void *)uc, (void *)rc); fclose(o); return 1; }
    memset(&c, 0, sizeof c); c.lpfnWndProc = proc; c.hInstance = me; c.lpszClassName = L"RexClsTest";
    a = rc(&c); fprintf(o, "RegisterClassW atom %04x err %lu\n", a, a ? 0 : GetLastError());
    n[0] = 0; r = GetClipboardFormatNameA(a, n, sizeof n); fprintf(o, "GetClipboardFormatNameA(atom) %d \"%s\"\n", r, n);
    n[0] = 0; r = GlobalGetAtomNameA(a, n, sizeof n); fprintf(o, "GlobalGetAtomNameA(atom) %d \"%s\"\n", r, n);
    memset(&q, 0, sizeof q); SetLastError(0);
    r = gci(me, L"RexClsTest", &q); fprintf(o, "GetClassInfoW(name) %d err %lu proc %s\n", r, r ? 0 : GetLastError(), q.lpfnWndProc == proc ? "same" : "other");
    memset(&q, 0, sizeof q); SetLastError(0); fflush(o);
    r = gci(me, (LPCWSTR)(ULONG_PTR)a, &q); fprintf(o, "GetClassInfoW(atom) %d err %lu proc %s\n", r, r ? 0 : GetLastError(), q.lpfnWndProc == proc ? "same" : "other");
    SetLastError(0); fflush(o);
    h = CreateWindowExW(0, (LPCWSTR)(ULONG_PTR)a, L"x", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, me, NULL);
    fprintf(o, "CreateWindowExW(atom) %s err %lu\n", h ? "made" : "none", h ? 0 : GetLastError());
    if (h) DestroyWindow(h);
    fprintf(o, "UnregisterClassW(atom) ..."); fflush(o); SetLastError(0);
    r = uc((LPCWSTR)(ULONG_PTR)a, me); fprintf(o, " %d err %lu\n", r, r ? 0 : GetLastError());
    memset(&q, 0, sizeof q);
    r = gci(me, L"RexClsTest", &q); fprintf(o, "GetClassInfoW(name) afterwards %d\n", r);
    fclose(o);
    return 0;
}
