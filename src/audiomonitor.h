#pragma once
#include <array>
#include <atomic>
#include <vector>
#include <algorithm>
#include <cstdint>
// Single writer per tap, GUI reader. Interleaved stereo is never treated as mono samples.
class AudioMonitorRing {
 static constexpr unsigned Capacity=32768;
 std::array<std::atomic<float>,Capacity*2> samples_{};
 uint64_t cursor_=0;std::atomic<uint64_t> published_{0};
public:
 void reset()noexcept{cursor_=0;published_=0;}
 void push(float l,float r)noexcept{auto i=unsigned(cursor_%Capacity)*2;samples_[i].store(l,std::memory_order_relaxed);samples_[i+1].store(r,std::memory_order_relaxed);++cursor_;}
 void commit()noexcept{published_.store(cursor_,std::memory_order_release);}
 std::vector<float> snapshot(unsigned count,int channel=0)const{
  count=std::min(count,Capacity/2);std::vector<float> out(count,0);
  for(int attempt=0;attempt<3;attempt++){uint64_t end=published_.load(std::memory_order_acquire),n=std::min<uint64_t>(count,end);
   for(uint64_t i=0;i<n;i++){auto at=unsigned((end-n+i)%Capacity)*2;float l=samples_[at].load(std::memory_order_relaxed),r=samples_[at+1].load(std::memory_order_relaxed);out[count-n+i]=channel==1?l:channel==2?r:0.5f*(l+r);}
   if(published_.load(std::memory_order_acquire)-end<Capacity-count-4096)return out;
  }return std::vector<float>(count,0); // discard a stale snapshot rather than show a splice
 }
};
