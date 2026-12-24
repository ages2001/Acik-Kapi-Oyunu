#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); HMODULE m=LoadLibraryExW(L"C:\\Program Files\\Notepad++\\notepad++.exe",0,2),cc=LoadLibraryA("COMCTL32.DLL"); int id,k; char nm[200]; HDC s=GetDC(0),d=CreateCompatibleDC(s); BITMAPINFO bi; DWORD*b; HBITMAP h;
 fprintf(o,"module %p err %lu bits %d planes %d\n",m,GetLastError(),GetDeviceCaps(s,BITSPIXEL),GetDeviceCaps(s,PLANES)); GetModuleFileNameA(cc,nm,200); fprintf(o,"comctl %s\n",nm);
 memset(&bi,0,sizeof bi); bi.bmiHeader.biSize=40; bi.bmiHeader.biWidth=16; bi.bmiHeader.biHeight=-16; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; h=CreateDIBSection(0,&bi,0,(void**)&b,0,0); SelectObject(d,h);
 for(id=201;id<204;id++) for(k=0;k<3;k++){ HICON i=0; ICONINFO ii; BITMAP bm; DWORD col[20]; int n[20],u=0,x,y; HRESULT r=0;
  if(k==0) i=(HICON)LoadImageW(m,(LPCWSTR)id,IMAGE_ICON,16,16,0); if(k==1) i=(HICON)LoadImageA(m,(LPCSTR)id,IMAGE_ICON,16,16,0); if(k==2){ HRESULT (WINAPI*f)(HINSTANCE,LPCWSTR,int,int,HICON*)=(void*)GetProcAddress(cc,(LPCSTR)381); r=f?f(m,(LPCWSTR)id,16,16,&i):-1; }
  memset(&bm,0,sizeof bm); if(i&&GetIconInfo(i,&ii)) GetObjectA(ii.hbmColor,sizeof bm,&bm); for(x=0;x<256;x++) b[x]=0x123456; GdiFlush(); if(i) DrawIconEx(d,0,0,i,16,16,0,0,3); GdiFlush();
  for(x=0;x<256;x++){ for(y=0;y<u&&col[y]!=(b[x]&0xFFFFFF);y++); if(y==u){ if(u==20) continue; col[u]=b[x]&0xFFFFFF; n[u++]=0; } n[y]++; }
  fprintf(o,"icon %d way %d: %p hr %lx colour bmp %dx%dx%d :",id,k,i,r,bm.bmWidth,bm.bmHeight,bm.bmBitsPixel*bm.bmPlanes); for(y=0;y<u;y++) fprintf(o," %06lx=%d",col[y],n[y]); fprintf(o,"\n"); fflush(o); }
 fclose(o); return 0; }
