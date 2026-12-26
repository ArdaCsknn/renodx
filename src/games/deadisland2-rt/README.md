# Dead Island 2 (Ray Tracing)

Work in progress. This build fixes screen space reflections that go missing when upscaling, and records what the game sends to FSR2, which is the starting point for DLSS. See [PLAN.md](PLAN.md).

HDR is a separate mod, `deadisland2`. Both can be loaded together.

## Capabilities

| Capability | Where | Why |
| --- | --- | --- |
| Settings | `addon.cpp` | Live control of each feature |
| Shader replacement | `disocclusion_0x60CB6414.ps_5_0.hlsl` | Fixes missing reflections |
| FSR2 dispatch hook | `upscaler_probe.hpp`, `fsr2_api.hpp` | Source of all DLSS inputs |
| MCP server | `debug_server.hpp` | Settings and snapshots for AI tools |
| Swapchain changes, resource upgrades | Not included | Nothing uses them yet |

## Build

Close the game, then build the `deadisland2-rt` target with the `clang-x64-debug` preset. Output: `build/Debug/renodx-deadisland2-rt.addon64`.

## Manual check

1. Set the game's upscaler to FSR2 and disable OptiScaler for the first run.
2. Load the addon and enter gameplay. `ReShade.log` must contain `FSR2 dispatch hook installed.` and `MCP server listening`.
3. Call `di2_get_upscaler_inputs` with `count` 8. Expect `displaySize` to match the screen, `renderSize` to follow the quality mode, and `jitterOffset` to change every frame.
4. Turn off **Record Upscaler Inputs** and call it again. `sequence` must stop increasing.
5. With **Fix Missing Reflections** off, the image must look the same as without the addon.
6. Upscale, set `r.SSR.UseDisocclusion=1` (the game's default) and look at a reflection in the top left. It must be cut off with the fix off and whole with it on.
