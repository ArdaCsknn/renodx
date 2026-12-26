/*
 * SPDX-License-Identifier: MIT
 */

#define ImTextureID ImU64

#define DEBUG_LEVEL_0

#include <deps/imgui/imgui.h>
#include <include/reshade.hpp>

#include <embed/shaders.h>

#include <mutex>

#include "../../mods/shader.hpp"
#include "../../utils/settings.hpp"
#include "./debug_server.hpp"
#include "./upscaler_probe.hpp"

namespace {

float fix_reflections = 1.f;

renodx::mods::shader::CustomShaders custom_shaders = {
    // Disocclusion mask, read by screen space reflections.
    CustomShaderEntryCallback(0x60CB6414, [](reshade::api::command_list*) { return fix_reflections != 0.f; }),
};

renodx::utils::settings::Settings settings = {
    new renodx::utils::settings::Setting{
        .key = "FixReflections",
        .binding = &fix_reflections,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "Fix Missing Reflections",
        .section = "Fixes",
        .tooltip = "Restores screen space reflections missing from the top left when upscaling.",
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "RecordUpscalerInputs",
        .binding = &deadisland2_rt::upscaler_probe::enabled,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "Record Upscaler Inputs",
        .section = "Developer",
        .is_global = true,
    },
};

// UE4 creates and drops D3D12 devices while probing adapters, so the hook follows the device count.
std::mutex device_mutex;
uint32_t device_count = 0;

void OnInitDevice(reshade::api::device* device) {
  if (device->get_api() != reshade::api::device_api::d3d12) return;
  const std::scoped_lock lock(device_mutex);
  if (device_count++ != 0) return;
  deadisland2_rt::upscaler_probe::Install();
  deadisland2_rt::debug_server::Start();
}

void OnDestroyDevice(reshade::api::device* device) {
  if (device->get_api() != reshade::api::device_api::d3d12) return;
  const std::scoped_lock lock(device_mutex);
  if (device_count == 0 || --device_count != 0) return;
  deadisland2_rt::debug_server::server->Stop();
  deadisland2_rt::upscaler_probe::Uninstall();
}

}  // namespace

extern "C" __declspec(dllexport) constexpr const char* NAME = "RenoDX RT";
extern "C" __declspec(dllexport) constexpr const char* DESCRIPTION = "RenoDX ray tracing for Dead Island 2";

BOOL APIENTRY DllMain(HMODULE h_module, DWORD fdw_reason, LPVOID lpv_reserved) {
  switch (fdw_reason) {
    case DLL_PROCESS_ATTACH:
      if (!reshade::register_addon(h_module)) return FALSE;
      // Keeps this mod's config apart from the HDR mod's when both are loaded.
      renodx::utils::settings::global_name = "renodx-deadisland2-rt";
      renodx::utils::settings::use_presets = false;
      reshade::register_event<reshade::addon_event::init_device>(OnInitDevice);
      reshade::register_event<reshade::addon_event::destroy_device>(OnDestroyDevice);
      break;
    case DLL_PROCESS_DETACH:
      reshade::unregister_event<reshade::addon_event::init_device>(OnInitDevice);
      reshade::unregister_event<reshade::addon_event::destroy_device>(OnDestroyDevice);
      break;
  }

  renodx::utils::settings::Use(fdw_reason, &settings);
  renodx::mods::shader::Use(fdw_reason, custom_shaders);
  if (fdw_reason == DLL_PROCESS_DETACH) reshade::unregister_addon(h_module);
  return TRUE;
}
