#include <windows.h>
#include <stdio.h>
static const char *D[]={"WINMM.dll","DSOUND.dll","MSACM32.dll","KERNEL32.dll","USER32.dll","ole32.dll","VERSION.dll",0};
static const char *F[]={"KillTimer","SetTimer","VerQueryValueA","GetFileVersionInfoA","CoInitialize","acmStreamOpen",0};
int main(int c,char**v){ FILE*o=fopen(v[1],"w"); int i,j; for(i=0;D[i];i++){ HMODULE m=LoadLibraryA(D[i]); fprintf(o,"%s %p %lu",D[i],m,m?0:GetLastError()); for(j=0;F[j];j++) if(m&&GetProcAddress(m,F[j])) fprintf(o," %s %p",F[j],GetProcAddress(m,F[j])); fprintf(o,"\n"); } fclose(o); return 0; }
