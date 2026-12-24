#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); HDC s=GetDC(0),d=CreateCompatibleDC(s); HBITMAP h=CreateCompatibleBitmap(s,32,32); struct{BITMAPINFOHEADER h; DWORD c[16];} q; static const DWORD V[16]={0,0x800000,0x8000,0x808000,0x80,0x800080,0x8080,0x808080,0xC0C0C0,0xFF0000,0xFF00,0xFFFF00,0xFF,0xFF00FF,0xFFFF,0xFFFFFF}; BYTE b[16*8]; int i,t,r; DWORD R[4]={SRCCOPY,SRCPAINT,SRCAND,SRCINVERT};
 SelectObject(d,h); memset(&q,0,sizeof q); q.h.biSize=40; q.h.biWidth=16; q.h.biHeight=16; q.h.biPlanes=1; q.h.biBitCount=4; memcpy(q.c,V,64); for(i=0;i<128;i++) b[i]=(BYTE)((i%8)*0x22+((i%8)*2+1)); /* colours 0..15 across */
 for(t=0;t<2;t++) for(r=0;r<4;r++){ HDC w=t?s:d; int k; PatBlt(w,0,0,32,32,WHITENESS); { HBRUSH g=CreateSolidBrush(RGB(192,192,192)); RECT a; SetRect(&a,0,0,32,32); FillRect(w,&a,g); DeleteObject(g);} k=StretchDIBits(w,0,0,16,16,0,0,16,16,b,(BITMAPINFO*)&q,0,R[r]); fprintf(o,"%s rop %08lx: %d :",t?"screen":"memory",R[r],k); for(i=0;i<16;i++) fprintf(o," %06lx",GetPixel(w,i,5)); fprintf(o,"\n"); }
 fclose(o); return 0; }
