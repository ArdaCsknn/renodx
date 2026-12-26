/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <d3d12.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>

#include <include/reshade.hpp>

#include "../../utils/log.hpp"
#include "./bindings.hpp"
#include "./fast-noise/fast_noise_ea.h"

// Gives the replaced reflection shaders more input without touching the game's root signatures:
// their first constant buffer is swapped, for one draw, for a larger copy that ends in our own data.
namespace deadisland2_rt::reflection_input {

inline float quality = 0.f;
inline float fast_noise = 1.f;
inline float fix_dither = 0.f;
inline float fix_noise = 1.f;
inline float fix_missing = 1.f;

// Matches cb0 in reflections.hlsli.
struct Constants {
  std::array<uint32_t, 20> game;  // The shaders read cb0[0] to cb0[4].
  std::array<uint32_t, 36> unused;
  std::array<uint32_t, 4> frame;  // x: use it. y: a count that does not repeat.
  std::array<uint32_t, 4> mode;
  std::array<uint8_t, 128 * 128 * 2> noise;
};
static_assert(sizeof(Constants) == 33024 && sizeof(Constants) % D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT == 0);

inline constexpr size_t DDS_HEADER = 148;
inline constexpr uint32_t NOISE_SLICES = 32;
static_assert(__fast_noise_ea.size() == DDS_HEADER + (NOISE_SLICES * sizeof(Constants::noise)));

inline constexpr uint32_t COPIES = 16;  // More than the reflection draws the GPU can have waiting.

inline std::mutex mutex;
inline reshade::api::device* owner = nullptr;
inline reshade::api::resource buffer = {0};
inline Constants* copies = nullptr;
inline uint32_t next_copy = 0;
inline std::atomic_uint32_t frame = 0;

inline thread_local uint32_t replaced_parameter = 0;

inline void OnPresent(
    reshade::api::command_queue*, reshade::api::swapchain*, const reshade::api::rect*, const reshade::api::rect*,
    uint32_t, const reshade::api::rect*) {
  frame.fetch_add(1, std::memory_order_relaxed);
}

inline void OnDestroyDevice(reshade::api::device* device) {
  const std::scoped_lock lock(mutex);
  if (device != owner) return;
  device->destroy_resource(buffer);
  buffer = {0};
  copies = nullptr;
  owner = nullptr;
}

inline void Push(reshade::api::command_list* cmd_list, const reshade::api::buffer_range& range) {
  cmd_list->push_descriptors(
      reshade::api::shader_stage::all_graphics, bindings::graphics.layout, replaced_parameter,
      {.count = 1, .type = reshade::api::descriptor_type::constant_buffer, .descriptors = &range});
}

// Returns why the swap was not possible, or nullptr.
inline const char* TryBind(reshade::api::command_list* cmd_list) {
  const auto& root = bindings::graphics;
  if (root.cmd_list != cmd_list) return "no constant buffers were seen on this command list";
  const auto parameter = bindings::FindBuffer(root, reshade::api::shader_stage::pixel, 0);
  if (!parameter.has_value()) return "the pixel shader's first constant buffer is not a bound root parameter";
  std::array<uint32_t, 20> game;
  if (!bindings::ReadBuffer(root.buffers[*parameter], 0, sizeof(game), &game)) return "the game's constant buffer is not readable";

  const std::scoped_lock lock(mutex);
  auto* device = cmd_list->get_device();
  if (owner == nullptr) {
    const reshade::api::resource_desc desc(
        sizeof(Constants) * COPIES, reshade::api::memory_heap::cpu_to_gpu, reshade::api::resource_usage::constant_buffer);
    if (device->create_resource(desc, nullptr, reshade::api::resource_usage::cpu_access, &buffer)) {
      owner = device;
      const D3D12_RANGE none = {};
      if (FAILED(reinterpret_cast<ID3D12Resource*>(buffer.handle)->Map(0, &none, reinterpret_cast<void**>(&copies)))) copies = nullptr;
    }
  }
  if (owner != device || copies == nullptr) return "the replacement buffer could not be created";
  const uint32_t index = next_copy++ % COPIES;
  auto& copy = copies[index];
  copy.game = game;
  copy.mode = {static_cast<uint32_t>(quality), (fast_noise != 0.f ? 1u : 0u), (fix_dither != 0.f ? 1u : 0u), (fix_missing != 0.f ? 1u : 0u)};
  const uint32_t current_frame = frame.load(std::memory_order_relaxed);
  copy.frame = {(fix_noise != 0.f ? 1u : 0u), current_frame, 0u, 0u};
  const size_t slice = current_frame % NOISE_SLICES;
  std::memcpy(copy.noise.data(), __fast_noise_ea.data() + DDS_HEADER + (slice * sizeof(copy.noise)), sizeof(copy.noise));

  replaced_parameter = *parameter;
  Push(cmd_list, {.buffer = buffer, .offset = index * sizeof(Constants), .size = sizeof(Constants)});
  return nullptr;
}

inline bool IsActive() { return quality != 0.f || fast_noise != 0.f || fix_dither != 0.f || fix_noise != 0.f || fix_missing != 0.f; }

inline bool Bind(reshade::api::command_list* cmd_list) {
  const char* error = TryBind(cmd_list);
  if (error == nullptr) return true;
  static std::once_flag logged;
  std::call_once(logged, [error] { renodx::utils::log::w("deadisland2-rt: keeping the game's reflection shader, ", error, "."); });
  return false;
}

inline void Restore(reshade::api::command_list* cmd_list) { Push(cmd_list, bindings::graphics.buffers[replaced_parameter]); }

inline void Use(DWORD reason) {
  bindings::Use(reason);
  if (reason == DLL_PROCESS_ATTACH) {
    reshade::register_event<reshade::addon_event::present>(OnPresent);
    reshade::register_event<reshade::addon_event::destroy_device>(OnDestroyDevice);
  } else if (reason == DLL_PROCESS_DETACH) {
    reshade::unregister_event<reshade::addon_event::present>(OnPresent);
    reshade::unregister_event<reshade::addon_event::destroy_device>(OnDestroyDevice);
  }
}

}  // namespace deadisland2_rt::reflection_input
