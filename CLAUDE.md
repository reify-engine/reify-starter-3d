# CLAUDE.md — Reify Starter 3D (`v0.3.0`)

This repository is a minimal, deterministic C++23 3D game template for **Reify v0.3.0** (`https://github.com/reify-engine/reify`, `Apache-2.0 OR MIT`).

## Quick Commands
- Bootstrap SDK (if `reify` is not on `PATH`): `bash scripts/bootstrap.sh`
- Build & run full deterministic verification (replay + scan + fuzz + gate): `bash ./verify.sh`
- Open native 3D window (macOS Metal / Linux Vulkan):
  ```sh
  EXT=$([ "$(uname -s)" = Darwin ] && echo dylib || echo so)
  reify play --game "./build/bin/libreify_starter_3d.${EXT}" --assets ./scene_manifest.json
  ```
- Fetch full 882-line engine reference manual: `curl -fsSL https://reify-engine.dev/llms-full.txt -o /tmp/reify-manual.txt`

## Non-Negotiable ABI v3 Guardrails
1. **Pure `alignas(64)` POD `StarterStateV3`**: Zero pointers, zero STL containers, zero `static` mutable sidecars.
2. **Zone A Determinism (0 `libm`)**: Use fixed-point integer math or `ae::core::det_*`.
3. **0-Based `pre_step_tick`**: Pass `s->tick - 1` after incrementing `s->tick` to `ae_clock_event_sample(&s->clock, pre_step_tick, 0u)`.
4. **29-Tool MCP Server**: `.vscode/mcp.json` and `.cursor/mcp.json` wire `mcp/reify_mcp_server.py` (Python 3 stdlib only, `shell=False`).
5. **Definition of Done**: `./verify.sh` exits `0` with identical `state_chain_sha256` across bot & replay runs and `promotion_authorized: true`.
