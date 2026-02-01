CODEX TASK GRAPH

safeview-interposer

GLOBAL CONSTRAINTS (APPLY TO ALL TASKS)

No OS-level display or audio presentation by browser engine

No DRM support

Deterministic latency

Fixed 100 ms video buffer; total added latency ≤150 ms

All processing local

GPU-first where possible

macOS primary target

TASK GROUP 0 — PROJECT FOUNDATION
T0.1 Repository & Build System

Depends on: none
Produces: buildable app skeleton

Create monorepo structure

Targets:

safeview-app

browser-engine

interception-core

CI builds on macOS

GPU + audio frameworks linked

Done when:
App launches empty window with render loop running.

T0.2 Platform Abstraction Layer

Depends on: T0.1
Produces: OS-agnostic interfaces

Define interfaces for:

GPU context

Window presentation

Audio output device

High-resolution clock

Done when:
macOS backend implements all interfaces.

TASK GROUP 1 — EMBEDDED BROWSER (OFFSCREEN ONLY)
T1.1 Browser Engine Selection & Integration

Depends on: T0.2
Produces: Embedded browser instance

Choose Chromium/WebKit fork

Disable direct OS presentation

Enable offscreen rendering

Enable GPU acceleration

Disable DRM explicitly

Done when:
A webpage renders to an offscreen surface only, with no OS-owned or browser-owned presentation surfaces and no browser-audio routed to OS devices.

Status note (2026-01-31): OSR frames now deliver non-zero buffers in app/smoke test after forcing opaque background; audio callback still not firing.
Packaging note (2026-01-31): Helper apps now include a verified CEF framework symlink from the main app bundle.

T1.2 Offscreen Visual Output Capture

Depends on: T1.1
Produces: Frame delivery callback

Capture final composited frames

Format: GPU texture or RGBA buffer

Include timestamps

Maintain frame order

Done when:
Each rendered frame is received by app code before display.

Status note (2026-01-31): Verified OSR frame delivery and non-zero buffers in smoke test; GPU texture handoff still pending.

T1.3 Custom Audio Sink

Depends on: T1.1
Produces: Mixed PCM audio stream

Intercept mixed audio output

Preserve sample rate & channels

Timestamp audio buffers

Done when:
No audio reaches OS directly from browser.

Status note (2026-01-31): Audio callbacks not firing; mixed PCM stream not yet observed.

TASK GROUP 2 — BUFFERING & TIMING
T2.1 Video Ring Buffer

Depends on: T1.2
Produces: Deterministic video buffer

Fixed-size circular buffer

Default latency: 100 ms

Configurable 50–300 ms

Timestamp-aware dequeue

Done when:
Frames are delayed deterministically by configured amount; total added latency (buffer + processing) stays ≤150 ms.

T2.2 Audio Ring Buffer

Depends on: T1.3
Produces: Deterministic audio buffer

PCM ring buffer

Same latency as video

Clock-synchronized with video

Done when:
Audio output aligns with video within ±10 ms.

T2.3 A/V Sync Controller

Depends on: T2.1, T2.2
Produces: Unified playback clock

Master clock selection

Drift correction

No timebase jumps

Done when:
Sustained playback shows ≤10 ms drift.
Drop/hold policy: if frames are dropped, hold last mitigated frame to preserve timebase.

TASK GROUP 3 — VISUAL ANALYSIS
T3.1 Frame Downsampling

Depends on: T2.1
Produces: Analysis-ready frames

Downsample frames (configurable)

Preserve luminance accuracy

CPU or GPU implementation

Done when:
Analysis runs <2 ms/frame @ 60 FPS.
GPU-first: GPU path is the default hot path; CPU path allowed only for debug/test.

T3.2 Luminance Delta Detection

Depends on: T3.1
Produces: Per-frame delta metrics

Compute frame-to-frame luminance change

Output scalar + spatial metrics

Done when:
Detects rapid luminance changes reliably.

T3.3 Flash Frequency Detection

Depends on: T3.2
Produces: Temporal frequency signal

Detect 3–60 Hz flicker

Windowed temporal analysis

Full-screen vs partial classification

Done when:
Synthetic test flashes are detected correctly.

TASK GROUP 4 — VISUAL MITIGATION
T4.1 Mitigation Decision Engine

Depends on: T3.3
Produces: Mitigation commands

Threshold comparison

Hysteresis

Severity levels

Done when:
Mitigation triggers deterministically.

T4.2 GPU Mitigation Shaders

Depends on: T4.1
Produces: Render-safe output frames

Global dimming

Contrast clamp

Frame freeze

Temporal fade

Done when:
Mitigation applies without dropping frames.

T4.3 Optional Warning Overlay

Depends on: T4.2
Produces: UI overlay layer

Non-blocking

Configurable visibility

Done when:
Overlay appears only during mitigation.

TASK GROUP 5 — AUDIO ANALYSIS & MITIGATION
T5.1 Audio Level Analysis

Depends on: T2.2
Produces: Audio metrics

RMS

Peak amplitude

ΔdB / Δt

Done when:
Detects synthetic spikes reliably.

T5.2 Audio Mitigation Engine

Depends on: T5.1
Produces: Safe PCM output

Gain reduction

Smooth fade

Temporary mute

Done when:
Mitigation does not introduce clicks or desync.

TASK GROUP 6 — SAFE PRESENTATION
T6.1 GPU Presentation Layer

Depends on: T4.2
Produces: On-screen output

App-owned window

GPU render loop

No browser-owned surfaces

Done when:
Only mitigated frames are ever shown.

T6.2 Audio Output Layer

Depends on: T5.2
Produces: Speaker output

App-owned audio device

Sync with video clock

Done when:
Only mitigated audio is audible.

TASK GROUP 7 — USER CONTROLS
T7.1 Settings & Presets

Depends on: T6.1, T6.2
Produces: Configurable behavior

Sensitivity presets

Delay adjustment

Enable/disable protection

T7.2 Panic Hotkey

Depends on: T7.1
Produces: Immediate safety override

Instant dim + mute

Global scope

Done when:
Activates within one frame.
Note: global hotkey capture is the only allowed system-wide capability and may require macOS accessibility permissions.

TASK GROUP 8 — VALIDATION & SAFETY
T8.1 Synthetic Trigger Test Suite

Depends on: all core systems
Produces: Automated validation

Flash patterns

Audio spikes

Mixed-content scenarios

T8.2 Performance & Latency Monitoring

Depends on: all core systems
Produces: Runtime metrics

FPS

Latency

CPU/GPU usage

A/V drift

TERMINAL SUCCESS CONDITION

All of the following must be true:

Browser never presents directly to OS

All frames/audio are intercepted

100 ms delay enforced

Flash + audio spike mitigation occurs pre-presentation

60 FPS sustained

Panic hotkey always works
