#define __C89_NAMELESS
#define __C89_NAMELESSSTRUCTNAME
#define __C89_NAMELESSUNIONNAME
#define __C89_NAMELESSUNIONNAME1
#define __C89_NAMELESSUNIONNAME2

typedef int WINBOOL_;
#define WINBOOL BOOL
#define CONST_VTBL const

#define COBJMACROS
#include <windows.h>
#ifndef HMONITOR_DECLARED
typedef HANDLE HMONITOR;
#endif
#include <objbase.h>
#include <d3d11_1.h>
#include <dxgi1_2.h>
int a = sizeof(D3D11_SHADER_RESOURCE_VIEW_DESC), b = sizeof(ID3D11DeviceContextVtbl), c = sizeof(DXGI_SWAP_CHAIN_DESC1);
D3D11_SHADER_RESOURCE_VIEW_DESC z; int f(void) { return z.Texture2D.MipLevels; }
