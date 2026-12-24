#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef BOOL (WINAPI *AB)(HDC,int,int,int,int,HDC,int,int,int,int,DWORD);
static FILE*o; static void row(const char*t,HDC w){ int x; fprintf(o,"%-28s",t); for(x=0;x<16;x++) fprintf(o," %06lx",GetPixel(w,x,0)); fprintf(o,"\n"); fflush(o); }
int main(int c,char**v){ static const DWORD V[16]={0,0x800000,0x8000,0x808000,0x80,0x800080,0x8080,0x808080,0xC0C0C0,0xFF0000,0xFF00,0xFFFF00,0xFF,0xFF00FF,0xFFFF,0xFFFFFF}; HDC s=GetDC(0),d=CreateCompatibleDC(s),e=CreateCompatibleDC(s); BITMAPINFO bi; DWORD*b; HBITMAP h,m,q; int i; HMODULE g=LoadLibraryA("GDI32.DLL"),ms=LoadLibraryA("MSIMG32.DLL"); AB f=(AB)GetProcAddress(g,"GdiAlphaBlend"); HBRUSH br=CreateSolidBrush(RGB(192,192,192)); RECT r;
 o=fopen(v[1],"w"); if(!f&&ms) f=(AB)GetProcAddress(ms,"AlphaBlend"); fprintf(o,"blend %p\n",f); memset(&bi,0,sizeof bi); bi.bmiHeader.biSize=40; bi.bmiHeader.biWidth=16; bi.bmiHeader.biHeight=-16; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; h=CreateDIBSection(0,&bi,0,(void**)&b,0,0); SelectObject(d,h); for(i=0;i<256;i++) b[i]=0xFF000000|V[i&15]; GdiFlush();
 { int t; for(t=0;t<2;t++){ fprintf(o,"-- round %d: %d bits %d planes\n",t,GetDeviceCaps(s,BITSPIXEL),GetDeviceCaps(s,PLANES)); row("section",d); m=CreateCompatibleBitmap(s,16,16); { BITMAP bb; GetObjectA(m,sizeof bb,&bb); fprintf(o,"memory bitmap %d x %d bits\n",bb.bmPlanes,bb.bmBitsPixel); } SelectObject(e,m); SetRect(&r,0,0,16,16); FillRect(e,&r,br);
 if(f){ f(e,0,0,16,16,d,0,0,16,16,0x01FF0000); row("AlphaBlend to memory",e); FillRect(s,&r,br); f(s,0,0,16,16,d,0,0,16,16,0x01FF0000); row("AlphaBlend to screen",s); }
 BitBlt(e,0,0,16,16,d,0,0,SRCCOPY); row("BitBlt to memory",e); BitBlt(s,0,0,16,16,d,0,0,SRCCOPY); row("BitBlt to screen",s);
 q=CreateCompatibleBitmap(s,16,16); i=SetDIBits(s,q,0,16,b,&bi,0); SelectObject(e,q); fprintf(o,"%d ",i); row("SetDIBits",e);
 SetDIBitsToDevice(s,0,0,16,16,0,0,0,16,b,&bi,0); row("SetDIBitsToDevice",s); StretchDIBits(s,0,0,16,16,0,0,16,16,b,&bi,0,SRCCOPY); row("StretchDIBits",s);
 q=CreateDIBitmap(s,&bi.bmiHeader,CBM_INIT,b,&bi,0); SelectObject(e,q); row("CreateDIBitmap",e); } } fclose(o); return 0; }
