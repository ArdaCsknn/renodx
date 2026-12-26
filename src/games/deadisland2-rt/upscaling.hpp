/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <include/reshade.hpp>

#include "../../utils/directx.hpp"
#include "../../utils/log.hpp"
#include "./character_view.hpp"
#include "./dlss.hpp"
#include "./film_grain.hpp"
#include "./fsr.hpp"
#include "./fsr2_api.hpp"
#include "./motion_vectors.hpp"

// Picks the upscaler that replaces the game's own FSR2 or TAA pass, and times it.
namespace deadisland2_rt::upscaling {

// Values of the Upscaler setting. The first keeps what the game uses.
inline constexpr float MODE_GAME = 0.f;
inline constexpr float MODE_DLSS = 1.f;
inline constexpr float MODE_FSR = 2.f;
inline constexpr float MODE_NONE = -1.f;

enum class Backend : uint8_t { FSR2, DLSS, FSR };
inline constexpr std::array BACKEND_NAMES = {"FSR2", "DLSS", "FSR"};

struct GpuTime {
  double milliseconds = 0.0;  // Smoothed.
  uint64_t samples = 0;
};

inline constexpr uint32_t TIMER_SLOTS = 16;
// The readback buffer holds every slot's timestamps, then one exposure texture copy per slot.
inline constexpr uint64_t EXPOSURE_STRIDE = D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
static_assert(TIMER_SLOTS * 2 * sizeof(uint64_t) <= EXPOSURE_STRIDE);

struct TimerSlot {
  uint64_t retire = 0;
  GpuTime* time = nullptr;
  bool exposure = false;
};

// What an upscaler keeps between the frames of one view.
struct View {
  dlss::Feature dlss;
  fsr::Session fsr;
  motion_vectors::Pass motion_vectors;  // Only for TAA. FSR2 gets the game's.
  const void* context = nullptr;
  std::optional<Backend> last_backend;  // The other upscalers' histories are stale.
  uint64_t last_dispatch = 0;  // Value of Device::signaled at the last upscaler call.
};

struct Device {
  Microsoft::WRL::ComPtr<ID3D12Device> device;
  dlss::Session dlss;
  View scene;
  View character;  // The character a menu draws over its background.
  character_view::Pass character_pass;

  // Signaled once per present. Work recorded now is finished two signals from now.
  Microsoft::WRL::ComPtr<ID3D12Fence> fence;
  uint64_t signaled = 0;

  Microsoft::WRL::ComPtr<ID3D12QueryHeap> queries;
  Microsoft::WRL::ComPtr<ID3D12Resource> readback;
  std::array<TimerSlot, TIMER_SLOTS> slots = {};
  uint32_t next_slot = 0;
  uint64_t timestamp_frequency = 0;

  film_grain::Pass film_grain;
};

struct Status {
  std::string message = "Not used yet.";
  uint32_t last_error = 0;
  uint64_t resets = 0;
  std::array<uint64_t, BACKEND_NAMES.size()> frames = {};
  std::array<GpuTime, BACKEND_NAMES.size()> gpu_times = {};
  uint64_t character_frames = 0;
  GpuTime character_gpu_time;
  std::array<float, 16> exposure = {};  // The game's 4x1 RGBA exposure texture.
};

inline float mode = MODE_GAME;
// The game skips its upscaler at ratios up to 1.0003. At 1.0005 it renders 3839x2159 for a 3840x2160 screen.
inline float native_ratio = 1.0005f;
inline float automatic_exposure = 1.f;
// Percent of the output's width and height to render without the game's FSR2. The first is DLAA and FSR Native AA.
inline constexpr std::array RENDER_PERCENTAGES = {100.f, 100.f / 1.5f, 100.f / 1.7f, 50.f};
inline constexpr float QUALITY_CUSTOM = static_cast<float>(RENDER_PERCENTAGES.size());
inline float render_quality = 1.f;
inline float custom_percentage = 67.f;
inline float settled_percentage = 67.f;  // The custom one, once its slider rests. A new size rebuilds the upscaler.

// The mode that failed. The game's own pass runs in its place until another mode is chosen.
inline std::atomic<float> failed_mode = MODE_NONE;
inline float failed_character_mode = MODE_NONE;  // The same for the character in menus.

inline std::mutex mutex;
inline std::unique_ptr<Device>& state = *new std::unique_ptr<Device>();  // Never destroyed at process exit.
inline Status status;

inline bool Active() { return mode != MODE_GAME && failed_mode != mode; }

// Tries a failed upscaler again once another was chosen.
inline void ForgetOldFailures() {
  if (failed_mode != mode) failed_mode = MODE_NONE;
  if (failed_character_mode != mode) failed_character_mode = MODE_NONE;
}

// The render resolution DLSS or FSR wants from the game's TAA, or 0 for the game's choice.
inline float RenderPercentage() {
  if (!Active()) return 0.f;
  return render_quality >= QUALITY_CUSTOM ? settled_percentage : RENDER_PERCENTAGES[static_cast<size_t>(render_quality)];
}

inline bool RendersAtFullResolution() { return RenderPercentage() >= 100.f; }

// Called once per frame.
inline void SettleCustomPercentage() {
  constexpr uint64_t REST_MILLISECONDS = 300;
  static float last = custom_percentage;
  static uint64_t changed = 0;
  const uint64_t now = GetTickCount64();
  if (std::exchange(last, custom_percentage) != custom_percentage) changed = now;
  if (now - changed >= REST_MILLISECONDS) settled_percentage = custom_percentage;
}

inline void Fail(const fsr2::Failure& failure) {
  failed_mode = mode;
  status.message = failure.message + " Using the game's own.";
  status.last_error = failure.code;
  renodx::utils::log::e("deadisland2-rt: ", status.message, " code=", failure.code);
}

// Values the game's FSR2 build converts to D3D12 states before its own barriers.
inline D3D12_RESOURCE_STATES ToD3D12State(uint32_t ffx_state) {
  switch (ffx_state) {
    case 1:  return D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    case 2:  return D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    case 4:  return D3D12_RESOURCE_STATE_COPY_SOURCE;
    case 6:  return D3D12_RESOURCE_STATE_GENERIC_READ;
    case 8:  return D3D12_RESOURCE_STATE_COPY_DEST;
    case 16: return D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    default: return D3D12_RESOURCE_STATE_COMMON;
  }
}

// The game hands FSR2 ReShade's command list. NGX and our queries record on the one below it.
inline ID3D12GraphicsCommandList* GetNativeCommandList(void* command_list) {
  auto* list = static_cast<ID3D12GraphicsCommandList*>(command_list);
  renodx::utils::directx::ReShadeRetrieveBaseInterface* base = nullptr;
  if (FAILED(list->QueryInterface(&base)) || base == nullptr) return list;
  base->Release();
  return reinterpret_cast<ID3D12GraphicsCommandList*>(base);
}

inline bool CreateDeviceObjects(Device& target) {
  const D3D12_QUERY_HEAP_DESC query_desc = {.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP, .Count = TIMER_SLOTS * 2};
  const D3D12_HEAP_PROPERTIES heap = {.Type = D3D12_HEAP_TYPE_READBACK};
  const D3D12_RESOURCE_DESC buffer = {
      .Dimension = D3D12_RESOURCE_DIMENSION_BUFFER,
      .Width = EXPOSURE_STRIDE * (TIMER_SLOTS + 1),
      .Height = 1,
      .DepthOrArraySize = 1,
      .MipLevels = 1,
      .SampleDesc = {.Count = 1},
      .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
  };
  return SUCCEEDED(target.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&target.fence)))
         && SUCCEEDED(target.device->CreateQueryHeap(&query_desc, IID_PPV_ARGS(&target.queries)))
         && SUCCEEDED(target.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer, D3D12_RESOURCE_STATE_COPY_DEST,
                                                             nullptr, IID_PPV_ARGS(&target.readback)));
}

// Returns the state for the command list's device, or null when its objects cannot be created.
inline Device* GetDevice(ID3D12GraphicsCommandList* list) {
  Microsoft::WRL::ComPtr<ID3D12Device> device;
  if (FAILED(list->GetDevice(IID_PPV_ARGS(&device)))) return nullptr;
  if (state == nullptr) {
    auto created = std::make_unique<Device>();
    created->device = device;
    created->dlss.device = device;
    if (!CreateDeviceObjects(*created)) return nullptr;
    state = std::move(created);
  }
  return state->device == device ? state.get() : nullptr;
}

// Reads a finished timer slot and starts the next one. Returns the slot's index.
inline uint32_t BeginTimer(Device& target, ID3D12GraphicsCommandList* list, GpuTime* gpu_time) {
  const uint32_t index = target.next_slot;
  auto& slot = target.slots[index];
  if (slot.retire != 0 && target.timestamp_frequency != 0 && target.fence->GetCompletedValue() >= slot.retire) {
    const D3D12_RANGE range = {.Begin = index * 2 * sizeof(uint64_t), .End = (index + 1) * 2 * sizeof(uint64_t)};
    void* data = nullptr;
    if (SUCCEEDED(target.readback->Map(0, &range, &data))) {
      const auto* ticks = static_cast<const uint64_t*>(data) + (index * 2);
      if (ticks[1] > ticks[0]) {
        const double value = static_cast<double>(ticks[1] - ticks[0]) * 1000.0 / static_cast<double>(target.timestamp_frequency);
        auto& time = *slot.time;
        time.milliseconds = time.samples++ == 0 ? value : (time.milliseconds * 0.95) + (value * 0.05);
      }
      constexpr D3D12_RANGE WRITTEN = {};
      target.readback->Unmap(0, &WRITTEN);
    }
    const D3D12_RANGE exposure_range = {
        .Begin = EXPOSURE_STRIDE * (index + 1),
        .End = (EXPOSURE_STRIDE * (index + 1)) + sizeof(status.exposure),
    };
    if (slot.exposure && SUCCEEDED(target.readback->Map(0, &exposure_range, &data))) {
      std::memcpy(status.exposure.data(), static_cast<const uint8_t*>(data) + exposure_range.Begin, sizeof(status.exposure));
      constexpr D3D12_RANGE WRITTEN = {};
      target.readback->Unmap(0, &WRITTEN);
    }
  }
  slot = {.retire = target.signaled + 2, .time = gpu_time};
  target.next_slot = (index + 1) % TIMER_SLOTS;
  list->EndQuery(target.queries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, index * 2);
  return index;
}

inline void EndTimer(Device& target, ID3D12GraphicsCommandList* list, uint32_t index) {
  list->EndQuery(target.queries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, (index * 2) + 1);
  list->ResolveQueryData(target.queries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, index * 2, 2, target.readback.Get(), index * 2 * sizeof(uint64_t));
}

// Copies the exposure texture for the status tool. The game hands it over ready to be copied from.
inline void CopyExposure(Device& target, ID3D12GraphicsCommandList* list, const fsr2::Resource& exposure, uint32_t index) {
  auto* resource = static_cast<ID3D12Resource*>(exposure.resource);
  if (resource == nullptr || ToD3D12State(exposure.state) != D3D12_RESOURCE_STATE_COPY_SOURCE) return;
  const auto desc = resource->GetDesc();
  if (desc.Format != DXGI_FORMAT_R32G32B32A32_FLOAT || desc.Width != 4 || desc.Height != 1) return;
  const D3D12_TEXTURE_COPY_LOCATION destination = {
      .pResource = target.readback.Get(),
      .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
      .PlacedFootprint = {
          .Offset = EXPOSURE_STRIDE * (index + 1),
          .Footprint = {.Format = desc.Format, .Width = 4, .Height = 1, .Depth = 1, .RowPitch = D3D12_TEXTURE_DATA_PITCH_ALIGNMENT},
      },
  };
  const D3D12_TEXTURE_COPY_LOCATION source = {.pResource = resource, .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
  list->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
  target.slots[index].exposure = true;
}

// Runs the chosen upscaler. On failure the resources are back in the states the game declared.
inline bool Run(Device& target, View& view, ID3D12GraphicsCommandList* list, const fsr2::ContextHeader& header,
                const fsr2::DispatchDescription& description, Backend backend, bool reset, fsr2::Failure* failure) {
  // FSR2 leaves its inputs readable and its output writable, and the game carries on from there. Do the same.
  std::vector<D3D12_RESOURCE_BARRIER> barriers;
  const auto transition = [&barriers](const fsr2::Resource& resource, D3D12_RESOURCE_STATES after) {
    const auto before = ToD3D12State(resource.state);
    if (resource.resource == nullptr || (before & after) == after) return;
    for (const auto& barrier : barriers) {
      if (barrier.Transition.pResource == resource.resource) return;
    }
    barriers.push_back({
        .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
        .Transition = {
            .pResource = static_cast<ID3D12Resource*>(resource.resource),
            .Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
            .StateBefore = before,
            .StateAfter = after,
        },
    });
  };
  for (const auto* input : {&description.color, &description.depth, &description.motion_vectors, &description.exposure,
                            &description.reactive, &description.transparency_and_composition}) {
    transition(*input, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  }
  transition(description.output, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  if (!barriers.empty()) list->ResourceBarrier(static_cast<UINT>(barriers.size()), barriers.data());

  const bool succeeded = backend == Backend::DLSS
                             ? dlss::Evaluate(target.dlss, view.dlss, list, description, reset, failure)
                             : fsr::Evaluate(view.fsr, list, header, description, reset, failure);
  if (!succeeded && !barriers.empty()) {
    for (auto& barrier : barriers) std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
    list->ResourceBarrier(static_cast<UINT>(barriers.size()), barriers.data());
  }
  return succeeded;
}

// Drops the upscalers' memory while the game's own pass runs.
inline void ReleaseUpscalers(Device& target, View& view) {
  view.last_dispatch = target.signaled;
  dlss::Retire(target.dlss, view.dlss, target.signaled + 2);
  fsr::Retire(view.fsr, target.signaled + 2);
}

// Writes the upscaled image with the chosen upscaler. On failure the output is untouched.
inline bool Upscale(Device& target, View& view, ID3D12GraphicsCommandList* list, const fsr2::ContextHeader& header,
                    const fsr2::DispatchDescription& description, Backend* used, bool* was_reset, fsr2::Failure* failure) {
  const bool changed_context = std::exchange(view.context, &header) != &header;
  view.last_dispatch = target.signaled;
  const uint64_t retire_value = target.signaled + 2;
  const auto backend = mode == MODE_DLSS ? Backend::DLSS : Backend::FSR;
  if (backend != Backend::DLSS) dlss::Retire(target.dlss, view.dlss, retire_value);
  if (backend != Backend::FSR) fsr::Retire(view.fsr, retire_value);

  bool reset = description.reset || changed_context || view.last_backend != backend;
  const bool use_automatic_exposure = automatic_exposure != 0.f;
  bool succeeded = false;
  if (description.color.resource == nullptr || description.depth.resource == nullptr || description.motion_vectors.resource == nullptr
      || description.output.resource == nullptr || description.render_size.width == 0 || description.render_size.height == 0) {
    *failure = {.message = "The game did not provide every upscaler input."};
  } else if (backend == Backend::DLSS
                 ? dlss::Prepare(target.dlss, view.dlss, list, header, description, use_automatic_exposure, retire_value, &reset, failure)
                 : fsr::Prepare(view.fsr, target.device.Get(), header, description, use_automatic_exposure, retire_value, &reset, failure)) {
    const auto timer = BeginTimer(target, list, &view == &target.scene ? &status.gpu_times[static_cast<size_t>(backend)] : &status.character_gpu_time);
    CopyExposure(target, list, description.exposure, timer);
    succeeded = Run(target, view, list, header, description, backend, reset, failure);
    EndTimer(target, list, timer);
  }
  if (!succeeded) return false;
  *used = backend;
  *was_reset = reset;
  view.last_backend = backend;
  target.film_grain.Draw(target.device.Get(), list, description.output);
  return true;
}

// Upscales the scene. On failure the game's own pass should run.
inline bool UpscaleScene(Device& target, ID3D12GraphicsCommandList* list, const fsr2::ContextHeader& header,
                         const fsr2::DispatchDescription& description, Backend* used) {
  fsr2::Failure failure;
  bool reset = false;
  if (!Upscale(target, target.scene, list, header, description, used, &reset, &failure)) {
    Fail(failure);
    return false;
  }
  ++status.frames[static_cast<size_t>(*used)];
  if (reset) ++status.resets;
  status.message = *used == Backend::DLSS ? std::string("DLSS ") + target.scene.dlss.quality.name : "FSR " + target.scene.fsr.version;
  status.message += ", " + std::to_string(description.render_size.width) + "x" + std::to_string(description.render_size.height);
  return true;
}

// Runs the chosen upscaler, or the game's FSR2 when that is chosen or the other fails.
inline int32_t Dispatch(void* context, const fsr2::DispatchDescription* description, fsr2::DispatchFunction original, Backend* used) {
  *used = Backend::FSR2;
  if (context == nullptr || description == nullptr || description->command_list == nullptr) return original(context, description);

  const std::scoped_lock lock(mutex);
  ForgetOldFailures();
  auto* list = GetNativeCommandList(description->command_list);
  auto* target = GetDevice(list);
  if (target == nullptr) {
    if (Active()) Fail({.message = "The game's D3D12 device could not be used."});
    return original(context, description);
  }
  if (Active() && UpscaleScene(*target, list, *static_cast<const fsr2::ContextHeader*>(context), *description, used)) return 0;

  ReleaseUpscalers(*target, target->scene);
  auto description_copy = *description;
  description_copy.reset |= target->scene.last_backend.value_or(Backend::FSR2) != Backend::FSR2;
  target->scene.last_backend = Backend::FSR2;
  if (mode == MODE_GAME) status.message = "FSR 2";
  const auto timer = BeginTimer(*target, list, &status.gpu_times[static_cast<size_t>(Backend::FSR2)]);
  CopyExposure(*target, list, description->exposure, timer);
  const auto result = original(context, &description_copy);
  EndTimer(*target, list, timer);
  ++status.frames[static_cast<size_t>(Backend::FSR2)];
  if (result == 0) target->film_grain.Draw(target->device.Get(), list, description->output);
  return result;
}

// Makes the motion vectors the game's TAA works without.
inline fsr2::Resource DrawMotionVectors(Device& target, View& view, ID3D12GraphicsCommandList* list, const motion_vectors::Inputs& motion) {
  return {
      .resource = view.motion_vectors.Draw(target.device.Get(), list, motion, target.signaled + 2),
      .name = L"RenoDX motion vectors",
      .width = motion.display_size.width,
      .height = motion.display_size.height,
      .state = 2,  // Ready to be read.
  };
}

// Runs the chosen upscaler on the inputs of the game's TAA. Leaves the command list's compute state changed.
inline bool ReplaceTemporalAa(ID3D12GraphicsCommandList* list, const fsr2::ContextHeader& header, fsr2::DispatchDescription* description,
                              const motion_vectors::Inputs& motion, Backend* used) {
  const std::scoped_lock lock(mutex);
  ForgetOldFailures();
  auto* target = GetDevice(list);
  if (target == nullptr) {
    Fail({.message = "The game's D3D12 device could not be used."});
    return false;
  }
  description->command_list = list;
  description->motion_vectors = DrawMotionVectors(*target, target->scene, list, motion);
  return UpscaleScene(*target, list, header, *description, used);
}

inline bool ReplacesCharacter() { return Active() && failed_character_mode != mode; }

// Runs the chosen upscaler for the character in a menu, after the game's TAA drew it, and replaces its color.
// Leaves the command list's compute state changed.
inline bool ReplaceCharacter(ID3D12GraphicsCommandList* list, const fsr2::ContextHeader& header, fsr2::DispatchDescription* description,
                             const motion_vectors::Inputs& motion, Backend* used) {
  const std::scoped_lock lock(mutex);
  fsr2::Failure failure = {.message = "The menu character's upscaler could not be set up."};
  auto* target = GetDevice(list);
  auto* texture = target == nullptr ? nullptr : target->character_pass.Prepare(target->device.Get(), motion.display_size, target->signaled + 2);
  if (texture != nullptr) {
    auto& view = target->character;
    auto* output = static_cast<ID3D12Resource*>(std::exchange(description->output.resource, texture));
    description->command_list = list;
    description->motion_vectors = DrawMotionVectors(*target, view, list, motion);
    description->reset |= target->signaled - view.last_dispatch > 2;  // The menu was closed since.
    bool reset = false;
    if (Upscale(*target, view, list, header, *description, used, &reset, &failure)) {
      target->character_pass.Draw(target->device.Get(), list, output, *used == Backend::DLSS);
      ++status.character_frames;
      return true;
    }
  }
  failed_character_mode = mode;
  renodx::utils::log::e("deadisland2-rt: keeping the game's TAA for the menu character. ", failure.message, " code=", failure.code);
  return false;
}

// Called for every frame the game's TAA draws itself.
inline void OnGameTemporalAa() {
  const std::scoped_lock lock(mutex);
  ForgetOldFailures();
  if (mode == MODE_GAME) status.message = "Game TAA";
  if (state == nullptr) return;
  ReleaseUpscalers(*state, state->scene);
  state->scene.last_backend = Backend::FSR2;  // Any other upscaler starts with an empty history.
}

inline void OnPresent(reshade::api::command_queue* queue, reshade::api::swapchain*, const reshade::api::rect*,
                      const reshade::api::rect*, uint32_t, const reshade::api::rect*) {
  if (queue->get_device()->get_api() != reshade::api::device_api::d3d12) return;
  const std::scoped_lock lock(mutex);
  if (state == nullptr || reinterpret_cast<ID3D12Device*>(queue->get_device()->get_native()) != state->device.Get()) return;
  auto* native_queue = reinterpret_cast<ID3D12CommandQueue*>(queue->get_native());
  if (state->timestamp_frequency == 0) native_queue->GetTimestampFrequency(&state->timestamp_frequency);
  if (SUCCEEDED(native_queue->Signal(state->fence.Get(), state->signaled + 1))) ++state->signaled;

  const auto completed = state->fence->GetCompletedValue();
  // Free the character's upscaler a while after the menu closes.
  if (auto& view = state->character; view.last_backend.has_value() && state->signaled - view.last_dispatch > 120) {
    ReleaseUpscalers(*state, view);
    state->character_pass.Retire(state->signaled + 2);
    view.last_backend.reset();
  }
  dlss::ReleaseRetired(state->dlss, completed);
  state->character_pass.ReleaseRetired(completed);
  for (auto* view : {&state->scene, &state->character}) {
    fsr::ReleaseRetired(view->fsr, completed);
    view->motion_vectors.ReleaseRetired(completed);
  }
}

inline void OnDestroyDevice(reshade::api::device* device) {
  const std::scoped_lock lock(mutex);
  if (state == nullptr || reinterpret_cast<ID3D12Device*>(device->get_native()) != state->device.Get()) return;
  for (auto* view : {&state->scene, &state->character}) {
    dlss::Retire(state->dlss, view->dlss, 0);
    fsr::Shutdown(view->fsr);
  }
  dlss::Shutdown(state->dlss);
  state.reset();
}

}  // namespace deadisland2_rt::upscaling
