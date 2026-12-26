# Dead Island 2 (Ray Tracing)

Work in progress. This build adds DLSS, DLAA and FSR 3/4 in place of the game's TAA or FSR2, and fixes screen space reflections that go missing when upscaling. See [PLAN.md](PLAN.md).

HDR is a separate mod, `deadisland2`. Both can be loaded together.

## Capabilities

| Capability | Where | Why |
| --- | --- | --- |
| Settings | `addon.cpp` | Live control of each feature |
| Shader replacement | `shader_replacements.hpp`, `disocclusion_*.hlsl`, `reflections_*.hlsl`, `film_grain_0x*.hlsl` | Fixes missing reflections, traces more reflection rays, gives reflection noise a count that does not repeat, scales the game's film grain. Not `mods::shader`: it crashes when two addons use it |
| FSR2 hooks | `upscaler.hpp`, `fsr2_api.hpp` | Source of all upscaler inputs, render resolution for DLAA and FSR Native AA |
| TAA replacement | `temporal_aa.hpp`, `bindings.hpp`, `motion_vectors.hpp`, `motion_vectors.cs_5_0.hlsl` | Upscaler inputs from the game's TAA pass, used while its FSR2 is off |
| Upscaler choice | `upscaling.hpp` | Live switching, fallback to the game's own pass, GPU timing |
| DLSS | `dlss.hpp` | Super resolution and DLAA through NVIDIA NGX |
| FSR 3/4 | `fsr.hpp`, `amd-fsr/` | AMD's loader runs the newest version the card supports |
| Reflection input | `reflection_input.hpp`, `reflections.hlsli`, `fast-noise/` | Gives the reflection shaders EA's FAST noise and the quality level |
| Film grain | `film_grain.hpp`, `film_grain.cs_5_0.hlsl` | RenoDX grain on the upscaled scene |
| Console variables | `console_variables.hpp` | Reflection denoiser, FSR reactive mask, sharpening, render resolution with TAA |
| MCP server | `debug_server.hpp` | Settings and snapshots for AI tools |
| Swapchain changes, resource upgrades | Not included | Nothing uses them yet |

## Build

Close the game, then build the `deadisland2-rt` target with the `clang-x64-debug` preset. Output: `build/Debug/renodx-deadisland2-rt.addon64`.

## Manual check

1. Set the game's upscaler to FSR2 and disable OptiScaler for the first run.
2. Load the addon and enter gameplay. `ReShade.log` must contain `FSR2 hooks installed.` and `MCP server listening`.
3. Call `di2_get_upscaler_inputs` with `count` 8. Expect `displaySize` to match the screen, `renderSize` to follow the quality mode, and `jitterOffset` to change every frame.
4. Turn off **Record Upscaler Inputs** and call it again. `sequence` must stop increasing.
5. With **Fix Missing Reflections** off, the image must look the same as without the addon.
6. Upscale, set `r.SSR.UseDisocclusion=1` (the game's default) and look at a reflection in the top left. It must be cut off with the fix off and whole with it on.
7. Set **Upscaler** to DLSS. `ReShade.log` must contain `DLSS <quality> created`, and `di2_get_upscaler_status` must report `DLSS <quality>` with rising DLSS `frames`.
8. Move the camera and compare DLSS with FSR 2. Look for ghosting, shimmer and flashes when switching.
9. Set **Render Resolution** to DLAA / Native AA. `renderSize` must be one pixel below `displaySize` (the game skips its upscaler at full size) and `presentsSinceUpscaler` must stay near 0. Return to FSR 2: the game's own render size and image must come back.
10. Compare `gpuMilliseconds` between upscalers.
11. Set **Upscaler** to FSR 3/4. **Running** must show the FSR version. Repeat steps 8 and 9 with it.
12. Set **Reflection Quality** to Medium, then High. In `di2_get_upscaler_status`, `replaced` must rise for one of the two reflection shaders, and reflections must get cleaner.
13. Set **Game Film Grain** to 0. The moving noise over the whole image must disappear and `filmGrain` `replaced` must rise. 100 must look like the game.
14. With TAA and DLSS on Performance, toggle **Denoise Reflections**. Grain must drop, and `reflectionsForDenoiser` must rise while it is on. Then walk and turn near a polished table: no white flashes may appear in reflections.
15. Toggle **FAST Reflection Noise** with **Denoise Reflections** on. `replaced` must rise for a reflection shader, and rough reflections must look smoother with it on. With it off and quality on Game, the game's own shader must run.
16. Move **Sharpening** from 0 to 100. 0 must look soft, 71 must look like the game.
17. With FSR 3/4, look at broken glass and turn **FSR Reactive Masks** off. Fine detail should be steadier; look for trails behind effects.
18. Look at a reflection edge on a polished table. With **Fix Reflection Dither** off it must break up into dots, with it on the edge must be clean.
19. With FSR 3/4, compare **FSR Stability** at 0 and 100 for shimmer and ghosting. `ReShade.log` must not say that FSR rejected it.
20. Hold the weapon over a polished counter with **Fix Reflection Dither** on. No white patch may appear beside it, and reflections of objects must not have dashed outlines.
21. Choose TAA in the game's settings, set **Upscaler** to DLSS and **Render Resolution** to DLAA / Native AA. `temporalAa` `replaced` must rise, and `di2_get_upscaler_inputs` must show `replaces` TAA with equal render and display sizes. The image must be stable when still and free of ghosting in motion.
22. Go through **Render Resolution**. On Custom, drag **Custom Resolution**: the size in **Running** must follow about a third of a second after the slider rests. `temporalAaUpsampling` `replaced` must rise and `renderSize` must follow. **Upscaler** on Game must restore `r.ScreenPercentage` and `r.TemporalAA.Upsampling`.
23. Repeat with FSR 3/4, then choose FSR 2 in the game again. Every upscaler must still work there.
24. In the main menu, go through every upscaler with TAA. The character must be solid and must not flicker.
25. Open the main menu and the Slayer menu with DLSS, then FSR 3/4. In `di2_get_upscaler_status`, `character` `frames` must rise and `temporalAaCharacter` must be replaced. The character's edges must be smooth, without a dark or bright outline. Close the menu: `frames` must stop.
26. In the main menu with an upscaler on, `di2_get_upscaler_status` must show `character` `image` `created` above 0, and the character must be as sharp as the menu text around it.
27. There, switch Fix Menu Character Hair on and off with Sharpening at 100. On, the hair must have no black dots and must stay sharp.
28. In the main menu, compare the character's outline between DLAA and the game's TAA. It must not be darker with DLAA.
29. In gameplay with DLSS, switch **Sharper Textures** on and off. Textures at an angle must gain detail without shimmer. With **Upscaler** on Game, `r.ViewTextureMipBias.Offset` and `Min` must return to -0.3 and -1.
30. Stand still by kitchen tiles and cabinets with DLSS and switch **Fix Reflection Noise** on and off. On, the fixed grain in their reflections must fade, at the same frame rate and brightness. Also check it in motion.

RenoDX Film Grain needs an upscaler or the game's FSR 2. It is not drawn over the game's own TAA.

FSR 3/4 needs `amd_fidelityfx_loader_dx12.dll` and `amd_fidelityfx_upscaler_dx12.dll` beside the game's exe. Get them from `Kits/FidelityFX/signedbin` in AMD's FidelityFX SDK v2.4.0.

The FAST noise texture is from Electronic Arts, under the [BSD licence](fast-noise/LICENSE.txt). Ship that notice with released builds.

DLSS needs `nvngx_dlss.dll` beside the game's exe. For NVIDIA's debug overlay, put the development DLL in `renodx-dev\ngx`; it is used first.
