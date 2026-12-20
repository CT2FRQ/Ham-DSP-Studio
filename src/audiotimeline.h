#pragma once
#include <cstdint>
#include <vector>
// Audio-thread-owned processing timeline. Unlike subtracting capture IDs,
// this preserves the declared delay across intentionally discarded input.
class AudioTimeline {
 static constexpr unsigned Capacity=65536;
 std::vector<uint64_t> ids_=std::vector<uint64_t>(Capacity,UINT64_MAX);
 uint64_t written_=0;
public:
 void reset(){written_=0;}
 uint64_t push(uint64_t source,unsigned delay)noexcept{
  ids_[written_%Capacity]=source;const auto position=written_++;
  if(delay>=Capacity||position<delay)return UINT64_MAX;
  return ids_[(position-delay)%Capacity];
 }
};
