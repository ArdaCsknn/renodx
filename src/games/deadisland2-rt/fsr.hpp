/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <Windows.h>
#include <d3d12.h>

#include <atomic>
#include <cfloat>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "../../utils/log.hpp"
#include "../../utils/path.hpp"
#include "./amd-fsr/api/include/dx12/ffx_api_dx12.h"
#include "./amd-fsr/upscalers/include/ffx_upscale.h"
#include "./fsr2_api.hpp"

// Runs AMD's FSR 3 or 4 on the inputs the game prepared for FSR2.
// AMD's loader picks the newest version the graphics card supports.
namespace deadisland2_rt::fsr {

// The game masks shiny and see-through surfaces so that FSR keeps less of their history.
inline float use_game_masks = 1.f;
inline float stability = 0.f;

struct Library {
  HMODULE module = nullptr;
  PfnFfxCreateContext create = nullptr;
  PfnFfxDestroyContext destroy = nullptr;
  PfnFfxQuery query = nullptr;
  PfnFfxConfigure configure = nullptr;
  PfnFfxDispatch dispatch = nullptr;
};

struct Session {
  ffxContext context = nullptr;
  uint32_t flags = 0;
  fsr2::Size render_size = {};
  fsr2::Size display_size = {};
  float stability = 0.f;  // What the context runs with.
  std::string version;
  std::vector<std::string> available_versions;
  std::vector<std::pair<ffxContext, uint64_t>> retired;  // Destroyed once the fence reaches the value.
  uint64_t creations = 0;
};

inline Library library;

// The game's FSR2 flags have the same bits in the newer API.
static_assert(fsr2::FLAG_HDR == FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE);
static_assert(fsr2::FLAG_DISPLAY_SIZE_MOTION == FFX_UPSCALE_ENABLE_DISPLAY_RESOLUTION_MOTION_VECTORS);
static_assert(fsr2::FLAG_JITTERED_MOTION == FFX_UPSCALE_ENABLE_MOTION_VECTORS_JITTER_CANCELLATION);
static_assert(fsr2::FLAG_DEPTH_INVERTED == FFX_UPSCALE_ENABLE_DEPTH_INVERTED);
static_assert(fsr2::FLAG_AUTO_EXPOSURE == FFX_UPSCALE_ENABLE_AUTO_EXPOSURE);

// The game passes 0 for both camera planes. This is the engine's near plane, read from the running game.
// Its depth is reversed with an infinite far plane.
inline constexpr float CAMERA_NEAR = 10.f;
inline constexpr float METERS_PER_UNIT = 0.01f;

inline bool Load(fsr2::Failure* failure) {
  if (library.module == nullptr) {
    Library loaded = {
        .module = LoadLibraryW((renodx::utils::path::GetExecutableBasePath() / L"amd_fidelityfx_loader_dx12.dll").c_str()),
    };
    if (loaded.module == nullptr) {
      *failure = {"amd_fidelityfx_loader_dx12.dll is missing.", GetLastError()};
      return false;
    }
    loaded.create = reinterpret_cast<PfnFfxCreateContext>(GetProcAddress(loaded.module, "ffxCreateContext"));
    loaded.destroy = reinterpret_cast<PfnFfxDestroyContext>(GetProcAddress(loaded.module, "ffxDestroyContext"));
    loaded.query = reinterpret_cast<PfnFfxQuery>(GetProcAddress(loaded.module, "ffxQuery"));
    loaded.configure = reinterpret_cast<PfnFfxConfigure>(GetProcAddress(loaded.module, "ffxConfigure"));
    loaded.dispatch = reinterpret_cast<PfnFfxDispatch>(GetProcAddress(loaded.module, "ffxDispatch"));
    library = loaded;
  }
  if (library.create == nullptr || library.destroy == nullptr || library.query == nullptr || library.dispatch == nullptr) {
    *failure = {"amd_fidelityfx_loader_dx12.dll is not usable."};
    return false;
  }
  return true;
}

inline void Retire(Session& session, uint64_t fence_value) {
  if (session.context != nullptr) session.retired.emplace_back(session.context, fence_value);
  session.context = nullptr;
}

inline void ReleaseRetired(Session& session, uint64_t completed) {
  std::erase_if(session.retired, [completed](auto& item) {
    if (completed < item.second) return false;
    library.destroy(&item.first, nullptr);
    return true;
  });
}

inline void Shutdown(Session& session) {
  Retire(session, 0);
  ReleaseRetired(session, UINT64_MAX);
  session = {};
}

inline void OnMessage(uint32_t type, const wchar_t* message) {
  static std::atomic_uint32_t count = 0;
  if (count.fetch_add(1) >= 32) return;
  const auto text = std::filesystem::path(message).string();
  if (type == FFX_API_MESSAGE_TYPE_ERROR) {
    renodx::utils::log::e("deadisland2-rt: FSR: ", text);
  } else {
    renodx::utils::log::w("deadisland2-rt: FSR: ", text);
  }
}

// Creates the context when none fits the frame. Sets created when its history is empty.
inline bool Prepare(Session& session, ID3D12Device* device, const fsr2::ContextHeader& header,
                    const fsr2::DispatchDescription& description, bool automatic_exposure, uint64_t retire_value,
                    bool* created, fsr2::Failure* failure) {
  if (!Load(failure)) return false;

  uint32_t flags = (header.flags & (fsr2::FLAG_HDR | fsr2::FLAG_DISPLAY_SIZE_MOTION | fsr2::FLAG_JITTERED_MOTION | fsr2::FLAG_DEPTH_INVERTED))
                   | FFX_UPSCALE_ENABLE_DEPTH_INFINITE;
  if ((header.flags & fsr2::FLAG_AUTO_EXPOSURE) != 0 || description.exposure.resource == nullptr || automatic_exposure) {
    flags |= FFX_UPSCALE_ENABLE_AUTO_EXPOSURE;
  }
  if (session.context != nullptr && session.flags == flags
      && session.render_size.width == description.render_size.width && session.render_size.height == description.render_size.height
      && session.display_size.width == header.display_size.width && session.display_size.height == header.display_size.height) {
    return true;
  }

  Retire(session, retire_value);
  ffxCreateBackendDX12Desc backend = {.header = {.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12}, .device = device};
  ffxCreateContextDescUpscaleVersion api_version = {
      .header = {.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION, .pNext = &backend.header},
      .version = FFX_UPSCALER_VERSION,
  };
  ffxCreateContextDescUpscale create = {
      .header = {.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE, .pNext = &api_version.header},
      .flags = flags,
      .maxRenderSize = {description.render_size.width, description.render_size.height},
      .maxUpscaleSize = {header.display_size.width, header.display_size.height},
      .fpMessage = OnMessage,
  };
  ffxContext context = nullptr;
  const auto result = library.create(&context, &create.header, nullptr);
  if (result != FFX_API_RETURN_OK || context == nullptr) {
    *failure = {"FSR could not be created.", result};
    return false;
  }
  session.context = context;
  session.stability = 0.f;
  session.flags = flags;
  session.render_size = description.render_size;
  session.display_size = header.display_size;
  ++session.creations;
  *created = true;

  ffxQueryGetProviderVersion running = {.header = {.type = FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION}};
  session.version = library.query(&session.context, &running.header) == FFX_API_RETURN_OK && running.versionName != nullptr
                        ? running.versionName
                        : "(unknown version)";

  uint64_t count = 0;
  ffxQueryDescGetVersions versions = {
      .header = {.type = FFX_API_QUERY_DESC_TYPE_GET_VERSIONS},
      .createDescType = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE,
      .device = device,
      .outputCount = &count,
  };
  session.available_versions.clear();
  if (library.query(nullptr, &versions.header) == FFX_API_RETURN_OK && count != 0) {
    std::vector<uint64_t> ids(count);
    std::vector<const char*> names(count);
    versions.versionIds = ids.data();
    versions.versionNames = names.data();
    if (library.query(nullptr, &versions.header) == FFX_API_RETURN_OK) {
      names.resize((std::min)(static_cast<size_t>(count), names.size()));
      for (const auto* name : names) {
        if (name != nullptr) session.available_versions.emplace_back(name);
      }
    }
  }
  renodx::utils::log::i("deadisland2-rt: FSR ", session.version, " created, ",
                        description.render_size.width, "x", description.render_size.height, " -> ",
                        header.display_size.width, "x", header.display_size.height);
  return true;
}

// Expects readable inputs and a writable output, and leaves them that way.
inline bool Evaluate(Session& session, ID3D12GraphicsCommandList* list, const fsr2::ContextHeader& header,
                     const fsr2::DispatchDescription& description, bool reset, fsr2::Failure* failure) {
  const auto input = [](const fsr2::Resource& resource) {
    return ffxApiGetResourceDX12(static_cast<ID3D12Resource*>(resource.resource), FFX_API_RESOURCE_STATE_COMPUTE_READ);
  };
  const bool automatic_exposure = (session.flags & FFX_UPSCALE_ENABLE_AUTO_EXPOSURE) != 0;
  const ffxDispatchDescUpscale dispatch = {
      .header = {.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE},
      .commandList = list,
      .color = input(description.color),
      .depth = input(description.depth),
      .motionVectors = input(description.motion_vectors),
      .exposure = automatic_exposure ? FfxApiResource{} : input(description.exposure),
      .reactive = use_game_masks != 0.f ? input(description.reactive) : FfxApiResource{},
      .transparencyAndComposition = use_game_masks != 0.f ? input(description.transparency_and_composition) : FfxApiResource{},
      .output = ffxApiGetResourceDX12(static_cast<ID3D12Resource*>(description.output.resource), FFX_API_RESOURCE_STATE_UNORDERED_ACCESS),
      .jitterOffset = {description.jitter_offset.x, description.jitter_offset.y},
      .motionVectorScale = {description.motion_vector_scale.x, description.motion_vector_scale.y},
      .renderSize = {description.render_size.width, description.render_size.height},
      .upscaleSize = {header.display_size.width, header.display_size.height},
      .enableSharpening = description.enable_sharpening,
      .sharpness = description.sharpness,
      .frameTimeDelta = description.frame_time_delta * 1000.f,  // The game passes seconds.
      .preExposure = description.pre_exposure,
      .reset = reset,
      .cameraNear = description.camera_near > 0.f ? description.camera_near : CAMERA_NEAR,
      .cameraFar = FLT_MAX,
      .cameraFovAngleVertical = description.camera_fov_vertical,
      .viewSpaceToMetersFactor = METERS_PER_UNIT,
  };
  if (session.stability != stability && library.configure != nullptr) {
    // How much FSR distrusts its history when a pixel moves or changes brightness. AMD's default is 1.
    float distrust = 1.f - (stability * 0.01f);
    for (const uint64_t key : {FFX_API_CONFIGURE_UPSCALE_KEY_FVELOCITYFACTOR, FFX_API_CONFIGURE_UPSCALE_KEY_FSHADINGCHANGESCALE}) {
      const ffxConfigureDescUpscaleKeyValue value = {
          .header = {.type = FFX_API_CONFIGURE_DESC_TYPE_UPSCALE_KEYVALUE},
          .key = key,
          .ptr = &distrust,
      };
      if (const auto configured = library.configure(&session.context, &value.header); configured != FFX_API_RETURN_OK) {
        renodx::utils::log::w("deadisland2-rt: FSR ", session.version, " rejected the stability setting, error ", configured, ".");
      }
    }
    session.stability = stability;
  }
  const auto result = library.dispatch(&session.context, &dispatch.header);
  if (result != FFX_API_RETURN_OK) *failure = {"FSR failed to run.", result};
  return result == FFX_API_RETURN_OK;
}

}  // namespace deadisland2_rt::fsr
