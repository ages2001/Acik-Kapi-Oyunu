#include <windows.h>
#include <stdio.h>
typedef struct IBlob { struct { HRESULT (WINAPI *q)(void*,void*,void**); ULONG (WINAPI *a)(void*); ULONG (WINAPI *r)(void*); void* (WINAPI *p)(void*); SIZE_T (WINAPI *n)(void*);} *v; } IBlob;
typedef HRESULT (WINAPI *PC)(const void*,SIZE_T,const char*,const void*,void*,const char*,const char*,UINT,UINT,IBlob**,IBlob**);
typedef HRESULT (WINAPI *PD)(const void*,SIZE_T,UINT,const char*,IBlob**);
int main(int c,char**v){ static char b[1<<20]; FILE*f=fopen(v[1],"rb"); int n=fread(b,1,sizeof b,f); fclose(f); HMODULE m=LoadLibraryA("Z:\\tmp\\uwp\\fx\\d3dcompiler_47.dll"); if(!m){printf("no dll %lu\n",GetLastError());return 1;}
PC pc=(PC)GetProcAddress(m,"D3DCompile"); PD pd=(PD)GetProcAddress(m,"D3DDisassemble"); IBlob*o=0,*e=0,*t=0; HRESULT hr=pc(b,n,v[1],0,0,v[2],v[3],0,0,&o,&e); if(e) printf("%s\n",(char*)e->v->p(e)); if(FAILED(hr)){printf("hr %08lx\n",hr);return 1;}
f=fopen(v[4],"wb"); fwrite(o->v->p(o),1,o->v->n(o),f); fclose(f); if(SUCCEEDED(pd(o->v->p(o),o->v->n(o),0,0,&t))) printf("%s\n",(char*)t->v->p(t)); return 0; }
