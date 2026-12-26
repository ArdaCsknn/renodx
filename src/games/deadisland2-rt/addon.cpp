/*
 * SPDX-License-Identifier: MIT
 */

#define ImTextureID ImU64

#define DEBUG_LEVEL_0

#include <deps/imgui/imgui.h>
#include <include/reshade.hpp>

#include <mutex>

#include "../../utils/settings.hpp"
#include "./character_image.hpp"
#include "./debug_server.hpp"
#include "./dlss.hpp"
#include "./film_grain.hpp"
#include "./reflection_input.hpp"
#include "./shader_replacements.hpp"
#include "./temporal_aa.hpp"
#include "./upscaler.hpp"
#include "./upscaling.hpp"

namespace {

renodx::utils::settings::Settings settings = {
    new renodx::utils::settings::Setting{
        .key = "Upscaler",
        .binding = &deadisland2_rt::upscaling::mode,
        .value_type = renodx::utils::settings::SettingValueType::INTEGER,
        .default_value = deadisland2_rt::upscaling::MODE_GAME,
        .label = "Upscaler",
        .section = "Upscaling",
        .tooltip = "Replaces the anti-aliasing chosen in the game's settings, TAA or FSR 2.",
        .labels = {"Game", "DLSS", "FSR 3/4"},
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "RenderScale",
        .binding = &deadisland2_rt::upscaling::render_quality,
        .value_type = renodx::utils::settings::SettingValueType::INTEGER,
        .default_value = 1.f,
        .label = "Render Resolution",
        .section = "Upscaling",
        .tooltip = "The first is DLAA with DLSS, Native AA with FSR 3/4. The others need TAA in the game's settings; with FSR 2, its own quality level is used.",
        .labels = {"DLAA / Native AA", "Quality", "Balanced", "Performance", "Custom"},
        .is_enabled = [] { return deadisland2_rt::upscaling::mode != deadisland2_rt::upscaling::MODE_GAME; },
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "CustomRenderScale",
        .binding = &deadisland2_rt::upscaling::custom_percentage,
        .default_value = 67.f,
        .label = "Custom Resolution",
        .section = "Upscaling",
        .tooltip = "Used with TAA. Percent of the screen's width and height.",
        .min = 50.f,
        .max = 100.f,
        .format = "%.0f%%",
        .is_enabled = [] { return deadisland2_rt::upscaling::mode != deadisland2_rt::upscaling::MODE_GAME
                                    && deadisland2_rt::upscaling::render_quality == deadisland2_rt::upscaling::QUALITY_CUSTOM; },
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "RecommendedMipBias",
        .binding = &deadisland2_rt::console_variables::recommended_mip_bias,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "Sharper Textures",
        .section = "Upscaling",
        .tooltip = "Used with TAA. Uses the texture detail NVIDIA and AMD recommend for the render resolution.",
        .is_enabled = [] { return deadisland2_rt::upscaling::mode != deadisland2_rt::upscaling::MODE_GAME; },
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "DlssPreset",
        .binding = &deadisland2_rt::dlss::preset,
        .value_type = renodx::utils::settings::SettingValueType::INTEGER,
        .default_value = 0.f,
        .label = "DLSS Model Preset",
        .section = "Upscaling",
        .labels = {"Default", "J", "K", "L", "M"},
        .is_enabled = [] { return deadisland2_rt::upscaling::mode == deadisland2_rt::upscaling::MODE_DLSS; },
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "UpscalerStatus",
        .value_type = renodx::utils::settings::SettingValueType::CUSTOM,
        .label = "Running",
        .section = "Upscaling",
        .on_draw = [] {
          const std::scoped_lock lock(deadisland2_rt::upscaling::mutex);
          ImGui::LabelText("Running", "%s", deadisland2_rt::upscaling::status.message.c_str());
          return false;
        },
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "FsrGameMasks",
        .binding = &deadisland2_rt::fsr::use_game_masks,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "FSR Reactive Masks",
        .section = "Upscaling",
        .tooltip = "Used with FSR 2. Off steadies fine detail like broken glass with FSR 3/4, but effects and moving glass may leave trails.",
        .is_enabled = [] { return deadisland2_rt::upscaling::mode == deadisland2_rt::upscaling::MODE_FSR; },
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "FsrStability",
        .binding = &deadisland2_rt::fsr::stability,
        .default_value = 0.f,
        .label = "FSR Stability",
        .section = "Upscaling",
        .tooltip = "Reduces shimmer with FSR 3/4. High values may add ghosting. 0 is AMD's default.",
        .is_enabled = [] { return deadisland2_rt::upscaling::mode == deadisland2_rt::upscaling::MODE_FSR; },
        .max = 100.f,
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "Sharpening",
        .binding = &deadisland2_rt::console_variables::sharpening,
        .default_value = deadisland2_rt::console_variables::GAME_SHARPENING,
        .label = "Sharpening",
        .section = "Sharpening",
        .tooltip = "Strength of the game's RCAS sharpening. 71 is the game's own.",
        .max = 100.f,
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "FixCharacterHair",
        .binding = &deadisland2_rt::shader_replacements::fix_character_hair,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "Fix Menu Character Hair",
        .section = "Sharpening",
        .tooltip = "Keeps sharpening from adding black dots to hair in menus.",
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "GameFilmGrain",
        .binding = &deadisland2_rt::shader_replacements::game_film_grain,
        .default_value = 100.f,
        .label = "Game Film Grain",
        .section = "Film Grain",
        .max = 100.f,
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "FilmGrain",
        .binding = &deadisland2_rt::film_grain::strength,
        .default_value = 0.f,
        .label = "RenoDX Film Grain",
        .section = "Film Grain",
        .max = 100.f,
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "FixReflections",
        .binding = &deadisland2_rt::reflection_input::fix_missing,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "Fix Missing Reflections",
        .section = "Reflections",
        .tooltip = "Restores screen space reflections missing from the top left when upscaling.",
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "ReflectionDenoiser",
        .binding = &deadisland2_rt::console_variables::reflection_denoiser,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 0.f,
        .label = "Denoise Reflections",
        .section = "Reflections",
        .tooltip = "Reduces grain in screen space reflections.",
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "FixReflectionNoise",
        .binding = &deadisland2_rt::reflection_input::fix_noise,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "Fix Reflection Noise",
        .section = "Reflections",
        .tooltip = "Lets upscalers clean up the grain in reflections. No performance cost.",
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "FixReflectionDither",
        .binding = &deadisland2_rt::reflection_input::fix_dither,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 0.f,
        .label = "Fix Reflection Dither",
        .section = "Reflections",
        .tooltip = "Removes the dotted edges in reflections on smooth surfaces.",
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "FastReflectionNoise",
        .binding = &deadisland2_rt::reflection_input::fast_noise,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "FAST Reflection Noise",
        .section = "Reflections",
        .tooltip = "Makes reflection noise finer and easier to denoise.",
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "ReflectionQuality",
        .binding = &deadisland2_rt::reflection_input::quality,
        .value_type = renodx::utils::settings::SettingValueType::INTEGER,
        .default_value = 0.f,
        .label = "Reflection Quality",
        .section = "Reflections",
        .tooltip = "Traces screen space reflections with more rays and steps. Costs performance.",
        .labels = {"Game", "Medium", "High"},
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "DlssAutomaticExposure",
        .binding = &deadisland2_rt::upscaling::automatic_exposure,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "Automatic Exposure",
        .section = "Developer",
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "DlaaRenderRatio",
        .binding = &deadisland2_rt::upscaling::native_ratio,
        .default_value = 1.0005f,
        .label = "Native AA Render Ratio",
        .section = "Developer",
        .min = 1.f,
        .max = 1.1f,
        .format = "%.5f",
        .is_global = true,
    },
    new renodx::utils::settings::Setting{
        .key = "RecordUpscalerInputs",
        .binding = &deadisland2_rt::upscaler::enabled,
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
  deadisland2_rt::upscaler::Install();
  deadisland2_rt::character_image::Install();
  deadisland2_rt::debug_server::Start();
}

void OnDestroyDevice(reshade::api::device* device) {
  if (device->get_api() != reshade::api::device_api::d3d12) return;
  deadisland2_rt::upscaling::OnDestroyDevice(device);
  const std::scoped_lock lock(device_mutex);
  if (device_count == 0 || --device_count != 0) return;
  deadisland2_rt::debug_server::server->Stop();
  deadisland2_rt::character_image::Uninstall();
  deadisland2_rt::upscaler::Uninstall();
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
      reshade::register_event<reshade::addon_event::init_swapchain>(deadisland2_rt::character_image::OnInitSwapchain);
      reshade::register_event<reshade::addon_event::present>(deadisland2_rt::upscaler::OnPresent);
      break;
    case DLL_PROCESS_DETACH:
      reshade::unregister_event<reshade::addon_event::init_swapchain>(deadisland2_rt::character_image::OnInitSwapchain);
      reshade::unregister_event<reshade::addon_event::present>(deadisland2_rt::upscaler::OnPresent);
      reshade::unregister_event<reshade::addon_event::init_device>(OnInitDevice);
      reshade::unregister_event<reshade::addon_event::destroy_device>(OnDestroyDevice);
      break;
  }

  renodx::utils::settings::Use(fdw_reason, &settings);
  deadisland2_rt::temporal_aa::Use(fdw_reason);
  deadisland2_rt::shader_replacements::Use(fdw_reason);
  if (fdw_reason == DLL_PROCESS_DETACH) reshade::unregister_addon(h_module);
  return TRUE;
}
