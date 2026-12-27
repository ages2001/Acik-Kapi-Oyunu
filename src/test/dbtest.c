/* DBT.EXE by the Retro Driver Consortium (initial development: ages2001) (src/test/dbtest.c): a tab control painted through a buffer the way Notepad++ does it (WM_PRINT into a memory DC) */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#ifndef WM_PRINT
#define WM_PRINT 0x317
#endif
#ifndef PRF_CLIENT
#define PRF_CLIENT 4
#define PRF_ERASEBKGND 8
#endif
static FILE *o; static WNDPROC old; static HDC md; static HBITMAP bb,db; static SIZE sz; static int n;
static LRESULT CALLBACK sub(HWND h,UINT m,WPARAM p,LPARAM l){
 if(m==WM_PAINT){ PAINTSTRUCT ps; HDC d=BeginPaint(h,&ps); RECT r; int s; GetClientRect(h,&r); n++;
  fprintf(o,"paint %d: rcPaint %ld,%ld-%ld,%ld client %ldx%ld;",n,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right,ps.rcPaint.bottom,r.right,r.bottom);
  if(ps.rcPaint.right<=ps.rcPaint.left||ps.rcPaint.bottom<=ps.rcPaint.top){ fprintf(o," nothing\n"); EndPaint(h,&ps); return 0; }
  if(!md) md=CreateCompatibleDC(d); if(!bb||sz.cx!=r.right||sz.cy!=r.bottom){ sz.cx=r.right; sz.cy=r.bottom; if(bb){ SelectObject(md,db); DeleteObject(bb); } bb=CreateCompatibleBitmap(d,sz.cx,sz.cy); if(bb) db=(HBITMAP)SelectObject(md,bb); fprintf(o," new buffer %p old %p;",(void*)bb,(void*)db); }
  s=SaveDC(md); IntersectClipRect(md,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right,ps.rcPaint.bottom);
  CallWindowProcA(old,h,WM_PRINT,(WPARAM)md,PRF_ERASEBKGND|PRF_CLIENT);
  fprintf(o," buffer after WM_PRINT %06lx",(long)GetPixel(md,sz.cx-20,8)); RestoreDC(md,s); fprintf(o," after RestoreDC %06lx",(long)GetPixel(md,sz.cx-20,8));
  BitBlt(d,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right-ps.rcPaint.left,ps.rcPaint.bottom-ps.rcPaint.top,md,ps.rcPaint.left,ps.rcPaint.top,SRCCOPY); EndPaint(h,&ps);
  d=GetDC(h); fprintf(o," screen %06lx\n",(long)GetPixel(d,sz.cx-20,8)); ReleaseDC(h,d); fflush(o); return 0; }
 if(m==WM_ERASEBKGND){ LRESULT r; if((HDC)p!=md) return FALSE; r=CallWindowProcA(old,h,m,p,l); fprintf(o," [erase: %ld, buffer %06lx]",(long)r,(long)GetPixel(md,sz.cx-20,8)); return r; }
 return CallWindowProcA(old,h,m,p,l); }
static void pump(void){ MSG g; DWORD t=GetTickCount(); while(GetTickCount()-t<400) if(PeekMessageA(&g,0,0,0,PM_REMOVE)) DispatchMessageA(&g); }
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM p,LPARAM l){ return DefWindowProcA(h,m,p,l); }
int main(int c,char**v){ WNDCLASSA k; HWND w,t; TC_ITEMA i; int q; o=fopen(c>1?v[1]:"DBT.TXT","w"); InitCommonControls();
 memset(&k,0,sizeof k); k.lpfnWndProc=wp; k.hInstance=GetModuleHandleA(0); k.lpszClassName="DBW"; k.hbrBackground=GetStockObject(WHITE_BRUSH); RegisterClassA(&k);
 w=CreateWindowA("DBW","DBT",WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_CLIPCHILDREN,20,20,500,200,0,0,k.hInstance,0); fprintf(o,"version %lx, button face %06lx\n",GetVersion(),GetSysColor(COLOR_BTNFACE));
 t=CreateWindowA("SysTabControl32","",WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|TCS_FOCUSNEVER|TCS_TABS|(c>2?TCS_OWNERDRAWFIXED:0),0,0,480,30,w,0,k.hInstance,0); old=(WNDPROC)SetWindowLongA(t,GWL_WNDPROC,(LONG)sub);
 for(q=0;q<3;q++){ memset(&i,0,sizeof i); i.mask=TCIF_TEXT; i.pszText="tab"; SendMessageA(t,TCM_INSERTITEMA,q,(LPARAM)&i); pump(); }
 SendMessageA(t,TCM_SETCURSEL,1,0); pump(); SetWindowPos(t,0,0,0,440,30,SWP_NOZORDER); pump(); InvalidateRect(t,NULL,TRUE); pump(); fclose(o); return 0; }
