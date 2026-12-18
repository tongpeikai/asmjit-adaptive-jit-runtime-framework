# Adaptive JIT Runtime Framework

The `adaptive_jit/` module is an additive layer over AsmJit's public `CodeHolder`, x86 `Assembler`, `JitRuntime`, `JitAllocator`, and `CpuInfo` APIs. The request path is reference execution -> EWMA admission -> keyed cache lookup -> single-flight compilation -> guard -> protected execution.

The implementation exposes admission state, a semantic cache key (program/variant/CPU/ABI), LRU budget accounting, allocator-backed code size, timing histograms, and fallback counters. Code is released only by the runtime destructor or LRU eviction; a shared entry keeps the function alive during a call.

The generated kernels are signed 64-bit reductions: scalar, SSE2 (two sign-extended qword accumulators with scalar tail), and AVX2 (when `CpuInfo` reports AVX2, with automatic SSE2 fallback). The dispatch key records the selected variant and host feature mask. A minimal upstream `BaseRAPass::PressureStats` hook captures live maxima, spills, spill slots/bytes, and frame bytes before arena cleanup; the framework compares a long-live and shortened-live-range Compiler kernel. No textual assembly heuristic is used.
