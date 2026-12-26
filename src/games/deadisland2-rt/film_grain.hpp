/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <d3d12.h>

#include <array>
#include <bit>
#include <cstdint>

#include <embed/film_grain.h>

#include "./compute_pass.hpp"
#include "./fsr2_api.hpp"

// Adds RenoDX's film grain to the upscaled scene. The game's own grain is a separate, later pass.
namespace deadisland2_rt::film_grain {

inline float strength = 0.f;

struct Pass {
  ComputePass compute;

  // Expects a writable output. Leaves the command list's compute state changed.
  void Draw(ID3D12Device* device, ID3D12GraphicsCommandList* list, const fsr2::Resource& output) {
    if (strength == 0.f || output.resource == nullptr) return;
    if (!SupportsTypedLoads(device) || !compute.Create(device, "film grain", __film_grain, 0, 1, 4)) return;

    auto* resource = static_cast<ID3D12Resource*>(output.resource);
    const D3D12_RESOURCE_BARRIER barrier = {.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV, .UAV = {.pResource = resource}};
    const std::array<uint32_t, 4> constants = {
        output.width,
        output.height,
        std::bit_cast<uint32_t>(strength * 0.01f * 0.03f),  // RenoDX's usual range.
        std::bit_cast<uint32_t>(static_cast<float>(compute.frame % 1024) / 1024.f),
    };
    list->ResourceBarrier(1, &barrier);
    compute.Dispatch(device, list, constants, output.width, output.height, [&](uint32_t, D3D12_CPU_DESCRIPTOR_HANDLE descriptor) {
      device->CreateUnorderedAccessView(resource, nullptr, nullptr, descriptor);
    });
    list->ResourceBarrier(1, &barrier);
  }
};

}  // namespace deadisland2_rt::film_grain
