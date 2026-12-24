#include <windows.h>
#include <stdio.h>
static void q(HWND h, const char *w) { RECT r; SendMessageA(h, EM_GETRECT, 0, (LPARAM)&r); printf("%-26s first %ld sel %08lX rect %ld,%ld-%ld,%ld\n", w, SendMessageA(h, 0xCE, 0, 0), SendMessageA(h, EM_GETSEL, 0, 0), r.left, r.top, r.right, r.bottom); }
int main(void)
{
    HWND p = CreateWindowA("STATIC", "", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 300, 300, 100, NULL, NULL, GetModuleHandleA(NULL), NULL), h; int k; MSG m;
    for (k = 0; k < 2; k++) {
        h = CreateWindowA("EDIT", NULL, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, p, NULL, GetModuleHandleA(NULL), NULL); q(h, "made");
        SetWindowTextA(h, "42"); q(h, "text"); SendMessageA(h, EM_SETSEL, 0, -1); q(h, "selected");
        if (k) { SetWindowPos(h, NULL, 0, 0, 0, 22, SWP_NOZORDER | SWP_NOMOVE); q(h, "0 x 22"); }
        SetWindowPos(h, NULL, 0, 0, 26, 22, SWP_NOZORDER | SWP_NOMOVE); q(h, "26 x 22");
        SendMessageA(h, EM_SETSEL, 0, 0); q(h, "sel 0,0"); SendMessageA(h, EM_SETSEL, 0, 2); q(h, "sel 0,2"); SendMessageA(h, EM_SETSEL, 2, 2); q(h, "sel 2,2"); SendMessageA(h, EM_SETSEL, 0, 2); q(h, "sel 0,2");
        while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessage(&m); Sleep(300);
    }
    return 0;
}
