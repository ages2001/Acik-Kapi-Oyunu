/* ES.EXE by ages2001: what moves the text of a multi-line edit field */
#include <windows.h>
#include <stdio.h>
#define FV(e) ((int)SendMessageA(e,0xCE,0,0))
static FILE *o; static HWND w;
static HWND mk(int rich){ HWND e; static char t[8000]; int i; t[0]=0; for(i=0;i<100;i++) wsprintfA(t+lstrlenA(t),"line %d\r\n",i);
 e=CreateWindowExA(0,"EDIT",NULL,WS_CHILD|WS_VISIBLE|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|rich,10,10,200,100,w,(HMENU)5,GetModuleHandleA(0),0); SetWindowTextA(e,t); return e; }
static void one(int st,const char *n){ HWND e; DWORD s=0,f=0;
 e=mk(st); fprintf(o,"%s: text set %d",n,FV(e));
 SendMessageA(e,EM_SETSEL,0,-1); fprintf(o,"; setsel 0,-1 %d",FV(e)); DestroyWindow(e);
 e=mk(st); SendMessageA(e,EM_SETSEL,500,500); fprintf(o,"; setsel 500 %d",FV(e)); SendMessageA(e,0xB7,0,0); fprintf(o,"; scrollcaret %d",FV(e)); SendMessageA(e,EM_SETSEL,0,0); fprintf(o,"; setsel 0 %d",FV(e)); SendMessageA(e,0xB7,0,0); fprintf(o,"; scrollcaret %d",FV(e)); DestroyWindow(e);
 e=mk(st); SendMessageA(e,EM_SETSEL,500,500); SendMessageA(e,EM_REPLACESEL,0,(LPARAM)"abc"); fprintf(o,"; replacesel at 500 %d",FV(e)); DestroyWindow(e);
 e=mk(st); SetFocus(e); fprintf(o,"; focus %d",FV(e)); SendMessageA(e,EM_SETSEL,0,-1); fprintf(o,"; setsel 0,-1 focused %d",FV(e)); DestroyWindow(e); SetFocus(w);
 e=mk(st); SendMessageA(e,EM_SETSEL,-1,0); fprintf(o,"; setsel -1 %d",FV(e)); DestroyWindow(e);
 e=mk(st); SendMessageA(e,EM_SETSEL,900,0); fprintf(o,"; setsel 900,0 %d",FV(e)); DestroyWindow(e);
 e=mk(st); SendMessageA(e,EM_SETSEL,0,900); fprintf(o,"; setsel 0,900 %d",FV(e)); SendMessageA(e,0xB7,0,0); fprintf(o,"; scrollcaret %d",FV(e)); DestroyWindow(e);
 fprintf(o,"\n"); }
int main(int c,char**v){ o=fopen(c>1?v[1]:"ES.TXT","w"); w=CreateWindowA("STATIC","ES",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,300,200,0,0,GetModuleHandleA(0),0);
 fprintf(o,"version %lx\n",GetVersion()); one(0,"plain"); one(ES_READONLY,"read only"); one(ES_NOHIDESEL,"nohidesel"); fclose(o); return 0; }
