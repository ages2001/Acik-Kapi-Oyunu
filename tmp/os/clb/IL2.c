#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { HBITMAP im,mk; int a,b; RECT r; } INF;
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); HMODULE m=LoadLibraryExW(L"C:\\Program Files\\Notepad++\\notepad++.exe",0,2),cc=LoadLibraryA("COMCTL32.DLL"); HDC s=GetDC(0),d=CreateCompatibleDC(s); BITMAPINFO bi; DWORD*b; HBITMAP h; int k,x,y,u,n[20]; DWORD col[20];
 void*(WINAPI*cr)(int,int,UINT,int,int)=(void*)GetProcAddress(cc,"ImageList_Create"); int(WINAPI*ri)(void*,int,HICON)=(void*)GetProcAddress(cc,"ImageList_ReplaceIcon"); BOOL(WINAPI*gi)(void*,int,INF*)=(void*)GetProcAddress(cc,"ImageList_GetImageInfo"); BOOL(WINAPI*dr)(void*,int,HDC,int,int,UINT)=(void*)GetProcAddress(cc,"ImageList_Draw");
 memset(&bi,0,sizeof bi); bi.bmiHeader.biSize=40; bi.bmiHeader.biWidth=16; bi.bmiHeader.biHeight=-16; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; h=CreateDIBSection(0,&bi,0,(void**)&b,0,0); SelectObject(d,h);
 for(k=0;k<2;k++){ void*il=cr(16,16,k?0x20:0x21,0,8); HICON i=(HICON)LoadImageW(m,(LPCWSTR)201,IMAGE_ICON,16,16,0); int r=ri(il,-1,i); INF f; DIBSECTION ds; ICONINFO ii; BITMAP bm; memset(&f,0,sizeof f); memset(&ds,0,sizeof ds); gi(il,0,&f);
  x=GetObjectA(f.im,sizeof ds,&ds); fprintf(o,"list %p icon %p added %d image bmp %p info %d: %dx%dx%d bits %p height %ld rect %ld,%ld\n",il,i,r,f.im,x,ds.dsBm.bmWidth,ds.dsBm.bmHeight,ds.dsBm.bmBitsPixel,ds.dsBm.bmBits,ds.dsBmih.biHeight,f.r.left,f.r.top);
  GetIconInfo(i,&ii); memset(&ds,0,sizeof ds); x=GetObjectA(ii.hbmColor,sizeof ds,&ds); fprintf(o,"icon's colour here %d: %dx%dx%d\n",x,ds.dsBm.bmWidth,ds.dsBm.bmHeight,ds.dsBm.bmBitsPixel);
  x=GetObjectA(f.im,sizeof ds,&ds); if(ds.dsBm.bmBits){ DWORD*p=(DWORD*)ds.dsBm.bmBits; int a=0; for(y=0;y<ds.dsBm.bmHeight*ds.dsBm.bmWidth;y++) if(p[y]>>24) a++; fprintf(o,"points with alpha in the list %d; first row of the last 16:",a); for(y=0;y<16;y++) fprintf(o," %08lx",p[(ds.dsBm.bmHeight-8)*ds.dsBm.bmWidth+y]); fprintf(o,"\n"); }
  for(x=0;x<256;x++) b[x]=0xC0C0C0; GdiFlush(); dr(il,0,d,0,0,1); GdiFlush(); for(u=x=0;x<256;x++){ for(y=0;y<u&&col[y]!=(b[x]&0xFFFFFF);y++); if(y==u){ if(u==20) continue; col[u]=b[x]&0xFFFFFF; n[u++]=0; } n[y]++; } fprintf(o,"drawn:"); for(y=0;y<u;y++) fprintf(o," %06lx=%d",col[y],n[y]); fprintf(o,"\n"); }
 fclose(o); return 0; }
