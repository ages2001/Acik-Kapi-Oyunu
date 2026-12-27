/* MBT.EXE by the Retro Driver Consortium (initial development: ages2001) (src/test/mbtest.c): drawing steps of an owner-drawn tab in a memory DC with a screen bitmap: which step touches pixels far from it */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#ifndef ILD_SELECTED
#define ILD_SELECTED 4
#endif
typedef COLORREF (WINAPI *PC)(HDC,COLORREF);
static FILE *o; static HDC m; static int bad;
static void see(const char *s){ long a=(long)GetPixel(m,600,8),b=(long)GetPixel(m,300,20),c=(long)GetPixel(m,20,3); if(a!=0xc0c0c0||b!=0xc0c0c0) bad++; fprintf(o,"%-28s far %06lx %06lx  near %06lx%s\n",s,a,b,c,a!=0xc0c0c0||b!=0xc0c0c0?"   <--":""); fflush(o); }
int main(int c,char**v){ HDC s=GetDC(0); HBITMAP b,q; RECT r,all; HMODULE g=GetModuleHandleA("GDI32.DLL"); PC bc=(PC)GetProcAddress(g,"SetDCBrushColor"),pc=(PC)GetProcAddress(g,"SetDCPenColor"); HIMAGELIST il; int k,i,sv,sw; HFONT f; HBRUSH e; HICON ic=LoadIcon(NULL,IDI_ASTERISK);
 o=fopen(c>1?v[1]:"MBT.TXT","w"); InitCommonControls(); fprintf(o,"version %lx, SetDCBrushColor %d\n",GetVersion(),bc!=NULL); f=CreateFontA(-11,0,0,0,400,0,0,0,0,0,0,0,0,"Segoe UI");
 for(k=0;k<4;k++){ static const UINT F[4]={ILC_COLOR32|ILC_MASK,ILC_COLOR24|ILC_MASK,ILC_COLOR4|ILC_MASK,ILC_COLOR32}; il=ImageList_Create(16,16,F[k],2,2); ImageList_AddIcon(il,ic); fprintf(o,"image list %02x\n",F[k]);
  m=CreateCompatibleDC(s); b=CreateCompatibleBitmap(s,640,378); q=(HBITMAP)SelectObject(m,b); see("new"); bad=0; sv=SaveDC(m); IntersectClipRect(m,0,0,640,378); sw=SaveDC(m);
  SetRect(&all,0,0,640,378); FillRect(m,&all,(HBRUSH)(COLOR_BTNFACE+1)); see("FillRect class brush"); SetRect(&r,2,2,100,25);
  if(bc){ bc(m,0xc0c0c0); FillRect(m,&r,(HBRUSH)GetStockObject(18)); see("FillRect DC_BRUSH"); bc(m,0xa0a0a0); FillRect(m,&r,(HBRUSH)GetStockObject(18)); see("FillRect DC_BRUSH grey"); }
  e=CreateSolidBrush(0x3cabfa); SetRect(&r,2,2,100,4); FillRect(m,&r,e); DeleteObject(e); see("FillRect brush");
  ImageList_Draw(il,0,m,80,6,ILD_TRANSPARENT); see("ImageList transparent"); ImageList_Draw(il,0,m,6,6,ILD_SELECTED); see("ImageList selected"); ImageList_Draw(il,0,m,24,6,ILD_BLEND25); see("ImageList blend 25");
  SetBkMode(m,TRANSPARENT); SelectObject(m,f); SetTextColor(m,0x808080); SetRect(&r,30,6,80,22); DrawTextA(m,"new 1",-1,&r,DT_SINGLELINE|DT_NOPREFIX); see("DrawText");
  SetRect(&r,0,26,640,378); DrawEdge(m,&r,EDGE_RAISED,BF_SOFT|BF_RECT); see("DrawEdge border"); SetRect(&r,100,0,200,27); DrawEdge(m,&r,EDGE_RAISED,BF_SOFT|BF_LEFT|BF_TOP|BF_RIGHT); see("DrawEdge tab");
  RestoreDC(m,sw); see("RestoreDC"); RestoreDC(m,sv); see("RestoreDC outer"); BitBlt(s,0,0,640,378,m,0,0,SRCCOPY); fprintf(o,"screen %06lx\n",(long)GetPixel(s,600,8)); SelectObject(m,q); DeleteObject(b); DeleteDC(m); ImageList_Destroy(il); }
 fprintf(o,"%d wrong\n",bad); fclose(o); ReleaseDC(0,s); (void)i; (void)pc; return 0; }
