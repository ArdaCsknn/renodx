# AGENTS: Dead Island 2 RT

Read before working: the repository `AGENTS.md`, `src/games/AGENTS.md`, `.agents/skills/setup-game-mod-dev/SKILL.md`, then [PLAN.md](PLAN.md). For DLSS work also read `.agents/skills/streamline/SKILL.md`. Read the relevant part of a reference (listed in PLAN.md) before writing a feature it already solves.

## Never

- Never edit RenoDX outside this folder. If a framework change looks necessary, stop and ask.
- Never edit `src/games/deadisland2` (the released HDR mod). Both addons must work together.
- Never state a guess as a fact. See Evidence.
- Never stop at "it can't be done". Say what blocks it, then how to get past it or what measurement would settle it.
- Never rewrite something `src/utils`, `src/mods` or Streamline already provides.
- Never start the next milestone before the user has accepted the current one.
- Never commit, push, build Release, restart the game or send it input unless the user asks.
- Never delete or overwrite files in the game folder that this project did not put there. It holds the user's own ReShade, OptiScaler and DLSS files.
- Never build while the game is running with the addon loaded.
- Never call a feature working because it compiled. Report the stage reached: compiled, loaded, runs, output used by the game, looks right to the user.

## Always

- Give every feature a live on/off setting. Off must restore the game's own path in the same session.
- Make every setting reachable through `di2_list_settings` and `di2_set_setting`.
- Give every new subsystem a snapshot tool and, if it produces images, a debug view.
- When a hook or input is missing or unexpected, run the game's own path and log once why.
- Identify engine functions by export name or a checked signature, never by a bare address: a game update moves them.
- Measure GPU and CPU cost before and after each feature.

## Evidence

Tag claims in PLAN.md and `.dev/notes.md`:

- **Known**: measured or read directly; name the source (file, disassembly, capture, tool call).
- **Inferred**: likely, not proven; name the measurement that would settle it.

Code may only rely on Known facts. When something is Inferred, collect the data first with DevKit, the mod's own tools, RenderDoc or disassembly.

## Tools

- `renodx-devkit` MCP: shaders, draws, resources, snapshots. Its addon must be loaded.
- `deadisland2-rt` MCP: this mod's settings and snapshots (`debug_server.hpp`).
- `renderdoc` MCP: frame captures.
- `graphify` MCP: C++ code graph of RenoDX. It does not cover HLSL.
