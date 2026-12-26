/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include <embed/character_view.h>

#include "./compute_pass.hpp"
#include "./fsr2_api.hpp"

// The character a menu draws over its background. Its image carries a transparency mask, which upscalers drop.
// They write to a texture of ours instead, and only the color goes back to the game's.
namespace deadisland2_rt::character_view {

struct Pass {
  ComputePass compute;
  Microsoft::WRL::ComPtr<ID3D12Resource> texture;
  fsr2::Size size = {};
  std::vector<std::pair<Microsoft::WRL::ComPtr<ID3D12Resource>, uint64_t>> retired;  // Released once the fence reaches the value.

  void Retire(uint64_t fence_value) {
    if (texture != nullptr) retired.emplace_back(std::move(texture), fence_value);
    texture = nullptr;
  }

  // Returns a writable texture for the upscaler, or null.
  ID3D12Resource* Prepare(ID3D12Device* device, const fsr2::Size& wanted, uint64_t retire_value) {
    if (!SupportsTypedLoads(device) || !compute.Create(device, "character view", __character_view, 1, 1, 3)) return nullptr;
    if (texture != nullptr && size.width == wanted.width && size.height == wanted.height) return texture.Get();
    Retire(retire_value);
    const D3D12_HEAP_PROPERTIES heap = {.Type = D3D12_HEAP_TYPE_DEFAULT};
    const D3D12_RESOURCE_DESC desc = {
        .Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D,
        .Width = wanted.width,
        .Height = wanted.height,
        .DepthOrArraySize = 1,
        .MipLevels = 1,
        .Format = DXGI_FORMAT_R16G16B16A16_FLOAT,
        .SampleDesc = {.Count = 1},
        .Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
    };
    if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                                               nullptr, IID_PPV_ARGS(&texture)))) return nullptr;
    size = wanted;
    return texture.Get();
  }

  // Expects a writable output that the game has drawn. Can keep the game's color on the character's outline. Leaves the command list's compute state changed.
  void Draw(ID3D12Device* device, ID3D12GraphicsCommandList* list, ID3D12Resource* output, bool keep_edges) {
    std::array<D3D12_RESOURCE_BARRIER, 2> barriers = {{
        {.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV, .UAV = {.pResource = output}},
        {
            .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
            .Transition = {
                .pResource = texture.Get(),
                .Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                .StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                .StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
            },
        },
    }};
    list->ResourceBarrier(static_cast<UINT>(barriers.size()), barriers.data());
    compute.Dispatch(device, list, std::array{size.width, size.height, keep_edges ? 1u : 0u}, size.width, size.height,
                     [&](uint32_t index, D3D12_CPU_DESCRIPTOR_HANDLE descriptor) {
                       if (index == 0) {
                         device->CreateShaderResourceView(texture.Get(), nullptr, descriptor);
                       } else {
                         device->CreateUnorderedAccessView(output, nullptr, nullptr, descriptor);
                       }
                     });
    std::swap(barriers[1].Transition.StateBefore, barriers[1].Transition.StateAfter);
    list->ResourceBarrier(static_cast<UINT>(barriers.size()), barriers.data());
  }

  void ReleaseRetired(uint64_t completed) {
    std::erase_if(retired, [completed](const auto& item) { return completed >= item.second; });
  }
};

}  // namespace deadisland2_rt::character_view
