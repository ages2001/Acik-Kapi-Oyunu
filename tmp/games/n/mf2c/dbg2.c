#include <windows.h>
#include <stdio.h>
/* dbg2 DLL BASE OUT : what the unpacker computes, step by step */
static BYTE *b; static FILE *o; static int n,st;
static LONG CALLBACK veh(EXCEPTION_POINTERS*p){ CONTEXT*x=p->ContextRecord; BYTE*e=(BYTE*)x->Eip;
 if(p->ExceptionRecord->ExceptionCode!=EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
 if(st){ st=0; x->EFlags&=~0x100; x->Dr7=0x55; x->Dr6=0; x->ContextFlags|=CONTEXT_DEBUG_REGISTERS; return EXCEPTION_CONTINUE_EXECUTION; }
 if(e==b+0x26bb8) fprintf(o,"key %08lx esi %08lx\n",x->Ebx,x->Esi);
 else if(e==b+0x26d03) fprintf(o,"%d v %08lx rel %08lx\n",n++,*(DWORD*)x->Edx,*(DWORD*)x->Eax);
 else if(e==b+0x26db1) fprintf(o,"end rel %08lx\n",*(DWORD*)(b+0x3e040));
 else if(e==b+0x26d1c) fprintf(o,"DLL %s not loaded, error %lu\n",(char*)b+*(DWORD*)(*(DWORD*)x->Esp+12),GetLastError());
 else fprintf(o,"? %p\n",e);
 fflush(o); x->EFlags|=0x100; st=1; x->Dr7=0; x->Dr6=0; x->ContextFlags|=CONTEXT_DEBUG_REGISTERS; return EXCEPTION_CONTINUE_EXECUTION; }
static DWORD WINAPI th(void*a){ HMODULE m=LoadLibraryA(a); fprintf(o,"module %p error %lu\n",m,GetLastError()); return 0; }
int main(int c,char**v){ HANDLE h; CONTEXT x; DWORD t; b=(BYTE*)strtoul(v[2],0,16); o=fopen(v[3],"w"); AddVectoredExceptionHandler(1,veh); h=CreateThread(0,0,th,v[1],CREATE_SUSPENDED,&t); memset(&x,0,sizeof x); x.ContextFlags=CONTEXT_DEBUG_REGISTERS; fprintf(o,"get %d\n",GetThreadContext(h,&x)); x.Dr0=(DWORD)b+0x26bb8; x.Dr1=(DWORD)b+0x26d03; x.Dr2=(DWORD)b+0x26db1; x.Dr3=(DWORD)b+0x26d1c; x.Dr7=0x55; x.Dr6=0; x.ContextFlags=CONTEXT_DEBUG_REGISTERS; fprintf(o,"set %d\n",SetThreadContext(h,&x)); fflush(o); ResumeThread(h); WaitForSingleObject(h,20000); fclose(o); return 0; }
