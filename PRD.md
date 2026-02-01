PRODUCT REQUIREMENTS DOCUMENT (PRD)
Product ID

safeview-interposer

Product Name

SafeView Interposer

Product Type

Desktop application with embedded browser engine

Target Users

Users with photosensitive epilepsy or sensory sensitivity who require pre-exposure mitigation of visual and audio stimuli during web browsing.

1. Objective

Create a desktop application that fully intercepts and buffers all visual and audio output from an embedded browser engine before OS presentation, analyzes the output for seizure-triggering patterns, and applies mitigation prior to user perception.

This is a risk-reduction system, not a medical device.

2. Core Constraints (Hard Requirements)

The browser MUST NOT present directly to:

OS display

OS audio devices

All rendering MUST be offscreen

All audio MUST be routed through an application-controlled sink

All analysis and mitigation MUST occur before presentation

No kernel drivers

No system-wide interception (MVP)

No DRM-protected video support (MVP)

Latency model (hard requirement)

- The only intentional delay is a fixed 100 ms video buffer.
- Total added latency (buffer + analysis + mitigation + presentation) must be ≤150 ms.
- Processing overhead beyond the 100 ms buffer must be ≤50 ms.

3. High-Level Architecture
Embedded Browser Engine
  ├─ Offscreen GPU Renderer → Video Frames
  ├─ Internal Audio Mixer → PCM Audio
        ↓
Interception Layer
  ├─ Video Ring Buffer (fixed latency)
  ├─ Audio Ring Buffer (fixed latency)
        ↓
Analysis Engine
        ↓
Mitigation Engine
        ↓
Safe Presentation Layer
  ├─ GPU-based display output
  ├─ App-owned audio output

Pipeline ordering (hard requirement)

Browser renders offscreen → frame capture + timestamp → 100 ms ring buffer → analysis on buffered frames → mitigation → presentation. No frame may be presented without 100 ms of prior buffered analysis.

4. Embedded Browser Requirements
Required Capabilities

Modern web compatibility (HTML5, CSS, JS)

GPU acceleration enabled

Offscreen rendering support

WebGL and Canvas support

Internal audio mixing

Custom audio output sink

Offscreen guarantee (hard requirement)

- No OS-owned or browser-owned presentation surfaces.
- No swapchains bound to OS windows.
- No audio routed to OS devices from the browser engine.

Explicit Exclusions (MVP)

DRM-protected media playback

Hardware-secure decode paths

5. Visual Interception Requirements
Scope

Intercept final composited output, including:

Non-DRM video

Images and GIFs

CSS animations and transitions

Ads and autoplay elements

Canvas and WebGL

Browser UI and overlays

Technical Requirements

Frame format: RGBA or GPU texture

Timestamped frames

Ordered delivery

≥60 FPS sustained

CPU readback allowed

GPU textures preferred

GPU-first analysis (hard requirement)

- Luminance and flicker detection must run on GPU in the hot path.
- CPU readback permitted only for debug/test or non-real-time modes.

6. Video Buffering

Fixed ring buffer

Default latency: 100 ms

Configurable range: 50–300 ms

Deterministic delay

No frame skipping unless mitigation requires it

Privacy constraint

- Ring buffer is volatile, fixed-size, and never persisted.
- Maximum retention is 300 ms.

7. Visual Analysis
Detection Algorithms

Frame-to-frame luminance delta

Flash frequency detection (3–60 Hz)

High-contrast flicker detection

Area-based detection (full-screen vs partial)

Constraints

Content-agnostic

Pixel-based only

Downsampled frames allowed

Deterministic execution time

8. Visual Mitigation Actions

Triggered when thresholds exceeded:

Global luminance dimming

Contrast clamping

Frame freeze

Temporal smoothing / fade

Optional visual warning overlay

Requirements

Must be applied before presentation

Must preserve frame order

Must not increase buffer latency

9. Audio Interception Requirements
Scope

Intercept mixed PCM audio from:

Video playback

Web Audio API

UI sounds

Ads

Technical Requirements

PCM access before OS output

Preserve:

Sample rate

Channel layout

Synchronized with video buffer

Deterministic buffering

10. Audio Analysis
Detection Algorithms

RMS loudness

Peak amplitude

Sudden amplitude spikes (ΔdB / Δt)

11. Audio Mitigation Actions

Automatic gain reduction

Smooth fade-in

Temporary mute on severe spikes

Requirements

Must not desync audio/video

Must preserve continuity when possible

Drop/hold policy (hard requirement)

- If frames are dropped, the last mitigated frame may be held to preserve timebase.
- Timebase must not jump; A/V sync correction may only use gradual drift correction.

12. User Controls
Required

Enable / disable protection

Sensitivity presets

Delay configuration

Panic hotkey (instant dim + mute)

Optional

Per-site overrides

Visual feedback indicators

System-wide hotkey exception (MVP policy)

- The panic hotkey may be captured globally as the sole system-wide capability.
- macOS accessibility permissions required; disclose in onboarding.

13. Performance Targets
Metric	Target
Added latency	≤150 ms
Video FPS	60 sustained
CPU usage	≤20% sustained
GPU usage	Preferred over CPU
A/V sync drift	≤10 ms
14. Safety & Privacy

Explicit disclaimer: risk reduction only

No medical claims

No recording or storage of content

All processing local

No telemetry required for MVP

15. Platform Support (MVP)

macOS: primary

Windows: secondary

Linux: experimental

16. Out of Scope (MVP)

DRM video playback

System-wide interception

Machine learning analysis

Cloud services

Medical alerts or diagnostics

17. MVP Acceptance Criteria

Browser output never reaches OS unfiltered

All visual frames intercepted and buffered

All audio intercepted and buffered

Flash and audio spike detection functional

Mitigation applied before presentation

Deterministic latency maintained

18. Future Extensions (Non-MVP)

DRM-safe mode

HDR-aware analysis

System-wide interception

External display support

Research instrumentation
