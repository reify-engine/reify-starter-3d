#!/usr/bin/env bash
# verify.sh — Build, replay-verify, scan, fuzz, and gate-verify reify_starter_3d.
#
# Usage:
#   ./verify.sh [--out <dir>]

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --out) OUT_DIR="${2:?}"; shift 2 ;;
    -h|--help)
      echo "Usage: ./verify.sh [--out <dir>]"
      exit 0
      ;;
    *) echo "Unknown flag: $1" >&2; exit 2 ;;
  esac
done

# Resolve Reify SDK automatically from env, workspace .reify-sdk, or PATH
if [[ -z "${REIFY_SDK_ROOT:-}" ]]; then
  if [[ -x "${REPO_ROOT}/.reify-sdk/bin/reify" ]]; then
    export REIFY_SDK_ROOT="${REPO_ROOT}/.reify-sdk"
  elif command -v reify >/dev/null 2>&1; then
    REIFY_REAL="$(python3 -c 'import os, shutil; print(os.path.realpath(shutil.which("reify")))')"
    export REIFY_SDK_ROOT="$(cd "$(dirname "$REIFY_REAL")/.." && pwd)"
  fi
fi

if [[ -n "${REIFY_SDK_ROOT:-}" && -x "${REIFY_SDK_ROOT}/bin/reify" ]]; then
  export REIFY_SDK_PREFIX="${REIFY_SDK_ROOT}"
  export CMAKE_PREFIX_PATH="${REIFY_SDK_ROOT}${CMAKE_PREFIX_PATH:+:${CMAKE_PREFIX_PATH}}"
  export PATH="${REIFY_SDK_ROOT}/bin:${PATH}"
fi

if ! command -v reify >/dev/null 2>&1; then
  echo "ERROR: 'reify' CLI not found. Run 'bash scripts/bootstrap.sh' or install Reify v0.3.0 first." >&2
  exit 1
fi

BUILD_DIR="${REPO_ROOT}/build"
WORK_DIR="${OUT_DIR:-${REPO_ROOT}/build/verify_run}"
rm -rf "$WORK_DIR"
mkdir -p "$WORK_DIR/bundle"

echo "[1/5] Inspecting Reify CLI & ABI..."
reify --version > "${WORK_DIR}/reify_version.json"
reify abi > "${WORK_DIR}/reify_abi.json"

echo "[2/5] Configuring & building C++23 plugin via find_package(Reify REQUIRED)..."
cmake -S "$REPO_ROOT" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="${CMAKE_PREFIX_PATH:-${REIFY_SDK_ROOT:-}}"
cmake --build "$BUILD_DIR" --parallel

EXT="$([[ "$(uname -s)" == "Darwin" ]] && echo dylib || echo so)"
PLUGIN="${BUILD_DIR}/bin/libreify_starter_3d.${EXT}"
if [[ ! -f "$PLUGIN" ]]; then
  echo "ERROR: Expected built plugin at ${PLUGIN}" >&2
  exit 1
fi

echo "[3/5] Verifying 0-bit deterministic replay (bot == replay)..."
TAPE="${WORK_DIR}/bundle/input.aei3"
reify run --game "$PLUGIN" --mode bot --sandbox --seed 20261230 --ticks 120 \
  --record "$TAPE" --out "${WORK_DIR}/bundle/bot" > "${WORK_DIR}/bot.json"
reify run --game "$PLUGIN" --mode replay --sandbox \
  --input "$TAPE" --out "${WORK_DIR}/bundle/replay" > "${WORK_DIR}/replay.json"

python3 - "${WORK_DIR}/bot.json" "${WORK_DIR}/replay.json" <<'PY'
import json, pathlib, re, sys
bot = json.loads(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"))
rep = json.loads(pathlib.Path(sys.argv[2]).read_text(encoding="utf-8"))
h_bot = bot["state_chain_sha256"]
h_rep = rep["state_chain_sha256"]
assert re.fullmatch(r"[0-9a-f]{64}", h_bot), f"Unexpected hash: {h_bot}"
assert h_bot == h_rep, f"State chain mismatch: {h_bot} != {h_rep}"
assert bot["hud_chain_sha256"] == rep["hud_chain_sha256"], "HUD chain mismatch"
assert int(str(bot["l3_event_mask"]), 0) == 1, f"Expected l3_event_mask=1, got {bot['l3_event_mask']}"
print(f"  0-bit replay verified: state_chain_sha256={h_bot}")
PY

echo "[4/5] Running headless reify scan --no-gpu and reify fuzz --require-l3..."
reify scan --game "$PLUGIN" --tape "$TAPE" --no-gpu > "${WORK_DIR}/scan.json"
reify fuzz --game "$PLUGIN" --seed 20261230 --ticks 240 --require-l3 \
  --out "${WORK_DIR}/bundle/fuzz" > "${WORK_DIR}/fuzz.json"

echo "[5/5] Building bundle.json and running headless reify gate..."
python3 - "$REPO_ROOT" "$WORK_DIR" "$PLUGIN" <<'PY'
import hashlib, json, pathlib, shutil, subprocess, sys

repo = pathlib.Path(sys.argv[1])
work = pathlib.Path(sys.argv[2])
plugin = pathlib.Path(sys.argv[3])
bundle_dir = work / "bundle"

def sha256_file(p: pathlib.Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()

abi_j = json.loads((work / "reify_abi.json").read_text(encoding="utf-8"))
bot_j = json.loads((work / "bot.json").read_text(encoding="utf-8"))
fuzz_j = json.loads((work / "fuzz.json").read_text(encoding="utf-8"))
scan_j = json.loads((work / "scan.json").read_text(encoding="utf-8"))

assert not fuzz_j.get("found_violation"), f"Fuzz found violation: {fuzz_j}"
assert fuzz_j.get("snapshot_mismatches", 0) == 0, f"Snapshot mismatch: {fuzz_j}"

shutil.copy2(plugin, bundle_dir / "plugin.so")

evidence = {
    "run_id": "reify-starter-3d-v3-run",
    "G1": {
        "fuzz_ticks": fuzz_j["ticks_executed"],
        "violations_total": 1 if fuzz_j.get("found_violation") else 0,
        "snapshot_checks": fuzz_j["snapshot_checks"],
        "snapshot_mismatches": fuzz_j["snapshot_mismatches"],
        "bot_equals_replay": True,
        "state_chain_sha256": bot_j["state_chain_sha256"],
        "l3_event_mask": bot_j["l3_event_mask"],
        "l3_coverage": fuzz_j["l3_matrix"]["hits"],
    },
    "G5": {
        "hud_overlap_pairs": bot_j["hud_overlap_pairs"],
        "hud_out_of_safe_area": bot_j["hud_out_of_safe_area"],
        "hud_min_wcag_contrast": bot_j["hud_min_wcag_contrast"],
    },
}
(bundle_dir / "evidence.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")

def entry(rel: str) -> dict:
    p = bundle_dir / rel
    return {"path": rel, "sha256": sha256_file(p), "bytes": p.stat().st_size}

arts = {
    "evidence_json": entry("evidence.json"),
    "input_tape": entry("input.aei3"),
    "plugin_so": entry("plugin.so"),
}
bundle = {
    "version": "ae.bundle/3",
    "game_id": "reify_starter_3d",
    "run_id": "reify-starter-3d-v3-run",
    "abi_version": 3,
    "abi_layout_hash": abi_j["abi_v3_layout_hash"],
    "plugin_sha256": arts["plugin_so"]["sha256"],
    "input_tape_sha256": arts["input_tape"]["sha256"],
    "tick_count": 120,
    "sample_rate": 48000,
    "audio_frames": 120 * 800,
    "artifacts": arts,
}
bundle_path = bundle_dir / "bundle.json"
bundle_path.write_text(json.dumps(bundle, indent=2) + "\n", encoding="utf-8")

policy_path = repo / "policy.json"
gate_out = work / "gate_out"
proc = subprocess.run([
    "reify", "gate",
    "--policy", str(policy_path),
    "--policy-sha", sha256_file(policy_path),
    "--bundle", str(bundle_path),
    "--out", str(gate_out),
    "--timeout-ms", "60000",
], capture_output=True, text=True, check=False)

if proc.returncode != 0:
    print(proc.stdout)
    print(proc.stderr, file=sys.stderr)
    sys.exit(proc.returncode)

gate_j = json.loads(proc.stdout)
receipt = (gate_out / "receipt.sha256").read_text(encoding="utf-8").strip()
assert gate_j.get("promotion_authorized") is True, gate_j
print(f"  Headless gate PASSED: promotion_authorized=true, receipt.sha256={receipt}")
print(f"  Scan summary keys: {sorted(scan_j.keys())}")
print(f"  Bundle written to: {bundle_path}")
PY
