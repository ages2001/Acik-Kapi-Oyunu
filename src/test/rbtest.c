/* rbtest.c by the Retro Driver Consortium (initial development: ages2001): a radio button whose parent paints its background in WM_CTLCOLOR... and gives the hollow brush */
#include <windows.h>
#include <stdio.h>
static FILE *o; static HWND w,b[4]; static int cc;
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM p,LPARAM l){
 if(m>=0x132&&m<=0x138){ RECT r; HBRUSH y=CreateSolidBrush(RGB(255,255,0)); cc++; GetClientRect((HWND)l,&r); FillRect((HDC)p,&r,y); DeleteObject(y); SetBkMode((HDC)p,TRANSPARENT); return (LRESULT)GetStockObject(NULL_BRUSH); }
 return DefWindowProcA(h,m,p,l); }
static int px(HWND h){ RECT r; HDC d=GetDC(h); int x,y,n=0; GetClientRect(h,&r); for(y=0;y<r.bottom;y++) for(x=20;x<r.right;x++) if((GetPixel(d,x,y)&0xFFFFFF)==0) n++; ReleaseDC(h,d); return n; }
static void pump(void){ MSG m; while(PeekMessageA(&m,0,0,0,PM_REMOVE)){ TranslateMessage(&m); DispatchMessageA(&m);} }
static void s(HWND h,const char *n){ int c1=cc,a=px(h),k; RECT u; int up=GetUpdateRect(h,&u,0); pump(); UpdateWindow(h); k=px(h); fprintf(o,"  %-22s at once %3d (%d colour messages%s), later %3d (%d)\n",n,a,c1,up?", to be painted":"",k,cc-c1); cc=0; }
int main(int c,char**v){ WNDCLASSA k; static const struct { DWORD st; const char *n; } T[4]={{BS_AUTORADIOBUTTON,"auto radio"},{BS_AUTOCHECKBOX,"auto check"},{BS_AUTORADIOBUTTON|0xC000,"auto radio, notify, flat"},{BS_PUSHBUTTON,"push"}}; int i;
 o=fopen(c>1?v[1]:"RB.TXT","w"); memset(&k,0,sizeof k); k.lpfnWndProc=wp; k.hInstance=GetModuleHandleA(0); k.lpszClassName="RBW"; k.hbrBackground=GetStockObject(WHITE_BRUSH); RegisterClassA(&k);
 w=CreateWindowA("RBW","RB",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,300,250,0,0,k.hInstance,0); SetForegroundWindow(w);
 for(i=0;i<4;i++) b[i]=CreateWindowA("BUTTON","Text of it",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_GROUP|T[i].st,10,10+i*30,200,24,w,(HMENU)(i+1),k.hInstance,0);
 pump(); fprintf(o,"version %lx\n",GetVersion());
 for(i=0;i<4;i++){ HWND h=b[i]; fprintf(o,"%s\n",T[i].n); cc=0; UpdateWindow(h); s(h,"painted"); SetFocus(h); s(h,"focus"); SendMessageA(h,BM_SETSTATE,1,0); s(h,"BM_SETSTATE 1"); SendMessageA(h,BM_SETSTATE,0,0); s(h,"BM_SETSTATE 0"); SendMessageA(h,BM_SETCHECK,1,0); s(h,"BM_SETCHECK 1"); SendMessageA(h,BM_SETCHECK,0,0); s(h,"BM_SETCHECK 0"); SetFocus(w); s(h,"focus lost"); EnableWindow(h,0); s(h,"disabled"); EnableWindow(h,1); s(h,"enabled"); SetWindowTextA(h,"Text of it"); s(h,"text"); SetFocus(h); s(h,"focus"); SendMessageA(h,WM_KEYDOWN,VK_SPACE,1); s(h,"space down"); SendMessageA(h,WM_KEYUP,VK_SPACE,1); s(h,"space up"); SetFocus(w); s(h,"focus lost"); }
 fclose(o); return 0; }
