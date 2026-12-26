/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <d3d12.h>
#include <profileapi.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <concepts>
#include <cstdint>
#include <utility>

#include <include/reshade.hpp>

#include "../../utils/command_action.hpp"
#include "../../utils/log.hpp"
#include "./bindings.hpp"
#include "./console_variables.hpp"
#include "./fsr2_api.hpp"
#include "./upscaler.hpp"
#include "./upscaling.hpp"

// Runs the chosen upscaler in place of the game's own TAA, which it uses while its FSR2 is off.
namespace deadisland2_rt::temporal_aa {

struct Shader {
  uint32_t hash;
  const char* name;
  bool character = false;  // Draws the character of a menu, with a transparency mask the upscalers cannot make.
  std::atomic_uint64_t draws = 0;     // Times the game ran it.
  std::atomic_uint64_t replaced = 0;  // Times an upscaler's image was used instead.
  fsr2::ContextHeader context = {};   // Its address stands for this pass's history.
  int64_t last_ticks = 0;
};

// The same inputs in the same registers. The second also upsamples, and runs when the render resolution is lower.
inline std::array<Shader, 3> shaders = {{
    {.hash = 0xA1FFD781, .name = "temporalAa"},
    {.hash = 0x90BD6584, .name = "temporalAaUpsampling"},
    {.hash = 0xB82D883C, .name = "temporalAaCharacter", .character = true},
}};

// The parts of both constant buffers that are used, at the registers the shaders read them from.
struct PassConstants {
  static constexpr uint64_t FLAGS = 0;              // z: camera cut.
  static constexpr uint64_t INPUT_RECT = 20 * 16;   // Integer pixels: first and last.
  static constexpr uint64_t OUTPUT_RECT = 24 * 16;  // Pixels: first and one past the last.
};

struct ViewConstants {
  static constexpr uint64_t FIRST = 122 * 16;
  std::array<float, 16> clip_to_previous_clip;  // 122
  std::array<float, 4> jitter;                  // 126: this frame's and the last one's, in clip space.
  std::array<float, 4> unused_0;
  std::array<float, 4> field_of_view;  // 128: horizontal and vertical radians.
  std::array<float, 20> unused_1;
  std::array<float, 4> exposure;  // 134: y is the pre-exposure.
};
static_assert(sizeof(ViewConstants) == (134 - 122 + 1) * 16);

inline fsr2::Resource Describe(ID3D12Resource* resource, const wchar_t* name, uint32_t state) {
  fsr2::Resource result = {.resource = resource, .state = state};
  if (resource == nullptr) return result;
  const auto desc = resource->GetDesc();
  wcsncpy_s(result.name, name, _TRUNCATE);
  result.width = static_cast<uint32_t>(desc.Width);
  result.height = desc.Height;
  return result;
}

inline float FrameSeconds(int64_t* last) {
  LARGE_INTEGER now;
  LARGE_INTEGER frequency;
  QueryPerformanceCounter(&now);
  QueryPerformanceFrequency(&frequency);
  const auto ticks = now.QuadPart - std::exchange(*last, now.QuadPart);
  return std::clamp(static_cast<float>(ticks) / static_cast<float>(frequency.QuadPart), 0.001f, 0.1f);
}

// Returns why the pass could not be replaced, or nullptr once an upscaler wrote its output.
inline const char* TryReplace(reshade::api::command_list* cmd_list, Shader* shader) {
  if (const char* error = bindings::CheckCompute(cmd_list); error != nullptr) return error;
  const auto& root = bindings::compute;
  const auto pass_buffer = bindings::FindBuffer(root, reshade::api::shader_stage::compute, 0);
  const auto view_buffer = bindings::FindBuffer(root, reshade::api::shader_stage::compute, 1);
  std::array<uint32_t, 4> flags;
  std::array<int32_t, 4> input_rect;
  std::array<float, 4> output_rect;
  ViewConstants view;
  if (!pass_buffer.has_value() || !view_buffer.has_value()) return "its constant buffers were not found";
  if (!bindings::ReadBuffer(root.buffers[*pass_buffer], PassConstants::FLAGS, sizeof(flags), &flags)
      || !bindings::ReadBuffer(root.buffers[*pass_buffer], PassConstants::INPUT_RECT, sizeof(input_rect), &input_rect)
      || !bindings::ReadBuffer(root.buffers[*pass_buffer], PassConstants::OUTPUT_RECT, sizeof(output_rect), &output_rect)
      || !bindings::ReadBuffer(root.buffers[*view_buffer], ViewConstants::FIRST, sizeof(view), &view)) {
    return "its constants are not readable";
  }
  if (input_rect[0] != 0 || input_rect[1] != 0 || output_rect[0] != 0.f || output_rect[1] != 0.f) return "its view does not start at the corner";
  const fsr2::Size render_size = {.width = static_cast<uint32_t>(input_rect[2] + 1), .height = static_cast<uint32_t>(input_rect[3] + 1)};
  const fsr2::Size display_size = {.width = static_cast<uint32_t>(output_rect[2]), .height = static_cast<uint32_t>(output_rect[3])};
  if (render_size.width < 64 || render_size.height < 64 || render_size.width > display_size.width || render_size.height > display_size.height
      || display_size.width > 16384 || display_size.height > 16384) return "its sizes are not usable";

  auto* device = cmd_list->get_device();
  const auto read = [device](uint32_t slot) {
    return bindings::FindComputeTexture(device, reshade::api::descriptor_type::texture_shader_resource_view, slot);
  };
  auto* exposure = read(0);
  auto* color = read(1);
  auto* depth = read(2);
  auto* velocity = read(3);
  auto* output = bindings::FindComputeTexture(device, reshade::api::descriptor_type::texture_unordered_access_view, 0);
  if (exposure == nullptr) return "its exposure texture was not found";
  if (color == nullptr) return "its color texture was not found";
  if (depth == nullptr) return "its depth texture was not found";
  if (velocity == nullptr) return "its velocity texture was not found";
  if (output == nullptr) return "its output texture was not found";
  const auto covers = [](ID3D12Resource* resource, const fsr2::Size& size) {
    const auto desc = resource->GetDesc();
    return desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE2D && desc.Width >= size.width && desc.Height >= size.height;
  };
  if (!covers(color, render_size) || !covers(depth, render_size) || !covers(velocity, render_size) || !covers(output, display_size)) {
    return "its textures are smaller than its view";
  }

  // The states the engine puts them in for this pass, in the numbering of the game's FSR2.
  constexpr uint32_t WRITABLE = 1;
  constexpr uint32_t READABLE = 2;
  shader->context = {
      .flags = fsr2::FLAG_HDR | fsr2::FLAG_DEPTH_INVERTED,
      .max_render_size = display_size,
      .display_size = display_size,
  };
  fsr2::DispatchDescription description = {
      .color = Describe(color, L"SceneColor", READABLE),
      .depth = Describe(depth, L"SceneDepth", READABLE),
      .exposure = Describe(exposure, L"EyeAdaptation", READABLE),
      .output = Describe(output, L"TemporalAA", WRITABLE),
      // Clip space spans two units and points up. Pixels point down.
      .jitter_offset = {.x = view.jitter[0] * 0.5f * static_cast<float>(render_size.width),
                        .y = view.jitter[1] * -0.5f * static_cast<float>(render_size.height)},
      .motion_vector_scale = {.x = static_cast<float>(render_size.width), .y = static_cast<float>(render_size.height)},
      .render_size = render_size,
      .frame_time_delta = FrameSeconds(&shader->last_ticks),
      .pre_exposure = view.exposure[1],
      .reset = flags[2] != 0,
      .camera_fov_vertical = view.field_of_view[1],
  };
  description.output.width = display_size.width;
  description.output.height = display_size.height;
  const motion_vectors::Inputs motion = {
      .depth = depth,
      .velocity = velocity,
      .clip_to_previous_clip = view.clip_to_previous_clip,
      .render_size = render_size,
      .display_size = display_size,
  };

  auto backend = upscaling::Backend::FSR2;
  auto* list = reinterpret_cast<ID3D12GraphicsCommandList*>(cmd_list->get_native());
  const bool succeeded = shader->character ? upscaling::ReplaceCharacter(list, shader->context, &description, motion, &backend)
                                           : upscaling::ReplaceTemporalAa(list, shader->context, &description, motion, &backend);
  bindings::RestoreCompute(cmd_list);
  if (!succeeded) return "the upscaler failed";
  upscaler::AddRecord(shader->context, description, 0, backend, shader->character ? "TAA of the menu character" : "TAA");
  return nullptr;
}

// Returns whether an upscaler's image was used.
inline bool Replace(reshade::api::command_list* cmd_list, Shader* shader) {
  if (const char* error = TryReplace(cmd_list, shader); error != nullptr) {
    static std::atomic<const char*> logged = nullptr;
    if (logged.exchange(error) != error) renodx::utils::log::w("deadisland2-rt: keeping the game's TAA, ", error, ".");
    return false;
  }
  shader->replaced.fetch_add(1, std::memory_order_relaxed);
  return true;
}

inline constexpr auto ON_DISPATCH = []<typename Context>(Context& context)
  requires(std::same_as<typename Context::ArgumentType, renodx::utils::command_action::DispatchArguments>)
{
  auto& shader = *const_cast<Shader*>(&context.template GetCallbackData<Shader>());
  shader.draws.fetch_add(1, std::memory_order_relaxed);
  renodx::utils::command_action::CallbackResult<Context> result = {};
  if (shader.character) {
    // The game's pass still runs first, for the mask.
    if (upscaling::ReplacesCharacter()) {
      result.post_callback = [](Context& context, const void*) {
        Replace(context.cmd_list, const_cast<Shader*>(&context.template GetCallbackData<Shader>()));
      };
    }
    return result;
  }
  console_variables::temporal_aa_frames = console_variables::SEEN_FRAMES;
  if (!upscaling::Active()) {
    upscaling::OnGameTemporalAa();
    return result;
  }
  if (Replace(context.cmd_list, &shader)) {
    result.bypass = true;
  } else {
    upscaling::OnGameTemporalAa();
  }
  return result;
};

// Copies a character that a menu shows over its background, with its transparency mask.
inline constexpr uint32_t CHARACTER_VIEW_SHADER = 0x5FE9D320;

inline constexpr auto ON_CHARACTER_VIEW = []<typename Context>(Context&)
  requires(std::same_as<typename Context::ArgumentType, renodx::utils::command_action::DrawArguments>
           || std::same_as<typename Context::ArgumentType, renodx::utils::command_action::DrawIndexedArguments>)
{
  console_variables::character_view_frames = console_variables::SEEN_FRAMES;
  return renodx::utils::command_action::CallbackResult<Context>{};
};

inline void Use(DWORD reason) {
  if (reason == DLL_PROCESS_ATTACH) {
    for (const auto& shader : shaders) {
      renodx::utils::command_action::Register(
          ON_DISPATCH, {.shader_hash = shader.hash, .command_types = renodx::utils::command_action::COMMAND_TYPE_DISPATCH}, &shader);
    }
    renodx::utils::command_action::Register(
        ON_CHARACTER_VIEW,
        {.shader_hash = CHARACTER_VIEW_SHADER, .command_types = renodx::utils::command_action::COMMAND_TYPE_DIRECT_DRAW});
  } else if (reason == DLL_PROCESS_DETACH) {
    renodx::utils::command_action::Unregister(ON_CHARACTER_VIEW);
    renodx::utils::command_action::Unregister(ON_DISPATCH);
  }
}

}  // namespace deadisland2_rt::temporal_aa
