// ---- Created with 3Dmigoto v1.4.1 on Sat Dec 26 09:39:17 2026
Texture2D<float4> t8 : register(t8);

Texture2D<float4> t7 : register(t7);

Texture2D<float4> t6 : register(t6);

Texture2D<float4> t5 : register(t5);

Texture2D<float4> t4 : register(t4);

Texture2D<float4> t3 : register(t3);

Texture2D<float4> t2 : register(t2);

Texture2D<float4> t1 : register(t1);

Texture2D<float4> t0 : register(t0);

SamplerState s3_s : register(s3);

SamplerState s2_s : register(s2);

SamplerState s1_s : register(s1);

SamplerState s0_s : register(s0);

cbuffer cb1 : register(b1)
{
  float4 cb1[144];
}

#include "./reflections.hlsli"  // CUSTOM: declares cb0 with this mod's data after the game's five values.




// 3Dmigoto declarations
#define cmp -


void main(
  float4 v0 : SV_POSITION0,
  out float4 o0 : SV_Target0,
  out float4 o1 : SV_Target1)
{
  float4 r0,r1,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r18,r19,r20,r21,r22,r23,r24,r25,r26;
  uint4 bitmask, uiDest;
  float4 fDest;

  r0.xy = (uint2)v0.xy;
  r0.z = 0;
  r1.xyz = t3.Load(r0.xyz).xzw;
  r2.xy = t4.Load(r0.xyz).xy;
  r3.xyzw = t5.Load(r0.xyz).xyzw;
  r1.z = 255 * r1.z;
  r1.z = round(r1.z);
  r1.z = (uint)r1.z;
  r1.zw = (int2)r1.zz & int2(15,16);
  r2.z = min(0.99000001, r1.x);
  r2.xy = r2.xy * r2.zz;
  r2.zw = saturate(r2.xy);
  r4.xy = sqrt(r2.zw);
  r2.xy = saturate(r2.xy * r3.ww);
  r2.xy = sqrt(r2.xy);
  r5.xyzw = cmp((int4)r1.zzzz == int4(12,8,5,1));
  r6.xy = r1.ww ? float2(0,0) : r3.xy;
  r6.z = r1.x;
  r6.w = 0;
  r6.xyz = r5.zzz ? r6.xyz : r6.xyw;
  r2.z = 0;
  r2.w = r3.w;
  r6.w = 0;
  r6.xyzw = r5.yyyy ? r2.xyzw : r6.xyzw;
  r4.zw = float2(0,0);
  r4.xyzw = r5.xxxx ? r4.xyzw : r6.xyzw;
  r1.x = r5.z ? r3.z : 1;
  r1.x = r5.w ? r2.w : r1.x;
  r2.xyz = cmp((int3)r1.zzz == int3(4,0,6));
  r1.w = (int)r5.z | (int)r2.x;
  if (r1.w != 0) {
    r1.w = sqrt(r4.z);
    r1.w = r5.z ? r1.w : r4.x;
    r1.z = cmp((int)r1.z != 5);
    r1.z = r1.z ? r4.y : 0;
    r1.z = r1.z + -r1.y;
    r1.z = r1.w * r1.z + r1.y;
  } else {
    r1.w = 0.649999976 + -r1.y;
    r1.w = r4.w * r1.w + r1.y;
    r1.z = r5.y ? r1.w : r1.y;
  }
  r1.y = r1.z * cb0[1].y + 2;
  r1.y = min(1, r1.y);
  r1.w = r1.y * r1.x;
  r2.x = cb0[2].x * 2 + -2;
  r2.x = max(0, r2.x);
  r1.x = r1.y * r1.x + r2.x;
  r1.y = cmp(0 >= r1.x);
  r1.y = (int)r2.y | (int)r1.y;
  r1.y = (int)r2.z | (int)r1.y;
  if (r1.y == 0) {
    r2.xy = -cb1[129].xy + v0.xy;
    r2.xy = cb1[130].zw * r2.xy;
    r2.xy = r2.xy + r2.xy;
    r3.xyz = t2.Load(r0.xyz).xyz;
    r0.z = t0.Load(r0.xyz).x;
    r1.y = r0.z * cb1[65].x + cb1[65].y;
    r0.z = r0.z * cb1[65].z + -cb1[65].w;
    r0.z = 1 / r0.z;
    r0.z = r1.y + r0.z;
    r3.xyz = r3.xyz * float3(2,2,2) + float3(-1,-1,-1);
    r1.y = dot(r3.xyz, r3.xyz);
    r1.y = rsqrt(r1.y);
    r3.xyw = r3.xyz * r1.yyy;
    r2.xy = r2.xy * float2(1,-1) + float2(-1,1);
    r2.xy = r2.xy * r0.zz;
    r2.yzw = cb1[53].xyz * r2.yyy;
    r2.xyz = r2.xxx * cb1[52].xyz + r2.yzw;
    r2.xyz = r0.zzz * cb1[54].xyz + r2.xyz;
    r2.xyz = cb1[55].xyz + r2.xyz;
    r4.xyz = cb1[68].xyz + -r2.xyz;
    r2.w = dot(r4.xyz, r4.xyz);
    r2.w = rsqrt(r2.w);
    r4.xyz = r4.xyz * r2.www;
    r2.w = r1.z * r1.z;
    r4.w = cmp(r1.w < 0);
    r5.x = asuint(cb1[143].y);
    r5.xy = r5.xx * float2(32.6650009,11.8149996) + v0.xy;
    r5.x = dot(r5.xy, float2(0.0671105608,0.00583714992));
    r5.x = frac(r5.x);
    r5.x = 52.9829178 * r5.x;
    r5.x = frac(r5.x);
    // CUSTOM: the game's noise repeats every 8 frames. DLSS and FSR average more frames than that, and what 8 patterns
    // leave behind stays on screen as grain. Step by the golden ratio instead, which spreads evenly and never repeats.
    if (reflection_frame.x != 0) {
      r5.x = frac(52.9829178 * frac(dot(v0.xy, float2(0.0671105608,0.00583714992))));
      r5.x = frac(r5.x + (reflection_frame.y & 0xffff) * 0.618033989);
    }
    // CUSTOM: the decompiler ran this integer noise through floats, which loses bits. Restored from the disassembly.
    uint3 noise = uint3(r0.xy, reflection_frame.x != 0 ? reflection_frame.y : asuint(cb1[143].y)) * 0x19660d + 0x3c6ef35f;
    noise.x += noise.y * noise.z;
    noise.y += noise.z * noise.x;
    noise.z += noise.x * noise.y;
    noise.x += noise.y * noise.z;
    noise.y += noise.z * noise.x;
    noise.x >>= 16;
    // CUSTOM: noise spread evenly over the screen and over time, so the denoiser and the upscaler can average it out.
    // It picks each pixel's ray directions (x, y). Where along the ray the steps start (r5.x) keeps the game's pattern:
    // a second copy of this noise there cancels the gain.
    if (reflection_mode.y != 0) noise.xy = uint2(FastNoise((uint2)v0.xy) * 65536.0) << uint2(0, 16);
    r0.w = cmp(r3.w >= 0);
    r5.yz = r0.ww ? float2(1,-1) : float2(-1,1);
    r0.w = r3.z * r1.y + r5.y;
    r0.w = rcp(r0.w);
    r6.xyz = r3.xxy * r3.yxy;
    r7.x = r6.x * -r0.w;
    r1.y = r5.y * -r0.w;
    r8.y = r1.y * r6.y + 1;
    r8.z = r7.x * r5.y;
    r8.x = r5.z * r3.x;
    r7.y = r6.z * -r0.w + r5.y;
    r7.w = -r3.y;
    r6.x = dot(r8.yzx, r4.xyz);
    r6.y = dot(r7.xyw, r4.xyz);
    r9.z = dot(r3.xyw, r4.xyz);
    r0.w = cmp(r1.z < 0.100000001);
    r1.y = -0.5 + r5.x;
    r0.x = noise.x;  // CUSTOM
    r9.xy = r6.xy * r2.ww;
    r3.z = dot(r9.xyz, r9.xyz);
    r3.z = rsqrt(r3.z);
    r5.xyz = r9.xyz * r3.zzz;
    r3.z = cmp(r5.z < 0.999899983);
    r6.xyz = float3(0,1,0) * r5.zxy;
    r6.xyz = -r5.yzx * float3(1,0,0) + r6.xyz;
    r5.w = dot(r6.xy, r6.xy);
    r5.w = rsqrt(r5.w);
    r6.xyz = r6.xyz * r5.www;
    r6.xyz = r3.zzz ? r6.xyz : float3(1,0,0);
    r9.xyz = r6.yzx * r5.zxy;
    r9.xyz = r5.yzx * r6.zxy + -r9.xyz;
    r3.z = r5.z * 0.5 + 0.5;
    r5.w = 1 + -r3.z;
    r6.w = dot(-r4.xyz, r3.xyw);
    r6.w = r6.w + r6.w;
    r10.xyz = r3.xyw * -r6.www + -r4.xyz;
    r11.xyzw = cb1[1].xyzw * r2.yyyy;
    r11.xyzw = r2.xxxx * cb1[0].xyzw + r11.xyzw;
    r11.xyzw = r2.zzzz * cb1[2].xyzw + r11.xyzw;
    r11.xyzw = cb1[3].xyzw + r11.xyzw;
    r6.w = rcp(r11.w);
    r12.xyz = r11.xyz * r6.www;
    r11.xy = r0.zz * cb1[30].zw + r11.zw;
    r6.w = rcp(r11.y);
    r6.w = -r11.x * r6.w + r12.z;
    r6.w = 4 * r6.w;
    r11.xy = r12.xy * float2(0.5,-0.5) + float2(0.5,0.5);
    r11.xy = cb0[3].xy * r11.xy;
    r13.xyzw = r0.wwww ? float4(24,1,1,0.0416669995) : float4(8,3,3,0.125);
    r7.w = r0.w ? 0.333333343 : 1;
    // CUSTOM: more steps and rays than the game's 24 x 1 (smooth) and 8 x 3 (rough). Steps must be a multiple of 4.
    // r13 is steps, rays, rays, 1 / steps. r7.w keeps the blur along the ray the same.
    if (reflection_mode.x == 2) {
      r13.xyzw = r0.wwww ? float4(64,1,1,1.0 / 64.0) : float4(16,12,12,1.0 / 16.0);
    } else if (reflection_mode.x == 1) {
      r13.xyzw = r0.wwww ? float4(32,1,1,1.0 / 32.0) : float4(8,6,6,1.0 / 8.0);
    }
    // Smooth surfaces trace one mirror ray. With the game's 24 steps, neighbouring pixels disagree on what it hits.
    if (reflection_mode.z != 0 && r0.w != 0) r13.xyzw = float4(128,1,1,1.0 / 128.0);
    if (any(reflection_mode.xz != 0)) r7.w = 8.0 / r13.x;
    // CUSTOM
    bool custom_mirror = reflection_mode.z != 0 && r0.w != 0;
    float2 custom_surface;
    float2 custom_hit_uv;
    float custom_thickness = 0;
    float custom_inside = 0;
    float custom_strength = 1;
    float2 custom_texel;
    t7.GetDimensions(custom_texel.x, custom_texel.y);
    custom_texel = 1.0 / custom_texel;
    r14.x = r8.y;
    r14.y = r7.x;
    r14.z = r3.x;
    r7.x = r8.z;
    r7.z = r3.y;
    r8.yz = float2(-1,1) * r3.yw;
    r15.xy = float2(0.5,-0.5);
    r15.z = r13.w;
    r11.z = r12.z;
    r16.w = 2;
    r17.z = 3;
    r18.z = 1;
    r19.z = 0;
    r20.w = 1;
    r21.xyzw = float4(0,0,0,0);
    r3.xy = float2(asfloat(0x7f800000),0);  // CUSTOM: infinity, which the decompiler printed as a number
    while (true) {
      r3.w = cmp((uint)r3.y >= (uint)r13.y);
      if (r3.w != 0) break;
      r3.w = (uint)r3.y;
      r3.w = r3.w / r13.z;
      r3.w = r0.x * 1.52587891e-05 + r3.w;
      r3.w = frac(r3.w);
      r8.w = (reversebits((uint)r3.y) ^ noise.y) >> 16;  // CUSTOM: kept in integers
      r8.w = 1.52587891e-05 * r8.w;
      r3.w = 6.28318548 * r3.w;
      r8.w = sqrt(r8.w);
      sincos(r3.w, r22.x, r23.x);
      r23.y = r22.x;
      r22.xy = r23.xy * r8.ww;
      r3.w = -r22.x * r22.x + 1;
      r3.w = sqrt(r3.w);
      r8.w = r22.y * r3.z;
      r22.z = r5.w * r3.w + r8.w;
      r23.xyz = r22.zzz * r9.xyz;
      r23.xyz = r22.xxx * r6.xyz + r23.xyz;
      r3.w = dot(r22.xz, r22.xz);
      r3.w = 1 + -r3.w;
      r3.w = max(0, r3.w);
      r3.w = sqrt(r3.w);
      r22.xyz = r3.www * r5.xyz + r23.xyz;
      r23.xy = r22.xy * r2.ww;
      r23.z = max(0, r22.z);
      r3.w = dot(r23.xyz, r23.xyz);
      r3.w = rsqrt(r3.w);
      r22.xyz = r23.xyz * r3.www;
      r23.x = dot(r22.xyz, r14.xyz);
      r23.y = dot(r22.xyz, r7.xyz);
      r23.z = dot(r22.xyz, r8.xyz);
      r3.w = dot(r4.xyz, r23.xyz);
      r3.w = r3.w + r3.w;
      r22.xyz = r3.www * r23.xyz + -r4.xyz;
      r22.xyz = r0.www ? r10.xyz : r22.xyz;
      r22.xyz = r22.xyz * r0.zzz + r2.xyz;
      r23.xyzw = cb1[1].xyzw * r22.yyyy;
      r23.xyzw = r22.xxxx * cb1[0].xyzw + r23.xyzw;
      r22.xyzw = r22.zzzz * cb1[2].xyzw + r23.xyzw;
      r22.xyzw = cb1[3].xyzw + r22.xyzw;
      r3.w = rcp(r22.w);
      r22.xyz = r22.xyz * r3.www + -r12.xyz;
      r3.w = dot(r22.xy, r22.xy);
      r3.w = sqrt(r3.w);
      r8.w = 0.5 * r3.w;
      r23.xy = r12.xy * r8.ww + r22.xy;
      r23.xy = -r3.ww * float2(0.5,0.5) + abs(r23.xy);
      r23.xy = max(float2(0,0), r23.xy);
      r23.xy = r23.xy / abs(r22.xy);
      r23.xy = float2(1,1) + -r23.xy;
      r3.w = min(r23.x, r23.y);
      r3.w = r3.w / r8.w;
      r22.xyz = r22.xyz * r3.www;
      r3.w = max(abs(r22.z), r6.w);
      r23.xy = cb0[3].xy * r22.xy;
      r22.xy = r23.xy * r13.ww;
      r8.w = r3.w * r13.w;
      // CUSTOM: how thick surfaces count as. It follows the step length, so finer steps would slip behind the player's
      // weapon and leave bright holes. Keep the game's thickness.
      if (reflection_mode.z != 0 && r0.w != 0) r8.w = r3.w / 24.0;
      custom_thickness = r8.w;  // CUSTOM
      r22.xyz = r22.xyz * r15.xyz;
      r23.xyz = r22.xyz * r1.yyy + r11.xyz;
      r9.w = 1;
      r19.x = 0;
      r18.x = 0;
      r16.xyz = float3(0,0,0);
      r10.w = 0;
      r11.w = 0;
      r12.w = 0;
      r14.w = 0;
      r15.w = 0;
      while (true) {
        r17.w = cmp((uint)r15.w >= (uint)r13.x);
        if (r17.w != 0) break;
        r17.w = (uint)r15.w;
        r24.xyzw = float4(1,2,1,1) + r17.wwww;
        r25.xyzw = r24.xyzw * r22.zzxy + r23.zzxy;
        r24.x = t8.SampleLevel(s3_s, r25.zw, r9.w).x;
        r24.yw = r24.yy * r22.xy + r23.xy;
        r24.z = t8.SampleLevel(s3_s, r24.yw, r9.w).x;
        custom_surface = r24.xz;  // CUSTOM
        r24.xy = r25.xy + -r24.xz;
        r24.zw = r8.ww + r24.xy;
        r24.zw = cmp(abs(r24.zw) < r8.ww);
        if (custom_mirror) r24.zw = HitsSurface(r24.xy, custom_surface, r8.w, cb1[65].z);  // CUSTOM
        r18.w = (int)r24.w | (int)r24.z;
        if (r18.w != 0) {
          r18.x = r24.x;
          r16.x = r24.y;
          r10.w = r24.z;
          r11.w = r24.w;
          r14.w = -1;
          break;
        }
        r18.w = r7.w * r1.z + r9.w;
        r25.xyzw = float4(3,4,3,3) + r17.wwww;
        r26.xyzw = r25.xyzw * r22.zzxy + r23.zzxy;
        r25.x = t8.SampleLevel(s3_s, r26.zw, r18.w).x;
        r25.yw = r25.yy * r22.xy + r23.xy;
        r25.z = t8.SampleLevel(s3_s, r25.yw, r18.w).x;
        r9.w = r7.w * r1.z + r18.w;
        custom_surface = r25.xz;  // CUSTOM
        r25.xy = r26.xy + -r25.xz;
        r25.zw = r8.ww + r25.xy;
        r25.zw = cmp(abs(r25.zw) < r8.ww);
        if (custom_mirror) r25.zw = HitsSurface(r25.xy, custom_surface, r8.w, cb1[65].z);  // CUSTOM
        r17.w = (int)r25.w | (int)r25.z;
        if (r17.w != 0) {
          r16.yz = r25.xy;
          r18.x = r24.x;
          r16.x = r24.y;
          r10.w = r24.z;
          r11.w = r24.w;
          r12.w = r25.z;
          r14.w = -1;
          break;
        }
        r16.yz = r25.xy;
        r12.w = r25.z;
        r14.w = r17.w;
        r19.x = r16.z;
        r15.w = (int)r15.w + 4;
        r18.x = r24.x;
        r16.x = r24.y;
        r10.w = r24.z;
        r11.w = r24.w;
      }
      if (r14.w != 0) {
        r17.xy = r16.yz;
        r17.xyw = r12.www ? r16.xyw : r17.xyz;
        r18.y = r16.x;
        r17.xyw = r11.www ? r18.xyz : r17.xyw;
        r19.y = r18.x;
        r17.xyw = r10.www ? r19.xyz : r17.xyw;
        r3.w = (uint)r15.w;
        r3.w = r17.w + r3.w;
        r8.w = r17.x + -r17.y;
        r8.w = saturate(r17.x / r8.w);
        // CUSTOM
        if (custom_mirror) {
          custom_inside = StepsInside(r17.x, r8.w, custom_thickness, r22.xy);
          custom_strength = HitStrength(r17.y, (r3.w + 1) * r22.z + r23.z, custom_thickness, cb1[65].z);
        }
        r3.w = r8.w + r3.w;
        r3.w += custom_inside;  // CUSTOM
        r17.xyw = r22.xyz * r3.www + r23.xyz;
        r17.xy = cb0[3].zw * r17.xy;
        r17.xy = r17.xy * float2(2,-2) + float2(-1,1);
        r18.yw = cb1[66].xy * r17.xy;
        r17.xy = r17.xy * cb1[66].xy + cb1[66].wz;
        r18.yw = r18.yw / cb1[66].xy;
        r3.w = r17.w * cb1[65].x + cb1[65].y;
        r8.w = r17.w * cb1[65].z + -cb1[65].w;
        r8.w = 1 / r8.w;
        r3.w = r8.w + r3.w;
        r19.yw = r18.yw * r3.ww;
        r22.xyz = cb1[53].xyz * r19.www;
        r22.xyz = r19.yyy * cb1[52].xyz + r22.xyz;
        r22.xyz = r3.www * cb1[54].xyz + r22.xyz;
        r22.xyz = cb1[55].xyz + r22.xyz;
        r22.xyz = -r22.xyz + r2.xyz;
        r3.w = dot(r22.xyz, r22.xyz);
        r3.x = min(r3.x, r3.w);
        r22.xyz = cb1[123].xyw * r18.www;
        r22.xyz = r18.yyy * cb1[122].xyw + r22.xyz;
        r22.xyz = r17.www * cb1[124].xyw + r22.xyz;
        r22.xyz = cb1[125].xyw + r22.xyz;
        r19.yw = r22.xy / r22.zz;
        custom_hit_uv = r17.xy;  // CUSTOM
        r17.xy = t1.SampleLevel(s0_s, r17.xy, 0).xy;
        r3.w = cmp(0 < r17.x);
        r17.xy = r17.xy * float2(4.00801611,4.00801611) + float2(-2.00397754,-2.00397754);
        r17.xy = r18.yw + -r17.xy;
        r17.xy = r3.ww ? r17.xy : r19.yw;
        r19.yw = r17.xy * cb0[4].xy + cb0[4].zw;
        r18.yw = saturate(abs(r18.yw) * float2(5,5) + float2(-4,-4));
        r3.w = dot(r18.yw, r18.yw);
        r3.w = 1 + -r3.w;
        r3.w = max(0, r3.w);
        r17.xy = saturate(abs(r17.xy) * float2(5,5) + float2(-4,-4));
        r8.w = dot(r17.xy, r17.xy);
        r8.w = 1 + -r8.w;
        r8.w = max(0, r8.w);
        r3.w = min(r8.w, r3.w);
        r3.w *= custom_strength;  // CUSTOM
        if (r4.w != 0) {
          r21.w = r21.w + r3.w;
        } else {
          r8.w = t7.SampleLevel(s2_s, r19.yw, 0).w;
          // CUSTOM: the mask covers this frame's view, which fills only part of its texture with upscaling. The game
          // reads it where the color was last frame, in a texture the view fills, and so drops the wrong reflections.
          if (reflection_mode.w != 0) r8.w = VisibleLastFrame(t7, s2_s, custom_hit_uv, custom_texel);
          r8.w = cmp(r8.w < 0.99000001);
          r8.w = r8.w ? 0 : 1;
          r17.xyw = t6.SampleLevel(s1_s, r19.yw, 0).xyz;
          r17.xyw = min(float3(0,0,0), -r17.xyw);
          r20.xyz = -r17.xyw;
          r22.xyzw = r20.xyzw * r3.wwww;
          r3.w = dot(r22.xyz, float3(0.300000012,0.589999974,0.109999999));
          r3.w = 1 + r3.w;
          r3.w = rcp(r3.w);
          r22.xyz = r22.xyz * r3.www;
          r21.xyzw = r22.xyzw * r8.wwww + r21.xyzw;
        }
      }
      r3.y = (int)r3.y + 1;
    }
    r0.xyzw = r21.xyzw / r13.zzzz;
    r1.y = dot(r0.xyz, float3(0.300000012,0.589999974,0.109999999));
    r1.y = 1 + -r1.y;
    r1.y = rcp(r1.y);
    r0.xyz = r1.yyy * r0.xyz;
    r1.y = cmp(r3.x == asfloat(0x7f800000));
    r1.y = r1.y ? -1 : r3.x;
    r1.xz = saturate(r1.xw);
    r2.xyz = r1.zzz * r0.xyz;
    r0.x = max(cb0[2].y, r1.w);
    r0.x = min(r1.x, r0.x);
    r2.w = r0.w * r0.x;
    r0.xyzw = cb0[1].xxxx * r2.xyzw;
    o0.xyz = cb0[2].zzz * r0.xyz;
    r0.x = cmp(0 < r1.y);
    r0.y = sqrt(r1.y);
    r0.y = min(65504, r0.y);
    o1.xyzw = r0.xxxx ? r0.yyyy : r1.yyyy;
    o0.w = r0.w;
  } else {
    o0.xyzw = float4(0,0,0,0);
  }
  return;
}
