SafeView Blockers

Last updated: 2026-02-01

- Custom audio sink validated in CEF app (audio callbacks fire with SAFEVIEW_AUDIO_TEST=1, including GPU-on run).
- GPU texture handoff path implemented and validated in GPU-on run (accelerated OSR -> IOSurface -> Metal texture).
- Helper app CEF framework linkage automated via post-build symlinks (verified on clean build).
