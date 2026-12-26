# Plan

Ray tracing for Dead Island 2, built up from DLSS. Each milestone ends with a review and the user's acceptance before the next starts.

## What we know

Known (from the game's exe, its CVar dump and the current install):

- UE4, D3D12, SM5 shaders. Output is 3840x2160 R10G10B10A2 HDR10.
- FSR2 is linked in and exported by name. Its native D3D12 path is on, so one hook on `ffxFsr2ContextDispatch` receives color, depth, motion vectors, exposure, jitter and camera values.
- FSR2 runs with `AutoExposure=0` and a reactive mask.
- UE4's D3D12 ray tracing code is compiled in, but `r.RayTracing=0`.
- The depth texture FSR2 receives is full output size; the other inputs are render size. DLSS must be given the matching depth region.
- With upscaling, `r.SSR.UseDisocclusion=1` (set by the game's quality settings) leaves a window at the top left without SSR. Reported by the user. Cause: the disocclusion mask (`0x60CB6414`) looks up last frame's depth as if the view filled the whole texture. Replacing that one mapping fixes it, with disocclusion still on (measured live, see `.dev/notes.md`).

Inferred, to settle by measurement:

- UE4's ray tracing shaders were not cooked, so its own ray tracing cannot simply be enabled. Settled in M4.
- Skinned meshes can be read after skinning. Settled in M4.

## Milestones

### M0: Base and first in-game proof

Addon, live settings, own MCP tools, read-only FSR2 recorder. Also carries the missing reflections fix, brought forward at the user's request.
Done when: the snapshot shows real gameplay dispatches with a 3840x2160 display size, changing jitter and sensible camera values; the game looks unchanged; the HDR mod still works beside it.

### M1: Upscaling: DLSS, DLAA and FSR 3/4

Replace the FSR2 dispatch, using the recorded inputs. Settings: FSR 2/DLSS/DLAA/FSR 3 or 4, model preset. No sharpness for DLSS: it no longer supports it.

1. DLSS and DLAA through NGX.
2. FSR 3/4 through AMD's FidelityFX loader, as in fate-extra (`upscaling/fsr.hpp`). AMD's DLL picks the version the GPU supports; the overlay shows which one runs.

Done when: every DLSS input is verified with NVIDIA's debug overlay, live switching between all upscalers works, and there is no ghosting or shimmer the user rejects.

Accepted by the user on 2026-12-26. Follow-ups: FSR 4 on AMD cards, NVIDIA's debug overlay.

### M2: QoL and performance

Find UE4 console variables safely; expose only useful ones (film grain, chromatic aberration, motion blur, sharpening, LOD and shadow distance). Test the UE4 optimizations from `fate-extra` one at a time.
Done when: each setting has a visible or measured effect in this game. Anything without one is dropped.

### M3: Frame Generation, Reflex and Anti-Lag 2

DLSS frame generation and Reflex through Streamline, FSR frame generation through FidelityFX, Anti-Lag 2 through AMD's SDK. AMD-only parts need testers with AMD cards. Study fate-extra's `presentation.hpp` and `frame_generation/` first.
Done when: UI stays clean, frame pacing is measured, and each can be toggled live or clearly says it needs a restart.

### M4: Ray tracing research

No visible feature. Answer with evidence: can UE4's own ray tracing run; where are the scene's meshes, transforms, materials, skinned vertices, lights and G-buffer; what are the exact camera matrices.
Done when: a written map of each data source exists and one static mesh is drawn from our own copy, aligned with the game.

### M5: Ray tracing scene

BLAS/TLAS with a memory pool, compaction, a per-frame build budget, streaming and skinned mesh updates.
Done when: a debug view of ray hits lines up with the game's depth in several areas, with no leaks over a long session.

### M6: Ray traced shadows and ambient occlusion

First visible effects, with denoising.
Done when: each replaces the game's version cleanly and toggles live.

### M7: Reflections and global illumination

Hit shading with materials and lights, using NRD or DLSS Ray Reconstruction.
Done when: stable in motion, indoors and outdoors, at an accepted frame rate.

### M8: Path tracing

Decided after M7 from measured cost and material coverage.

## References

| Project | Use it for |
| --- | --- |
| [MGSV Phantom FX](https://github.com/teemupynnonen/mgsv-phantom-fx) | M4-M7: reading engine meshes, BLAS budgets, skinning, denoising (`docs/DEVELOPMENT.md`) |
| [twattila](https://github.com/arshiatn/renodx/tree/atn-mods/src/games/twattila) | M5-M8: D3D12 ray tracing inside RenoDX, NRD, Ray Reconstruction, RTXDI, SHaRC |
| [fate-extra](https://github.com/Toru77/renodx/tree/main/src/games/fate-extra) | M1-M3: UE4 D3D12 DLSS and FSR 3/4, both frame generations, console variables, optimizations (`optimizations.md`) |
| `src/games/ff7remake` | M1: DLAA in a UE4 D3D12 game with current RenoDX helpers |
