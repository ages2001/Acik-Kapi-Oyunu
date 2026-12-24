#include <windows.h>
#include <stdio.h>
static void one(HWND h, int d) { char c[40], t[40]; RECT r, u, k, cl; HDC dc; int b; c[0]=t[0]=0; GetClassNameA(h,c,40); GetWindowTextA(h,t,30); GetWindowRect(h,&r); GetClientRect(h,&cl); SetRect(&u,0,0,0,0); GetUpdateRect(h,&u,FALSE);
  dc = GetDC(h); SetRect(&k,-9,-9,-9,-9); b = GetClipBox(dc,&k); ReleaseDC(h,dc);
  printf("%*s%lx [%s] \"%s\" st %08lx at %ld,%ld-%ld,%ld client %ldx%ld upd %ld,%ld-%ld,%ld clip(%d) %ld,%ld-%ld,%ld\n", d*2,"",(long)h,c,t,GetWindowLongA(h,GWL_STYLE),r.left,r.top,r.right,r.bottom,cl.right,cl.bottom,u.left,u.top,u.right,u.bottom,b,k.left,k.top,k.right,k.bottom); }
static void tree(HWND h, int d) { HWND c; if (d>4) return; one(h,d); for (c=GetWindow(h,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)) tree(c,d+1); }
int main(int n, char **a) { HWND h = FindWindowA(a[1],NULL); if (!h) { printf("no window %s\n", a[1]); return 1; } tree(h,0);
  if (n>2) { RedrawWindow(h,NULL,NULL,0x485); Sleep(3000); printf("---- after RedrawWindow 485\n"); tree(h,0); } return 0; }
