#include <windows.h>
#include <stdio.h>
static FILE *o; static int n;
static BOOL CALLBACK wn(HWND h,LPARAM l){ WCHAR t[100]; char a[100]; int k; t[0]=0; if(!IsWindowVisible(h)) return TRUE; k=InternalGetWindowText(h,t,100); WideCharToMultiByte(0,0,t,-1,a,100,0,0); fprintf(o,"  win %p owner %p text %d '%s'\n",h,GetWindow(h,4),k,k?a:""); return ++n<40; }
static BOOL CALLBACK dt(LPWSTR s,LPARAM l){ HANDLE d,old; char a[60]; WideCharToMultiByte(0,0,s,-1,a,60,0,0); d=OpenDesktopW(s,0,FALSE,1); fprintf(o," desktop %s open %p err %lu\n",a,d,GetLastError()); old=GetThreadDesktop(GetCurrentThreadId()); fprintf(o," thread's %p set %d\n",old,SetThreadDesktop(d)); fprintf(o," enum %d err %lu\n",EnumWindows(wn,0),GetLastError()); fprintf(o," close %d\n",CloseDesktop(d)); return TRUE; }
static BOOL CALLBACK st(LPWSTR s,LPARAM l){ HANDLE w; char a[60]; WideCharToMultiByte(0,0,s,-1,a,60,0,0); w=OpenWindowStationW(s,FALSE,1); fprintf(o,"station %s open %p err %lu process's %p set %d\n",a,w,GetLastError(),GetProcessWindowStation(),SetProcessWindowStation(w)); fprintf(o,"desktops %d err %lu\n",EnumDesktopsW(w,dt,0),GetLastError()); fflush(o); return TRUE; }
int main(int c,char**v){ o=fopen(v[1],"w"); fprintf(o,"stations %d err %lu\n",EnumWindowStationsW(st,0),GetLastError()); fclose(o); return 0; }
