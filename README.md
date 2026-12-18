# AsmJit Adaptive JIT Runtime Framework

An engineering-oriented extension of the upstream [AsmJit](https://github.com/asmjit/asmjit) source tree for compiler backends, CPU instruction optimization, and low-level toolchain work. The adaptive layer is opt-in and does not change native AsmJit behavior.

## Seven independent contributions

1. Adaptive JIT admission using call heat, EWMA, compile cost, estimated benefit, and cold-start uncertainty.
2. Concurrent machine-code cache with semantic keys, LRU eviction, single-flight compilation, and execution lifetime protection.
3. Executable-memory budget management based on real `JitAllocator::Statistics`, admission pressure, rollback, and active-code protection.
4. CPU-aware dispatch with real AsmJit-generated Scalar, SSE2, and host-supported AVX2 kernels, including unaligned input and tails.
5. Register-pressure telemetry from the real register-allocation path, with live-range shortening comparison and spill/frame metrics.
6. Correctness admission guard with reference differential checks, ABI/feature checks, fault injection, and reference fallback.
7. Compilation-stage attribution with bounded histograms, error classes, P50/P95/P99 diagnostics, and regression checks.

## Architecture

The execution path is `request -> admission -> semantic cache/single-flight -> budget reservation -> AsmJit Compiler -> JitRuntime install -> guarded execution -> metrics`. Generated code is retained while an execution reference is alive; failed compilation or validation returns to the trusted C++ reference implementation. See [ARCHITECTURE.md](ARCHITECTURE.md).

## Measured results

These are small, deterministic WSL2 x86-64 measurements, not universal performance claims:

| Measurement | Result |
|---|---:|
| Linux Release CTest | 13/13 passed |
| ASan adaptive test | passed |
| Reference / cached adaptive request | 490 ns / 401 ns |
| Different-key compilation | 1052 ns |
| Budget-pressure evictions | 63 |
| Real allocator used bytes | 128 B |
| RA baseline: max live GP / spills / frame | 33 / 18 / 144 B |
| Shortened live range: max live GP / spills | 2 / 0 |

The SIMD measurements are retained as measured, including cases where Scalar/SSE2/AVX2 were slower than the reference. No unverified speedup is claimed. Raw data is in [adaptive_jit/benchmark_linux_release.csv](adaptive_jit/benchmark_linux_release.csv) and [adaptive_jit/results.csv](adaptive_jit/results.csv).

## Build and reproduce

Linux/WSL2:

```bash
cmake -S . -B build-adaptive-linux-release -G Ninja \
  -DASMJIT_STATIC=ON -DASMJIT_ADAPTIVE_JIT=ON \
  -DASMJIT_TEST=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-adaptive-linux-release --parallel 2
ctest --test-dir build-adaptive-linux-release -R adaptive_jit --output-on-failure
build-adaptive-linux-release/adaptive_jit_benchmark
```

Windows has the equivalent CMake targets, but the published validation distinction is explicit: Linux/WSL2 received the complete local Release suite and ASan adaptive test; GitHub Actions runs the lightweight adaptive smoke/targeted test; Windows Debug received the abort regression fix and targeted checks, but was not used as the complete release gate.

## Source, copyright, and license

AsmJit is a C++ low-latency machine-code generation library by its upstream authors. This repository preserves the upstream source, copyright notices, and [Zlib License](LICENSE.md). Upstream links: [official site](https://asmjit.com), [official repository](https://github.com/asmjit/asmjit), and [documentation](https://asmjit.com/doc/index.html). The `adaptive_jit/` directory contains the independent framework layer and its experiments; no upstream history or commit identity is fabricated.

## Project documents

- [ARCHITECTURE.md](ARCHITECTURE.md) — component and lifetime design.
- [EXPERIMENT_REPORT.md](EXPERIMENT_REPORT.md) — commands, raw observations, limitations, and resource use.
- [CHANGELOG.md](CHANGELOG.md) — project changes.

The framework uses only the existing C++, CMake, Ninja, and compiler toolchain; it does not require model training, datasets, LLVM, Docker, or QEMU.
