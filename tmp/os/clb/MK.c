#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); HDC s=GetDC(0),d=CreateCompatibleDC(s),e=CreateCompatibleDC(s); int bpp,k,x; static int B[4]={0,8,24,32}; static COLORREF C[3]={RGB(192,192,192),RGB(255,0,255),RGB(198,195,198)};
 HBITMAP m=CreateBitmap(16,1,1,1,0); SelectObject(e,m);
 for(bpp=0;bpp<4;bpp++) for(k=0;k<3;k++){ HBITMAP h; void*p; struct{BITMAPINFOHEADER h; DWORD q[256];} bi; HGDIOBJ old; memset(&bi,0,sizeof bi); bi.h.biSize=40; bi.h.biWidth=16; bi.h.biHeight=1; bi.h.biPlanes=1; bi.h.biBitCount=(WORD)B[bpp]; for(x=0;x<256;x++) bi.q[x]=x*0x010101; bi.q[1]=0xC0C0C0; bi.q[2]=0xFF00FF; bi.q[3]=0xC6C3C6; bi.q[4]=0xFF;
  h=B[bpp]?CreateDIBSection(0,(BITMAPINFO*)&bi,0,&p,0,0):CreateCompatibleBitmap(s,16,1); old=SelectObject(d,h);
  for(x=0;x<16;x++) SetPixel(d,x,0,x<4?C[k]:x<8?RGB(255,255,255):x<12?0:RGB(255,0,0)); GdiFlush();
  fprintf(o,"%2d bits, ground %06lx (is %06lx): mask",B[bpp],C[k],GetPixel(d,0,0)); SetBkColor(d,C[k]); SetBkColor(e,RGB(255,255,255)); SetTextColor(e,0); PatBlt(e,0,0,16,1,BLACKNESS); BitBlt(e,0,0,16,1,d,0,0,SRCCOPY); for(x=0;x<16;x++) fprintf(o,"%c",GetPixel(e,x,0)?'1':'0'); fprintf(o,"\n"); SelectObject(d,old); DeleteObject(h); }
 fclose(o); return 0; }
