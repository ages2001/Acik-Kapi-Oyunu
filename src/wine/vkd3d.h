/*
 * vkd3d.h - before each source of VKD3D (tools/mkwine.sh)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * C99 mathematics that Wine's <math.h> declares for newer C runtimes only; the
 * functions are musl's (libmusl.a).
 */
#ifndef REX_VKD3D_H
#define REX_VKD3D_H
#include <math.h>
float __cdecl fmaxf(float, float);
float __cdecl fminf(float, float);
double __cdecl fmax(double, double);
double __cdecl fmin(double, double);
float __cdecl truncf(float);
double __cdecl trunc(double);
float __cdecl roundf(float);
float __cdecl rintf(float);
double __cdecl rint(double);
float __cdecl exp2f(float);
float __cdecl log2f(float);
double __cdecl log2(double);
#ifdef REX_VKD3D_UTILS          /* its own D3DCompile() and so on: under the names D3DCOMPILER calls them by, as WINED3D.SPEC has it */
#define D3DCompile vkd3d_D3DCompile
#define D3DCompile2 vkd3d_D3DCompile2
#define D3DCompile2VKD3D vkd3d_D3DCompile2VKD3D
#define D3DPreprocess vkd3d_D3DPreprocess
#define D3DCreateBlob vkd3d_D3DCreateBlob
#define D3DDisassemble vkd3d_D3DDisassemble
#define D3DGetBlobPart vkd3d_D3DGetBlobPart
#define D3DGetDebugInfo vkd3d_D3DGetDebugInfo
#define D3DGetInputAndOutputSignatureBlob vkd3d_D3DGetInputAndOutputSignatureBlob
#define D3DGetInputSignatureBlob vkd3d_D3DGetInputSignatureBlob
#define D3DGetOutputSignatureBlob vkd3d_D3DGetOutputSignatureBlob
#define D3DStripShader vkd3d_D3DStripShader
#endif
#endif
