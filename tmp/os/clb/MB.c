#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); HDC s=GetDC(0),d=CreateCompatibleDC(s),e=CreateCompatibleDC(s); static BYTE m[32]={0xF0,0,0xCC,0,0xAA,0,0xFF,0}; HBITMAP a=CreateBitmap(16,4,1,1,m),b=CreateBitmap(16,4,1,1,0),im; struct{BITMAPINFOHEADER h; DWORD q[2]; DWORD x[256];} n; BITMAPINFO bi; void*p; BYTE bits[64]; int i,r,t;
 memset(&bi,0,sizeof bi); bi.bmiHeader.biSize=40; bi.bmiHeader.biWidth=16; bi.bmiHeader.biHeight=4; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; im=CreateDIBSection(0,&bi,0,&p,0,0); SelectObject(d,im);
 for(t=0;t<4;t++){ memset(&n,0x11,sizeof n); memset(&n.h,0,40); n.h.biSize=40; n.h.biWidth=16; n.h.biHeight=t&1?4:-4; n.h.biPlanes=1; n.h.biBitCount=1; n.h.biSizeImage=t&2?0:16; memset(bits,0,64); r=GetDIBits(d,a,0,4,bits,(BITMAPINFO*)&n,0); fprintf(o,"GetDIBits %d table %08lx %08lx used %ld bits %02x %02x %02x %02x\n",r,n.q[0],n.q[1],n.h.biClrUsed,bits[0],bits[4],bits[8],bits[12]);
  SelectObject(e,b); PatBlt(e,0,0,16,4,BLACKNESS); r=StretchDIBits(e,0,0,16,4,0,0,16,4,bits,(BITMAPINFO*)&n,0,SRCCOPY); fprintf(o," StretchDIBits %d:",r); for(i=0;i<16;i++) fprintf(o,"%c",GetPixel(e,i,0)?'1':'0'); fprintf(o," "); for(i=0;i<16;i++) fprintf(o,"%c",GetPixel(e,i,1)?'1':'0'); fprintf(o,"\n"); }
 fclose(o); return 0; }
