/* ntfrep.c - which replacing renames make the NTFS driver of Windows NT 3.51 say "corrupt" (rexkeep.h)
 * RetroExtender - a project of the Retro Driver Consortium; initial development by ages2001.  GPL-2.0.
 *   NTFREP.EXE D:\   (an NTFS drive; makes folders S1 ... M3; the message names the folder) */
#include <windows.h>
static HANDLE L; static char D[80];
static void lg(const char *s, DWORD v){ char b[200]; DWORD n; wsprintfA(b,"%s  %lu\r\n",s,v); WriteFile(L,b,lstrlenA(b),&n,0); FlushFileBuffers(L); }
static void mk(const char *n, DWORD k){ HANDLE h=CreateFileA(n,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0); static char z[4096]; DWORD w,i; if(h==INVALID_HANDLE_VALUE){ lg("  create failed",GetLastError()); return;} for(i=0;i<k;i++) WriteFile(h,z,4096,&w,0); CloseHandle(h);}
/* existing name, source (relative), target name, how */
static struct { const char *id,*have,*src,*dst; int how; } T[]={
 {"S1","AAAA.DLL","AAAA.NEW","AAAA.DLL",0},   /* same folder, same case */
 {"S2","AAAA.DLL","AAAA.NEW","AAAA.dll",0},   /* same folder, other case */
 {"C1","AAAA.DLL","_REX\\AAAA.NEW","AAAA.DLL",0},
 {"C2","AAAA.DLL","_REX\\AAAA.NEW","AAAA.dll",0},
 {"C3","AAAA.DLL","_REX\\AAAA.dNW","AAAA.dll",0},
 {"C4","AAAA.dll","_REX\\AAAA.dNW","AAAA.dll",0},
 {"C5","AAAA.DLL","_REX\\AAAA.dNW","AAAA.DLL",0},
 {"D2","AAAA.DLL","_REX\\AAAA.NEW","AAAA.dll",1},   /* delete, then move */
 {"D3","AAAA.DLL","_REX\\AAAA.dNW","AAAA.dll",1},
 {"N3",0,         "_REX\\AAAA.dNW","AAAA.dll",1},   /* nothing there */
 {"M3","AAAA.DLL","_REX\\AAAA.dNW","AAAA.dll",2},   /* the existing one moved to _REX first (backup) */
 {0,0,0,0,0}};
int WINAPI WinMain(HINSTANCE i0, HINSTANCE p0, LPSTR c, int s0){
  int i,j; char d[80],a[160],s[160],t[160]; lstrcpynA(D,c,70);
  L=CreateFileA("C:\\NTFU.TXT",GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  for(i=0;T[i].id;i++){ BOOL r=0;
    wsprintfA(d,"%s%s",D,T[i].id); CreateDirectoryA(d,0); wsprintfA(a,"%s\\_REX",d); CreateDirectoryA(a,0);
    for(j=0;j<30;j++){ wsprintfA(a,"%s\\X%d.DLL",d,j); mk(a,1); }
    if(T[i].have){ wsprintfA(a,"%s\\%s",d,T[i].have); mk(a,3);} 
    wsprintfA(s,"%s\\%s",d,T[i].src); mk(s,5); wsprintfA(t,"%s\\%s",d,T[i].dst);
    if(T[i].how==0) r=MoveFileExA(s,t,1); 
    else if(T[i].how==1){ DeleteFileA(t); r=MoveFileA(s,t);} 
    else { wsprintfA(a,"%s\\_REX\\AAAA.DLL",d); MoveFileA(t,a); r=MoveFileA(s,t);} 
    lg(T[i].id,r?0:GetLastError()); Sleep(2500);
  }
  lg("end",0); return 0; }
