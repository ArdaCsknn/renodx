// ---- Created with 3Dmigoto v1.4.1 on Sat Dec 26 08:04:41 2026
Texture2D<float4> t2 : register(t2);

Texture2D<float4> t1 : register(t1);

Texture2D<float4> t0 : register(t0);

SamplerState s0_s : register(s0);

cbuffer cb1 : register(b1)
{
  float4 cb1[131];
}

cbuffer cb0 : register(b0)
{
  float4 cb0[3];
}




// 3Dmigoto declarations
#define cmp -


void main(
  float4 v0 : SV_POSITION0,
  out float4 o0 : SV_Target0)
{
  float4 r0,r1,r2,r3;
  uint4 bitmask, uiDest;
  float4 fDest;

  r0.xy = v0.xy * cb0[1].xy + cb0[1].zw;
  r0.zw = -cb1[66].wz + r0.xy;
  r0.zw = r0.zw / cb1[66].xy;
  r1.xyz = cb1[123].xyw * r0.www;
  r1.xyz = r0.zzz * cb1[122].xyw + r1.xyz;
  r1.w = t0.SampleLevel(s0_s, r0.xy, 0).x;
  r0.xy = t1.SampleLevel(s0_s, r0.xy, 0).xy;
  r1.xyz = r1.www * cb1[124].xyw + r1.xyz;
  r1.xyz = cb1[125].xyw + r1.xyz;
  r1.xy = r1.xy / r1.zz;
  r2.xy = r0.xy * float2(4.00801611,4.00801611) + float2(-2.00397754,-2.00397754);
  r0.x = cmp(0 < r0.x);
  r0.yz = -r2.xy + r0.zw;
  r0.xy = r0.xx ? r0.yz : r1.xy;
  float2 custom_previous_ndc = r0.xy;
  r0.xy = r0.xy * cb0[2].xy + cb0[2].zw;
  // CUSTOM: cb0[2] maps last frame's position to the whole texture. With upscaling the view
  // fills only part of it, so use the view's own mapping (UE4 ScreenPositionScaleBias).
  r0.xy = custom_previous_ndc * cb1[66].xy + cb1[66].wz;
  r0.xy = r0.xy / cb0[1].xy;
  r0.zw = frac(r0.xy);
  r1.xy = float2(1,1) + -r0.wz;
  r1.z = r1.y * r1.x;
  r1.xy = r1.xy * r0.zw;
  r0.z = r0.z * r0.w;
  r2.xy = floor(r0.xy);
  r0.xy = float2(1,1) + r0.xy;
  r0.xy = floor(r0.xy);
  r3.xy = cb0[1].xy * r0.xy;
  r3.zw = cb0[1].xy * r2.xy;
  r0.x = t2.SampleLevel(s0_s, r3.zw, 0).x;
  r0.y = r0.x * cb1[65].z + -cb1[65].w;
  r0.x = r0.x * cb1[65].x + cb1[65].y;
  r0.y = 1 / r0.y;
  r0.x = r0.x + r0.y;
  r0.y = r1.w * cb1[65].z + -cb1[65].w;
  r0.w = r1.w * cb1[65].x + cb1[65].y;
  r0.y = 1 / r0.y;
  r0.y = r0.w + r0.y;
  r0.w = r0.y + -r0.x;
  r1.w = min(r0.y, r0.x);
  r0.x = cmp(r0.x < r0.y);
  r2.x = cb1[130].x * cb1[36].x;
  r2.x = 6.84999986e-06 * r2.x;
  r1.w = r2.x * r1.w;
  r1.w = saturate(r1.w / r0.w);
  r0.w = r0.w * r0.w;
  r0.w = min(1, r0.w);
  r0.w = r0.w * 3 + 1;
  r0.x = r0.x ? r1.w : 1;
  r0.x = r0.x * r0.w;
  float custom_visible = r0.x;  // CUSTOM
  r0.w = t2.SampleLevel(s0_s, r3.xw, 0).x;
  r1.w = t2.SampleLevel(s0_s, r3.zy, 0).x;
  r2.y = t2.SampleLevel(s0_s, r3.xy, 0).x;
  r2.z = r0.w * cb1[65].z + -cb1[65].w;
  r0.w = r0.w * cb1[65].x + cb1[65].y;
  r2.z = 1 / r2.z;
  r0.w = r2.z + r0.w;
  r2.z = min(r0.y, r0.w);
  r2.z = r2.x * r2.z;
  r2.w = r0.y + -r0.w;
  r0.w = cmp(r0.w < r0.y);
  r2.z = saturate(r2.z / r2.w);
  r2.w = r2.w * r2.w;
  r2.w = min(1, r2.w);
  r2.w = r2.w * 3 + 1;
  r0.w = r0.w ? r2.z : 1;
  r0.w = r0.w * r2.w;
  custom_visible = max(custom_visible, r0.w);  // CUSTOM
  r0.w = r0.w * r1.x;
  r0.x = r0.x * r1.z + r0.w;
  r0.w = r1.w * cb1[65].z + -cb1[65].w;
  r1.x = r1.w * cb1[65].x + cb1[65].y;
  r0.w = 1 / r0.w;
  r0.w = r1.x + r0.w;
  r1.x = min(r0.y, r0.w);
  r1.x = r2.x * r1.x;
  r1.z = r0.y + -r0.w;
  r0.w = cmp(r0.w < r0.y);
  r1.x = saturate(r1.x / r1.z);
  r1.z = r1.z * r1.z;
  r1.z = min(1, r1.z);
  r1.z = r1.z * 3 + 1;
  r0.w = r0.w ? r1.x : 1;
  r0.w = r0.w * r1.z;
  custom_visible = max(custom_visible, r0.w);  // CUSTOM
  r0.x = r0.w * r1.y + r0.x;
  r0.w = r2.y * cb1[65].z + -cb1[65].w;
  r1.x = r2.y * cb1[65].x + cb1[65].y;
  r0.w = 1 / r0.w;
  r0.w = r1.x + r0.w;
  r1.x = min(r0.y, r0.w);
  r1.x = r2.x * r1.x;
  r1.y = r0.y + -r0.w;
  r0.y = cmp(r0.w < r0.y);
  r0.w = saturate(r1.x / r1.y);
  r1.x = r1.y * r1.y;
  r1.x = min(1, r1.x);
  r1.x = r1.x * 3 + 1;
  r0.y = r0.y ? r0.w : 1;
  r0.y = r0.y * r1.x;
  custom_visible = max(custom_visible, r0.y);  // CUSTOM
  o0.xyzw = r0.yyyy * r0.zzzz + r0.xxxx;
  // CUSTOM: blending the four samples marks a one pixel line around every object, which cuts lines into reflections.
  // Something was hidden last frame only if all four samples say so.
  o0.xyzw = custom_visible;
  return;
}
