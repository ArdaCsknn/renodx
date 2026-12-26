/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <Windows.h>
#include <intrin.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <exception>

#include <include/reshade.hpp>

#include "../../utils/detour.hpp"
#include "../../utils/log.hpp"
#include "./game_code.hpp"
#include "./upscaling.hpp"

// The game draws a menu's character into an image that it fits to the screen. It multiplies the screen's size by
// r.ScreenPercentage once, when it creates the image, so a lower percentage at that moment leaves the character
// at a low resolution. While an upscaler is chosen, the image gets the screen's full size.
namespace deadisland2_rt::character_image {

using ScaleFunction = float (*)();

inline ScaleFunction original_scale = nullptr;
inline const void* creation = nullptr;       // Where the image's constructor continues after it asked for the scale.
inline const int32_t* scene_size = nullptr;  // The engine's width and height of the screen, which it scales.
inline std::atomic_uint32_t display_width = 0;

// For the status tool: the last image that was created.
struct Creation {
  std::atomic_uint32_t count = 0;
  std::atomic<float> game_scale = 0.f;
  std::atomic<float> scale = 0.f;
  std::atomic_int32_t scene_width = 0;
  std::atomic_int32_t scene_height = 0;
};
inline Creation last;

__declspec(noinline) inline float OnGetScale() {
  const void* caller = _ReturnAddress();
  const float game_scale = original_scale();
  if (caller != creation) return game_scale;
  const int32_t width = scene_size[0];
  float scale = game_scale;
  if (upscaling::Active()) {
    const uint32_t display = display_width;
    scale = width > 0 && display != 0 ? std::max(1.f, static_cast<float>(display) / static_cast<float>(width)) : 1.f;
  }
  last.game_scale = game_scale;
  last.scale = scale;
  last.scene_width = width;
  last.scene_height = scene_size[1];
  ++last.count;
  renodx::utils::log::i("deadisland2-rt: image fitted to the screen, ", width, "x", scene_size[1], " game scale=", game_scale, " used=", scale);
  return scale;
}

// Finds the constructor's only call for the scale:
//   call scale; test byte [image + 0xDA], 0x10; movd xmm2, [width]; movd xmm3, [height]
inline ScaleFunction Find() {
  constexpr std::array<uint8_t, 5> FLAG = {0xDA, 0x00, 0x00, 0x00, 0x10};
  constexpr std::array<uint8_t, 4> LOAD_WIDTH = {0x66, 0x0F, 0x6E, 0x15};
  constexpr std::array<uint8_t, 4> LOAD_HEIGHT = {0x66, 0x0F, 0x6E, 0x1D};
  constexpr size_t SIZE = 28;

  const auto image = game_code::Image();
  const auto text = game_code::Text();
  if (text.size() < SIZE) return nullptr;
  const auto relative = [](const uint8_t* displacement) {
    int32_t offset = 0;
    std::memcpy(&offset, displacement, sizeof(offset));
    return displacement + 4 + offset;
  };
  const uint8_t* found = nullptr;
  const auto* end = text.data() + text.size() - SIZE;
  for (const auto* at = text.data(); at < end; ++at) {
    at = static_cast<const uint8_t*>(std::memchr(at, 0xE8, static_cast<size_t>(end - at)));
    if (at == nullptr) break;
    if (at[5] != 0xF6 || (at[6] & 0xF8) != 0x80 || std::memcmp(at + 7, FLAG.data(), FLAG.size()) != 0
        || std::memcmp(at + 12, LOAD_WIDTH.data(), LOAD_WIDTH.size()) != 0
        || std::memcmp(at + 20, LOAD_HEIGHT.data(), LOAD_HEIGHT.size()) != 0) continue;
    if (found != nullptr) return nullptr;
    found = at;
  }
  if (found == nullptr) return nullptr;
  const auto* scale = relative(found + 1);
  const auto* width = relative(found + 16);
  if (scale < text.data() || scale >= end || width < image.data() || width + 8 > image.data() + image.size()
      || relative(found + 24) != width + 4) return nullptr;
  creation = found + 5;
  scene_size = reinterpret_cast<const int32_t*>(width);
  return reinterpret_cast<ScaleFunction>(const_cast<uint8_t*>(scale));
}

// The game creates the image before it presents its first frame.
inline void OnInitSwapchain(reshade::api::swapchain* swapchain, bool) {
  auto* device = swapchain->get_device();
  if (device->get_api() != reshade::api::device_api::d3d12) return;
  display_width = device->get_resource_desc(swapchain->get_back_buffer(0)).texture.width;
}

inline void Install() {
  original_scale = Find();
  if (original_scale == nullptr) {
    renodx::utils::log::w("deadisland2-rt: the image of the menu character was not found. It keeps the game's resolution.");
    return;
  }
  try {
    renodx::utils::detour::Install(std::array{renodx::utils::detour::Function(&original_scale, &OnGetScale)});
  } catch (const std::exception& error) {
    original_scale = nullptr;
    renodx::utils::log::e("deadisland2-rt: the menu character's resolution hook failed. ", error.what());
  }
}

inline void Uninstall() {
  if (original_scale == nullptr) return;
  renodx::utils::detour::Uninstall(std::array{renodx::utils::detour::Function(&original_scale, &OnGetScale)});
  original_scale = nullptr;
}

}  // namespace deadisland2_rt::character_image
