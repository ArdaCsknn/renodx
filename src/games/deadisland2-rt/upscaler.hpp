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
#include "./character_image.hpp"
#include "./console_variables.hpp"
#include "./fsr2_api.hpp"
#include "./upscaling.hpp"

// Hooks the game's FSR2 calls: records their inputs and hands them to the chosen upscaler.
namespace deadisland2_rt::upscaler {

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
  const char* replaces;  // The game's pass that got these inputs.
  int32_t result;
  upscaling::Backend backend;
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
inline fsr2::UpscaleRatioFunction original_upscale_ratio = nullptr;
inline std::mutex mutex;
inline std::deque<Record> records;
inline uint64_t sequence = 0;

inline void AddRecord(const fsr2::ContextHeader& header, const fsr2::DispatchDescription& description, int32_t result,
                      upscaling::Backend backend, const char* replaces) {
  if (enabled == 0.f) return;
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
  const std::scoped_lock lock(mutex);
  if (records.size() == MAX_RECORDS) records.pop_front();
  records.push_back({
      .sequence = sequence++,
      .replaces = replaces,
      .result = result,
      .backend = backend,
      .context_flags = header.flags,
      .max_render_size = header.max_render_size,
      .display_size = header.display_size,
      .render_size = description.render_size,
      .jitter_offset = description.jitter_offset,
      .motion_vector_scale = description.motion_vector_scale,
      .enable_sharpening = description.enable_sharpening,
      .sharpness = description.sharpness,
      .frame_time_delta = description.frame_time_delta,
      .pre_exposure = description.pre_exposure,
      .reset = description.reset,
      .camera_near = description.camera_near,
      .camera_far = description.camera_far,
      .camera_fov_vertical = description.camera_fov_vertical,
      .inputs = {
          input("color", description.color),
          input("depth", description.depth),
          input("motionVectors", description.motion_vectors),
          input("exposure", description.exposure),
          input("reactive", description.reactive),
          input("transparencyAndComposition", description.transparency_and_composition),
          input("output", description.output),
      },
  });
}

inline int32_t OnDispatch(void* context, const fsr2::DispatchDescription* description) {
  auto backend = upscaling::Backend::FSR2;
  const int32_t result = upscaling::Dispatch(context, description, original_dispatch, &backend);
  if (context != nullptr && description != nullptr) {
    AddRecord(*static_cast<const fsr2::ContextHeader*>(context), *description, result, backend, "FSR2");
  }
  return result;
}

// Not part of the dispatch, which only happens while the game's FSR2 is on.
inline void OnPresent(reshade::api::command_queue* queue, reshade::api::swapchain* swapchain, const reshade::api::rect* source,
                      const reshade::api::rect* destination, uint32_t dirty_count, const reshade::api::rect* dirty) {
  if (queue->get_device()->get_api() != reshade::api::device_api::d3d12) return;
  upscaling::SettleCustomPercentage();
  console_variables::render_percentage = upscaling::RenderPercentage();
  console_variables::Apply();
  upscaling::OnPresent(queue, swapchain, source, destination, dirty_count, dirty);
}

// The game divides its render resolution by this ratio.
inline float OnGetUpscaleRatio(uint32_t quality_mode) {
  if (upscaling::RendersAtFullResolution()) return upscaling::native_ratio;
  return original_upscale_ratio(quality_mode);
}

inline std::vector<Record> CopyRecords(size_t count) {
  const std::scoped_lock lock(mutex);
  return {records.end() - static_cast<ptrdiff_t>((std::min)(count, records.size())), records.end()};
}

inline void Install() {
  const std::array exports = {
      renodx::utils::detour::Export("ffxFsr2ContextDispatch", &original_dispatch, &OnDispatch),
      renodx::utils::detour::Export("ffxFsr2GetUpscaleRatioFromQualityMode", &original_upscale_ratio, &OnGetUpscaleRatio),
  };
  const auto result = renodx::utils::detour::Install(GetModuleHandleW(nullptr), exports);
  if (result.Complete()) {
    renodx::utils::log::i("deadisland2-rt: FSR2 hooks installed.");
  } else {
    renodx::utils::log::e("deadisland2-rt: FSR2 hooks failed, missing=", result.missing,
                          " error=", result.error.message());
  }
}

inline void Uninstall() {
  std::vector<renodx::utils::detour::Function> functions;
  if (original_dispatch != nullptr) functions.emplace_back(&original_dispatch, &OnDispatch);
  if (original_upscale_ratio != nullptr) functions.emplace_back(&original_upscale_ratio, &OnGetUpscaleRatio);
  if (functions.empty()) return;
  renodx::utils::detour::Uninstall(functions);
  original_dispatch = nullptr;
  original_upscale_ratio = nullptr;
}

}  // namespace deadisland2_rt::upscaler
