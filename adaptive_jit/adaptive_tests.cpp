#include "adaptive_runtime.h"
#undef NDEBUG
#include <cassert>
#include <iostream>
#include <thread>

using adaptive_jit::Runtime;
using adaptive_jit::Variant;

int main() {
  std::vector<int32_t> v(4096);
  for (size_t i = 0; i < v.size(); ++i) v[i] = int32_t(i % 17) - 8;
  int64_t expected = 0;
  for (int32_t x : v) expected += x;
  Runtime r(4096);
  assert(r.run(nullptr, 0, 99, Variant::SSE2) == 0);
  assert(r.run(v.data(), 1, 98, Variant::AVX2) == v[0]);
  for (int i = 0; i != 8; ++i) assert(r.run(v.data(), v.size(), 1, Variant::SSE2) == expected);
  for (int i = 0; i != 8; ++i) assert(r.run(v.data(), v.size(), 2, Variant::AVX2) == expected);
  assert(r.cache_size() >= 1);
  assert(r.used_bytes() > 0);

  std::vector<std::thread> workers;
  for (int t = 0; t != 8; ++t) workers.emplace_back([&] {
    for (int i = 0; i != 20; ++i) assert(r.run(v.data(), v.size(), 1, Variant::SSE2) == expected);
  });
  for (auto& t : workers) t.join();

  r.inject_guard_failure(true);
  assert(r.run(v.data(), v.size(), 1, Variant::SSE2) == expected);
  r.inject_guard_failure(false);
  assert(r.diagnostics().guard_fail.load() != 0);

  Runtime tiny(1);
  for (uint64_t id = 1; id != 8; ++id) {
    for (int n = 0; n != 5; ++n) (void)tiny.run(v.data(), v.size(), id, n & 1 ? Variant::Scalar : Variant::SSE2);
  }
  assert(tiny.diagnostics().evictions.load() != 0);
  auto pressure = adaptive_jit::analyze_register_pressure(32);
  auto shortened = adaptive_jit::analyze_register_pressure(32, true);
  assert(pressure.available);
  assert(pressure.virtual_regs == 32);
  assert(shortened.available);
  assert(shortened.max_live_gp <= pressure.max_live_gp);
  std::cout << "adaptive_jit_tests passed cache=" << r.cache_size()
            << " evictions=" << tiny.diagnostics().evictions.load()
            << " guard_fallbacks=" << r.diagnostics().guard_fail.load()
            << " ra_max_live_gp=" << pressure.max_live_gp
            << " ra_spills=" << pressure.spilled_regs
            << " ra_frame_bytes=" << pressure.stack_frame_bytes
            << " shortened_live_gp=" << shortened.max_live_gp
            << " shortened_spills=" << shortened.spilled_regs << "\n";
  return 0;
}
