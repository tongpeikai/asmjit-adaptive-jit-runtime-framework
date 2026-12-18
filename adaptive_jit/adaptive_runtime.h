// Adaptive JIT Runtime Framework built on the public AsmJit API.
// This file is project code; AsmJit remains available under LICENSE.md.
#pragma once
#include <asmjit/core.h>
#include <asmjit/x86.h>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace adaptive_jit {
using Kernel = int64_t(*)(const int32_t*, size_t);
enum class Variant : uint8_t { Reference, Scalar, SSE2, AVX2 };
struct Key { uint64_t program=0; Variant variant=Variant::Scalar; uint64_t cpu=0; uint32_t abi=0;
  bool operator==(const Key& x) const { return program==x.program&&variant==x.variant&&cpu==x.cpu&&abi==x.abi; } };
struct KeyHash { size_t operator()(const Key& k) const { return size_t(k.program ^ (uint64_t(k.cpu)<<1) ^ (uint64_t(k.abi)<<17) ^ uint64_t(k.variant)); } };
struct Sample { uint64_t generate=0, install=0, execute=0; bool compiled=false, fallback=false; };
struct Percentiles { uint64_t p50=0,p95=0,p99=0; };
struct PressureReport { bool available=false; uint32_t virtual_regs=0, instructions=0, max_live_gp=0, max_live_vec=0, spilled_regs=0, spill_slots=0, spill_bytes=0, stack_frame_bytes=0; };
PressureReport analyze_register_pressure(uint32_t virtual_regs = 24, bool shorten_live_ranges = false);

class Histogram { std::mutex m_; std::vector<uint64_t> v_; public:
  void add(uint64_t x) { std::lock_guard<std::mutex> l(m_); if(v_.size()<4096)v_.push_back(x); }
  Percentiles percentiles() const { std::lock_guard<std::mutex> l(const_cast<std::mutex&>(m_)); auto x=v_; if(x.empty())return{}; std::sort(x.begin(),x.end()); auto at=[&](size_t p){return x[(x.size()-1)*p/100];}; return{at(50),at(95),at(99)}; }
  size_t size() const { return v_.size(); }
};
struct Diagnostics { Histogram generate, install, execute; std::atomic<uint64_t> compile_fail{0}, guard_fail{0}, evictions{0}, singleflight_waits{0}; };

class Admission { double ewma_=0; uint64_t calls_=0; uint64_t compile_ns_=0; public:
  bool admit(uint64_t expected_ns) { ++calls_; if(calls_<3)return false; double uncertainty=1.0/std::sqrt(double(calls_)); return expected_ns*(1.0+uncertainty) > double(compile_ns_ ? compile_ns_ : 1000) && ewma_>0; }
  void observe(uint64_t ns) { ewma_=ewma_?0.8*ewma_+0.2*double(ns):double(ns); }
  void compiled(uint64_t ns) { compile_ns_=ns; }
  uint64_t calls() const{return calls_;}
};

class Runtime {
  struct Entry { Kernel fn=nullptr; asmjit::JitRuntime* owner=nullptr; size_t bytes=0; uint64_t hits=0; std::shared_ptr<std::mutex> flight=std::make_shared<std::mutex>(); };
  asmjit::JitRuntime jit_; mutable std::mutex m_; std::mutex compile_m_; std::unordered_map<Key,std::shared_ptr<Entry>,KeyHash> map_; std::unordered_map<uint64_t,Admission> admissions_; std::list<Key> lru_; size_t budget_; size_t used_=0; Diagnostics diag_; std::atomic<bool> fault_{false};
  static int64_t reference(const int32_t* p,size_t n); static uint64_t cpu_key();
  std::shared_ptr<Entry> compile(const Key&, Variant, size_t* gen_ns);
  void evict_locked();
public:
  explicit Runtime(size_t budget=1<<20):budget_(budget){} ~Runtime();
  int64_t run(const int32_t*,size_t,uint64_t id=1,Variant preferred=Variant::SSE2);
  bool verify(Kernel,const int32_t*,size_t) const; void inject_guard_failure(bool x){ fault_.store(x); }
  const Diagnostics& diagnostics()const{return diag_;} size_t cache_size()const{std::lock_guard<std::mutex>l(m_);return map_.size();} size_t used_bytes()const{std::lock_guard<std::mutex>l(m_);return used_;} asmjit::JitAllocator::Statistics allocator_stats() const noexcept { return jit_.allocator().statistics(); }
};
}
