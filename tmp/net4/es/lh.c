/* LH.EXE by ages2001: an owner-drawn list with strings in a dialog whose window procedure is replaced */
#include <windows.h>
#include <stdio.h>
static FILE *o; static HWND w,b; static WNDPROC old; static int sub,wide,how,dlg,sent;
static LRESULT CALLBACK sp(HWND h,UINT m,WPARAM p,LPARAM l){
 if(m==WM_MEASUREITEM){ MEASUREITEMSTRUCT *s=(MEASUREITEMSTRUCT*)l; fprintf(o,"[window: item %u data %lx] ",s->itemID,s->itemData); fflush(o); }
 return sub==2?CallWindowProcW(old,h,m,p,l):CallWindowProcA(old,h,m,p,l); }
static BOOL CALLBACK dp(HWND h,UINT m,WPARAM p,LPARAM l){
 if(m==WM_MEASUREITEM){ MEASUREITEMSTRUCT *s=(MEASUREITEMSTRUCT*)l; fprintf(o,"[dialog: item %u data %lx] ",s->itemID,s->itemData); fflush(o); s->itemHeight=30; return 1; } return m==WM_INITDIALOG; }
int main(int c,char**v){ static DWORD t[64]; DLGTEMPLATE *d=(DLGTEMPLATE*)t; int i; o=fopen(v[1],"a"); sub=atoi(v[2]); wide=atoi(v[3]);
 d->style=WS_POPUP|WS_VISIBLE|WS_CAPTION; d->cx=150; d->cy=100; d->x=20; d->y=20;
 fprintf(o,"replaced %c dialog %c: ",sub==0?'-':sub==2?'W':'A',wide?'W':'A'); fflush(o);
 w=wide?CreateDialogIndirectParamW(GetModuleHandleA(0),d,0,(DLGPROC)dp,0):CreateDialogIndirectParamA(GetModuleHandleA(0),d,0,(DLGPROC)dp,0);
 if(sub) old=(WNDPROC)(sub==1?SetWindowLongA(w,GWL_WNDPROC,(LONG)sp):SetWindowLongW(w,GWL_WNDPROC,(LONG)sp));
 b=CreateWindowW(L"ListBox",NULL,0x50010569,10,10,200,100,w,(HMENU)5,GetModuleHandleA(0),0);
 for(i=0;i<2;i++){ long r=(long)SendMessageW(b,LB_ADDSTRING,0,(LPARAM)L"Thank you|http://go"); fprintf(o,"%ld ",r); fflush(o); }
 fprintf(o,"ok\n"); fclose(o); return 0; }
