#include <windows.h>
#include <stdio.h>
int main(void){ FILE *o=fopen("D:\\OEM.TXT","w"); HBITMAP b=LoadBitmapA(NULL,MAKEINTRESOURCEA(32759)); BITMAP m; HDC d=CreateCompatibleDC(0); int x,y; COLORREF seen[16]; int n=0,k;
 GetObjectA(b,sizeof m,&m); fprintf(o,"%ldx%ld planes %d bpp %d\n",m.bmWidth,m.bmHeight,m.bmPlanes,m.bmBitsPixel); SelectObject(d,b);
 for(y=0;y<m.bmHeight;y++){ for(x=0;x<m.bmWidth;x++){ COLORREF c=GetPixel(d,x,y); for(k=0;k<n&&seen[k]!=c;k++); if(k==n&&n<16) seen[n++]=c; fputc("0123456789abcdef"[k&15],o);} fputc('\n',o);} for(k=0;k<n;k++) fprintf(o,"%d=%06lx ",k,seen[k]); fprintf(o,"\ntext %06lx bk %06lx\n",GetTextColor(d),GetBkColor(d)); fclose(o); return 0; }
