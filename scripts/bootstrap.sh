#!/usr/bin/env bash
# scripts/bootstrap.sh — Download & SHA-256 verify Reify SDK v0.3.0 into .reify-sdk
# Used automatically by GitHub Codespaces (.devcontainer/devcontainer.json) or locally.

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="v0.3.0"
SDK_DIR="${REPO_ROOT}/.reify-sdk"

OS_NAME="$(uname -s)"
ARCH_NAME="$(uname -m)"
case "${OS_NAME}:${ARCH_NAME}" in
  Linux:x86_64|Linux:amd64)
    TARGET="linux-x86_64"
    PINNED_SHA="d5c0b61b8913ec44b5365bb4d2c0ef9c7ed946d581df1d2ec0b1132bde140047"
    ;;
  Darwin:arm64|Darwin:aarch64)
    TARGET="macos-arm64"
    PINNED_SHA="74c727cd6ef60d045b105b9624f417d4e81044947f6f0cebc4230d5e7e6eb9ed"
    ;;
  *)
    echo "[bootstrap] Unsupported platform ${OS_NAME}/${ARCH_NAME}." >&2
    exit 1
    ;;
esac

if [[ "$OS_NAME" == "Linux" ]] && command -v apt-get >/dev/null 2>&1; then
  MISSING_PKGS=()
  command -v ninja >/dev/null 2>&1 || MISSING_PKGS+=(ninja-build)
  command -v cmake >/dev/null 2>&1 || MISSING_PKGS+=(cmake)
  command -v python3 >/dev/null 2>&1 || MISSING_PKGS+=(python3)
  dpkg -s libpng-dev >/dev/null 2>&1 || MISSING_PKGS+=(libpng-dev)
  dpkg -s libssl-dev >/dev/null 2>&1 || MISSING_PKGS+=(libssl-dev)
  dpkg -s zlib1g-dev >/dev/null 2>&1 || MISSING_PKGS+=(zlib1g-dev)
  dpkg -s libvulkan1 >/dev/null 2>&1 || MISSING_PKGS+=(libvulkan1)
  dpkg -s libshaderc1 >/dev/null 2>&1 || MISSING_PKGS+=(libshaderc1)
  dpkg -s fonts-dejavu-core >/dev/null 2>&1 || MISSING_PKGS+=(fonts-dejavu-core)
  if [[ ${#MISSING_PKGS[@]} -gt 0 ]]; then
    echo "[bootstrap] Installing Linux C++23 build dependencies: ${MISSING_PKGS[*]}"
    if command -v sudo >/dev/null 2>&1; then
      sudo apt-get update -qq
      sudo DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${MISSING_PKGS[@]}"
    else
      apt-get update -qq
      DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${MISSING_PKGS[@]}"
    fi
  fi
fi

compute_sha256() {
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$1" | awk '{print tolower($1)}'
  else
    shasum -a 256 "$1" | awk '{print tolower($1)}'
  fi
}

if [[ ! -x "${SDK_DIR}/bin/reify" || ! -f "${SDK_DIR}/lib/cmake/Reify/ReifyConfig.cmake" ]]; then
  WORK="$(mktemp -d)"
  trap 'rm -rf "$WORK"' EXIT
  TARBALL="reify-${VERSION}-${TARGET}-sdk.tar.gz"
  BASE_URL="https://github.com/reify-engine/reify/releases/download/${VERSION}"
  echo "[bootstrap] Downloading ${TARBALL} and SHA256SUMS.txt..."
  curl -fsSL --retry 3 --retry-delay 2 -o "${WORK}/${TARBALL}" "${BASE_URL}/${TARBALL}"
  curl -fsSL --retry 3 --retry-delay 2 -o "${WORK}/SHA256SUMS.txt" "${BASE_URL}/SHA256SUMS.txt"

  ACTUAL_SHA="$(compute_sha256 "${WORK}/${TARBALL}")"
  if [[ "$ACTUAL_SHA" != "$PINNED_SHA" ]]; then
    echo "[bootstrap] ERROR: SHA-256 mismatch: expected ${PINNED_SHA}, got ${ACTUAL_SHA}" >&2
    exit 1
  fi
  grep -Fq "${PINNED_SHA}  ${TARBALL}" "${WORK}/SHA256SUMS.txt"
  echo "[bootstrap] Verified SHA-256: ${ACTUAL_SHA}"

  mkdir -p "${WORK}/extract"
  tar -xzf "${WORK}/${TARBALL}" -C "${WORK}/extract"
  rm -rf "$SDK_DIR"
  mv "${WORK}/extract/${TARBALL%.tar.gz}" "$SDK_DIR"
fi

export REIFY_SDK_ROOT="$SDK_DIR"
export REIFY_SDK_PREFIX="$SDK_DIR"
export CMAKE_PREFIX_PATH="$SDK_DIR"
export PATH="${SDK_DIR}/bin:${PATH}"

if [[ -n "${HOME:-}" && -f "${HOME}/.bashrc" ]] && ! grep -Fq "REIFY_SDK_ROOT" "${HOME}/.bashrc"; then
  cat >> "${HOME}/.bashrc" <<EOF

# Reify v0.3.0 SDK
export REIFY_SDK_ROOT="${SDK_DIR}"
export REIFY_SDK_PREFIX="${SDK_DIR}"
export CMAKE_PREFIX_PATH="${SDK_DIR}\${CMAKE_PREFIX_PATH:+:\$CMAKE_PREFIX_PATH}"
export PATH="${SDK_DIR}/bin:\$PATH"
EOF
fi

echo "[bootstrap] Checking Reify CLI & deterministic continuum hash..."
reify --version
reify continuum --cleave-check --field-chain | python3 -c '
import json, sys
d = json.load(sys.stdin)
assert d.get("ok") is True and d.get("state_hash") == "0x90fdf34131d53b25", d
print(f"[bootstrap] Verified continuum state_hash: {d[\"state_hash\"]}")
'

echo "[bootstrap] Building and verifying reify_starter_3d..."
bash "${REPO_ROOT}/verify.sh"
