#pragma once
// Two SPSC taps. Callbacks only copy preallocated frames; one writer owns disk I/O.
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include <memory>
#include <functional>
#include "recordingcodec.h"
struct RecordingOptions {int format=0,bitrate=96;bool paired=false,syncSeparate=false;double maxSeconds=0,minFreePercent=0;uint64_t minFreeBytes=0;std::filesystem::path encoderDirectory;std::function<std::filesystem::space_info(const std::filesystem::path&)> spaceProbe;};
class AudioRecorder final {
 struct Frame {float l=0,r=0;};
 static constexpr uint64_t Capacity=262144;
 struct Ring {std::vector<Frame> data=std::vector<Frame>(Capacity);std::atomic<uint64_t> read{0},written{0};};
 std::array<std::unique_ptr<RecordingCodec>,2> codecs_;RecordingOptions options_;std::atomic<bool> paired_{false},syncSeparate_{false};std::filesystem::path directory_;
 std::array<Ring,2> rings_;std::array<std::ofstream,2> files_;
 std::array<std::string,2> paths_;std::array<std::atomic<uint64_t>,2> counts_{};
 std::atomic<uint64_t> accept_{0},drops_{0};std::atomic<unsigned> inflight_{0};
 std::atomic<bool> active_{false},paused_{false},finish_{false};std::atomic<int> fault_{0};
 std::array<std::chrono::steady_clock::time_point,2> headerAt_{};
 std::thread writer_;uint64_t epoch_=0;int mask_=0,rate_=48000,bits_=16,channels_=2;
 static void u16(std::ostream& s,unsigned x){char b[]={char(x),char(x>>8)};s.write(b,2);}
 static void u32(std::ostream& s,uint32_t x){u16(s,x);u16(s,x>>16);}
 void header(int tap){auto& s=files_[tap];uint32_t bytes=uint32_t(counts_[tap].load()*channels_*(bits_/8));s.seekp(0);s.write("RIFF",4);u32(s,bytes+36+(bytes&1));s.write("WAVEfmt ",8);u32(s,16);u16(s,1);u16(s,channels_);u32(s,rate_);u32(s,rate_*channels_*(bits_/8));u16(s,channels_*(bits_/8));u16(s,bits_);s.write("data",4);u32(s,bytes);}
 void disable(){accept_.store((++epoch_)<<8,std::memory_order_seq_cst);while(inflight_.load(std::memory_order_seq_cst))std::this_thread::yield();}
 void work(){
  std::array<char,1024*2*3> encoded{};std::array<float,2048> raw{};auto spaceAt=std::chrono::steady_clock::now();
  while(true){bool had=false;auto now=std::chrono::steady_clock::now();if(now-spaceAt>=std::chrono::seconds(2)){spaceAt=now;if(!enoughSpace()){fault_=5;accept_=0;}}
   for(int tap=0;tap<2;tap++){if(!(mask_&(1<<tap)))continue;auto& q=rings_[tap];uint64_t at=q.read.load(std::memory_order_relaxed),end=q.written.load(std::memory_order_acquire);unsigned n=unsigned(std::min<uint64_t>(1024,end-at));if(!n)continue;had=true;if(fault_.load()==5){q.read=end;continue;}if(options_.maxSeconds>0){uint64_t limit=uint64_t(options_.maxSeconds*rate_),count=counts_[tap].load();n=unsigned(std::min<uint64_t>(n,limit>count?limit-count:0));if(!n){fault_=4;accept_=0;q.read=end;continue;}}
    if(options_.format==0&&(counts_[tap].load()+n)*channels_*(bits_/8)>0xfffffff0ULL-36){fault_=3;accept_=0;q.read=end;continue;}
    size_t bytes=0;for(unsigned i=0;i<n;i++){auto f=q.data[(at+i)%Capacity];raw[2*i]=f.l;raw[2*i+1]=f.r;for(int c=0;c<channels_;c++){double sample=channels_==1?.5*(double(f.l)+f.r):(c==0?f.l:f.r);if(!std::isfinite(sample))sample=0;const int scale=bits_==16?32768:8388608;int v=int(std::round(std::clamp(sample,-1.0,1.0-1.0/scale)*scale));for(int b=0;b<bits_/8;b++)encoded[bytes++]=char(uint32_t(v)>>(8*b));}}
    if(codecs_[tap]){if(!codecs_[tap]->write(raw.data(),n)){fault_=6;accept_=0;}}else files_[tap].write(encoded.data(),std::streamsize(bytes));if(!files_[tap]){fault_=1;accept_=0;}else counts_[tap].fetch_add(n,std::memory_order_relaxed);
    // V26: keep the WAV playable even if Windows crashes before Stop.
    if(options_.format==0&&!fault_.load()&&now-headerAt_[tap]>=std::chrono::seconds(2)){headerAt_[tap]=now;header(tap);files_[tap].seekp(0,std::ios::end);files_[tap].flush();if(!files_[tap]){fault_=1;accept_=0;}}
    q.read.store(at+n,std::memory_order_release);if(!fault_.load()&&options_.maxSeconds>0&&counts_[tap].load()>=uint64_t(options_.maxSeconds*rate_)){fault_=4;accept_=0;}
   }
   // A producer can publish between the empty read above and stop().
   // Recheck after acquiring finish, which follows the producer drain barrier.
   if(finish_.load(std::memory_order_acquire)&&!had){bool pending=false;for(int tap=0;tap<2;tap++)if(mask_&(1<<tap))pending|=rings_[tap].read.load(std::memory_order_relaxed)!=rings_[tap].written.load(std::memory_order_acquire);if(!pending)break;}
   if(!had)std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
 }
 bool enoughSpace()const noexcept{if(!options_.minFreeBytes&&options_.minFreePercent<=0)return true;try{auto s=options_.spaceProbe?options_.spaceProbe(directory_):std::filesystem::space(directory_);return s.available>=options_.minFreeBytes&&double(s.available)>=double(s.capacity)*options_.minFreePercent/100.;}catch(...){return false;}}
 bool enter(int tap)noexcept{auto state=accept_.load(std::memory_order_seq_cst);if(!(state&(1u<<tap)))return false;inflight_.fetch_add(1,std::memory_order_seq_cst);if(accept_.load(std::memory_order_seq_cst)!=state){inflight_.fetch_sub(1,std::memory_order_seq_cst);return false;}return true;}
public:
 ~AudioRecorder(){stop();}
 bool start(const std::filesystem::path& directory,const std::string& stamp,int mask,int rate,int bits,int channels,const RecordingOptions& options={}){
  if(active_||!(mask&3)||mask>3||rate<8000||rate>192000||(bits!=16&&bits!=24)||(channels!=1&&channels!=2))return false;
  disable();fault_=0;drops_=0;options_=options;directory_=directory;paired_=options.paired;syncSeparate_=options.syncSeparate&&mask==3&&!options.paired;mask_=options.paired?1:mask;rate_=rate;bits_=bits;channels_=options.paired?2:channels;if(options.format<0||options.format>2){fault_=5;return false;}finish_=false;paused_=false;
  try{std::filesystem::create_directories(directory);if(!enoughSpace()){fault_=5;throw std::runtime_error("Disk reserve");}for(int tap=0;tap<2;tap++){counts_[tap]=0;rings_[tap].read=0;rings_[tap].written=0;paths_[tap].clear();if(!(mask_&(1<<tap)))continue;std::string ext=options.format==1?".flac":options.format==2?".mp3":".wav";auto p=directory/((options.paired?"IN-OUT_":tap==0?"IN_":"OUT_")+stamp+ext);if(std::filesystem::exists(p))throw std::runtime_error("Recording exists");paths_[tap]=p.u8string();files_[tap].open(p,std::ios::binary|std::ios::out);if(!files_[tap])throw std::runtime_error("Cannot write recording");if(options.format==0)header(tap);else{codecs_[tap]=std::make_unique<RecordingCodec>();if(!codecs_[tap]->open(files_[tap],options.format,rate,bits,channels_,options.bitrate,options.encoderDirectory)){fault_=6;throw std::runtime_error("Encoder unavailable");}}}writer_=std::thread([this]{work();});active_=true;accept_.store(((++epoch_)<<8)|unsigned(mask),std::memory_order_seq_cst);return true;
  }catch(...){if(!fault_)fault_=1;for(auto& c:codecs_)c.reset();for(auto& f:files_){if(f.is_open())f.close();f.clear();}return false;}
 }
 bool beginTap(int tap)noexcept{return !paired_.load()&&!syncSeparate_.load()&&enter(tap);}
 bool beginPair()noexcept{return (paired_.load()||syncSeparate_.load())&&enter(0);}
 bool paired()const noexcept{return paired_;}

 void push(int tap,float l,float r)noexcept{auto& q=rings_[tap];auto w=q.written.load(std::memory_order_relaxed);if(w-q.read.load(std::memory_order_acquire)>=Capacity){drops_.fetch_add(1,std::memory_order_relaxed);fault_=2;accept_=0;return;}q.data[w%Capacity]={l,r};q.written.store(w+1,std::memory_order_release);}
 void endTap()noexcept{inflight_.fetch_sub(1,std::memory_order_seq_cst);}
 void pause(bool on){if(!active_)return;disable();paused_=on;if(!on&&!fault_)accept_.store(((++epoch_)<<8)|unsigned(mask_),std::memory_order_seq_cst);}
 void stop(){disable();finish_=true;if(writer_.joinable())writer_.join();for(int tap=0;tap<2;tap++)if(files_[tap].is_open()){if(codecs_[tap]){if(!codecs_[tap]->finish()&&!fault_)fault_=6;codecs_[tap].reset();}else{if((counts_[tap].load()*channels_*(bits_/8))&1)files_[tap].put('\0');header(tap);}files_[tap].flush();if(!files_[tap])fault_=1;files_[tap].close();files_[tap].clear();}active_=false;paused_=false;}
 bool active()const noexcept{return active_;}bool paused()const noexcept{return paused_;}
 int sampleRate()const noexcept{return rate_;}
 int fault()const noexcept{return fault_;}uint64_t dropped()const noexcept{return drops_;}
 uint64_t frames(int tap)const noexcept{return counts_[tap];}const std::string& path(int tap)const{return paths_[tap];}
};
