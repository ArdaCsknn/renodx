/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <d3d12.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>

#include <include/reshade.hpp>

#include "../../utils/pipeline_layout.hpp"

// Remembers what the game bound on the command list this thread is recording, so a pass can be read, replaced
// and followed by the game's own commands. utils::state and utils::descriptor track every descriptor of the game
// under shared locks; this keeps only what the current thread set last.
namespace deadisland2_rt::bindings {

struct Root {
  reshade::api::command_list* cmd_list = nullptr;
  reshade::api::pipeline_layout layout = {0};
  std::array<reshade::api::buffer_range, 64> buffers = {};
  std::array<reshade::api::descriptor_table, 64> tables = {};
  bool has_constants = false;  // The game set root constants, which are not kept.
};

struct Pipeline {
  reshade::api::command_list* cmd_list = nullptr;
  reshade::api::pipeline pipeline = {0};
};

struct Copy {
  reshade::api::descriptor_table source = {0};
  reshade::api::descriptor_table destination = {0};
  uint32_t count = 0;
};

inline thread_local Root graphics;
inline thread_local Root compute;
inline thread_local Pipeline pipeline;
// The engine fills a pass's descriptor tables right before the pass, on the same thread.
inline thread_local std::array<Copy, 256> copies;
inline thread_local size_t next_copy = 0;

inline constexpr auto COMPUTE_STAGES = reshade::api::shader_stage::all_compute | reshade::api::shader_stage::all_ray_tracing;

template <typename F>
void ForEachRoot(reshade::api::command_list* cmd_list, reshade::api::shader_stage stages, reshade::api::pipeline_layout layout, F&& f) {
  const auto visit = [&](Root& root) {
    if (root.cmd_list != cmd_list || root.layout != layout) root = {.cmd_list = cmd_list, .layout = layout};
    f(root);
  };
  if ((stages & reshade::api::shader_stage::pixel) != 0) visit(graphics);
  if ((stages & reshade::api::shader_stage::compute) != 0) visit(compute);
}

inline void OnPushDescriptors(
    reshade::api::command_list* cmd_list, reshade::api::shader_stage stages, reshade::api::pipeline_layout layout,
    uint32_t parameter, const reshade::api::descriptor_table_update& update) {
  if (update.type != reshade::api::descriptor_type::constant_buffer || update.count != 1) return;
  ForEachRoot(cmd_list, stages, layout, [&](Root& root) {
    if (parameter < root.buffers.size()) root.buffers[parameter] = *static_cast<const reshade::api::buffer_range*>(update.descriptors);
  });
}

inline void OnBindDescriptorTables(
    reshade::api::command_list* cmd_list, reshade::api::shader_stage stages, reshade::api::pipeline_layout layout,
    uint32_t first, uint32_t count, const reshade::api::descriptor_table* tables) {
  ForEachRoot(cmd_list, stages, layout, [&](Root& root) {
    for (uint32_t i = 0; i < count && first + i < root.tables.size(); ++i) root.tables[first + i] = tables[i];
  });
}

inline void OnPushConstants(
    reshade::api::command_list* cmd_list, reshade::api::shader_stage stages, reshade::api::pipeline_layout layout,
    uint32_t, uint32_t, uint32_t, const void*) {
  ForEachRoot(cmd_list, stages, layout, [](Root& root) { root.has_constants = true; });
}

inline void OnBindPipeline(reshade::api::command_list* cmd_list, reshade::api::pipeline_stage, reshade::api::pipeline bound) {
  pipeline = {.cmd_list = cmd_list, .pipeline = bound};
}

inline bool OnCopyDescriptorTables(reshade::api::device*, uint32_t count, const reshade::api::descriptor_table_copy* items) {
  for (uint32_t i = 0; i < count; ++i) {
    copies[next_copy++ % copies.size()] = {.source = items[i].source_table, .destination = items[i].dest_table, .count = items[i].count};
  }
  return false;
}

inline void OnResetCommandList(reshade::api::command_list* cmd_list) {
  if (graphics.cmd_list == cmd_list) graphics = {};
  if (compute.cmd_list == cmd_list) compute = {};
  if (pipeline.cmd_list == cmd_list) pipeline = {};
}

// Returns the root parameter that holds a constant buffer register of a shader stage.
inline std::optional<uint32_t> FindBuffer(const Root& root, reshade::api::shader_stage stage, uint32_t slot) {
  std::optional<uint32_t> parameter;
  renodx::utils::pipeline_layout::GetPipelineLayoutData(root.layout, [&](const auto* data) {
    for (uint32_t i = 0; i < data->params.size() && i < root.buffers.size(); ++i) {
      if (root.buffers[i].buffer.handle == 0) continue;
      const auto location = renodx::utils::pipeline_layout::FindDescriptorLocation(
          data->params[i], reshade::api::device_api::d3d12, {.type = reshade::api::descriptor_type::constant_buffer}, 0);
      if (location.has_value() && location->register_slot == slot && location->register_space == 0
          && (location->shader_visibility & stage) != 0) parameter = i;
    }
  });
  return parameter;
}

// Reads a constant buffer the CPU can see, which is where the engine keeps the ones it writes every frame.
inline bool ReadBuffer(const reshade::api::buffer_range& range, uint64_t offset, size_t size, void* destination) {
  auto* resource = reinterpret_cast<ID3D12Resource*>(range.buffer.handle);
  const D3D12_RANGE read = {.Begin = range.offset + offset, .End = range.offset + offset + size};
  void* data = nullptr;
  if (read.End > resource->GetDesc().Width || FAILED(resource->Map(0, &read, &data))) return false;
  std::memcpy(destination, static_cast<const uint8_t*>(data) + read.Begin, size);
  constexpr D3D12_RANGE WRITTEN = {};
  resource->Unmap(0, &WRITTEN);
  return true;
}

// Returns the texture behind a register of the bound compute shader, or null.
inline ID3D12Resource* FindComputeTexture(reshade::api::device* device, reshade::api::descriptor_type type, uint32_t slot) {
  reshade::api::descriptor_heap heap = {0};
  uint32_t offset = 0;
  renodx::utils::pipeline_layout::GetPipelineLayoutData(compute.layout, [&](const auto* data) {
    for (uint32_t i = 0; i < data->params.size() && i < compute.tables.size(); ++i) {
      if (compute.tables[i].handle == 0) continue;
      const auto location = renodx::utils::pipeline_layout::FindDescriptorLocation(
          data->params[i], reshade::api::device_api::d3d12, {.binding = slot, .type = type}, 0);
      if (!location.has_value() || location->register_slot != slot || location->register_space != 0) continue;
      device->get_descriptor_heap_offset(compute.tables[i], location->binding, 0, &heap, &offset);
      return;
    }
  });
  if (heap.handle == 0) return nullptr;

  for (size_t age = 1; age <= (std::min)(copies.size(), next_copy); ++age) {
    const auto& copy = copies[(next_copy - age) % copies.size()];
    reshade::api::descriptor_heap copy_heap = {0};
    uint32_t first = 0;
    device->get_descriptor_heap_offset(copy.destination, 0, 0, &copy_heap, &first);
    if (copy_heap.handle != heap.handle || offset < first || offset - first >= copy.count) continue;

    // ReShade names a view by the CPU descriptor it was created in.
    uint32_t source_first = 0;
    device->get_descriptor_heap_offset(copy.source, 0, 0, &copy_heap, &source_first);
    auto* source = reinterpret_cast<ID3D12DescriptorHeap*>(copy_heap.handle);
    const auto stride = reinterpret_cast<ID3D12Device*>(device->get_native())->GetDescriptorHandleIncrementSize(source->GetDesc().Type);
    const auto index = static_cast<SIZE_T>(source_first) + (offset - first);
    const auto resource = device->get_resource_from_view({source->GetCPUDescriptorHandleForHeapStart().ptr + (index * stride)});
    return reinterpret_cast<ID3D12Resource*>(resource.handle);
  }
  return nullptr;
}

// Returns why RestoreCompute could not put back what the bound compute pass uses, or nullptr.
inline const char* CheckCompute(reshade::api::command_list* cmd_list) {
  if (compute.cmd_list != cmd_list) return "its root signature was not seen";
  if (pipeline.cmd_list != cmd_list) return "its pipeline was not seen";
  bool restorable = false;
  // Root constants may be in the layout: the HDR mod adds its own for the passes it replaces. The game sets none.
  if (!renodx::utils::pipeline_layout::GetPipelineLayoutData(
          compute.layout, [&](const auto* data) { restorable = data->params.size() <= compute.tables.size(); })) {
    return "its root signature is unknown";
  }
  return restorable && !compute.has_constants ? nullptr : "its root signature cannot be restored";
}

// Puts back the game's compute state, and the graphics tables that a change of descriptor heaps invalidates.
// The engine only sends what it changes, so it would not do this itself.
inline void RestoreCompute(reshade::api::command_list* cmd_list) {
  // Without tables, ReShade sets the descriptor heaps and the root signature even if it believes they are current.
  cmd_list->bind_descriptor_tables(COMPUTE_STAGES, compute.layout, 0, 0, nullptr);
  for (uint32_t i = 0; i < compute.tables.size(); ++i) {
    if (compute.tables[i].handle != 0) cmd_list->bind_descriptor_tables(COMPUTE_STAGES, compute.layout, i, 1, &compute.tables[i]);
    if (compute.buffers[i].buffer.handle == 0) continue;
    cmd_list->push_descriptors(COMPUTE_STAGES, compute.layout, i,
                               {.count = 1, .type = reshade::api::descriptor_type::constant_buffer, .descriptors = &compute.buffers[i]});
  }
  if (graphics.cmd_list == cmd_list) {
    for (uint32_t i = 0; i < graphics.tables.size(); ++i) {
      if (graphics.tables[i].handle == 0) continue;
      cmd_list->bind_descriptor_tables(reshade::api::shader_stage::all_graphics, graphics.layout, i, 1, &graphics.tables[i]);
    }
  }
  cmd_list->bind_pipeline(reshade::api::pipeline_stage::all, pipeline.pipeline);
}

inline void Use(DWORD reason) {
  renodx::utils::pipeline_layout::Use(reason);
  if (reason == DLL_PROCESS_ATTACH) {
    reshade::register_event<reshade::addon_event::push_descriptors>(OnPushDescriptors);
    reshade::register_event<reshade::addon_event::bind_descriptor_tables>(OnBindDescriptorTables);
    reshade::register_event<reshade::addon_event::push_constants>(OnPushConstants);
    reshade::register_event<reshade::addon_event::bind_pipeline>(OnBindPipeline);
    reshade::register_event<reshade::addon_event::copy_descriptor_tables>(OnCopyDescriptorTables);
    reshade::register_event<reshade::addon_event::reset_command_list>(OnResetCommandList);
  } else if (reason == DLL_PROCESS_DETACH) {
    reshade::unregister_event<reshade::addon_event::push_descriptors>(OnPushDescriptors);
    reshade::unregister_event<reshade::addon_event::bind_descriptor_tables>(OnBindDescriptorTables);
    reshade::unregister_event<reshade::addon_event::push_constants>(OnPushConstants);
    reshade::unregister_event<reshade::addon_event::bind_pipeline>(OnBindPipeline);
    reshade::unregister_event<reshade::addon_event::copy_descriptor_tables>(OnCopyDescriptorTables);
    reshade::unregister_event<reshade::addon_event::reset_command_list>(OnResetCommandList);
  }
}

}  // namespace deadisland2_rt::bindings
