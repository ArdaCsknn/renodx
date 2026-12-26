/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <nvsdk_ngx.h>
#include <nvsdk_ngx_helpers.h>

#include "../../utils/dlss/nvngx_host.hpp"
#include "../../utils/log.hpp"
#include "../../utils/path.hpp"
#include "./fsr2_api.hpp"

// Runs DLSS on the inputs the game prepared for FSR2.
// RenoDX's D3D12Reconstruction only covers DLAA with matching texture sizes, so super resolution lives here.
namespace deadisland2_rt::dlss {

using renodx::utils::dlss::nvngx_host::RenderPreset;

struct Quality {
  NVSDK_NGX_PerfQuality_Value value;
  const char* preset_parameter;
  const char* name;
};

struct Feature {
  NVSDK_NGX_Handle* handle = nullptr;
  fsr2::Size render_size = {};
  fsr2::Size display_size = {};
  Quality quality = {};
  RenderPreset preset = RenderPreset::DEFAULT;
  int flags = 0;
};

struct Session {
  Microsoft::WRL::ComPtr<ID3D12Device> device;
  NVSDK_NGX_Parameter* parameters = nullptr;
  bool initialized = false;
  bool supported = false;
  std::vector<std::pair<NVSDK_NGX_Handle*, uint64_t>> retired;  // Released once the fence reaches the value.
  std::string library;
  uint64_t creations = 0;
};

inline float preset = static_cast<float>(RenderPreset::DEFAULT);

inline Quality SelectQuality(const fsr2::Size& render, const fsr2::Size& display) {
  const float ratio = static_cast<float>(display.height) / static_cast<float>(render.height);
  // Midpoints between the game's FSR2 ratios: 1.5, 1.7, 2.0 and 3.0.
  if (ratio < 1.05f) return {NVSDK_NGX_PerfQuality_Value_DLAA, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_DLAA, "DLAA"};
  if (ratio < 1.6f) return {NVSDK_NGX_PerfQuality_Value_MaxQuality, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Quality, "Quality"};
  if (ratio < 1.85f) return {NVSDK_NGX_PerfQuality_Value_Balanced, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Balanced, "Balanced"};
  if (ratio < 2.5f) return {NVSDK_NGX_PerfQuality_Value_MaxPerf, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Performance, "Performance"};
  return {NVSDK_NGX_PerfQuality_Value_UltraPerformance, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_UltraPerformance, "Ultra Performance"};
}

inline bool Initialize(Session& session, fsr2::Failure* failure) {
  if (!session.initialized) {
    const auto game_path = renodx::utils::path::GetExecutableBasePath();
    // Optional folder for NVIDIA's development DLL, so the game's own copy stays untouched.
    const auto development_path = game_path / L"renodx-dev" / L"ngx";
    std::vector<const wchar_t*> paths;
    if (std::filesystem::exists(development_path / L"nvngx_dlss.dll")) paths.push_back(development_path.c_str());
    paths.push_back(game_path.c_str());
    const NVSDK_NGX_FeatureCommonInfo info = {
        .PathListInfo = {.Path = paths.data(), .Length = static_cast<unsigned int>(paths.size())},
    };
    auto result = NVSDK_NGX_D3D12_Init_with_ProjectID("5d0c1f0e-6a53-4b8e-9d0f-2c7b1e94a6d3", NVSDK_NGX_ENGINE_TYPE_CUSTOM,
                                                      "UE4-DeadIsland2", game_path.c_str(), session.device.Get(), &info);
    if (NVSDK_NGX_FAILED(result)) {
      *failure = {"DLSS could not start.", static_cast<uint32_t>(result)};
      return false;
    }
    session.initialized = true;
    result = NVSDK_NGX_D3D12_GetCapabilityParameters(&session.parameters);
    int available = 0;
    if (NVSDK_NGX_SUCCEED(result)) {
      result = session.parameters->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &available);
    }
    session.supported = NVSDK_NGX_SUCCEED(result) && available != 0;
  }
  if (!session.supported) {
    *failure = {"DLSS is not available on this system.", static_cast<uint32_t>(NVSDK_NGX_Result_FAIL_FeatureNotSupported)};
  }
  return session.supported;
}

inline void Retire(Session& session, Feature& feature, uint64_t fence_value) {
  if (feature.handle != nullptr) session.retired.emplace_back(feature.handle, fence_value);
  feature = {};
}

inline void ReleaseRetired(Session& session, uint64_t completed) {
  std::erase_if(session.retired, [completed](const auto& item) {
    if (completed < item.second) return false;
    NVSDK_NGX_D3D12_ReleaseFeature(item.first);
    return true;
  });
}

// Expects every feature to be retired.
inline void Shutdown(Session& session) {
  ReleaseRetired(session, UINT64_MAX);
  if (session.parameters != nullptr) NVSDK_NGX_D3D12_DestroyParameters(session.parameters);
  if (session.initialized) NVSDK_NGX_D3D12_Shutdown1(session.device.Get());
  session = {};
}

// Creates the feature when none fits the frame. Sets created when its history is empty.
inline bool Prepare(Session& session, Feature& feature, ID3D12GraphicsCommandList* list, const fsr2::ContextHeader& header,
                    const fsr2::DispatchDescription& description, bool automatic_exposure, uint64_t retire_value,
                    bool* created, fsr2::Failure* failure) {
  if (!Initialize(session, failure)) return false;

  int flags = 0;
  if ((header.flags & fsr2::FLAG_HDR) != 0) flags |= NVSDK_NGX_DLSS_Feature_Flags_IsHDR;
  if ((header.flags & fsr2::FLAG_DISPLAY_SIZE_MOTION) == 0) flags |= NVSDK_NGX_DLSS_Feature_Flags_MVLowRes;
  if ((header.flags & fsr2::FLAG_JITTERED_MOTION) != 0) flags |= NVSDK_NGX_DLSS_Feature_Flags_MVJittered;
  if ((header.flags & fsr2::FLAG_DEPTH_INVERTED) != 0) flags |= NVSDK_NGX_DLSS_Feature_Flags_DepthInverted;
  if ((header.flags & fsr2::FLAG_AUTO_EXPOSURE) != 0 || description.exposure.resource == nullptr || automatic_exposure) {
    flags |= NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
  }

  const auto quality = SelectQuality(description.render_size, header.display_size);
  const auto requested_preset = static_cast<RenderPreset>(preset);
  if (feature.handle != nullptr
      && feature.display_size.width == header.display_size.width && feature.display_size.height == header.display_size.height
      && feature.render_size.width == description.render_size.width && feature.render_size.height == description.render_size.height
      && feature.quality.value == quality.value && feature.preset == requested_preset && feature.flags == flags) {
    return true;
  }

  Retire(session, feature, retire_value);
  session.parameters->Set(quality.preset_parameter,
                         static_cast<unsigned int>(renodx::utils::dlss::nvngx_host::ToNativeRenderPreset(requested_preset)));
  NVSDK_NGX_DLSS_Create_Params create = {
      .Feature = {
          .InWidth = description.render_size.width,
          .InHeight = description.render_size.height,
          .InTargetWidth = header.display_size.width,
          .InTargetHeight = header.display_size.height,
          .InPerfQualityValue = quality.value,
      },
      .InFeatureCreateFlags = flags,
  };
  NVSDK_NGX_Handle* handle = nullptr;
  const auto result = NGX_D3D12_CREATE_DLSS_EXT(list, 1, 1, &handle, session.parameters, &create);
  if (NVSDK_NGX_FAILED(result)) {
    *failure = {"DLSS could not be created.", static_cast<uint32_t>(result)};
    return false;
  }
  feature = {
      .handle = handle,
      .render_size = description.render_size,
      .display_size = header.display_size,
      .quality = quality,
      .preset = requested_preset,
      .flags = flags,
  };
  *created = true;
  ++session.creations;

  std::wstring library(32768, L'\0');
  const auto* module = GetModuleHandleW(L"nvngx_dlss.dll");
  library.resize(module == nullptr ? 0 : GetModuleFileNameW(const_cast<HMODULE>(module), library.data(), static_cast<DWORD>(library.size())));
  session.library = std::filesystem::path(library).string();
  renodx::utils::log::i("deadisland2-rt: DLSS ", quality.name, " created, ",
                        description.render_size.width, "x", description.render_size.height, " -> ",
                        header.display_size.width, "x", header.display_size.height, ", library ", session.library);
  return true;
}

// Expects readable inputs and a writable output.
inline bool Evaluate(Session& session, const Feature& feature, ID3D12GraphicsCommandList* list, const fsr2::DispatchDescription& description,
                     bool reset, fsr2::Failure* failure) {
  const auto native = [](const fsr2::Resource& resource) { return static_cast<ID3D12Resource*>(resource.resource); };
  NVSDK_NGX_D3D12_DLSS_Eval_Params evaluate = {
      .Feature = {.pInColor = native(description.color), .pInOutput = native(description.output)},
      .pInDepth = native(description.depth),
      .pInMotionVectors = native(description.motion_vectors),
      .InJitterOffsetX = description.jitter_offset.x,
      .InJitterOffsetY = description.jitter_offset.y,
      .InRenderSubrectDimensions = {description.render_size.width, description.render_size.height},
      .InReset = reset ? 1 : 0,
      .InMVScaleX = description.motion_vector_scale.x,
      .InMVScaleY = description.motion_vector_scale.y,
      .pInExposureTexture = native(description.exposure),
      .InPreExposure = description.pre_exposure,
      .InExposureScale = 1.f,
      .InFrameTimeDeltaInMsec = description.frame_time_delta * 1000.f,  // The game passes seconds.
  };
  const auto result = NGX_D3D12_EVALUATE_DLSS_EXT(list, feature.handle, session.parameters, &evaluate);
  if (NVSDK_NGX_FAILED(result)) {
    *failure = {"DLSS failed to run.", static_cast<uint32_t>(result)};
    return false;
  }
  return true;
}

}  // namespace deadisland2_rt::dlss
