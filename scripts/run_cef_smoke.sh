#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build-cef}"

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DSAFEVIEW_BROWSER_BACKEND=cef
cmake --build "${BUILD_DIR}" -j

export SAFEVIEW_AUDIO_TEST=1
export SAFEVIEW_MUTE_AUDIO=0
export DYLD_FRAMEWORK_PATH="${CEF_ROOT:-${ROOT_DIR}/cef_binary_144.0.12+g1a1008c+chromium-144.0.7559.110_macosarm64}/Release"
export SAFEVIEW_HELPER_PATH="${SAFEVIEW_HELPER_PATH:-${BUILD_DIR}/safeview-app/safeview-app.app/Contents/Frameworks/SafeView Helper.app/Contents/MacOS/SafeView Helper}"
export SAFEVIEW_MAIN_BUNDLE_PATH="${SAFEVIEW_MAIN_BUNDLE_PATH:-${BUILD_DIR}/safeview-app/safeview-app.app}"

if [ -x "${BUILD_DIR}/tests/safeview-test-cef-offscreen" ]; then
  APP_BIN="${BUILD_DIR}/safeview-app/safeview-app.app/Contents/MacOS/safeview-test-cef-offscreen"
  cp -f "${BUILD_DIR}/tests/safeview-test-cef-offscreen" "${APP_BIN}"
  chmod +x "${APP_BIN}"
  "${APP_BIN}"
else
  echo "Missing test binary at ${BUILD_DIR}/tests/safeview-test-cef-offscreen" >&2
  exit 1
fi
