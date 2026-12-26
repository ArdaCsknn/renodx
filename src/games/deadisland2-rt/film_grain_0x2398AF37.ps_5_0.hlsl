// ---- Created with 3Dmigoto v1.4.1 on Sat Dec 26 10:06:13 2026
Texture2D<float4> t2 : register(t2);

Texture2D<float4> t1 : register(t1);

Texture2D<float4> t0 : register(t0);

SamplerState s2_s : register(s2);

SamplerState s1_s : register(s1);

SamplerState s0_s : register(s0);

cbuffer cb3 : register(b3)
{
  float4 cb3[4];
}

cbuffer cb2 : register(b2)
{
  float4 cb2[1];
}

cbuffer cb1 : register(b1)
{
  float4 cb1[153];
}

cbuffer cb0 : register(b0)
{
  float4 cb0[45];
}




// 3Dmigoto declarations
#define cmp -


void main(
  float4 v0 : SV_POSITION0,
  out float4 o0 : SV_Target0)
{
  float4 r0,r1,r2;
  uint4 bitmask, uiDest;
  float4 fDest;

  r0.x = cb3[2].y * cb1[141].w;
  r0.xy = t0.Sample(s0_s, r0.xx).xy;
  r0.zw = asuint(cb0[37].xy);
  r0.zw = v0.xy + -r0.zw;
  r0.zw = cb0[38].zw * r0.zw;
  r0.xy = r0.xy * float2(2,2) + r0.zw;
  r0.zw = r0.zw * cb0[5].xy + cb0[4].xy;
  r0.zw = max(cb0[6].xy, r0.zw);
  r0.zw = min(cb0[6].zw, r0.zw);
  r1.xyzw = t2.Sample(s2_s, r0.zw).xyzw;
  r0.xy = float2(-1,-1) + r0.xy;
  r0.xy = cb3[2].zz * r0.xy;
  r2.x = cb1[130].x / cb1[130].y;
  r2.y = 1;
  r0.xy = r2.xy * r0.xy;
  r0.xyz = t1.Sample(s1_s, r0.xy).xyz;
  r0.w = dot(r0.xyz, float3(0.300000012,0.589999974,0.109999999));
  r2.xyz = r0.www + -r0.xyz;
  r0.xyz = cb3[2].www * r2.xyz + r0.xyz;
  r0.xyz = float3(-0.5,-0.5,-0.5) + r0.xyz;
  r0.w = -cb2[0].y + cb1[152].y;
  r2.x = cb2[0].z + -cb2[0].y;
  r0.w = saturate(r0.w / r2.x);
  r2.x = -1 + cb3[3].x;
  r0.w = r0.w * r2.x + 1;
  r2.x = cb3[3].y * cb2[0].x;
  r0.w = r2.x * r0.w;
  r0.xyz = r0.xyz * r0.www;
  r0.xyz = max(float3(-0.899999976,-0.899999976,-0.899999976), r0.xyz);
  r0.xyz = min(float3(0.899999976,0.899999976,0.899999976), r0.xyz);
  r0.xyz *= v0.z;  // CUSTOM: grain strength, which the addon passes as the viewport's depth.
  r0.xyz = float3(1,1,1) + r0.xyz;
  r1.xyz = cb1[134].zzz * r1.xyz;
  o0.w = saturate(r1.w);
  r2.xyz = r1.xyz * r0.xyz;
  r0.xyz = -r1.xyz * r0.xyz + cb3[1].xyz;
  r0.xyz = cb3[3].zzz * r0.xyz + r2.xyz;
  r0.xyz = max(float3(0,0,0), r0.xyz);
  r0.w = asuint(cb0[44].x) ? 1 : cb1[134].y;  // CUSTOM: the flag is an integer, as in the disassembly.
  o0.xyz = r0.xyz * r0.www;
  return;
}
