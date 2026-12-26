/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>

#include "../../utils/log.hpp"
#include "./game_code.hpp"

// Overrides UE4 console variables while a setting asks for it, and puts the game's value back after.
namespace deadisland2_rt::console_variables {

inline float reflection_denoiser = 0.f;

// The game sharpens the final image with RCAS at 0.5 stops, which is a strength of 2^-0.5.
inline constexpr float GAME_SHARPENING = 71.f;
inline float sharpening = GAME_SHARPENING;
inline float recommended_mip_bias = 1.f;
inline float render_percentage = 0.f;  // For the game's TAA. 0 keeps the game's.

// Slots of the call that returns a variable's values, as its own registration code uses them.
inline constexpr size_t INTEGER_VALUES = 0x58 / sizeof(void*);
inline constexpr size_t FLOAT_VALUES = 0x60 / sizeof(void*);
// Registered with a reference to one of the game's own floats, which the console interface does not hand out.
inline constexpr size_t GAME_REFERENCE = 0;

struct Override {
  const wchar_t* name;
  size_t accessor;
  std::optional<int32_t> (*wanted)();  // The bits of the value, or nothing to keep the game's.
  size_t count = 2;  // The variable's game thread and render thread values, or 1 for a variable the game owns.
  int32_t* values = nullptr;
  std::optional<std::array<int32_t, 2>> original = std::nullopt;
  int32_t written = 0;
};

// Frames left in which the game counts as using its TAA. No console variable says so: r.TemporalAA.Upscaler
// can be 1 while the game's FSR2 is off.
inline constexpr int32_t SEEN_FRAMES = 30;
inline std::atomic_int32_t temporal_aa_frames = 0;
// The same for a character drawn over a menu. With upsampling on, the engine draws it without its transparency
// mask, so these scenes render at full resolution.
inline std::atomic_int32_t character_view_frames = 0;

// The percentage to render the game's TAA scenes at, or 0 for the game's choice.
inline float TemporalAaPercentage() {
  if (temporal_aa_frames <= 0 || render_percentage == 0.f) return 0.f;
  return character_view_frames > 0 ? 100.f : render_percentage;
}

inline bool CorrectsMipBias() {
  const float percentage = TemporalAaPercentage();
  return recommended_mip_bias != 0.f && percentage != 0.f && percentage < 100.f;
}

template <typename T>
std::optional<int32_t> When(bool active, T value) {
  return active ? std::optional(std::bit_cast<int32_t>(value)) : std::nullopt;
}

inline std::array overrides = {
    // The game's FSR2 integration turns the engine's reflection denoiser into a pass-through unless this is 1.
    Override{.name = L"r.FidelityFX.FSR2.UseSSRExperimentalDenoiser", .accessor = INTEGER_VALUES, .wanted = [] { return When(reflection_denoiser != 0.f, 1); }},
    // The engine's denoiser takes one history sample per pixel. Eight cut the noise on metal by a third for little cost.
    Override{.name = L"r.Reflections.Denoiser.HistoryConvolution.SampleCount", .accessor = INTEGER_VALUES, .wanted = [] { return When(reflection_denoiser != 0.f, 8); }},
    // Without FSR2 the engine asks this one instead. The FSR2 integration sets it to 1 while it is on.
    Override{.name = L"r.SSR.ExperimentalDenoiser", .accessor = INTEGER_VALUES, .wanted = [] { return When(reflection_denoiser != 0.f, 1); }},
    Override{.name = L"r.FidelityFX.FSR.RCAS.Sharpness", .accessor = GAME_REFERENCE, .wanted = [] {
      return When(sharpening != GAME_SHARPENING, -std::log2(std::max(sharpening * 0.01f, 0.0001f)));
    }, .count = 1},
    // Without FSR2, these make the engine render at a lower resolution and leave the rest to its TAA pass.
    Override{.name = L"r.ScreenPercentage", .accessor = FLOAT_VALUES, .wanted = [] { return When(TemporalAaPercentage() != 0.f, TemporalAaPercentage()); }},
    // At full resolution this must stay off: the engine would use yet another TAA shader.
    Override{.name = L"r.TemporalAA.Upsampling", .accessor = INTEGER_VALUES, .wanted = [] {
      const float percentage = TemporalAaPercentage();
      return When(percentage != 0.f && percentage < 100.f, 1);
    }},
    // The engine's texture mip bias is log2(render / display) + Offset, but at least Min. The game's -0.3 and -1 make
    // textures blurrier than NVIDIA and AMD recommend, which is log2(render / display) - 1.
    Override{.name = L"r.ViewTextureMipBias.Offset", .accessor = FLOAT_VALUES, .wanted = [] { return When(CorrectsMipBias(), -1.f); }},
    Override{.name = L"r.ViewTextureMipBias.Min", .accessor = FLOAT_VALUES, .wanted = [] { return When(CorrectsMipBias(), -3.f); }},
};

// Finds the engine's console manager through code that looks up a known variable by name:
//   mov rcx, [manager]; mov rax, [rcx]; lea rdx, L"r.SSR.ExperimentalDenoiser"; mov r8b, 1; call [rax + 0xB0]
inline void* FindManager() {
  constexpr std::wstring_view NAME = L"r.SSR.ExperimentalDenoiser";
  constexpr std::array<uint8_t, 6> LOAD = {0x48, 0x8B, 0x01, 0x48, 0x8D, 0x15};
  constexpr std::array<uint8_t, 9> CALL = {0x41, 0xB0, 0x01, 0xFF, 0x90, 0xB0, 0x00, 0x00, 0x00};

  const auto image = game_code::Image();
  const auto text = game_code::Text();
  if (text.size() < 32) return nullptr;
  const auto* base = image.data();
  const auto* image_end = base + image.size();
  const auto* end = text.data() + text.size() - 32;
  for (const auto* at = text.data() + 7; at < end; ++at) {
    at = static_cast<const uint8_t*>(std::memchr(at, LOAD[0], static_cast<size_t>(end - at)));
    if (at == nullptr) break;
    if (std::memcmp(at, LOAD.data(), LOAD.size()) != 0 || std::memcmp(at + 10, CALL.data(), CALL.size()) != 0) continue;
    if (at[-7] != 0x48 || at[-6] != 0x8B || at[-5] != 0x0D) continue;
    const auto relative = [](const uint8_t* displacement) {
      int32_t offset = 0;
      std::memcpy(&offset, displacement, sizeof(offset));
      return displacement + 4 + offset;
    };
    const auto* name = relative(at + 6);
    const auto* manager = relative(at - 4);
    const size_t name_size = (NAME.size() + 1) * sizeof(wchar_t);
    if (name < base || name + name_size > image_end || manager < base || manager + sizeof(void*) > image_end) continue;
    if (std::memcmp(name, NAME.data(), name_size) != 0) continue;
    return *reinterpret_cast<void* const*>(manager);
  }
  return nullptr;
}

// Finds the float a console variable refers to, through the code that registers it:
//   lea r8, [value]; mov dword [rsp + 0x20], 0x20; lea rdx, name; call [rax + 0x30]
inline int32_t* FindReference(std::wstring_view name) {
  constexpr std::array<uint8_t, 3> LOAD = {0x4C, 0x8D, 0x05};
  constexpr std::array<uint8_t, 11> FLAGS = {0xC7, 0x44, 0x24, 0x20, 0x20, 0x00, 0x00, 0x00, 0x48, 0x8D, 0x15};
  constexpr std::array<uint8_t, 3> CALL = {0xFF, 0x50, 0x30};

  const auto image = game_code::Image();
  const auto text = game_code::Text();
  if (text.size() < 32) return nullptr;
  const auto* image_end = image.data() + image.size();
  const auto* end = text.data() + text.size() - 32;
  for (const auto* at = text.data(); at < end; ++at) {
    at = static_cast<const uint8_t*>(std::memchr(at, LOAD[0], static_cast<size_t>(end - at)));
    if (at == nullptr) break;
    if (std::memcmp(at, LOAD.data(), LOAD.size()) != 0 || std::memcmp(at + 7, FLAGS.data(), FLAGS.size()) != 0
        || std::memcmp(at + 22, CALL.data(), CALL.size()) != 0) continue;
    const auto relative = [](const uint8_t* displacement) {
      int32_t offset = 0;
      std::memcpy(&offset, displacement, sizeof(offset));
      return displacement + 4 + offset;
    };
    const auto* value = relative(at + 3);
    const auto* found = relative(at + 18);
    const size_t name_size = (name.size() + 1) * sizeof(wchar_t);
    if (found < image.data() || found + name_size > image_end || value < image.data() || value + sizeof(float) > image_end) continue;
    if (std::memcmp(found, name.data(), name_size) == 0) return reinterpret_cast<int32_t*>(const_cast<uint8_t*>(value));
  }
  return nullptr;
}

inline void Resolve() {
  static bool attempted = false;
  if (attempted) return;
  attempted = true;
  auto* manager = FindManager();
  if (manager == nullptr) {
    renodx::utils::log::w("deadisland2-rt: console manager not found. Denoise Reflections, Sharpening and Render Resolution have no effect.");
    return;
  }
  // Slots the game's own lookups and registrations call.
  using FindVariable = void* (*)(void* manager, const wchar_t* name, bool track_frequent_calls);
  using GetValues = int32_t* (*)(void* variable);
  const auto find = (*static_cast<FindVariable**>(manager))[0xB0 / sizeof(void*)];
  for (auto& item : overrides) {
    if (item.accessor == GAME_REFERENCE) {
      item.values = FindReference(item.name);
      if (item.values == nullptr) renodx::utils::log::w("deadisland2-rt: the sharpening variable is missing.");
      continue;
    }
    auto* variable = find(manager, item.name, false);
    if (variable != nullptr) item.values = (*static_cast<GetValues**>(variable))[item.accessor](variable);
    if (item.values == nullptr) renodx::utils::log::w("deadisland2-rt: a console variable is missing.");
  }
}

// Called once per frame, because the game sets some of these itself.
inline void Apply() {
  Resolve();
  if (temporal_aa_frames > 0) --temporal_aa_frames;
  if (character_view_frames > 0) --character_view_frames;
  for (auto& item : overrides) {
    if (item.values == nullptr) continue;
    const auto write = [&item](const std::array<int32_t, 2>& wanted) {
      for (size_t i = 0; i < item.count; ++i) std::atomic_ref(item.values[i]).store(wanted[i], std::memory_order_relaxed);
    };
    if (const auto wanted = item.wanted(); wanted.has_value()) {
      // A value that is not ours was set by the game since, for example in its menu.
      if (!item.original.has_value() || item.values[0] != item.written) item.original = {item.values[0], item.values[item.count - 1]};
      item.written = *wanted;
      write({*wanted, *wanted});
    } else if (item.original.has_value()) {
      if (item.values[0] == item.written) write(*item.original);
      item.original.reset();
    }
  }
}

}  // namespace deadisland2_rt::console_variables
