#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
CEF_ROOT_DEFAULT="${ROOT_DIR}/cef_binary_144.0.12+g1a1008c+chromium-144.0.7559.110_macosarm64"
CEF_ROOT="${CEF_ROOT:-${CEF_ROOT_DEFAULT}}"
HELPER_PATH_DEFAULT="${BUILD_DIR}/safeview-app/safeview-app.app/Contents/Frameworks/SafeView Helper.app/Contents/MacOS/SafeView Helper"
HELPER_PATH="${SAFEVIEW_HELPER_PATH:-${HELPER_PATH_DEFAULT}}"

if [[ ! -d "${BUILD_DIR}" ]]; then
  echo "Build dir not found: ${BUILD_DIR}" >&2
  exit 1
fi
if [[ ! -d "${CEF_ROOT}" ]]; then
  echo "CEF_ROOT not found: ${CEF_ROOT}" >&2
  exit 1
fi
if [[ ! -x "${HELPER_PATH}" ]]; then
  echo "Helper not found: ${HELPER_PATH}" >&2
  exit 1
fi

export CEF_ROOT
export SAFEVIEW_HELPER_PATH="${HELPER_PATH}"
export TMPDIR="${TMPDIR:-/tmp}"

ctest --test-dir "${BUILD_DIR}" -R safeview.test_cef_offscreen --output-on-failure
