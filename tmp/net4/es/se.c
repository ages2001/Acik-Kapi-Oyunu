/* SD.EXE by ages2001: a small picture drawn higher: from a device bitmap, a DIB section, a static control */
#include <windows.h>
#include <stdio.h>
#include "side.h"
#define STM_SETIMAGE_ 0x172
static FILE *o; static HWND w;
static void row(const char *n,HDC d,int y){ int x; fprintf(o,"%-34s",n); for(x=0;x<14;x++) fprintf(o," %06lx",(long)GetPixel(d,x,y)); fprintf(o,"\n"); fflush(o); }
int main(int c,char**v){ const BITMAPINFO *bi=(const BITMAPINFO*)side; const BYTE *bits=side+40+4*(bi->bmiHeader.biClrUsed?bi->bmiHeader.biClrUsed:256); HDC s,m,t; HBITMAP b,q; void *p; HWND h; MSG g; int i; char x[60];
 o=fopen(v[1],"w"); w=CreateWindowA("STATIC","SD",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,300,260,0,0,GetModuleHandleA(0),0); while(PeekMessageA(&g,0,0,0,PM_REMOVE)) DispatchMessageA(&g);
 s=GetDC(w); fprintf(o,"version %lx, %d bits\n",GetVersion(),GetDeviceCaps(s,BITSPIXEL)*GetDeviceCaps(s,PLANES));
 for(i=0;i<4;i++){ if(i&1) { b=CreateDIBSection(s,bi,DIB_RGB_COLORS,&p,0,0); if(b) memcpy(p,bits,16*20); } else b=CreateDIBitmap(s,&bi->bmiHeader,CBM_INIT,bits,bi,DIB_RGB_COLORS);
  m=CreateCompatibleDC(s); SelectObject(m,b); if(i<2){ row(i?"section itself":"bitmap itself",m,10); SetStretchBltMode(s,COLORONCOLOR); StretchBlt(s,0,0,14,150,m,0,0,14,20,SRCCOPY); wsprintfA(x,"%s stretched on the window",i?"section":"bitmap"); row(x,s,75); StretchBlt(s,0,0,28,150,m,0,0,14,20,SRCCOPY); wsprintfA(x,"%s twice as wide",i?"section":"bitmap"); row(x,s,75);
   t=CreateCompatibleDC(s); q=CreateCompatibleBitmap(s,14,150); SelectObject(t,q); SetStretchBltMode(t,COLORONCOLOR); StretchBlt(t,0,0,14,150,m,0,0,14,20,SRCCOPY); wsprintfA(x,"%s stretched in memory",i?"section":"bitmap"); row(x,t,75); DeleteDC(t); DeleteObject(q); DeleteDC(m); }
  else { DeleteDC(m); h=CreateWindowA("STATIC","",WS_CHILD|WS_VISIBLE|0xE,100+i*30,10,14,150,w,0,GetModuleHandleA(0),0); SendMessageA(h,STM_SETIMAGE_,0,(LPARAM)b); SetWindowPos(h,0,100+i*30,10,14,150,SWP_NOZORDER); InvalidateRect(h,0,1); UpdateWindow(h); { HDC d=GetDC(h); row(i&1?"static, section":"static, bitmap",d,75); ReleaseDC(h,d); } } }
 fclose(o); for(i=0;i<80;i++){ while(PeekMessageA(&g,0,0,0,PM_REMOVE)) DispatchMessageA(&g); Sleep(100); } return 0; }
