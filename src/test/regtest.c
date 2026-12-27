/* regtest.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A window procedure that does not give ebx, esi and edi back.  Windows 2000
 * and later keep them around every window procedure, NT 3.1's USER32 lives on
 * them.  Run it through REXLDR; without it NT 3.1 ends the program. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    static BYTE code[32]; WNDCLASSA c; HWND h; int i = 0, k; BYTE *p = VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE); LRESULT r = 0;
    code[i++] = 0x31; code[i++] = 0xDB; code[i++] = 0x31; code[i++] = 0xF6; code[i++] = 0x31; code[i++] = 0xFF;   /* xor ebx,ebx  xor esi,esi  xor edi,edi */
    code[i++] = 0xB8; *(DWORD *)(code + i) = 0x1234; i += 4; code[i++] = 0xC2; code[i++] = 16; code[i++] = 0;     /* mov eax,1234h  ret 16 */
    memcpy(p, code, sizeof code);
    ZeroMemory(&c, sizeof c); c.lpfnWndProc = DefWindowProcA; c.hInstance = GetModuleHandleA(0); c.lpszClassName = "RexReg"; RegisterClassA(&c);
    h = CreateWindowA("RexReg", "", WS_POPUP, 0, 0, 10, 10, 0, 0, c.hInstance, 0);
    SetWindowLongA(h, GWL_WNDPROC, (LONG)p); printf("procedure %s\n", GetWindowLongA(h, GWL_WNDPROC) == (LONG)p ? "the program's own" : "ANOTHER"); fflush(stdout);
    for (k = 0; k < 3; k++) r = SendMessageA(h, WM_SETCURSOR + k * 200, 0, 0);
    printf("sent, answer %lx\n", (DWORD)r); fflush(stdout);
    ShowWindow(h, SW_SHOWNA); printf("shown\n"); fflush(stdout);          /* (these messages come from the USER server, another way through USER32) */
    SetWindowPos(h, 0, 5, 5, 20, 20, SWP_NOZORDER | SWP_NOACTIVATE); printf("moved\n"); fflush(stdout);
    SetWindowLongA(h, GWL_WNDPROC, (LONG)DefWindowProcA); DestroyWindow(h); printf("done\n");
    return 0;
}
