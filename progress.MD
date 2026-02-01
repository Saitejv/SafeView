SafeView Progress

Last updated: 2026-02-01

What works
- Monorepo CMake build with app + core libs.
- macOS app launches a window with a Metal render loop.
- PAL interfaces for GPU, window, audio, high-res clock; macOS implementations compile.
- Browser engine interface and CEF backend are wired behind SAFEVIEW_BROWSER_BACKEND=cef.
- CEF OSR client implements OnPaint + audio callbacks and timestamps in code (CPU buffer path); OSR frames verified non-zero in smoke test.
- CEF audio callbacks fire in app with SAFEVIEW_AUDIO_TEST=1 (GetAudioParameters, stream start, audio packets observed).
- CEF helper app bundles (including alerts/GPU/plugin/renderer) are built, copied into the app bundle, and now symlinked to the CEF framework automatically (verified on clean build).
- CEF framework is bundled into the app and runtime paths are set in CEF settings.
- CEF main app uses internal CEF message loop (CefRunMessageLoop) and custom NSApplication subclass.
- Video/audio ring buffers, AV sync controller, and AV pipeline scaffolding exist; unit tests pass.
- App wires browser callbacks into AV pipeline and drains on a timer (scaffolded integration).
- Luminance downsampling + delta metrics implemented with unit tests.
- App computes luminance deltas from CPU frames; GPU path uses MPS downscale for analysis readback.
- Flash frequency detector implemented with unit test (windowed analysis + full-screen classification).
- Offscreen browser UI scaffold: toolbar (back/forward/reload/go), address bar, and basic tab strip.
- Offscreen input routing for mouse, scroll, and keyboard events.

What does not work yet
- CEF app launches without the earlier crash; OSR frames deliver non-zero buffers (opaque background forced).
- GPU texture handoff path validated in GPU-on run (accelerated OSR -> IOSurface -> Metal texture).
- Audio callbacks verified in app with SAFEVIEW_AUDIO_TEST=1, including GPU-on run.
- No deterministic buffering/sync in a running app session (only scaffolding + tests).
- Mitigation pipeline, presentation safety, settings UI, or panic hotkey.
- No browser chrome beyond basic tabs/URL bar (no history, downloads, or bookmarks).

Task graph status
- T0.1 Repository & Build System: DONE (buildable app skeleton, render loop).
- T0.2 Platform Abstraction Layer: DONE (interfaces + macOS backend + app wiring).
- T1.1 Browser Engine Selection & Integration: IN PROGRESS (CEF chosen and integrated; app now launches, audio still pending).
- T1.2 Offscreen Visual Output Capture: IN PROGRESS (OSR callback validated with non-zero frames; GPU texture path still pending).
- T1.3 Custom Audio Sink: IN PROGRESS (CEF audio callback implemented, but no audio packets observed).
- T2.1 Video Ring Buffer: IN PROGRESS (scaffold + tests; not validated in runtime).
- T2.2 Audio Ring Buffer: IN PROGRESS (scaffold + tests; not validated in runtime).
- T2.3 A/V Sync Controller: IN PROGRESS (scaffold + tests; not validated in runtime).
- T3.1 Frame Downsampling: DONE.
- T3.2 Luminance Delta Detection: DONE.
- T3.3 Flash Frequency Detection: DONE.
- T4.1–T8.2: NOT STARTED.

Engine choice (macOS-only)
- Recommendation: CEF (Alloy runtime) with OSR (windowless/offscreen) mode.
- Rationale: CEF explicitly supports offscreen rendering via windowless mode and a render handler callback, matching offscreen-only interception needs.
- Plan: stabilize CEF launch, then map OSR frames to Metal textures and route audio through a custom sink.
