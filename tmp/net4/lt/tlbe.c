#define COBJMACROS
#include <windows.h>
#include <oleauto.h>
#include <stdio.h>
int wmain(int c, WCHAR **v){ ITypeLib *t; HRESULT h=LoadTypeLibEx(v[1],REGKIND_NONE,&t); UINT i,n; TLIBATTR *la; if(FAILED(h)){printf("%lx\n",h);return 1;} ITypeLib_GetLibAttr(t,&la); printf("lib %d.%d n %u\n",la->wMajorVerNum,la->wMinorVerNum,ITypeLib_GetTypeInfoCount(t)); n=ITypeLib_GetTypeInfoCount(t);
 for(i=0;i<n;i++){ ITypeInfo *ti; TYPEATTR *a; BSTR b=0; WCHAR g[50]; ITypeLib_GetTypeInfo(t,i,&ti); ITypeInfo_GetTypeAttr(ti,&a); if(a->typekind==TKIND_INTERFACE||a->typekind==TKIND_DISPATCH){ ITypeInfo_GetDocumentation(ti,-1,&b,0,0,0); StringFromGUID2(&a->guid,g,50); printf("%d %x %ls %ls\n",a->typekind,a->wTypeFlags,g,b);} } return 0; }
