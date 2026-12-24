/* LC.EXE by ages2001: owner-drawn list of variable height: sizes and heights the system's list box dies of */
#include <windows.h>
#include <stdio.h>
static FILE *o; static HWND w,b; static int hh;
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM p,LPARAM l){
 if(m==WM_MEASUREITEM){ MEASUREITEMSTRUCT *s=(MEASUREITEMSTRUCT*)l; fprintf(o,"[measure item %u was %u -> %d] ",s->itemID,s->itemHeight,hh); fflush(o); if(hh>=0) s->itemHeight=hh; return 1; }
 return DefWindowProcA(h,m,p,l); }
int main(int c,char**v){ WNDCLASSA k; int a=atoi(v[2]),cx=atoi(v[3]),cy=atoi(v[4]),i; DWORD st=c>5?strtoul(v[5],0,16):0x50010569; hh=a;
 o=fopen(v[1],"a"); memset(&k,0,sizeof k); k.lpfnWndProc=wp; k.hInstance=GetModuleHandleA(0); k.lpszClassName="LBW"; k.hbrBackground=GetStockObject(WHITE_BRUSH); RegisterClassA(&k);
 w=CreateWindowA("LBW","LB",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,300,250,0,0,k.hInstance,0);
 fprintf(o,"height %d window %dx%d style %lx: ",hh,cx,cy,st); fflush(o); b=CreateWindowW(L"ListBox",NULL,st,10,10,cx,cy,w,(HMENU)5,k.hInstance,0); fprintf(o,"made %lx ",(long)b); fflush(o);
 SendMessageW(b,LB_RESETCONTENT,0,0);
 for(i=0;i<3;i++){ long r=(long)SendMessageW(b,LB_ADDSTRING,0,(LPARAM)L"Thank you|http://go"); fprintf(o,"%ld ",r); fflush(o); }
 fprintf(o,"ok\n"); fclose(o); return 0; }
