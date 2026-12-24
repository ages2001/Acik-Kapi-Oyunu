/* LR.EXE by ages2001: an owner-drawn list with strings in a dialog whose window procedure is replaced */
#include <windows.h>
#include <stdio.h>
static FILE *o; static HWND w,b; static WNDPROC old; static int sub,wide,how,dlg,sent;
static LRESULT CALLBACK sp(HWND h,UINT m,WPARAM p,LPARAM l){
 if(m==WM_MEASUREITEM){ MEASUREITEMSTRUCT *s=(MEASUREITEMSTRUCT*)l; fprintf(o,"[window: item %u data %lx] ",s->itemID,s->itemData); fflush(o); }
 return sub==2?CallWindowProcW(old,h,m,p,l):CallWindowProcA(old,h,m,p,l); }
static BOOL CALLBACK dp(HWND h,UINT m,WPARAM p,LPARAM l){
 if(m==WM_MEASUREITEM){ MEASUREITEMSTRUCT *s=(MEASUREITEMSTRUCT*)l; fprintf(o,"[dialog: item %u data %lx] ",s->itemID,s->itemData); fflush(o); s->itemHeight=30;
  if(how==1) return 0; if(how==2){ char x[400]; fprintf(o,"len %ld ",(long)SendMessageA(b,LB_GETTEXTLEN,s->itemID,0)); fflush(o); fprintf(o,"text %ld ",(long)SendMessageA(b,LB_GETTEXT,s->itemID,(LPARAM)x)); fflush(o); }
  if(how==3){ fprintf(o,"data %lx ",(long)SendMessageA(b,LB_GETITEMDATA,s->itemID,0)); fflush(o); } if(how==4){ HDC dc=GetDC(h); RECT r; r.left=r.top=0; r.right=100; r.bottom=0; DrawTextW(dc,(LPCWSTR)s->itemData,-1,&r,DT_CALCRECT|DT_WORDBREAK); ReleaseDC(h,dc); s->itemHeight=r.bottom; fprintf(o,"height %ld ",r.bottom); }
  if(how==5) SetWindowLongA(h,DWL_MSGRESULT,1); if(how==6) s->itemHeight=0;
  return 1; } return m==WM_INITDIALOG; }
static HHOOK hk; static int hc,v7; static LRESULT CALLBACK hp(int c,WPARAM p,LPARAM l){ hc++; if((((CWPSTRUCT*)l)->message&0xffff)==0x2c){ fprintf(o,"[hook %lx data %lx] ",(long)((CWPSTRUCT*)l)->message,((MEASUREITEMSTRUCT*)((CWPSTRUCT*)l)->lParam)->itemData); fflush(o); } return v7==0?0:v7==1?CallNextHookEx(0,c,p,l):CallNextHookEx(hk,c,p,l); }
int main(int c,char**v){ static DWORD t[64]; DLGTEMPLATE *d=(DLGTEMPLATE*)t; int i; o=fopen(v[1],"a"); sub=atoi(v[2]); wide=atoi(v[3]); how=atoi(v[4]);
 d->style=WS_POPUP|WS_VISIBLE|WS_CAPTION; d->cx=150; d->cy=100; d->x=20; d->y=20;
 fprintf(o,"replaced %c dialog %c way %d hook %s: ",sub==0?'-':sub==2?'W':'A',wide?'W':'A',how,v[5]); fflush(o);
 w=wide?CreateDialogIndirectParamW(GetModuleHandleA(0),d,0,(DLGPROC)dp,0):CreateDialogIndirectParamA(GetModuleHandleA(0),d,0,(DLGPROC)dp,0);
 if(atoi(v[5])) hk=(v[6][0]==87?SetWindowsHookExW:SetWindowsHookExA)(atoi(v[5]),(HOOKPROC)hp,0,GetCurrentThreadId());
 v7=atoi(v[7]); fprintf(o,"(next %d, hook %lx) ",v7,(long)hk); fflush(o);
 if(sub) old=(WNDPROC)(sub==1?SetWindowLongA(w,GWL_WNDPROC,(LONG)sp):SetWindowLongW(w,GWL_WNDPROC,(LONG)sp));
 b=CreateWindowW(L"ListBox",NULL,0x50010569,10,10,200,100,w,(HMENU)5,GetModuleHandleA(0),0);
 for(i=0;i<2;i++){ long r=(long)SendMessageW(b,LB_ADDSTRING,0,(LPARAM)L"Thank you|http://go"); fprintf(o,"%ld ",r); fflush(o); }
 { MSG m; UpdateWindow(w); while(PeekMessageA(&m,0,0,0,PM_REMOVE)) DispatchMessageA(&m); } fprintf(o,"(hook called %d) ok\n",hc); fclose(o); return 0; }
