#include "adaptive_runtime.h"
#include <asmjit/core/ra_pass_p.h>
#include <algorithm>
#include <cmath>
namespace adaptive_jit {
PressureReport analyze_register_pressure(uint32_t virtual_regs, bool shorten_live_ranges) {
  PressureReport out; out.virtual_regs = virtual_regs;
#if !defined(ASMJIT_NO_COMPILER) && !defined(ASMJIT_NO_X86)
  asmjit::CodeHolder code; if (code.init(asmjit::Environment::host()) != asmjit::Error::kOk) return out;
  asmjit::x86::Compiler cc(&code); std::vector<asmjit::x86::Gp> regs; regs.reserve(virtual_regs);
  cc.add_func(asmjit::FuncSignature::build<int64_t>());
  auto sum=cc.new_gp64(); cc.xor_(sum,sum);
  for (uint32_t i=0; i<virtual_regs; ++i) { auto r=cc.new_gp64(); cc.mov(r, int64_t(i+1)); regs.push_back(r); if (shorten_live_ranges) cc.add(sum,r); }
  if (!shorten_live_ranges) for (auto r:regs) cc.add(sum,r); cc.ret(sum); cc.end_func();
  if (cc.finalize() != asmjit::Error::kOk) return out;
  auto* pass=cc.pass_by_name("RAPass"); if (!pass) return out;
  auto* ra=static_cast<asmjit::BaseRAPass*>(pass); auto s=ra->pressure_stats(); out.available=true; out.instructions=s.instruction_count; out.max_live_gp=s.max_live_gp; out.max_live_vec=s.max_live_vec; out.spilled_regs=s.spilled_work_reg_count; out.spill_slots=s.spill_slot_count; out.spill_bytes=s.spill_bytes; out.stack_frame_bytes=s.stack_frame_bytes;
#else
  (void)virtual_regs;
#endif
  return out;
}
int64_t Runtime::reference(const int32_t* p,size_t n){int64_t s=0;for(size_t i=0;i<n;i++)s+=p[i];return s;}
uint64_t Runtime::cpu_key(){auto f=asmjit::CpuInfo::host().features(); return uint64_t(f.has(asmjit::CpuFeatures::X86::kSSE2)) | (uint64_t(f.has(asmjit::CpuFeatures::X86::kAVX2))<<1);}
std::shared_ptr<Runtime::Entry> Runtime::compile(const Key& k,Variant v,size_t* gen_ns){
 std::lock_guard<std::mutex> compile_lock(compile_m_); auto t=std::chrono::steady_clock::now(); auto e=std::make_shared<Entry>(); asmjit::CodeHolder code; code.init(asmjit::Environment::host()); asmjit::x86::Assembler a(&code);
 // Scalar and SSE2 are real generated variants. SSE2 uses two signed 64-bit
 // accumulators, so its result has the same non-wrapping int64 semantics as the reference.
 using namespace asmjit::x86; asmjit::Label loop=a.new_label(), done=a.new_label();
#if defined(_WIN32)
 if(v==Variant::AVX2) {
   asmjit::Label vec=a.new_label(), tail=a.new_label(); a.xor_(rax,rax); a.vpxor(ymm0,ymm0,ymm0); a.vpxor(ymm1,ymm1,ymm1); a.mov(r8,rdx); a.shr(r8,3); a.test(r8,r8); a.jz(tail); a.bind(vec); a.vmovdqu(ymm2,ptr(rcx)); a.vpmovsxdq(ymm3,xmm2); a.vextracti128(xmm4,ymm2,1); a.vpmovsxdq(ymm4,xmm4); a.vpaddq(ymm0,ymm0,ymm3); a.vpaddq(ymm1,ymm1,ymm4); a.add(rcx,32); a.dec(r8); a.jnz(vec); a.vextracti128(xmm2,ymm0,1); a.paddq(xmm0,xmm2); a.movdqa(xmm2,xmm0); a.psrldq(xmm2,8); a.paddq(xmm0,xmm2); a.movq(rax,xmm0); a.vextracti128(xmm2,ymm1,1); a.paddq(xmm1,xmm2); a.movdqa(xmm2,xmm1); a.psrldq(xmm2,8); a.paddq(xmm1,xmm2); a.movq(r8,xmm1); a.add(rax,r8); a.and_(rdx,7); a.jz(done); a.bind(tail); a.movsxd(r8,dword_ptr(rcx)); a.add(rax,r8); a.add(rcx,4); a.dec(rdx); a.jnz(tail); a.vzeroupper();
 } else if(v==Variant::SSE2) {
   asmjit::Label vec=a.new_label(), tail=a.new_label(); a.xor_(rax,rax); a.pxor(xmm0,xmm0); a.pxor(xmm1,xmm1); a.pxor(xmm2,xmm2); a.mov(r8,rdx); a.shr(r8,2); a.test(r8,r8); a.jz(tail); a.bind(vec); a.movdqu(xmm3,ptr(rcx)); a.movdqa(xmm4,xmm3); a.psrad(xmm4,31); a.movdqa(xmm5,xmm3); a.punpckldq(xmm3,xmm4); a.punpckhdq(xmm5,xmm4); a.paddq(xmm0,xmm3); a.paddq(xmm1,xmm5); a.add(rcx,16); a.dec(r8); a.jnz(vec); a.movdqa(xmm2,xmm0); a.psrldq(xmm2,8); a.paddq(xmm0,xmm2); a.movq(rax,xmm0); a.movdqa(xmm2,xmm1); a.psrldq(xmm2,8); a.paddq(xmm1,xmm2); a.movq(r8,xmm1); a.add(rax,r8); a.and_(rdx,3); a.jz(done); a.bind(tail); a.movsxd(r8,dword_ptr(rcx)); a.add(rax,r8); a.add(rcx,4); a.dec(rdx); a.jnz(tail);
 } else { a.xor_(rax,rax); a.test(rdx,rdx); a.jz(done); a.bind(loop); a.movsxd(r8,dword_ptr(rcx)); a.add(rax,r8); a.add(rcx,4); a.dec(rdx); a.jnz(loop); }
#else
 if(v==Variant::AVX2) {
   asmjit::Label vec=a.new_label(), tail=a.new_label(); a.xor_(rax,rax); a.vpxor(ymm0,ymm0,ymm0); a.vpxor(ymm1,ymm1,ymm1); a.mov(r8,rsi); a.shr(r8,3); a.test(r8,r8); a.jz(tail); a.bind(vec); a.vmovdqu(ymm2,ptr(rdi)); a.vpmovsxdq(ymm3,xmm2); a.vextracti128(xmm4,ymm2,1); a.vpmovsxdq(ymm4,xmm4); a.vpaddq(ymm0,ymm0,ymm3); a.vpaddq(ymm1,ymm1,ymm4); a.add(rdi,32); a.dec(r8); a.jnz(vec); a.vextracti128(xmm2,ymm0,1); a.paddq(xmm0,xmm2); a.movdqa(xmm2,xmm0); a.psrldq(xmm2,8); a.paddq(xmm0,xmm2); a.movq(rax,xmm0); a.vextracti128(xmm2,ymm1,1); a.paddq(xmm1,xmm2); a.movdqa(xmm2,xmm1); a.psrldq(xmm2,8); a.paddq(xmm1,xmm2); a.movq(r8,xmm1); a.add(rax,r8); a.and_(rsi,7); a.jz(done); a.bind(tail); a.movsxd(r8,dword_ptr(rdi)); a.add(rax,r8); a.add(rdi,4); a.dec(rsi); a.jnz(tail); a.vzeroupper();
 } else if(v==Variant::SSE2) {
   asmjit::Label vec=a.new_label(), tail=a.new_label(); a.xor_(rax,rax); a.pxor(xmm0,xmm0); a.pxor(xmm1,xmm1); a.pxor(xmm2,xmm2); a.mov(r8,rsi); a.shr(r8,2); a.test(r8,r8); a.jz(tail); a.bind(vec); a.movdqu(xmm3,ptr(rdi)); a.movdqa(xmm4,xmm3); a.psrad(xmm4,31); a.movdqa(xmm5,xmm3); a.punpckldq(xmm3,xmm4); a.punpckhdq(xmm5,xmm4); a.paddq(xmm0,xmm3); a.paddq(xmm1,xmm5); a.add(rdi,16); a.dec(r8); a.jnz(vec); a.movdqa(xmm2,xmm0); a.psrldq(xmm2,8); a.paddq(xmm0,xmm2); a.movq(rax,xmm0); a.movdqa(xmm2,xmm1); a.psrldq(xmm2,8); a.paddq(xmm1,xmm2); a.movq(r8,xmm1); a.add(rax,r8); a.and_(rsi,3); a.jz(done); a.bind(tail); a.movsxd(r8,dword_ptr(rdi)); a.add(rax,r8); a.add(rdi,4); a.dec(rsi); a.jnz(tail);
 } else { a.xor_(rax,rax); a.test(rsi,rsi); a.jz(done); a.bind(loop); a.movsxd(rcx,dword_ptr(rdi)); a.add(rax,rcx); a.add(rdi,4); a.dec(rsi); a.jnz(loop); }
#endif
 a.bind(done); a.ret();
 if(a.finalize()!=asmjit::Error::kOk){diag_.compile_fail++;return{};} auto t1=std::chrono::steady_clock::now(); if(jit_.add(&e->fn,&code)!=asmjit::Error::kOk){diag_.compile_fail++;return{};} e->owner=&jit_; e->bytes=code.code_size(); *gen_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(t1-t).count(); diag_.generate.add(*gen_ns); diag_.install.add(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-t1).count()); return e;
}
void Runtime::evict_locked(){size_t examined=0;while(used_>budget_&&!lru_.empty()&&examined++<lru_.size()){Key k=lru_.back();auto i=map_.find(k);if(i==map_.end()){lru_.pop_back();continue;} if(i->second.use_count()>1){lru_.splice(lru_.begin(),lru_,std::prev(lru_.end()));continue;} jit_.release(i->second->fn);used_-=i->second->bytes;map_.erase(i);lru_.pop_back();diag_.evictions++;examined=0;}}
Runtime::~Runtime(){std::lock_guard<std::mutex>l(m_);for(auto&x:map_)if(x.second->fn)jit_.release(x.second->fn);}
bool Runtime::verify(Kernel f,const int32_t*p,size_t n)const{return f&&f(p,n)==reference(p,n);}
int64_t Runtime::run(const int32_t*p,size_t n,uint64_t id,Variant preferred){
 auto start=std::chrono::steady_clock::now(); if(fault_.load()){diag_.guard_fail++;return reference(p,n);} bool dojit=false; { std::lock_guard<std::mutex> l(m_); auto& ad=admissions_[id]; ad.observe(n?uint64_t(n):1); dojit=ad.admit(n*20); } uint64_t cpu=cpu_key(); Variant selected=preferred; if(selected==Variant::AVX2 && !(cpu&2u)) selected=Variant::SSE2; if(selected==Variant::SSE2 && !(cpu&1u)) selected=Variant::Scalar; Key k{id,selected,cpu,sizeof(void*)}; if(!dojit)return reference(p,n);
 std::shared_ptr<Entry> e; {std::lock_guard<std::mutex>l(m_);auto it=map_.find(k);if(it!=map_.end()){e=it->second;e->hits++;lru_.remove(k);lru_.push_front(k);}}
 if(!e){std::unique_lock<std::mutex> l(m_);auto& slot=map_[k];if(!slot)slot=std::make_shared<Entry>();e=slot;l.unlock();std::lock_guard<std::mutex> f(*e->flight);if(!e->fn){size_t g=0;auto fresh=compile(k,selected,&g);if(!fresh){diag_.compile_fail++;return reference(p,n);}l.lock();/* Preserve the flight mutex while publishing the payload. */e->fn=fresh->fn;e->owner=fresh->owner;e->bytes=fresh->bytes;e->hits=fresh->hits;used_+=e->bytes;lru_.push_front(k);evict_locked();l.unlock();{std::lock_guard<std::mutex> al(m_);admissions_[id].compiled(g);}}else diag_.singleflight_waits++;}
 if(!verify(e->fn,p,n)){diag_.guard_fail++;return reference(p,n);}auto out=e->fn(p,n);diag_.execute.add(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count());return out;
}
}
