/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <bit>
#include <filesystem>
#include <format>
#include <string>

#include "../../utils/log.hpp"
#include "../../utils/mcp/arguments.hpp"
#include "../../utils/mcp/server.hpp"
#include "../../utils/settings.hpp"
#include "./character_image.hpp"
#include "./console_variables.hpp"
#include "./shader_replacements.hpp"
#include "./temporal_aa.hpp"
#include "./upscaler.hpp"
#include "./upscaling.hpp"

// The mod's own MCP tools, reached with: renodx-mcp-bridge.exe --pipe renodx-deadisland2-rt
namespace deadisland2_rt::debug_server {

using renodx::utils::mcp::json;
using renodx::utils::mcp::ToolResult;

// Never destroyed: at process exit its threads are already gone.
inline auto* server = new renodx::utils::mcp::Server({
    .pipe_name = L"renodx-deadisland2-rt",
    .server_name = "renodx-deadisland2-rt",
    .server_title = "RenoDX Dead Island 2 RT",
});

inline ToolResult ListSettings(const json&) {
  json list = json::array();
  for (const auto* setting : *renodx::utils::settings::settings) {
    if (!setting->HasNumericValue()) continue;
    list.push_back({
        {"key", setting->key},
        {"label", setting->label},
        {"value", setting->GetValue()},
        {"default", setting->default_value},
        {"min", setting->min},
        {"max", setting->GetMax()},
        {"labels", setting->labels},
    });
  }
  return {.text = std::format("{} settings.", list.size()), .structured_content = {{"settings", list}}};
}

inline ToolResult SetSetting(const json& arguments) {
  const auto key = renodx::utils::mcp::arguments::GetRequired<std::string>(arguments, "key");
  const auto* value = renodx::utils::mcp::arguments::FindValue(arguments, "value");
  if (value == nullptr || !value->is_number()) return {.text = "value must be a number.", .is_error = true};

  const auto* setting = renodx::utils::settings::FindSetting(key);
  if (setting == nullptr || !setting->HasNumericValue()) {
    return {.text = std::format("No numeric setting named {}.", key), .is_error = true};
  }
  const auto requested = value->get<float>();
  if (requested < setting->min || requested > setting->GetMax()) {
    return {.text = std::format("{} must be between {} and {}.", key, setting->min, setting->GetMax()), .is_error = true};
  }
  const float previous = setting->GetValue();
  renodx::utils::settings::UpdateSetting(key, requested);
  return {
      .text = std::format("{}: {} -> {} (this session only).", key, previous, setting->GetValue()),
      .structured_content = {{"key", key}, {"previous", previous}, {"value", setting->GetValue()}},
  };
}

inline ToolResult GetUpscalerInputs(const json& arguments) {
  const auto count = renodx::utils::mcp::arguments::ValidateRange<int64_t>(
      "count", renodx::utils::mcp::arguments::GetOptional<int64_t>(arguments, "count").value_or(1),
      1, upscaler::MAX_RECORDS);
  const auto size = [](const fsr2::Size& value) { return json::array({value.width, value.height}); };
  const auto pair = [](const fsr2::Float2& value) { return json::array({value.x, value.y}); };

  json list = json::array();
  for (const auto& record : upscaler::CopyRecords(static_cast<size_t>(count))) {
    json inputs = json::array();
    for (const auto& input : record.inputs) {
      inputs.push_back({
          {"role", input.role},
          {"name", std::filesystem::path(input.name).string()},
          {"handle", std::format("0x{:016X}", input.handle)},
          {"ffxFormat", input.surface_format},
          {"size", json::array({input.width, input.height})},
          {"ffxState", input.state},
      });
    }
    list.push_back({
        {"sequence", record.sequence},
        {"replaces", record.replaces},
        {"result", record.result},
        {"upscaler", upscaling::BACKEND_NAMES[static_cast<size_t>(record.backend)]},
        {"contextFlags", record.context_flags},
        {"maxRenderSize", size(record.max_render_size)},
        {"displaySize", size(record.display_size)},
        {"renderSize", size(record.render_size)},
        {"jitterOffset", pair(record.jitter_offset)},
        {"motionVectorScale", pair(record.motion_vector_scale)},
        {"enableSharpening", record.enable_sharpening},
        {"sharpness", record.sharpness},
        {"frameTimeDelta", record.frame_time_delta},
        {"preExposure", record.pre_exposure},
        {"reset", record.reset},
        {"cameraNear", record.camera_near},
        {"cameraFar", record.camera_far},
        {"cameraFovVertical", record.camera_fov_vertical},
        {"inputs", inputs},
    });
  }
  return {
      .text = std::format("hook={}, {} dispatches returned.",
                          (upscaler::original_dispatch != nullptr ? "installed" : "missing"), list.size()),
      .structured_content = {{"hookInstalled", upscaler::original_dispatch != nullptr}, {"dispatches", list}},
  };
}

inline ToolResult GetUpscalerStatus(const json&) {
  const std::scoped_lock lock(upscaling::mutex);
  const auto& status = upscaling::status;
  const auto size = [](const fsr2::Size& value) { return json::array({value.width, value.height}); };
  json content = {
      {"message", status.message},
      {"failed", upscaling::failed_mode != upscaling::MODE_NONE},
      {"lastError", std::format("0x{:08X}", status.last_error)},
      {"historyResets", status.resets},
      {"exposureTexels", status.exposure},
  };
  for (const auto& replacement : shader_replacements::replacements) {
    content["replacedShaders"][replacement.name] = {{"draws", replacement.draws.load()}, {"replaced", replacement.replaced.load()}};
  }
  for (const auto& shader : temporal_aa::shaders) {
    content["replacedShaders"][shader.name] = {{"draws", shader.draws.load()}, {"replaced", shader.replaced.load()}};
  }
  for (size_t i = 0; i < upscaling::BACKEND_NAMES.size(); ++i) {
    content["upscalers"][upscaling::BACKEND_NAMES[i]] = {
        {"frames", status.frames[i]},
        {"gpuMilliseconds", status.gpu_times[i].milliseconds},
        {"gpuSamples", status.gpu_times[i].samples},
    };
  }
  content["character"] = {
      {"frames", status.character_frames},
      {"gpuMilliseconds", status.character_gpu_time.milliseconds},
      {"failed", upscaling::failed_character_mode != upscaling::MODE_NONE},
      {"image", {
          {"created", character_image::last.count.load()},
          {"gameScale", character_image::last.game_scale.load()},
          {"usedScale", character_image::last.scale.load()},
          {"screenSize", {character_image::last.scene_width.load(), character_image::last.scene_height.load()}},
      }},
  };
  json variables = json::object();
  for (const auto& item : console_variables::overrides) {
    variables[std::filesystem::path(item.name).string()] = nullptr;
    if (item.values == nullptr) continue;
    const auto add = [&](auto first, auto second) { variables[std::filesystem::path(item.name).string()] = json::array({first, second}); };
    if (item.accessor != console_variables::INTEGER_VALUES) {
      add(std::bit_cast<float>(item.values[0]), std::bit_cast<float>(item.values[item.count - 1]));
    } else {
      add(item.values[0], item.values[1]);
    }
  }
  content["consoleVariables"] = variables;
  if (upscaling::state != nullptr) {
    const auto& device = *upscaling::state;
    content["presentsSinceUpscaler"] = device.signaled - device.scene.last_dispatch;
    content["dlss"] = {{"library", device.dlss.library}, {"created", device.dlss.creations}, {"retired", device.dlss.retired.size()}};
    if (const auto& feature = device.scene.dlss; feature.handle != nullptr) {
      content["dlss"]["feature"] = {
          {"quality", feature.quality.name},
          {"preset", static_cast<int>(feature.preset)},
          {"flags", feature.flags},
          {"renderSize", size(feature.render_size)},
          {"displaySize", size(feature.display_size)},
      };
    }
    content["fsr"] = {
        {"running", device.scene.fsr.context != nullptr},
        {"version", device.scene.fsr.version},
        {"availableVersions", device.scene.fsr.available_versions},
        {"created", device.scene.fsr.creations},
        {"retired", device.scene.fsr.retired.size()},
        {"flags", device.scene.fsr.flags},
        {"renderSize", size(device.scene.fsr.render_size)},
        {"displaySize", size(device.scene.fsr.display_size)},
    };
  }
  return {.text = status.message, .structured_content = content};
}

inline void Start() {
  server->RegisterTool({
      .name = "di2_list_settings",
      .title = "List mod settings",
      .description = "List the mod's settings with their live values and ranges.",
      .annotations = {.read_only_hint = true},
      .handler = ListSettings,
  });
  server->RegisterTool({
      .name = "di2_set_setting",
      .title = "Set a mod setting",
      .description = "Change one mod setting in the running game, for A/B checks. Not written to the config by this call.",
      .input_schema = {
          .properties = {{"key", {.types = {"string"}}}, {"value", {.types = {"number"}}}},
          .required = {"key", "value"},
      },
      .handler = SetSetting,
  });
  server->RegisterTool({
      .name = "di2_get_upscaler_inputs",
      .title = "Snapshot upscaler inputs",
      .description = "Return what the game passed to its last upscaler dispatches: sizes, jitter, motion scale, "
                     "camera, exposure and resources. Empty until FSR2 runs or an upscaler replaces TAA.",
      .input_schema = {.properties = {{"count", {.types = {"integer"}, .minimum = 1, .maximum = upscaler::MAX_RECORDS}}}},
      .annotations = {.read_only_hint = true},
      .handler = GetUpscalerInputs,
  });
  server->RegisterTool({
      .name = "di2_get_upscaler_status",
      .title = "Snapshot the running upscaler",
      .description = "Return which upscaler produces the image, the DLSS library and FSR version, sizes, "
                     "frame counts, the last error, GPU times and how often each replaceable shader was drawn and replaced, and the live console variables.",
      .annotations = {.read_only_hint = true},
      .handler = GetUpscalerStatus,
  });
  if (server->Start()) {
    renodx::utils::log::i("deadisland2-rt: MCP server listening on renodx-deadisland2-rt.");
  } else {
    renodx::utils::log::e("deadisland2-rt: MCP server failed to start.");
  }
}

}  // namespace deadisland2_rt::debug_server
