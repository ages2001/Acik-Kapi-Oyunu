#define COBJMACROS
#include <windows.h>
#include <oleauto.h>
#include <stdio.h>
int wmain(int c, WCHAR **v){ ITypeLib *t=0; HRESULT h=LoadTypeLib(v[1],&t); printf("load %lx\n",h); if(!h){ h=RegisterTypeLib(t,v[1],0); printf("reg %lx\n",h);} h=LoadTypeLibEx(v[1],REGKIND_REGISTER,&t); printf("ex %lx\n",h); return 0; }
