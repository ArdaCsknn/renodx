// Puts the upscaled color of a menu's character over the game's, and keeps the game's transparency mask.
Texture2D<float4> upscaled : register(t0);
RWTexture2D<float4> output : register(u0);

cbuffer Constants : register(b0) {
  uint2 size;
  uint keep_edges;
};

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID) {
  if (any(id.xy >= size)) return;
  const float4 game = output[id.xy];
  float3 color = upscaled[id.xy].rgb;
  if (keep_edges != 0) {
    // DLSS lets the empty background eat into the outline, which the game's mask still counts as the character.
    // The game's own color matches its mask there. Use it on the outline, and half of it one pixel further in.
    float2 near_range = game.a;
    float2 far_range = game.a;
    for (int y = -2; y <= 2; ++y) {
      for (int x = -2; x <= 2; ++x) {
        const int2 position = clamp(int2(id.xy) + int2(x, y), 0, int2(size) - 1);
        const float mask = output[position].a;
        far_range = float2(min(far_range.x, mask), max(far_range.y, mask));
        if (max(abs(x), abs(y)) <= 1) near_range = float2(min(near_range.x, mask), max(near_range.y, mask));
      }
    }
    const float2 edge = saturate(4 * float2(near_range.y - near_range.x, far_range.y - far_range.x));
    color = lerp(color, game.rgb, max(edge.x, 0.5 * edge.y));
  }
  output[id.xy] = float4(color, game.a);
}
