#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); HMODULE m=LoadLibraryExW(L"C:\\Program Files\\Notepad++\\notepad++.exe",0,2); HDC s=GetDC(0),d=CreateCompatibleDC(s); int k,f,x; static int F[5]={0,0x20,0x1000,0x1020,0x2000};
 for(k=2;k<c;k++) for(f=0;f<5;f++){ HBITMAP h=(HBITMAP)LoadImageW(m,(LPCWSTR)atoi(v[k]),IMAGE_BITMAP,16,16,F[f]); BITMAP b; HGDIOBJ old; memset(&b,0,sizeof b); GetObjectA(h,sizeof b,&b); old=SelectObject(d,h); fprintf(o,"%s flags %04x %p %dx%dx%d:",v[k],F[f],h,b.bmWidth,b.bmHeight,b.bmPlanes*b.bmBitsPixel); for(x=0;x<16;x++) fprintf(o," %06lx",GetPixel(d,x,8)); fprintf(o," corner %06lx\n",GetPixel(d,0,0)); SelectObject(d,old); }
 fclose(o); return 0; }
