// What the addon binds in place of the game's cb0: the game's values, this mod's mode, and one slice of FAST noise.
cbuffer cb0 : register(b0)
{
  float4 cb0[14];
  uint4 reflection_frame;         // x: use a frame count that does not repeat. y: that count.
  uint4 reflection_mode;          // x: 0 game, 1 medium, 2 high quality. y: use FAST noise. z: fix dither.
                                  // w: fix missing reflections.
  uint4 fast_noise_texels[2048];  // 128 x 128, two bytes each.
}

// Whether a reflected point was visible last frame. The jitter marks one pixel lines along outlines as hidden in some
// frames, which makes reflections of edges blink, so only areas wider than that count.
float VisibleLastFrame(Texture2D<float4> mask, SamplerState mask_sampler, float2 uv, float2 texel)
{
  float visible = mask.SampleLevel(mask_sampler, uv, 0).w;
  [unroll] for (uint i = 0; i < 4; ++i) {
    float2 offset = float2(i & 1, i >> 1) * 3.0 - 1.5;
    visible = max(visible, mask.SampleLevel(mask_sampler, uv + offset * texel, 0).w);
  }
  return visible;
}

// Whether two samples of a mirror ray are inside a surface: behind its front, but by less than twice the thickness.
// The game's thickness, 1/24 of the ray, makes rays that pass behind an object hit it, on and off with every jitter.
// Only the player's hands and weapon still need it: without a hit there, they leave bright holes.
float2 SurfaceThickness(float2 surface_depth, float thickness, float depth_scale)
{
  return thickness * (surface_depth * depth_scale > 1.0 / 120.0 ? 1.0 : 24.0 / 40.0);  // 120 cm
}

float2 HitsSurface(float2 distance, float2 surface_depth, float thickness, float depth_scale)
{
  float2 thicknesses = SurfaceThickness(surface_depth, thickness, depth_scale);
  return -(float2)(abs(distance + thicknesses) < thicknesses);
}

// Fades out hits near the far limit of the thickness, where the jitter would switch them on and off.
float HitStrength(float distance, float ray_depth, float thickness, float depth_scale)
{
  float limit = 2.0 * SurfaceThickness(ray_depth - distance, thickness, depth_scale).x;
  if (limit >= 2.0 * thickness) return 1;  // Hands and weapon: a faded hit would let the bright hole through.
  return saturate((limit + distance) / (0.5 * limit));
}

// Extra steps for the color of a mirror ray's hit. A ray that reaches an object from open space hits its outline, and
// there the jitter picks the object's color in one frame and the background's in the next. Move just inside the object.
float StepsInside(float distance_before, float refined_step, float thickness, float2 step_uv)
{
  const float HIZ_TEXELS = 1.5;  // The depth used for tracing is at half resolution and grows objects by up to a texel.
  if (distance_before <= thickness) return 0;
  return 1.0 - refined_step + HIZ_TEXELS / max(length(step_uv * 1024.0), 0.25);
}

float2 FastNoise(uint2 pixel) {
  pixel &= 127;
  uint index = pixel.y * 128 + pixel.x;
  uint texels = fast_noise_texels[index >> 3][(index >> 1) & 3] >> ((index & 1) * 16);
  return (float2(texels & 255, (texels >> 8) & 255) + 0.5) / 256.0;
}
