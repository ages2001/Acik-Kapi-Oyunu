#include <windows.h>
#include <stdio.h>
int main(int ac,char **av){ FILE*o=fopen(av[1],"w"); WCHAR b[128]; int r; const WCHAR *k=L"{b80393e9-4F6F}CPython-3.15-32"; int n=lstrlenW(k); DWORD fl[4]={LCMAP_UPPERCASE,LCMAP_LOWERCASE,0x01000200,0}; int i,l; LCID lc[4]={0x7F,0x409,0x400,0x800};
 for(l=0;l<4;l++) for(i=0;i<3;i++){ memcpy(b,k,2*(n+1)); SetLastError(0); r=LCMapStringW(lc[l],fl[i],b,n,b,n); fprintf(o,"lcid %lx flags %lx in place: %d err %lu %ls\n",lc[l],fl[i],r,GetLastError(),b); SetLastError(0); memset(b,0,sizeof b); r=LCMapStringW(lc[l],fl[i],k,n,b,n); fprintf(o,"   other buffer: %d err %lu %ls\n",r,GetLastError(),b);} 
 SetLastError(0); r=LCMapStringW(0x7F,LCMAP_UPPERCASE,k,-1,b,128); fprintf(o,"-1: %d err %lu\n",r,GetLastError()); b[0]=0; SetLastError(0); r=LCMapStringW(0x7F,LCMAP_UPPERCASE,b,0,b,0); fprintf(o,"0: %d err %lu\n",r,GetLastError());
 fprintf(o,"cmp %d\n",CompareStringW(0x7F,0,L"a",1,L"a",1)); fclose(o); return 0; }
