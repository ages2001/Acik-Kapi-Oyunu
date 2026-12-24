#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { HBITMAP im,mk; int a,b; RECT r; } INF;
static FILE*o; static HDC s,d;
static void cnt(const char*t,HDC w,int W,int H){ DWORD col[20]; int n[20],u=0,x,y,i; for(y=0;y<H;y++) for(x=0;x<W;x++){ DWORD p=GetPixel(w,x,y); for(i=0;i<u&&col[i]!=p;i++); if(i==u){ if(u==20) continue; col[u]=p; n[u++]=0; } n[i]++; } fprintf(o,"%s:",t); for(i=0;i<u;i++) fprintf(o," %06lx=%d",col[i],n[i]); fprintf(o,"\n"); fflush(o); }
int main(int c,char**v){ HMODULE m=LoadLibraryExW(L"C:\\Program Files\\Notepad++\\notepad++.exe",0,2),cc=LoadLibraryA("COMCTL32.DLL"); HBITMAP h; HBRUSH g=CreateSolidBrush(RGB(192,192,192)); RECT a; ICONINFO ii; HGDIOBJ old; HICON i; int k; INF f; void*il; HBITMAP b;
 void*(WINAPI*cr)(int,int,UINT,int,int)=(void*)GetProcAddress(cc,"ImageList_Create"); int(WINAPI*am)(void*,HBITMAP,COLORREF)=(void*)GetProcAddress(cc,"ImageList_AddMasked"); BOOL(WINAPI*gi)(void*,int,INF*)=(void*)GetProcAddress(cc,"ImageList_GetImageInfo"); BOOL(WINAPI*dr)(void*,int,HDC,int,int,UINT)=(void*)GetProcAddress(cc,"ImageList_Draw");
 o=fopen(v[1],"w"); s=GetDC(0); d=CreateCompatibleDC(s); h=CreateCompatibleBitmap(s,16,16); SelectObject(d,h); SetRect(&a,0,0,16,16);
 i=(HICON)LoadImageW(m,(LPCWSTR)100,IMAGE_ICON,16,16,0); FillRect(d,&a,g); DrawIconEx(d,0,0,i,16,16,0,0,3); cnt("icon 100 drawn",d,16,16); GetIconInfo(i,&ii); { HDC e=CreateCompatibleDC(s); old=SelectObject(e,ii.hbmMask); cnt(" mask",e,16,16); SelectObject(e,ii.hbmColor); cnt(" colour",e,16,16); SelectObject(e,old); DeleteDC(e); } DrawIconEx(s,0,0,i,16,16,0,g,3); cnt("icon 100 on the screen",s,16,16);
 for(k=0;k<2;k++){ il=cr(16,16,k?0x21:0x05,0,8); b=(HBITMAP)LoadImageW(m,(LPCWSTR)1500,IMAGE_BITMAP,16,16,0x1020); fprintf(o,"list %x: %d\n",k?0x21:5,am(il,b,RGB(192,192,192))); memset(&f,0,sizeof f); gi(il,0,&f); { BITMAP bm; HBITMAP q; HDC e=CreateCompatibleDC(s),e2=CreateCompatibleDC(s); HBITMAP t=CreateBitmap(16,16,1,1,0); GetObjectA(f.im,sizeof bm,&bm); fprintf(o," image %dx%dx%d\n",bm.bmWidth,bm.bmHeight,bm.bmPlanes*bm.bmBitsPixel); (void)q; (void)e2; (void)t; DeleteDC(e); } FillRect(d,&a,g); dr(il,0,d,0,0,1); cnt(" drawn",d,16,16); FillRect(s,&a,g); dr(il,0,s,0,0,1); cnt(" on the screen",s,16,16); dr(il,0,d,0,0,0x10); cnt(" mask alone",d,16,16); }
 fclose(o); return 0; }
