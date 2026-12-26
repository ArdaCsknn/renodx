// Motion from this frame to the previous one, in texture coordinates, for every rendered pixel.
// The game's TAA works this out per pixel instead of storing it: camera motion from depth, and the velocity
// texture where an object moves on its own.
Texture2D<float> depth : register(t0);
Texture2D<float2> velocity : register(t1);
RWTexture2D<float2> motion : register(u0);

cbuffer Constants : register(b0) {
  float4 clip_to_previous_clip[4];
  uint2 size;
};

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID) {
  if (any(id.xy >= size)) return;
  const float2 position = ((id.xy + 0.5f) / size) * float2(2.f, -2.f) + float2(-1.f, 1.f);
  const float4 previous = position.x * clip_to_previous_clip[0] + position.y * clip_to_previous_clip[1]
                          + depth[id.xy] * clip_to_previous_clip[2] + clip_to_previous_clip[3];
  float2 moved = position - previous.xy / previous.w;

  // Zero means nothing was drawn here. The numbers undo the engine's packing.
  const float2 encoded = velocity[id.xy];
  if (encoded.x > 0.f) moved = encoded * 4.008016f - 2.003978f;

  motion[id.xy] = moved * float2(-0.5f, 0.5f);
}
