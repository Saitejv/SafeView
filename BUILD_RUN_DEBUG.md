# SafeView Build + Run Debug

## Build (CEF backend)
Use CEF to get offscreen frames (stub backend renders nothing).

```
cmake -S . -B build \
  -DSAFEVIEW_BROWSER_BACKEND=cef \
  -DCEF_ROOT=/Users/saitejvelaga/Documents/projects/SafeView/cef_binary_144.0.12+g1a1008c+chromium-144.0.7559.110_macosarm64 \
  -DCEF_FRAMEWORK=/Users/saitejvelaga/Documents/projects/SafeView/cef_binary_144.0.12+g1a1008c+chromium-144.0.7559.110_macosarm64/Release/Chromium\ Embedded\ Framework.framework
cmake --build build --target safeview-app
```

## Run
```
./build/safeview-app/safeview-app.app/Contents/MacOS/safeview-app
```

## Run (recommended flags for smoother video playback)
These disable OSR background throttling in Chromium (wired in `cef_runtime.cpp`)
and keep GPU OSR enabled:
```
SAFEVIEW_ANALYSIS=0 SAFEVIEW_ENABLE_GPU=1 SAFEVIEW_CEF_GPU=1 \
  ./build/safeview-app/safeview-app.app/Contents/MacOS/\\safeview-app
```

## Runtime flags (env vars)
These are the supported runtime environment variables and what they do.

### App-level
- `SAFEVIEW_ANALYSIS=0`: disable GPU analysis work in the app.
- `SAFEVIEW_CEF_GPU=0`: force CPU OSR in the app (disables GPU OSR).

### CEF runtime (browser-engine)
- `SAFEVIEW_ENABLE_GPU=1`: enable Chromium/CEF GPU features. If unset/0, CEF uses
  SwiftShader and disables GPU compositing/accel features.
- `SAFEVIEW_MUTE_AUDIO=1`: add Chromium `--mute-audio`.
- `SAFEVIEW_SINGLE_PROCESS=1`: run CEF in single-process mode and in-process GPU.
- `SAFEVIEW_DISABLE_APP_SHIM=0`: enable macOS app shim; default behavior is to
  disable app shim to avoid helper crashes.
- `SAFEVIEW_HELPER_PATH=/path/to/SafeView Helper`: override helper app binary.
- `SAFEVIEW_MAIN_BUNDLE_PATH=/path/to/SafeView.app`: override bundle path for
  locating the CEF framework/resources.

### Chromium switches applied by default
These are always set in `browser-engine/src/cef_runtime.cpp` to support OSR:
- DRM/CDM disabled: `--disable-encrypted-media`, `--disable-widevine-cdm`,
  `--disable-cdm`.
- Autoplay without gesture: `--autoplay-policy=no-user-gesture-required`.
- Begin-frame scheduling: `--enable-begin-frame-scheduling`.
- Background throttling/occlusion disabled:
  `--disable-renderer-backgrounding`,
  `--disable-background-timer-throttling`,
  `--disable-backgrounding-occluded-windows`,
  `--disable-features=CalculateNativeWinOcclusion,IntensiveWakeUpThrottling`.
- App shim/PWA/extension related features disabled by default unless
  `SAFEVIEW_DISABLE_APP_SHIM=0` is set.
- Keychain and first-run prompts disabled:
  `--use-mock-keychain`, `--no-first-run`, `--no-default-browser-check`,
  `--no-process-singleton`.
- GPU disabled by default unless `SAFEVIEW_ENABLE_GPU=1` is set:
  `--disable-gpu`, `--disable-gpu-compositing`, `--disable-gpu-rasterization`,
  `--disable-accelerated-2d-canvas`, `--disable-accelerated-video-decode`,
  `--disable-accelerated-video-encode`, `--disable-gpu-sandbox`,
  `--disable-gpu-process-crash-limit`, `--disable-gpu-watchdog`,
  `--use-gl=swiftshader`, `--use-angle=swiftshader`.

## Optional: Force CPU OSR (debug)
If GPU frames are black, force CPU OSR:
```
SAFEVIEW_CEF_GPU=0 ./build/safeview-app/safeview-app.app/Contents/MacOS/safeview-app
```

## Verify backend + config
Confirm the build uses CEF:
```
cmake -LAH build | rg SAFEVIEW_BROWSER_BACKEND
```

## Symptom: black view + frames:0, no CEF logs
Likely running stub backend. Reconfigure with the CEF build command above.
