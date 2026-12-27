/* sftest.c by the Retro Driver Consortium (initial development: ages2001): static controls of the picture kinds without a picture: what is painted with the parent's brush? */
#include <windows.h>
#include <stdio.h>
static FILE *o; static HWND w; static HBRUSH y,pt; static int ask,use;
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM p,LPARAM l){ if(m>=0x132&&m<=0x138){ ask++; return (LRESULT)(use?pt:y); } return DefWindowProcA(h,m,p,l); }
static void one(DWORD st,int u){ HWND h; MSG g; HDC d; int i; static const int P[6][2]={{0,0},{1,1},{3,9},{13,19},{5,30},{13,58}}; use=u; ask=0; h=CreateWindowA("STATIC","",WS_CHILD|WS_VISIBLE|st,10,10,40,60,w,0,GetModuleHandleA(0),0);
 while(PeekMessageA(&g,0,0,0,PM_REMOVE)) DispatchMessageA(&g); if(h){ UpdateWindow(h); d=GetDC(h); fprintf(o,"style %3lx %s: asked %d; ",st,u?"pattern":"plain  ",ask); for(i=0;i<6;i++) fprintf(o,"%06lx ",(long)GetPixel(d,P[i][0],P[i][1])); ReleaseDC(h,d); fprintf(o,"\n"); DestroyWindow(h);} else fprintf(o,"style %lx: no window\n",st); fflush(o); }
int main(int c,char**v){ WNDCLASSA k; int i,x,yy; HDC s,m; HBITMAP b; static const DWORD S[]={0,3,5,0xd,0xe,0xf,0x20e,0x4e}; { HMODULE q=LoadLibraryA("COMCTL32.DLL"); FARPROC f=q?GetProcAddress(q,"InitCommonControls"):0; if(f) f(); } o=fopen(c>1?v[1]:"SF.TXT","w"); memset(&k,0,sizeof k); k.lpfnWndProc=wp; k.hInstance=GetModuleHandleA(0); k.lpszClassName="SFW"; k.hbrBackground=GetStockObject(WHITE_BRUSH); RegisterClassA(&k); y=CreateSolidBrush(RGB(255,255,0));
 w=CreateWindowA("SFW","SF",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,300,200,0,0,k.hInstance,0); s=GetDC(0); m=CreateCompatibleDC(s); b=CreateCompatibleBitmap(s,14,20); SelectObject(m,b); for(x=0;x<14;x++) for(yy=0;yy<20;yy++) SetPixel(m,x,yy,RGB(x*18,yy*12,128)); DeleteDC(m); ReleaseDC(0,s); pt=CreatePatternBrush(b); fprintf(o,"version %lx\n",GetVersion());
 for(i=0;i<8;i++){ one(S[i],0); one(S[i],1);} fclose(o); return 0; }
