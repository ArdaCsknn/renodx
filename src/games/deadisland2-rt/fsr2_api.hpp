/*
 * SPDX-License-Identifier: MIT
 *
 * Structure layouts from AMD FidelityFX FSR2 v2.1.2 (ffx_types.h, ffx_fsr2.h).
 * Copyright (c) 2022-2023 Advanced Micro Devices, Inc. MIT License.
 */

#pragma once

#include <cstddef>
#include <cstdint>

// The game links FSR2 statically and exports its API by name.
namespace deadisland2_rt::fsr2 {

struct Float2 {
  float x;
  float y;
};

struct Size {
  uint32_t width;
  uint32_t height;
};

struct Resource {
  void* resource;  // ID3D12Resource*
  wchar_t name[64];
  uint32_t type;
  uint32_t surface_format;
  uint32_t width;
  uint32_t height;
  uint32_t depth;
  uint32_t mip_count;
  uint32_t flags;
  uint32_t state;
  bool is_depth;
  uint64_t descriptor_data;
};

struct DispatchDescription {
  void* command_list;  // ID3D12GraphicsCommandList*
  Resource color;
  Resource depth;
  Resource motion_vectors;
  Resource exposure;
  Resource reactive;
  Resource transparency_and_composition;
  Resource output;
  Float2 jitter_offset;
  Float2 motion_vector_scale;
  Size render_size;
  bool enable_sharpening;
  float sharpness;
  float frame_time_delta;
  float pre_exposure;
  bool reset;
  float camera_near;
  float camera_far;
  float camera_fov_vertical;
};

// Leading fields of FfxFsr2ContextDescription, which the context starts with.
struct ContextHeader {
  uint32_t flags;
  Size max_render_size;
  Size display_size;
};

// Offsets read by the game's own code: ffxGetResourceDX12 fills a 0xB8-byte resource, and
// ffxFsr2ContextDispatch compares the render size at 0x520 with the context's at 0x4.
static_assert(sizeof(Resource) == 0xB8);
static_assert(offsetof(Resource, width) == 0x90);
static_assert(offsetof(Resource, state) == 0xA4);
static_assert(offsetof(DispatchDescription, render_size) == 0x520);
static_assert(offsetof(ContextHeader, max_render_size) == 0x4);

using DispatchFunction = int32_t (*)(void* context, const DispatchDescription* description);

}  // namespace deadisland2_rt::fsr2
