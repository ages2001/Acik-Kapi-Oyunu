#include <windows.h>
#include <stdio.h>
static BYTE *stop; static int done;
static LONG CALLBACK veh(EXCEPTION_POINTERS*p){ if(p->ExceptionRecord->ExceptionCode==EXCEPTION_SINGLE_STEP && !done && (BYTE*)p->ContextRecord->Eip==stop){ FILE*f=fopen("st2.bin","wb"); done=1; fwrite((void*)0x10000000,1,0x3f000,f); fclose(f); printf("stage 2: eax %lx ebx %lx ecx %lx edx %lx esp %lx\n",p->ContextRecord->Eax,p->ContextRecord->Ebx,p->ContextRecord->Ecx,p->ContextRecord->Edx,p->ContextRecord->Esp); p->ContextRecord->Dr0=0; p->ContextRecord->Dr7=0; return EXCEPTION_CONTINUE_EXECUTION; } return EXCEPTION_CONTINUE_SEARCH; }
static DWORD WINAPI th(void*a){ HMODULE m=LoadLibraryA(a); printf("%p\n",m); return 0; }
int main(int c,char**v){ HANDLE h; CONTEXT x; stop=(BYTE*)0x10026a96; AddVectoredExceptionHandler(1,veh); h=CreateThread(0,0,th,v[1],CREATE_SUSPENDED,0); x.ContextFlags=CONTEXT_DEBUG_REGISTERS; GetThreadContext(h,&x); x.Dr0=(DWORD)stop; x.Dr7=1; x.Dr1=x.Dr2=x.Dr3=x.Dr6=0; SetThreadContext(h,&x); ResumeThread(h); WaitForSingleObject(h,8000); return 0; }
