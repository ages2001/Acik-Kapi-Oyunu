// dxapp.hlsl - shaders of the Direct3D 11 test program (dxapp.cpp), for feature level 9_3
// by the Retro Driver Consortium (initial development: ages2001)
// Compiled with Microsoft's D3DCompiler_47 into dxapp_sh.h: vs_4_0_level_9_3, ps_4_0_level_9_3 (see tools/mkuwpt.sh)
cbuffer Frame : register(b0) { float4x4 wvp; float4x4 world; float4 light; };
Texture2D tex : register(t0); SamplerState smp : register(s0);
struct CV { float3 p : POSITION; float3 n : NORMAL; float2 uv : TEXCOORD0; };
struct CP { float4 p : SV_POSITION; float2 uv : TEXCOORD0; float3 n : TEXCOORD1; };
CP cube_vs(CV i) { CP o; o.p = mul(float4(i.p, 1), wvp); o.n = mul(i.n, (float3x3)world); o.uv = i.uv; return o; }
float4 cube_ps(CP i) : SV_TARGET { float d = saturate(dot(normalize(i.n), light.xyz)); return float4(tex.Sample(smp, i.uv).rgb * (0.25 + 0.75 * d), 1); }
struct QV { float2 p : POSITION; float2 uv : TEXCOORD0; float4 c : COLOR0; };
struct QP { float4 p : SV_POSITION; float2 uv : TEXCOORD0; float4 c : COLOR0; };
QP quad_vs(QV i) { QP o; o.p = float4(i.p, 0.5, 1); o.uv = i.uv; o.c = i.c; return o; }
float4 quad_ps(QP i) : SV_TARGET { return tex.Sample(smp, i.uv) * i.c; }
float4 fill_ps(QP i) : SV_TARGET { return i.c; }
