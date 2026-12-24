#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); HDC s=GetDC(0),d=CreateCompatibleDC(s); BITMAPINFO bi; DWORD *b,out[64*4]; HBITMAP h,m; int i,r; struct{BITMAPINFOHEADER h; RGBQUAD q[2];} mi; BYTE mb[64]; BITMAP bm; DIBSECTION ds;
 memset(&bi,0,sizeof bi); bi.bmiHeader.biSize=40; bi.bmiHeader.biWidth=16; bi.bmiHeader.biHeight=16; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; h=CreateDIBSection(0,&bi,0,(void**)&b,0,0); for(i=0;i<256;i++) b[i]=0x80000000|i; memset(&bm,0,sizeof bm); r=GetObjectA(h,sizeof bm,&bm); fprintf(o,"object %d bits %d planes %d bits %p\n",r,bm.bmBitsPixel,bm.bmPlanes,bm.bmBits); r=GetObjectA(h,sizeof ds,&ds); fprintf(o,"section %d compr %ld sizeimage %ld\n",r,ds.dsBmih.biCompression,ds.dsBmih.biSizeImage);
 for(i=0;i<6;i++){ BITMAPINFO q=bi; HGDIOBJ old=0; memset(out,0xEE,sizeof out); q.bmiHeader.biHeight=i&1?-16:16; q.bmiHeader.biSizeImage=i&2?0:1024; if(i>=4) old=SelectObject(d,h); SetLastError(0); r=GetDIBits(i>=4?d:s,h,0,16,out,&q,0); fprintf(o,"GetDIBits 32 height %ld sizeimage %ld sel %d: %d err %lu first %08lx last %08lx\n",(long)(i&1?-16:16),(long)(i&2?0:1024),i>=4,r,GetLastError(),out[0],out[255]); if(old) SelectObject(d,old); }
 m=CreateBitmap(16,16,1,1,0); for(i=0;i<2;i++){ memset(&mi,0,sizeof mi); mi.h.biSize=40; mi.h.biWidth=16; mi.h.biHeight=i?-16:16; mi.h.biPlanes=1; mi.h.biBitCount=1; r=GetDIBits(s,m,0,16,mb,(BITMAPINFO*)&mi,0); fprintf(o,"mask height %d: %d err %lu\n",i?-16:16,r,GetLastError()); }
 fclose(o); return 0; }
