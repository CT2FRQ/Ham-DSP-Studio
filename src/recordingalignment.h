#pragma once
#include <atomic>
#include <memory>
#include <cstdint>
#include <limits>
// Raw input indexed by sample identity. The output queue carries the corresponding
// identity after subtracting declared DSP latency, so queue waiting adds no offset.
class RecordingAlignment {
 static constexpr uint64_t Capacity=131072,Invalid=std::numeric_limits<uint64_t>::max();
 struct Cell{std::atomic<uint64_t> tag{Invalid};std::atomic<float> l{0},r{0};};
 std::unique_ptr<Cell[]> data_{new Cell[Capacity]};
public:
 void reset(){for(uint64_t i=0;i<Capacity;i++)data_[i].tag.store(Invalid);}
 void push(uint64_t id,float l,float r)noexcept{auto& c=data_[id%Capacity];c.tag.store(Invalid,std::memory_order_release);c.l.store(l,std::memory_order_relaxed);c.r.store(r,std::memory_order_relaxed);c.tag.store(id,std::memory_order_release);}
 bool readStereo(uint64_t id,float& left,float& right)const noexcept{if(id==Invalid)return false;auto& c=data_[id%Capacity];if(c.tag.load(std::memory_order_acquire)!=id)return false;float l=c.l.load(std::memory_order_relaxed),r=c.r.load(std::memory_order_relaxed);if(c.tag.load(std::memory_order_acquire)!=id)return false;left=l;right=r;return true;}
 bool read(uint64_t id,float& mono)const noexcept{float l=0,r=0;if(!readStereo(id,l,r))return false;mono=.5f*(l+r);return true;}
};
