/* WL.EXE by ages2001: windows and their children */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int d;
static BOOL CALLBACK ch(HWND h,LPARAM l){ char c[80],t[60]; RECT r; HWND p=h; int n=0; while((p=GetParent(p))!=0&&n<9)n++; c[0]=t[0]=0; GetClassNameA(h,c,80); SendMessageA(h,WM_GETTEXT,58,(LPARAM)t); GetWindowRect(h,&r);
 fprintf(o,"%*s%lx %s [%s] id %ld st %lx ex %lx (%ld,%ld)-(%ld,%ld) len %ld first %ld sel %lx\n",n*2,"",(long)h,c,t,GetWindowLongA(h,GWL_ID),GetWindowLongA(h,GWL_STYLE),GetWindowLongA(h,GWL_EXSTYLE),r.left,r.top,r.right,r.bottom,SendMessageA(h,WM_GETTEXTLENGTH,0,0),SendMessageA(h,0xCE,0,0),SendMessageA(h,EM_GETSEL,0,0)); return 1; }
static BOOL CALLBACK tp(HWND h,LPARAM l){ char c[80]; if(!IsWindowVisible(h)) return 1; c[0]=0; GetClassNameA(h,c,80); if(!lstrcmpA(c,"Progman")) return 1; ch(h,0); EnumChildWindows(h,(WNDENUMPROC)ch,0); return 1; }
int main(int c,char**v){ o=fopen(v[1],"w"); EnumWindows((WNDENUMPROC)tp,0); fclose(o); return 0; }
