#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); HDC s=GetDC(0),d=CreateCompatibleDC(s),e=CreateCompatibleDC(s); struct{BITMAPINFOHEADER h; DWORD q[256];} a; BITMAPINFO bi; DWORD*b; HBITMAP h,q; BYTE src[64*4]; int bpp,i,r; static int B[4]={4,8,24,32};
 memset(&bi,0,sizeof bi); bi.bmiHeader.biSize=40; bi.bmiHeader.biWidth=8; bi.bmiHeader.biHeight=-1; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; h=CreateDIBSection(0,&bi,0,(void**)&b,0,0);
 for(bpp=0;bpp<4;bpp++){ memset(&a,0,sizeof a); a.h.biSize=40; a.h.biWidth=8; a.h.biHeight=-1; a.h.biPlanes=1; a.h.biBitCount=(WORD)B[bpp]; for(i=0;i<256;i++) a.q[i]=i*0x112233&0xFFFFFF; for(i=0;i<256;i++) src[i]=(BYTE)(i*37); memset(b,0x55,32);
  r=SetDIBits(s,h,0,1,src,(BITMAPINFO*)&a,0); GdiFlush(); fprintf(o,"SetDIBits from %2d: %d",B[bpp],r); for(i=0;i<8;i++) fprintf(o," %08lx",b[i]); fprintf(o,"\n");
  memset(b,0x55,32); SelectObject(d,h); r=StretchDIBits(d,0,0,8,1,0,0,8,1,src,(BITMAPINFO*)&a,0,SRCCOPY); GdiFlush(); fprintf(o,"Stretch   from %2d: %d",B[bpp],r); for(i=0;i<8;i++) fprintf(o," %08lx",b[i]); fprintf(o,"\n");
  q=CreateDIBitmap(s,&a.h,CBM_INIT,src,(BITMAPINFO*)&a,0); SelectObject(e,q); memset(b,0x55,32); BitBlt(d,0,0,8,1,e,0,0,SRCCOPY); GdiFlush(); fprintf(o,"BitBlt from the display's:"); for(i=0;i<8;i++) fprintf(o," %08lx",b[i]); fprintf(o,"\n"); SelectObject(d,CreateCompatibleBitmap(s,1,1)); }
 { HBRUSH g=CreateSolidBrush(RGB(192,192,192)); RECT x; SetRect(&x,0,0,8,1); memset(b,0x55,32); SelectObject(d,h); FillRect(d,&x,g); GdiFlush(); fprintf(o,"FillRect"); for(i=0;i<8;i++) fprintf(o," %08lx",b[i]); PatBlt(d,0,0,8,1,WHITENESS); GdiFlush(); fprintf(o,"\nwhite %08lx",b[0]); SetPixel(d,0,0,RGB(1,2,3)); GdiFlush(); fprintf(o," pixel %08lx\n",b[0]); }
 fclose(o); return 0; }
