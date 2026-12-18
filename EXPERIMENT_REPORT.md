# Experiment report

Run from the project root:

```powershell
cmake -S . -B build-adaptive -DASMJIT_STATIC=ON -DASMJIT_ADAPTIVE_JIT=ON -DASMJIT_TEST=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-adaptive --parallel 2
ctest --test-dir build-adaptive -R adaptive_jit_smoke --output-on-failure
build-adaptive\adaptive_jit_demo.exe | Tee-Object adaptive_jit\results.txt
```

The captured Windows x64 and WSL2 x86-64 runs are in `adaptive_jit/results.csv`. The smoke workload uses a fixed seed (7), 120 requests, and a 16 KiB executable budget. Percentiles are measured with `steady_clock`; allocator accounting is code bytes returned by `CodeHolder::code_size`, not RSS. These are one-host smoke measurements, not a general speedup claim. The optimized WSL2 Release build completed all 13 CTest entries in 86.44 seconds, including `asmjit_bench_regalloc` in 50.22 seconds; Debug functional/adaptive tests also passed, while the Debug version of that existing benchmark exceeded the 120-second diagnostic timeout.

The independent Release benchmark is in `adaptive_jit/benchmark_linux_release.csv`. With a 4096-element fixed-seed array, reference was 490 ns/call and cached adaptive dispatch was 401 ns/call in the captured run; this single small result is not a general speedup claim. Eight different keys averaged 1052 ns/call during compile/warmup, and the 2/4/8-thread wall times for 50 calls per thread were 304961/293071/822030 ns. A one-byte budget produced 63 evictions and allocator-used 128 bytes. These measurements are intentionally small and host-specific.

The real Compiler/RA comparison for 32 virtual GP registers was: baseline max-live 33, 18 spilled work registers, 144-byte frame; shortened live ranges reduced this to max-live 2, zero spills, and zero spill frame in the captured run. These values come from a minimal upstream `BaseRAPass` telemetry hook captured before arena cleanup, not disassembly matching. The generated code is controlled project output and this is not a machine-code sandbox. An independent WSL2 ASan build of `adaptive_jit_tests` passed with `ASAN_OPTIONS=detect_leaks=0:abort_on_error=1`; CMake explicitly propagates sanitizer link flags to the adaptive targets.

The clean Release rebuild used Ninja `--parallel 2`, took 1:20.44, peaked at 634036 kB RSS, and produced 28 MB in its build directory. Debug, Release, and ASan build directories together occupied about 419 MB at measurement time.
