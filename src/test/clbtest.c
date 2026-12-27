/* CLB.EXE by the Retro Driver Consortium (initial development: ages2001) (src/test/clbtest.c): window classes whose background is a system colour (index + 1), also the later ones */
#include <windows.h>
#include <stdio.h>
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM p,LPARAM l){ return DefWindowProcW(h,m,p,l); }
int main(int c,char**v){ FILE *o=fopen(c>1?v[1]:"CLB.TXT","w"); int i; fprintf(o,"version %lx\n",GetVersion());
 for(i=1;i<=33;i++){ WNDCLASSW k; WCHAR n[16]; ATOM a; DWORD e; HWND h; HDC d; MSG g; memset(&k,0,sizeof k); k.lpfnWndProc=wp; k.hInstance=GetModuleHandleW(0); wsprintfW(n,L"CLB%d",i); k.lpszClassName=n; k.hbrBackground=(HBRUSH)i;
  SetLastError(0); a=RegisterClassW(&k); e=GetLastError(); fprintf(o,"background %2d (colour %06lx): atom %s error %lu",i,GetSysColor(i-1),a?"yes":"no",a?0:e);
  if(a){ h=CreateWindowW(n,L"",WS_POPUP|WS_VISIBLE,20,20,60,60,0,0,k.hInstance,0); while(PeekMessageW(&g,0,0,0,PM_REMOVE)) DispatchMessageW(&g); UpdateWindow(h); d=GetDC(h); fprintf(o," window %s painted %06lx",h?"yes":"no",(long)GetPixel(d,30,30)); ReleaseDC(h,d); fprintf(o," class says %lx",GetClassLongW(h,GCL_HBRBACKGROUND)); DestroyWindow(h); }
  fprintf(o,"\n"); fflush(o); } fclose(o); return 0; }
