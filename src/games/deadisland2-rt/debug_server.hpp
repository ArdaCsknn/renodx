/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <filesystem>
#include <format>
#include <string>

#include "../../utils/log.hpp"
#include "../../utils/mcp/arguments.hpp"
#include "../../utils/mcp/server.hpp"
#include "../../utils/settings.hpp"
#include "./upscaler_probe.hpp"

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
      1, upscaler_probe::MAX_RECORDS);
  const auto size = [](const fsr2::Size& value) { return json::array({value.width, value.height}); };
  const auto pair = [](const fsr2::Float2& value) { return json::array({value.x, value.y}); };

  json list = json::array();
  for (const auto& record : upscaler_probe::CopyRecords(static_cast<size_t>(count))) {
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
        {"result", record.result},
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
                          (upscaler_probe::original_dispatch != nullptr ? "installed" : "missing"), list.size()),
      .structured_content = {{"hookInstalled", upscaler_probe::original_dispatch != nullptr}, {"dispatches", list}},
  };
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
      .description = "Return what the game passed to its last FSR2 dispatches: sizes, jitter, motion scale, "
                     "camera, exposure and resources. Empty when FSR2 is off or nothing has rendered.",
      .input_schema = {.properties = {{"count", {.types = {"integer"}, .minimum = 1, .maximum = upscaler_probe::MAX_RECORDS}}}},
      .annotations = {.read_only_hint = true},
      .handler = GetUpscalerInputs,
  });
  if (server->Start()) {
    renodx::utils::log::i("deadisland2-rt: MCP server listening on renodx-deadisland2-rt.");
  } else {
    renodx::utils::log::e("deadisland2-rt: MCP server failed to start.");
  }
}

}  // namespace deadisland2_rt::debug_server
