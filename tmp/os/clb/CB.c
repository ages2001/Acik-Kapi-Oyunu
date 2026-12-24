#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); HDC s=GetDC(0),d; DIBSECTION ds; int k,r; HBITMAP b=0,g; DWORD px[4]={0x112233,0x445566,0x778899,0xAABBCC}; void*il; HMODULE cc=LoadLibraryA("COMCTL32.DLL"); void*(WINAPI*cr)(int,int,UINT,int,int)=(void*)GetProcAddress(cc,"ImageList_Create"); typedef struct { HBITMAP im,mk; int a,b; RECT r; } INF; BOOL(WINAPI*gi)(void*,int,INF*)=(void*)GetProcAddress(cc,"ImageList_GetImageInfo"); BOOL(WINAPI*sc)(void*,UINT)=(void*)GetProcAddress(cc,"ImageList_SetImageCount"); INF f;
 fprintf(o,"bits %d planes %d\n",GetDeviceCaps(s,BITSPIXEL),GetDeviceCaps(s,PLANES)); g=CreateBitmap(1,1,1,1,0);
 for(k=0;k<5;k++){ if(k==0) b=CreateBitmap(16,16,1,32,NULL); if(k==1) b=CreateBitmap(2,2,1,32,px); if(k==2) b=CreateBitmap(16,16,GetDeviceCaps(s,PLANES),GetDeviceCaps(s,BITSPIXEL),NULL); if(k==3){ il=cr(16,16,0xFF,4,8); sc(il,2); memset(&f,0,sizeof f); r=gi(il,0,&f); fprintf(o,"list %p info %d ",il,r); b=f.im; } if(k==4){ BITMAP q; memset(&q,0,sizeof q); q.bmWidth=q.bmHeight=16; q.bmWidthBytes=64; q.bmPlanes=1; q.bmBitsPixel=32; b=CreateBitmapIndirect(&q); }
  memset(&ds,0,sizeof ds); r=GetObjectA(b,sizeof ds,&ds); fprintf(o,"way %d: %p object %d %dx%dx%dx%d bits %p",k,b,r,ds.dsBm.bmWidth,ds.dsBm.bmHeight,ds.dsBm.bmPlanes,ds.dsBm.bmBitsPixel,ds.dsBm.bmBits); d=CreateCompatibleDC(s); SelectObject(d,b); if(k==1) fprintf(o," %06lx %06lx %06lx",GetPixel(d,0,0),GetPixel(d,1,0),GetPixel(d,0,1)); SetPixel(d,0,0,RGB(255,0,0)); fprintf(o," pixel %06lx\n",GetPixel(d,0,0)); }
 fclose(o); return 0; }
