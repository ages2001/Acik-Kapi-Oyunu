/* LB.EXE by ages2001: owner-drawn list of variable height with strings: which lines does it take? */
#include <windows.h>
#include <stdio.h>
static FILE *o; static HWND w,b; static int meas;
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM p,LPARAM l){
 if(m==WM_MEASUREITEM){ MEASUREITEMSTRUCT *s=(MEASUREITEMSTRUCT*)l; meas++; s->itemHeight=meas>1000?300:40; return 1; }
 return DefWindowProcA(h,m,p,l); }
int main(int c,char**v){ WNDCLASSA k; static const int L[]={10,100,120,127,128,200,255,256,300,500,511,512,600,1000,2000,5000,20000}; int i,j; static WCHAR s[30000]; static const DWORD S[]={0x50010101,0x50010151,0x50010161,0x50010569}; 
 o=fopen(v[1],"w"); memset(&k,0,sizeof k); k.lpfnWndProc=wp; k.hInstance=GetModuleHandleA(0); k.lpszClassName="LBW"; k.hbrBackground=GetStockObject(WHITE_BRUSH); RegisterClassA(&k);
 w=CreateWindowA("LBW","LB",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,300,250,0,0,k.hInstance,0);
 for(j=0;j<4;j++){ b=CreateWindowW(L"ListBox",NULL,S[j],10,10,200,150,w,(HMENU)5,k.hInstance,0); fprintf(o,"style %lx window %lx\n",S[j],(long)b); fflush(o);
  for(i=0;i<17;i++){ int q; long r; for(q=0;q<L[i];q++) s[q]=(WCHAR)('a'+q%26); s[L[i]]=0; fprintf(o," %d: ",L[i]); fflush(o); meas=0; r=(long)SendMessageW(b,LB_ADDSTRING,0,(LPARAM)s); fprintf(o,"%ld (%d measured) len %ld\n",r,meas,(long)SendMessageW(b,LB_GETTEXTLEN,r,0)); fflush(o); }
  DestroyWindow(b); }
 fclose(o); return 0; }
