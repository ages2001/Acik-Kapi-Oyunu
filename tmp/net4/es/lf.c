/* LF.EXE by ages2001: a list made with A or W, asked with A or W, its procedure replaced with A or W */
#include <windows.h>
#include <stdio.h>
static FILE *o; static HWND w,b; static WNDPROC old; static int mk,sb,sd,n; static WCHAR sw[20000]; static char sa[20000];
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM p,LPARAM l){ if(m==WM_MEASUREITEM){ ((MEASUREITEMSTRUCT*)l)->itemHeight=20; return 1; } return DefWindowProcW(h,m,p,l); }
static LRESULT CALLBACK sp(HWND h,UINT m,WPARAM p,LPARAM l){ return sb==1?CallWindowProcA(old,h,m,p,l):CallWindowProcW(old,h,m,p,l); }
int main(int c,char**v){ WNDCLASSW k; int i; DWORD st=strtoul(v[2],0,16); mk=atoi(v[3]); sb=atoi(v[4]); sd=atoi(v[5]); n=atoi(v[6]); for(i=0;i<n;i++) sw[i]=sa[i]=(char)(97+i%26);
 o=fopen(v[1],"a"); memset(&k,0,sizeof k); k.lpfnWndProc=wp; k.hInstance=GetModuleHandleA(0); k.lpszClassName=L"LBW"; k.hbrBackground=GetStockObject(WHITE_BRUSH); RegisterClassW(&k);
 w=CreateWindowW(L"LBW",L"LB",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,300,250,0,0,k.hInstance,0);
 fprintf(o,"style %lx made %c subclass %c sent %c length %d: ",st,mk?'W':'A',sb==0?'-':sb==1?'A':'W',sd?'W':'A',n); fflush(o);
 b=mk?CreateWindowW(L"ListBox",NULL,st,10,10,200,100,w,(HMENU)5,k.hInstance,0):CreateWindowA("ListBox",NULL,st,10,10,200,100,w,(HMENU)5,k.hInstance,0);
 if(sb) old=(WNDPROC)(sb==1?SetWindowLongA(b,GWL_WNDPROC,(LONG)sp):SetWindowLongW(b,GWL_WNDPROC,(LONG)sp));
 for(i=0;i<3;i++){ long r=sd?(long)SendMessageW(b,LB_ADDSTRING,0,(LPARAM)sw):(long)SendMessageA(b,LB_ADDSTRING,0,(LPARAM)sa); fprintf(o,"%ld ",r); fflush(o); }
 fprintf(o,"ok\n"); fclose(o); return 0; }
