/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include <embed/motion_vectors.h>

#include "./compute_pass.hpp"
#include "./fsr2_api.hpp"

// Builds the motion vectors an upscaler needs from the inputs of the game's TAA.
namespace deadisland2_rt::motion_vectors {

struct Inputs {
  ID3D12Resource* depth;
  ID3D12Resource* velocity;
  std::array<float, 16> clip_to_previous_clip;
  fsr2::Size render_size;
  fsr2::Size display_size;
};

inline DXGI_FORMAT ReadableDepthFormat(DXGI_FORMAT format) {
  switch (format) {
    case DXGI_FORMAT_R32G8X24_TYPELESS:
    case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:
      return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
    case DXGI_FORMAT_R24G8_TYPELESS:
    case DXGI_FORMAT_D24_UNORM_S8_UINT:
      return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    case DXGI_FORMAT_R32_TYPELESS:
    case DXGI_FORMAT_D32_FLOAT:
      return DXGI_FORMAT_R32_FLOAT;
    default:
      return format;
  }
}

struct Pass {
  ComputePass compute;
  Microsoft::WRL::ComPtr<ID3D12Resource> texture;  // As large as the output, so a new render size needs no new texture.
  fsr2::Size size = {};
  std::vector<std::pair<Microsoft::WRL::ComPtr<ID3D12Resource>, uint64_t>> retired;  // Released once the fence reaches the value.

  // Returns the motion vectors, ready to be read, or null. Leaves the command list's compute state changed.
  ID3D12Resource* Draw(ID3D12Device* device, ID3D12GraphicsCommandList* list, const Inputs& inputs, uint64_t retire_value) {
    if (!compute.Create(device, "motion vector", __motion_vectors, 2, 1, 18)) return nullptr;
    if (texture == nullptr || size.width != inputs.display_size.width || size.height != inputs.display_size.height) {
      if (texture != nullptr) retired.emplace_back(std::move(texture), retire_value);
      texture = nullptr;
      const D3D12_HEAP_PROPERTIES heap = {.Type = D3D12_HEAP_TYPE_DEFAULT};
      const D3D12_RESOURCE_DESC desc = {
          .Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D,
          .Width = inputs.display_size.width,
          .Height = inputs.display_size.height,
          .DepthOrArraySize = 1,
          .MipLevels = 1,
          .Format = DXGI_FORMAT_R16G16_FLOAT,
          .SampleDesc = {.Count = 1},
          .Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
      };
      if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                                                 nullptr, IID_PPV_ARGS(&texture)))) return nullptr;
      size = inputs.display_size;
    }

    D3D12_RESOURCE_BARRIER barrier = {
        .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
        .Transition = {
            .pResource = texture.Get(),
            .Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
            .StateBefore = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
            .StateAfter = D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        },
    };
    std::array<uint32_t, 18> constants = {};
    std::memcpy(constants.data(), inputs.clip_to_previous_clip.data(), sizeof(inputs.clip_to_previous_clip));
    constants[16] = inputs.render_size.width;
    constants[17] = inputs.render_size.height;

    list->ResourceBarrier(1, &barrier);
    compute.Dispatch(device, list, constants, inputs.render_size.width, inputs.render_size.height,
                     [&](uint32_t index, D3D12_CPU_DESCRIPTOR_HANDLE descriptor) {
                       if (index == 2) {
                         device->CreateUnorderedAccessView(texture.Get(), nullptr, nullptr, descriptor);
                         return;
                       }
                       auto* resource = index == 0 ? inputs.depth : inputs.velocity;
                       const auto format = resource->GetDesc().Format;
                       const D3D12_SHADER_RESOURCE_VIEW_DESC view = {
                           .Format = index == 0 ? ReadableDepthFormat(format) : format,
                           .ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D,
                           .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
                           .Texture2D = {.MipLevels = 1},
                       };
                       device->CreateShaderResourceView(resource, &view, descriptor);
                     });
    std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
    list->ResourceBarrier(1, &barrier);
    return texture.Get();
  }

  void ReleaseRetired(uint64_t completed) {
    std::erase_if(retired, [completed](const auto& item) { return completed >= item.second; });
  }
};

}  // namespace deadisland2_rt::motion_vectors
