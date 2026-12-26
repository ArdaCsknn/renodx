/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <Windows.h>

#include <array>
#include <atomic>
#include <concepts>
#include <cstdint>
#include <mutex>
#include <span>

#include <embed/shaders.h>

#include "../../utils/command_action.hpp"
#include "../../utils/log.hpp"
#include "../../utils/shader.hpp"
#include "./reflection_input.hpp"

// Replaces game shaders while a setting asks for it.
// mods::shader keeps its device data under one ID for every addon, so it cannot run here and in the HDR mod
// at once: the first to clean up frees the other's data. These utilities are shared between addons safely.
namespace deadisland2_rt::shader_replacements {

inline float game_film_grain = 100.f;
inline float fix_character_hair = 1.f;

// A command list is recorded by one thread at a time, so its last viewport is the recording thread's last one.
struct BoundViewport {
  reshade::api::command_list* cmd_list = nullptr;
  reshade::api::viewport viewport = {};
};
inline thread_local BoundViewport bound_viewport;

inline void OnBindViewports(
    reshade::api::command_list* cmd_list, uint32_t first, uint32_t count, const reshade::api::viewport* viewports) {
  if (first == 0 && count != 0) bound_viewport = {.cmd_list = cmd_list, .viewport = viewports[0]};
}

// This full-screen draw does not use depth, so the viewport's depth range can carry the strength to SV_POSITION.z.
inline bool BindFilmGrain(reshade::api::command_list* cmd_list) {
  if (bound_viewport.cmd_list != cmd_list) {
    static std::once_flag logged;
    std::call_once(logged, [] { renodx::utils::log::w("deadisland2-rt: keeping the game's film grain, its viewport is unknown."); });
    return false;
  }
  auto viewport = bound_viewport.viewport;
  viewport.min_depth = viewport.max_depth = game_film_grain * 0.01f;
  cmd_list->bind_viewports(0, 1, &viewport);
  return true;
}

struct Replacement {
  uint32_t shader_hash;
  const char* name;
  bool (*is_active)();
  std::span<const uint8_t> bytecode;
  // Optional: gives our shader its extra input for one draw, or returns false to keep the game's shader.
  bool (*bind)(reshade::api::command_list* cmd_list) = nullptr;
  void (*restore)(reshade::api::command_list* cmd_list) = nullptr;
  std::atomic_uint64_t draws = 0;     // Times the game drew with this shader.
  std::atomic_uint64_t replaced = 0;  // Times ours ran instead.
};

inline std::array<Replacement, 5> replacements = {{
    {
        .shader_hash = 0x60CB6414,
        .name = "disocclusion",
        .is_active = [] { return reflection_input::fix_missing != 0.f; },
        .bytecode = __0x60CB6414,
    },
    // The engine has quality levels, but the game's shader has the same step and ray counts built in for all of them.
    {
        .shader_hash = 0x06657545,
        .name = "reflections",
        .is_active = reflection_input::IsActive,
        .bytecode = __0x06657545,
        .bind = reflection_input::Bind,
        .restore = reflection_input::Restore,
    },
    {
        .shader_hash = 0x7A7082B9,
        .name = "reflectionsForDenoiser",
        .is_active = reflection_input::IsActive,
        .bytecode = __0x7A7082B9,
        .bind = reflection_input::Bind,
        .restore = reflection_input::Restore,
    },
    {
        .shader_hash = 0x2398AF37,
        .name = "filmGrain",
        .is_active = [] { return game_film_grain != 100.f; },
        .bytecode = __0x2398AF37,
        .bind = BindFilmGrain,
        .restore = [](reshade::api::command_list* cmd_list) { cmd_list->bind_viewports(0, 1, &bound_viewport.viewport); },
    },
    {
        .shader_hash = 0x5FE9D320,
        .name = "characterSharpening",
        .is_active = [] { return fix_character_hair != 0.f; },
        .bytecode = __0x5FE9D320,
    },
}};

inline constexpr auto ON_DRAW = []<typename Context>(Context& context)
  requires(std::same_as<typename Context::ArgumentType, renodx::utils::command_action::DrawArguments>
           || std::same_as<typename Context::ArgumentType, renodx::utils::command_action::DrawIndexedArguments>)
{
  auto& replacement = *const_cast<Replacement*>(&context.template GetCallbackData<Replacement>());
  replacement.draws.fetch_add(1, std::memory_order_relaxed);
  renodx::utils::command_action::CallbackResult<Context> result = {};
  if (!replacement.is_active()) return result;
  if (replacement.bind != nullptr && !replacement.bind(context.cmd_list)) return result;
  if (!renodx::utils::shader::ApplyBoundReplacement(context.cmd_list, reshade::api::pipeline_stage::pixel_shader)) {
    if (replacement.restore != nullptr) replacement.restore(context.cmd_list);
    return result;
  }
  replacement.replaced.fetch_add(1, std::memory_order_relaxed);
  if (replacement.restore != nullptr) {
    result.post_callback = [](Context& context, const void*) {
      context.template GetCallbackData<Replacement>().restore(context.cmd_list);
    };
  }
  return result;
};

inline void Use(DWORD reason) {
  reflection_input::Use(reason);
  if (reason == DLL_PROCESS_ATTACH) {
    reshade::register_event<reshade::addon_event::bind_viewports>(OnBindViewports);
    // Replace per draw, so the settings work live.
    renodx::utils::shader::use_replace_on_bind = false;
    for (const auto& replacement : replacements) {
      renodx::utils::shader::QueueRuntimeReplacement(replacement.shader_hash, replacement.bytecode);
    }
  }
  renodx::utils::shader::Use(reason);
  if (reason == DLL_PROCESS_ATTACH) {
    for (const auto& replacement : replacements) {
      renodx::utils::command_action::Register(
          ON_DRAW,
          {
              .shader_hash = replacement.shader_hash,
              .command_types = renodx::utils::command_action::COMMAND_TYPE_DIRECT_DRAW,
          },
          &replacement);
    }
  } else if (reason == DLL_PROCESS_DETACH) {
    reshade::unregister_event<reshade::addon_event::bind_viewports>(OnBindViewports);
    renodx::utils::command_action::Unregister(ON_DRAW);
  }
  renodx::utils::command_action::Use(reason);
}

}  // namespace deadisland2_rt::shader_replacements
