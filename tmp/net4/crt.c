#include <windows.h>
#include <stdio.h>
typedef struct { DWORD cb; BYTE *pb; } BLOB_;
typedef struct { DWORD enc; BYTE *pb; DWORD cb; BYTE *info; void *store; } CTX;
typedef struct { DWORD cb; CTX *ctx; DWORD err, inf; } EL;
typedef struct { DWORD cb, err, inf, n; EL **el; } SC;
typedef struct { DWORD cb, err, inf, n; SC **sc; } CH;
#define P(n) FARPROC n = GetProcAddress(LoadLibraryA("crypt32.dll"), #n)
int main(int c,char **v){
 FILE *o=fopen("D:\\CRT.TXT","w"); void *st=0,*msg=0; DWORD i,n; WCHAR w[300]; CTX *k=0; CH *ch=0; DWORD para[4]={16,0,0,0}; BYTE h[20]; char nm[200]; int j;
 P(CryptQueryObject); P(CertEnumCertificatesInStore); P(CertGetCertificateChain); P(CertGetNameStringA); P(CryptHashPublicKeyInfo); P(CertVerifyCertificateChainPolicy); P(CryptMsgGetAndVerifySigner);
 MultiByteToWideChar(CP_ACP,0,v[1],-1,w,300);
 j=((int(WINAPI*)(DWORD,void*,DWORD,DWORD,DWORD,void*,void*,void*,void*,void*,void*))CryptQueryObject)(1,w,0x500,0xe,0,0,0,0,&st,&msg,0); fprintf(o,"query %d (%lx)\n",j,GetLastError());
 k=0; j=((int(WINAPI*)(void*,DWORD,void*,DWORD,void*,void*))CryptMsgGetAndVerifySigner)(msg,0,0,0,&k,0); fprintf(o,"signer %d (%lx)\n",j,GetLastError());
 if (k) { ((DWORD(WINAPI*)(void*,DWORD,DWORD,void*,char*,DWORD))CertGetNameStringA)(k,4,0,0,nm,200); fprintf(o," %s\n",nm);
  { SYSTEMTIME s; FILETIME f; memset(&s,0,sizeof s); s.wYear=2010; s.wMonth=3; s.wDay=19; SystemTimeToFileTime(&s,&f);
  j=((int(WINAPI*)(void*,void*,void*,void*,void*,DWORD,void*,void*))CertGetCertificateChain)(0,k,&f,st,para,0,0,&ch); }
  fprintf(o,"chain %d (%lx)\n",j,GetLastError()); if (ch) { fprintf(o,"status %lx %lx chains %lu\n",ch->err,ch->inf,ch->n); for(n=0;n<ch->n;n++) for(i=0;i<ch->sc[n]->n;i++) { EL *e=ch->sc[n]->el[i]; DWORD cb=20; ((DWORD(WINAPI*)(void*,DWORD,DWORD,void*,char*,DWORD))CertGetNameStringA)(e->ctx,4,0,0,nm,200); fprintf(o," %lu.%lu %lx %lx %s ",n,i,e->err,e->inf,nm);
    j=((int(WINAPI*)(DWORD,DWORD,DWORD,DWORD,void*,void*,void*))CryptHashPublicKeyInfo)(0,0x8004,0,1,e->ctx->info+0x38,h,&cb); fprintf(o,"hash %d (%lx) ",j,GetLastError()); for(j=0;j<20;j++) fprintf(o,"%02x",h[j]); fprintf(o,"\n"); } } }
 fclose(o); return 0; }
