# Changelog

## 0.1.0 - local adaptive runtime

- Added an optional `adaptive_jit_demo` target.
- Added EWMA admission, keyed cache, single-flight locking, LRU budget, guard/fallback counters, and stage histograms.
- Added a deterministic smoke benchmark and release acceptance instructions.
- Added real `BaseRAPass::PressureStats` telemetry and a live-range shortening comparison.
- Added generated SSE2/AVX2 reduction kernels, allocator used/reserved reporting, regression tests, and sanitizer target propagation.
