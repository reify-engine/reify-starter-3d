# `reify-starter-3d` — 1-Click Codespaces & GitHub Template for Reify C++23 3D Games

[![CI](https://github.com/reify-engine/reify-starter-3d/actions/workflows/ci.yml/badge.svg)](https://github.com/reify-engine/reify-starter-3d/actions/workflows/ci.yml)
[![Open in GitHub Codespaces](https://github.com/codespaces/badge.svg)](https://codespaces.new/reify-engine/reify-starter-3d?quickstart=1)
[![License: Apache-2.0 OR MIT](https://img.shields.io/badge/license-Apache--2.0%20OR%20MIT-blue.svg)](LICENSE-APACHE)

<p align="center">
  <a href="https://codespaces.new/reify-engine/reify-starter-3d?quickstart=1"><strong>Open in GitHub Codespaces</strong></a> ·
  <a href="https://github.com/reify-engine/reify-starter-3d/generate"><strong>Use this template</strong></a> ·
  <a href="https://reify-engine.dev/play/"><strong>Play 149 KB (47 KB gzipped) Browser Demo</strong></a> ·
  <a href="https://reify-engine.dev/#showcase"><strong>Built with Reify: SUBSTRATA</strong></a> ·
  <a href="https://github.com/reify-engine/reify"><strong>⭐ Star Reify Core</strong></a>
</p>

> [!IMPORTANT]
> **⭐ Star Reify Core: [`https://github.com/reify-engine/reify`](https://github.com/reify-engine/reify)**
>
> All engine source code, prebuilt `v0.3.0` SDK releases, and docs live in the main repository. This template gives you a zero-setup deterministic C++23 3D starter wired with GitHub Codespaces, `reify-mcp` (`29` stdio tools), `CLAUDE.md` / `AGENTS.md`, and CI powered by [`reify-engine/setup-reify@v1`](https://github.com/reify-engine/setup-reify).

---

## Launch in ~20 Seconds (Zero Local Setup)

1. Click **[Open in GitHub Codespaces](https://codespaces.new/reify-engine/reify-starter-3d?quickstart=1)** (or **[Use this template](https://github.com/reify-engine/reify-starter-3d/generate)** to create your own repository).
2. The devcontainer (`mcr.microsoft.com/devcontainers/cpp:ubuntu-24.04`) automatically:
   - Downloads and SHA-256 verifies **Reify SDK `v0.3.0`** (`linux-x86_64`) into `.reify-sdk/`
   - Wires the zero-dependency 29-tool **`reify-mcp`** stdio server into `.vscode/mcp.json` and `.cursor/mcp.json`
   - Compiles `src/starter_3d_v3.cpp` via `find_package(Reify 0.3 CONFIG REQUIRED ...)`
   - Verifies 0-bit deterministic replay (`bot == replay`), `reify scan --no-gpu`, `reify fuzz --require-l3`, and headless `reify gate` (`receipt.sha256`).

---

## Run Locally (`macOS Apple Silicon` or `Linux x86_64`)

```sh
# 1. Install Reify v0.3.0 CLI & SDK (or run: bash scripts/bootstrap.sh)
brew install reify-engine/tap/reify
# Linux/macOS without Homebrew: curl -fsSL https://reify-engine.dev/install.sh | sh

# 2. Build & run full deterministic verification suite
bash ./verify.sh

# 3. Launch native 3D window (Apple Metal on macOS / Vulkan 1.4 on Linux)
EXT=$([ "$(uname -s)" = Darwin ] && echo dylib || echo so)
reify play --game "./build/bin/libreify_starter_3d.${EXT}" --assets ./scene_manifest.json
```

Controls in the native 3D window: `WASD` / Arrow keys move the amber beacon (`entity:10`) across the courtyard onto the emerald resonance pad (`entity:30`); `Space` triggers a deterministic resonance pulse and audio cue.

---

## What's Inside

| Path | Purpose |
|---|---|
| `src/starter_3d_v3.cpp` | Pure C++23 ABI v3 (`ae_game_v3_entry`) deterministic 3D game: `alignas(64)` POD state, 0 `libm`, fixed-point coordinates, 3D scene submission, audio cues, WCAG HUD, bot policy, invariants. |
| `scene_manifest.json` | Zero-external-asset `reify.scene_manifest/1` defining procedural meshes, PBR materials, and atmosphere. |
| `CMakeLists.txt` | Out-of-tree CMake project linking selectively via `find_package(Reify 0.3 CONFIG REQUIRED COMPONENTS core sim ui audio)`. |
| `verify.sh` | One-command build, 0-bit replay check, `reify scan --no-gpu`, `reify fuzz`, and `reify gate` verification. |
| `policy.json` | Headless `reify gate` policy (`ae.policy/2`). |
| `.devcontainer/devcontainer.json` | 1-click GitHub Codespaces environment with automatic SHA-256 verified SDK bootstrap. |
| `.vscode/mcp.json` · `.cursor/mcp.json` | Pre-wired 29-tool stdio MCP configuration using `mcp/reify_mcp_server.py`. |
| `CLAUDE.md` · `AGENTS.md` | Agent instructions for Claude Code, Codex, Cursor, Windsurf, OpenCode, and Antigravity. |
| `.github/workflows/ci.yml` | Cross-platform CI (`ubuntu-24.04` + `macos-15`) dogfooding `reify-engine/setup-reify@v1`. |

---

## Ecosystem & Showcase

- **Core Engine (`Apache-2.0 OR MIT`):** [`https://github.com/reify-engine/reify`](https://github.com/reify-engine/reify)
- **GitHub Action & GHCR Container:** [`https://github.com/reify-engine/setup-reify`](https://github.com/reify-engine/setup-reify) (`ghcr.io/reify-engine/reify-sdk:0.3.0`)
- **Agent Skill Pack & 29-Tool MCP Adapter:** [`https://github.com/reify-engine/reify-agent-skill`](https://github.com/reify-engine/reify-agent-skill)
- **Play 149 KB (47 KB gzipped) Browser Demo (0 install):** [`https://reify-engine.dev/play/`](https://reify-engine.dev/play/)
- **Built with Reify (`SUBSTRATA`):** [`https://reify-engine.dev/#showcase`](https://reify-engine.dev/#showcase) — selectively links 5 Reify SDK `v0.3.0` modules (`core`, `session`, `audio`, `audio_device`, `platform`) for deterministic `.aei3` replay and `ae::audio`, paired with `SUBSTRATA`'s own custom Apple Metal hardware path tracer.

## License

Dual-licensed under [`Apache-2.0`](LICENSE-APACHE) OR [`MIT`](LICENSE-MIT), at your option. Created by Moonsun Kim ([@moonsunkim](https://github.com/moonsunkim)).
