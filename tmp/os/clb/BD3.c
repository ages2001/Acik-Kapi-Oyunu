#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { HBITMAP im,mk; int a,b; RECT r; } INF;
static FILE*o; static HDC s;
static void raw(const char*t,HBITMAP h){ DIBSECTION ds; int x,r; memset(&ds,0,sizeof ds); r=GetObjectA(h,sizeof ds,&ds); fprintf(o,"%s: object %d, %dx%dx%d:",t,r,ds.dsBm.bmWidth,ds.dsBm.bmHeight,ds.dsBm.bmPlanes*ds.dsBm.bmBitsPixel); if(ds.dsBm.bmBits&&ds.dsBm.bmBitsPixel==32) for(x=0;x<16;x++) fprintf(o," %08lx",((DWORD*)ds.dsBm.bmBits)[(ds.dsBmih.biHeight>0?ds.dsBm.bmHeight-1-6:6)*ds.dsBm.bmWidth+x]); else { HDC e=CreateCompatibleDC(s); HGDIOBJ q=SelectObject(e,h); for(x=0;x<16;x++) fprintf(o," %06lx",GetPixel(e,x,6)); SelectObject(e,q); DeleteDC(e); } fprintf(o,"\n"); fflush(o); }
int main(int c,char**v){ HMODULE m=LoadLibraryExW(L"C:\\Program Files\\Notepad++\\notepad++.exe",0,2),cc=LoadLibraryA("COMCTL32.DLL"); INF f; void*il; HBITMAP b; int k,x; HDC d; HBRUSH g=CreateSolidBrush(RGB(192,192,192)); RECT a; static int F[3]={0x1020,0x1020,0x1020};
 void*(WINAPI*cr)(int,int,UINT,int,int)=(void*)GetProcAddress(cc,"ImageList_Create"); int(WINAPI*am)(void*,HBITMAP,COLORREF)=(void*)GetProcAddress(cc,"ImageList_AddMasked"); int(WINAPI*ad)(void*,HBITMAP,HBITMAP)=(void*)GetProcAddress(cc,"ImageList_Add"); BOOL(WINAPI*gi)(void*,int,INF*)=(void*)GetProcAddress(cc,"ImageList_GetImageInfo"); BOOL(WINAPI*dr)(void*,int,HDC,int,int,UINT)=(void*)GetProcAddress(cc,"ImageList_Draw");
 o=fopen(v[1],"w"); s=GetDC(0); SetRect(&a,0,0,16,16);
 for(k=0;k<3;k++){ static UINT L[3]={0xFF,0x09,0x05}; if(k<3) b=(HBITMAP)LoadImageW(m,(LPCWSTR)1500,IMAGE_BITMAP,16,16,F[k]); else b=(HBITMAP)LoadImageW((HINSTANCE)cc,(LPCWSTR)124,IMAGE_BITMAP,0,0,0x2000); if(!b){ fprintf(o,"%d none\n",k); continue; } raw("loaded",b); il=cr(16,16,L[k],0,8); x=k<3?am(il,b,RGB(192,192,192)):ad(il,b,0); fprintf(o," added %d\n",x); raw(" after adding",b); memset(&f,0,sizeof f); gi(il,k<2?0:0,&f); raw(" list image",f.im); raw(" list mask",f.mk); FillRect(s,&a,g); dr(il,0,s,0,0,1); fprintf(o," drawn:"); for(x=0;x<16;x++) fprintf(o," %06lx",GetPixel(s,x,6)); fprintf(o,"\n"); }
 fclose(o); return 0; }
