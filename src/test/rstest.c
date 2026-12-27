/* rstest.c by the Retro Driver Consortium (initial development: ages2001): when does a RichEdit field without the focus move its text to the caret? */
#include <windows.h>
#include <stdio.h>
#define FV(e) ((int)SendMessageA(e,0xCE,0,0))
typedef DWORD (CALLBACK *CB)(DWORD,LPBYTE,LONG,LONG *);
typedef struct { DWORD a,b; CB c; } ES;
static FILE *o; static HWND w; static char t[8000]; static int pos;
static DWORD CALLBACK rd(DWORD c,LPBYTE b,LONG n,LONG *g){ int k=lstrlenA(t)-pos; if(k>n)k=n; memcpy(b,t+pos,k); pos+=k; *g=k; return 0; }
static HWND mk(int st,int set){ HWND e; int i; t[0]=0; for(i=0;i<100;i++) wsprintfA(t+lstrlenA(t),"line %d\r\n",i);
 e=CreateWindowExA(0,"RichEdit20W",NULL,WS_CHILD|WS_VISIBLE|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|st,10,10,200,100,w,(HMENU)5,GetModuleHandleA(0),0); if(set) SetWindowTextA(e,t); return e; }
static void in(HWND e,DWORD f){ ES s; pos=0; s.a=0; s.b=0; s.c=rd; SendMessageA(e,WM_USER+73,f,(LPARAM)&s); }
static void one(int st,const char *n){ HWND e; int i;
 e=mk(st,1); fprintf(o,"%s: text set %d",n,FV(e)); SendMessageA(e,EM_SETSEL,0,-1); fprintf(o,"; setsel 0,-1 %d",FV(e)); SetFocus(e); fprintf(o,"; then focus %d",FV(e)); DestroyWindow(e);
 e=mk(st,1); SendMessageA(e,EM_SETSEL,500,500); fprintf(o,"; setsel 500 %d",FV(e)); SendMessageA(e,0xB7,0,0); fprintf(o,"; scrollcaret %d",FV(e)); SendMessageA(e,EM_SETSEL,0,0); fprintf(o,"; setsel 0 %d",FV(e)); SendMessageA(e,0xB7,0,0); fprintf(o,"; scrollcaret %d",FV(e)); DestroyWindow(e);
 e=mk(st,0); in(e,1); fprintf(o,"; streamin %d",FV(e)); DestroyWindow(e);
 e=mk(st,0); in(e,1|0x8000); fprintf(o,"; streamin selection %d",FV(e)); SetFocus(e); fprintf(o,"; then focus %d",FV(e)); DestroyWindow(e);
 e=mk(st,0); for(i=0;i<40;i++) SendMessageA(e,EM_REPLACESEL,0,(LPARAM)"abc\r\n"); fprintf(o,"; 40 replacesel %d",FV(e)); SetFocus(e); fprintf(o,"; then focus %d",FV(e)); DestroyWindow(e);
 e=mk(st,0); SetFocus(e); for(i=0;i<40;i++) SendMessageA(e,EM_REPLACESEL,0,(LPARAM)"abc\r\n"); fprintf(o,"; focused: 40 replacesel %d",FV(e)); SendMessageA(e,EM_SETSEL,0,0); fprintf(o,"; setsel 0 %d",FV(e)); DestroyWindow(e);
 fprintf(o,"\n"); }
int main(int c,char**v){ o=fopen(c>1?v[1]:"RS.TXT","w"); w=CreateWindowA("STATIC","RS",WS_OVERLAPPEDWINDOW|WS_VISIBLE,50,50,300,200,0,0,GetModuleHandleA(0),0);
 fprintf(o,"version %lx riched20 %lx\n",GetVersion(),(long)LoadLibraryA("RICHED20.DLL")); one(0,"plain"); one(ES_READONLY,"read only"); one(ES_NOHIDESEL,"nohidesel"); fclose(o); return 0; }
