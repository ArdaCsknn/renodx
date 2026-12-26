/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <Windows.h>

#include <array>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include <include/reshade.hpp>

#include "../../utils/detour.hpp"
#include "../../utils/log.hpp"
#include "./fsr2_api.hpp"

// Records what the game passes to FSR2. It never changes a dispatch.
namespace deadisland2_rt::upscaler_probe {

struct Input {
  const char* role;
  std::wstring name;
  uint64_t handle;
  uint32_t surface_format;
  uint32_t width;
  uint32_t height;
  uint32_t state;
};

struct Record {
  uint64_t sequence;
  int32_t result;
  uint32_t context_flags;
  fsr2::Size max_render_size;
  fsr2::Size display_size;
  fsr2::Size render_size;
  fsr2::Float2 jitter_offset;
  fsr2::Float2 motion_vector_scale;
  bool enable_sharpening;
  float sharpness;
  float frame_time_delta;
  float pre_exposure;
  bool reset;
  float camera_near;
  float camera_far;
  float camera_fov_vertical;
  std::array<Input, 7> inputs;
};

inline constexpr size_t MAX_RECORDS = 64;

inline float enabled = 1.f;
inline fsr2::DispatchFunction original_dispatch = nullptr;
inline std::mutex mutex;
inline std::deque<Record> records;
inline uint64_t sequence = 0;

inline int32_t OnDispatch(void* context, const fsr2::DispatchDescription* description) {
  const int32_t result = original_dispatch(context, description);
  if (enabled == 0.f || context == nullptr || description == nullptr) return result;

  const auto input = [](const char* role, const fsr2::Resource& resource) {
    return Input{
        .role = role,
        .name = std::wstring(resource.name, wcsnlen(resource.name, std::size(resource.name))),
        .handle = reinterpret_cast<uint64_t>(resource.resource),
        .surface_format = resource.surface_format,
        .width = resource.width,
        .height = resource.height,
        .state = resource.state,
    };
  };
  const auto* header = static_cast<const fsr2::ContextHeader*>(context);
  const std::scoped_lock lock(mutex);
  if (records.size() == MAX_RECORDS) records.pop_front();
  records.push_back({
      .sequence = sequence++,
      .result = result,
      .context_flags = header->flags,
      .max_render_size = header->max_render_size,
      .display_size = header->display_size,
      .render_size = description->render_size,
      .jitter_offset = description->jitter_offset,
      .motion_vector_scale = description->motion_vector_scale,
      .enable_sharpening = description->enable_sharpening,
      .sharpness = description->sharpness,
      .frame_time_delta = description->frame_time_delta,
      .pre_exposure = description->pre_exposure,
      .reset = description->reset,
      .camera_near = description->camera_near,
      .camera_far = description->camera_far,
      .camera_fov_vertical = description->camera_fov_vertical,
      .inputs = {
          input("color", description->color),
          input("depth", description->depth),
          input("motionVectors", description->motion_vectors),
          input("exposure", description->exposure),
          input("reactive", description->reactive),
          input("transparencyAndComposition", description->transparency_and_composition),
          input("output", description->output),
      },
  });
  return result;
}

inline std::vector<Record> CopyRecords(size_t count) {
  const std::scoped_lock lock(mutex);
  return {records.end() - static_cast<ptrdiff_t>((std::min)(count, records.size())), records.end()};
}

inline void Install() {
  const std::array exports = {
      renodx::utils::detour::Export("ffxFsr2ContextDispatch", &original_dispatch, &OnDispatch),
  };
  const auto result = renodx::utils::detour::Install(GetModuleHandleW(nullptr), exports);
  if (result.Complete()) {
    renodx::utils::log::i("deadisland2-rt: FSR2 dispatch hook installed.");
  } else {
    renodx::utils::log::e("deadisland2-rt: FSR2 dispatch hook failed, missing=", result.missing,
                          " error=", result.error.message());
  }
}

inline void Uninstall() {
  if (original_dispatch == nullptr) return;
  renodx::utils::detour::Uninstall(std::array{
      renodx::utils::detour::Function(&original_dispatch, &OnDispatch),
  });
  original_dispatch = nullptr;
}

}  // namespace deadisland2_rt::upscaler_probe
