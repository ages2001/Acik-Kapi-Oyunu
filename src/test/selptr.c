/* selptr.c - EM_GETSEL and CB_GETEDITSEL with both pointers, one of them or none (documented: each may be NULL), to Windows' own
 * edit and combo box and to classes made from them, sent by the ANSI and the Unicode function.  Each question in a thread of its
 * own, for on NT 3.1 a wrong one takes the thread with it.  SELPTR OUT.TXT; by the Retro Driver Consortium (initial development:
 * ages2001) */
#include <windows.h>
#include <stdio.h>
static struct { int cls, how, wide; DWORD a, b, r; int done; } q; static FILE *o; static WNDPROC old;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { return CallWindowProcA(old, h, m, w, l); }
static DWORD WINAPI ask(void *x)
{
    static const char *const n[4] = { "EDIT", "COMBOBOX", "MYEDIT", "MYCOMBO" }; HWND h; UINT m = q.cls & 1 ? 0x140 : 0xB0; WPARAM w = q.how & 1 ? (WPARAM)&q.a : 0; LPARAM l = q.how & 2 ? (LPARAM)&q.b : 0; (void)x;
    h = CreateWindowA(n[q.cls], "", WS_POPUP | (q.cls & 1 ? CBS_DROPDOWN : 0), 0, 0, 120, 90, NULL, NULL, GetModuleHandleA(NULL), NULL); SetWindowTextA(h, "0123456789"); if (q.cls & 1) SendMessageA(h, 0x142, 0, MAKELONG(2, 5)); else SendMessageA(h, 0xB1, 2, 5);
    q.r = q.wide ? SendMessageW(h, m, w, l) : SendMessageA(h, m, w, l); DestroyWindow(h); q.done = 1; return 0;
}
int main(int ac, char **av)
{
    static const char *const n[4] = { "EDIT", "COMBOBOX", "class made from EDIT", "class made from COMBOBOX" }; int c, k, w, bad = 0; WNDCLASSA wc; DWORD t;
    o = fopen(ac > 1 ? av[1] : "C:\\SELPTR.TXT", "w"); if (!o) return 99;
    GetClassInfoA(NULL, "EDIT", &wc); old = wc.lpfnWndProc; wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "MYEDIT"; RegisterClassA(&wc);
    GetClassInfoA(NULL, "COMBOBOX", &wc); old = wc.lpfnWndProc; wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "MYCOMBO"; RegisterClassA(&wc);
    for (c = 0; c < 4; c++) for (w = 0; w < 2; w++) for (k = 0; k < 4; k++) {
        HANDLE h; int no;
        if (c == 2) { GetClassInfoA(NULL, "EDIT", &wc); old = wc.lpfnWndProc; } else if (c == 3) { GetClassInfoA(NULL, "COMBOBOX", &wc); old = wc.lpfnWndProc; }
        q.cls = c; q.how = k; q.wide = w; q.a = q.b = 77; q.r = 0; q.done = 0;
        fprintf(o, "%-26s %s wParam %s lParam %s: ", n[c], w ? "W" : "A", k & 1 ? "yes" : "0  ", k & 2 ? "yes" : "0  "); fflush(o);
        h = CreateThread(NULL, 0, ask, NULL, 0, &t); WaitForSingleObject(h, 8000); CloseHandle(h);
        no = !q.done || q.r != MAKELONG(2, 5) || q.a != (k & 1 ? 2u : 77u) || q.b != (k & 2 ? 5u : 77u); bad += no;
        fprintf(o, "%s %lx, %lu %lu%s\n", q.done ? "" : "NO ANSWER", q.r, q.a, q.b, no ? "  WRONG" : ""); fflush(o);
    }
    fprintf(o, "%d wrong\n", bad); fclose(o); ExitProcess(bad); return bad;
}
