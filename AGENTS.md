# AGENTS.md — Reify Starter 3D (`v0.3.0`)

Agent workspace instructions for **Codex CLI, OpenCode, Cursor, Windsurf, Claude Code, and Antigravity**.

- Core engine repository: `https://github.com/reify-engine/reify` (`Apache-2.0 OR MIT`)
- Complete engine manual (`882` lines): `https://reify-engine.dev/llms-full.txt`
- Local 29-tool stdio MCP adapter: `python3 ./mcp/reify_mcp_server.py` (wired in `.vscode/mcp.json` and `.cursor/mcp.json`)

## Files You Edit
- `src/starter_3d_v3.cpp` — Deterministic C++23 ABI v3 (`ae_game_v3_entry`) simulation, 3D scene submission, audio cues, HUD, and invariants.
- `scene_manifest.json` — Procedural meshes, PBR materials, and atmosphere (`reify.scene_manifest/1`, 0 external assets).
- `policy.json` — Headless `reify gate` verification policy (`ae.policy/2`).

## Verification Loop
```sh
bash ./verify.sh
```
`verify.sh` compiles with `find_package(Reify 0.3 CONFIG REQUIRED COMPONENTS core sim ui audio)`, verifies 0-bit `bot == replay` (`state_chain_sha256` & `hud_chain_sha256`), runs `reify scan --no-gpu` and `reify fuzz --require-l3`, and executes `reify gate` to emit `receipt.sha256`.

## Rules
- Keep `StarterStateV3` pure `alignas(64)` trivially-copyable POD (no pointers, no heap containers, no `static` sidecars).
- Zero `libm` calls inside simulation (`v3_step`); use fixed-point micrometres or `ae::core::det_*`.
- Pass 0-based `pre_step_tick` (`s->tick - 1`) to `ae_clock_event_sample`.
- Always pass CLI flags as `--flag value` (never `--flag=value`).
