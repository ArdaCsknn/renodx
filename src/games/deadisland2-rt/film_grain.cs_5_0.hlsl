#include "../../shaders/effects.hlsl"

// Scene color after upscaling, before the game's bloom and tonemapping.
RWTexture2D<float4> scene : register(u0);

cbuffer Constants : register(b0) {
  uint2 size;
  float strength;
  float seed;
};

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID) {
  if (any(id.xy >= size)) return;
  float4 color = scene[id.xy];
  color.rgb = renodx::effects::ApplyFilmGrain(color.rgb, (id.xy + 0.5f) / size, seed, strength);
  scene[id.xy] = color;
}
