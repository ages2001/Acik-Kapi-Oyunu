/* SB.EXE by the Retro Driver Consortium (initial development: ages2001) (src/test/sbtest.c): SS_BITMAP: how the picture lies in a static control that is not as large as it */
#include <windows.h>
#include <stdio.h>
#ifndef STM_SETIMAGE
#define STM_SETIMAGE 0x172
#endif
static FILE *o; static HWND w;
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM p,LPARAM l){ if(m>=0x132&&m<=0x138){ static HBRUSH y; if(!y) y=CreateSolidBrush(RGB(255,255,0)); return (LRESULT)y; } return DefWindowProcA(h,m,p,l); }
static void row(HWND h,int x,int y){ HDC d=GetDC(h); fprintf(o,"%06lx ",(long)GetPixel(d,x,y)); ReleaseDC(h,d); }
static void one(DWORD st,int bw,int bh,int order){ HWND h; HDC s=GetDC(0),m=CreateCompatibleDC(s); HBITMAP b=CreateCompatibleBitmap(s,bw,bh); HGDIOBJ q=SelectObject(m,b); RECT r; HBRUSH e; int i; MSG g; static const COLORREF C[4]={255,0xff00,0xff0000,0xff00ff};
 for(i=0;i<4;i++){ r.left=bw*i/4; r.right=bw*(i+1)/4; r.top=0; r.bottom=bh; e=CreateSolidBrush(C[i]); FillRect(m,&r,e); DeleteObject(e); } SelectObject(m,q); DeleteDC(m); ReleaseDC(0,s);
 h=CreateWindowA("STATIC","",WS_CHILD|WS_VISIBLE|0xE|st,10,10,40,60,w,0,GetModuleHandleA(0),0);
 SendMessageA(h,STM_SETIMAGE,0,(LPARAM)b); GetClientRect(h,&r); fprintf(o,"style %3lx picture %dx%d: size after it %ldx%ld; ",st,bw,bh,r.right,r.bottom);
 if(order){ SetWindowPos(h,0,10,10,40,60,SWP_NOZORDER); GetClientRect(h,&r); fprintf(o,"moved to %ldx%ld; ",r.right,r.bottom); if(order==2){ SendMessageA(h,STM_SETIMAGE,0,(LPARAM)b); GetClientRect(h,&r); fprintf(o,"again %ldx%ld; ",r.right,r.bottom); } }
 while(PeekMessageA(&g,0,0,0,PM_REMOVE)) DispatchMessageA(&g); UpdateWindow(h);
 fprintf(o,"points: "); row(h,1,0); row(h,9,0); row(h,15,0); row(h,35,0); fprintf(o,"| row 30 "); row(h,1,30); row(h,9,30); row(h,15,30); row(h,35,30); fprintf(o,"\n"); fflush(o); DestroyWindow(h); DeleteObject(b); }
int main(int c,char**v){ WNDCLASSA k; int i,j; static const DWORD S[4]={0,0x40,0x200,0x800}; o=fopen(c>1?v[1]:"SB.TXT","w"); memset(&k,0,sizeof k); k.lpfnWndProc=wp; k.hInstance=GetModuleHandleA(0); k.lpszClassName="SBW"; k.hbrBackground=GetStockObject(WHITE_BRUSH); RegisterClassA(&k);
 w=CreateWindowA("SBW","SB",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,300,200,0,0,k.hInstance,0); SetForegroundWindow(w); fprintf(o,"version %lx\n",GetVersion());
 for(i=0;i<4;i++) for(j=0;j<3;j++){ one(S[i],16,1,j); one(S[i],16,80,j); } fclose(o); return 0; }
