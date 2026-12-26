/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <Windows.h>

#include <cstdint>
#include <cstring>
#include <span>

// The game's loaded executable, for finding engine functions by their code.
namespace deadisland2_rt::game_code {

inline std::span<const uint8_t> Image() {
  const auto* base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
  const auto* headers = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
  return {base, headers->OptionalHeader.SizeOfImage};
}

inline std::span<const uint8_t> Text() {
  const auto image = Image();
  const auto* headers = reinterpret_cast<const IMAGE_NT_HEADERS*>(image.data() + reinterpret_cast<const IMAGE_DOS_HEADER*>(image.data())->e_lfanew);
  const auto* section = IMAGE_FIRST_SECTION(headers);
  for (uint32_t i = 0; i < headers->FileHeader.NumberOfSections; ++i, ++section) {
    if (std::memcmp(section->Name, ".text", 6) == 0) return image.subspan(section->VirtualAddress, section->Misc.VirtualSize);
  }
  return {};
}

}  // namespace deadisland2_rt::game_code
