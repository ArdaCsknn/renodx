/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <span>

#include "../../utils/log.hpp"

// One of our compute shaders: textures in a single table, read ones first, and root constants in b0.
namespace deadisland2_rt {

// Whether shaders can read back the formats of the game's images.
inline bool SupportsTypedLoads(ID3D12Device* device) {
  static const bool supported = [device] {
    D3D12_FEATURE_DATA_D3D12_OPTIONS options = {};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &options, sizeof(options)))
        && options.TypedUAVLoadAdditionalFormats != FALSE) return true;
    renodx::utils::log::w("deadisland2-rt: this GPU lacks typed UAV loads. No RenoDX Film Grain, no upscaling of menu characters.");
    return false;
  }();
  return supported;
}

struct ComputePass {
  static constexpr uint32_t FRAMES = 16;  // More than the GPU can have waiting.

  Microsoft::WRL::ComPtr<ID3D12RootSignature> root_signature;
  Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline;
  Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> heap;
  uint32_t textures = 0;
  uint32_t frame = 0;
  bool attempted = false;

  bool Create(ID3D12Device* device, const char* name, std::span<const uint8_t> bytecode, uint32_t read, uint32_t written, uint32_t constants) {
    if (attempted) return pipeline != nullptr;
    attempted = true;
    textures = read + written;
    const std::array ranges = {
        D3D12_DESCRIPTOR_RANGE{.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV, .NumDescriptors = written, .OffsetInDescriptorsFromTableStart = read},
        D3D12_DESCRIPTOR_RANGE{.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV, .NumDescriptors = read},
    };
    const std::array parameters = {
        D3D12_ROOT_PARAMETER{
            .ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
            .DescriptorTable = {.NumDescriptorRanges = read == 0 ? 1u : 2u, .pDescriptorRanges = ranges.data()},
        },
        D3D12_ROOT_PARAMETER{
            .ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS,
            .Constants = {.Num32BitValues = constants},
        },
    };
    const D3D12_ROOT_SIGNATURE_DESC layout = {.NumParameters = static_cast<UINT>(parameters.size()), .pParameters = parameters.data()};
    // Loaded by name so the addon does not need to link d3d12.lib.
    const auto serialize = reinterpret_cast<PFN_D3D12_SERIALIZE_ROOT_SIGNATURE>(
        GetProcAddress(GetModuleHandleW(L"d3d12.dll"), "D3D12SerializeRootSignature"));
    Microsoft::WRL::ComPtr<ID3DBlob> blob;
    const D3D12_DESCRIPTOR_HEAP_DESC heap_desc = {
        .Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
        .NumDescriptors = FRAMES * textures,
        .Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
    };
    if (serialize == nullptr || FAILED(serialize(&layout, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr))
        || FAILED(device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root_signature)))
        || FAILED(device->CreateDescriptorHeap(&heap_desc, IID_PPV_ARGS(&heap)))) {
      renodx::utils::log::e("deadisland2-rt: setup of the ", name, " pass failed.");
      return false;
    }
    const D3D12_COMPUTE_PIPELINE_STATE_DESC pipeline_desc = {
        .pRootSignature = root_signature.Get(),
        .CS = {.pShaderBytecode = bytecode.data(), .BytecodeLength = bytecode.size()},
    };
    if (FAILED(device->CreateComputePipelineState(&pipeline_desc, IID_PPV_ARGS(&pipeline)))) {
      renodx::utils::log::e("deadisland2-rt: the ", name, " shader failed.");
      return false;
    }
    return true;
  }

  // Runs one 8x8 thread group per block of pixels. create_view(index, descriptor) fills each texture's descriptor.
  template <typename F>
  void Dispatch(ID3D12Device* device, ID3D12GraphicsCommandList* list, std::span<const uint32_t> constants,
                uint32_t width, uint32_t height, F&& create_view) {
    const auto stride = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    const uint32_t first = (frame++ % FRAMES) * textures;
    for (uint32_t i = 0; i < textures; ++i) {
      auto descriptor = heap->GetCPUDescriptorHandleForHeapStart();
      descriptor.ptr += static_cast<SIZE_T>(first + i) * stride;
      create_view(i, descriptor);
    }
    auto table = heap->GetGPUDescriptorHandleForHeapStart();
    table.ptr += static_cast<UINT64>(first) * stride;
    list->SetDescriptorHeaps(1, heap.GetAddressOf());
    list->SetComputeRootSignature(root_signature.Get());
    list->SetPipelineState(pipeline.Get());
    list->SetComputeRootDescriptorTable(0, table);
    list->SetComputeRoot32BitConstants(1, static_cast<UINT>(constants.size()), constants.data(), 0);
    list->Dispatch((width + 7) / 8, (height + 7) / 8, 1);
  }
};

}  // namespace deadisland2_rt
