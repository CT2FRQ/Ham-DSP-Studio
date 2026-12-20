#pragma once
#include <string>
#include <cstdint>
// V08 uses the versioned AF adapter compiled together with original WDSP 2.11.
// Two independent mono DSP states; stereo is never collapsed into receiver IQ.
class WdspBridge final {
public:
 enum class Mode:int {Bypass=0,NR1=1,NR2=2,NR3=3,NR4=4,NR5=5,NR6=6};
 ~WdspBridge(){close();}
 WdspBridge()=default;
 WdspBridge(const WdspBridge&)=delete;
 WdspBridge& operator=(const WdspBridge&)=delete;
 bool open(const std::string&,int,unsigned=256);
 void close() noexcept;
 bool loaded() const noexcept{return handle_ && state_;}
 bool setMode(Mode,int=0) noexcept;
 bool process(float*,unsigned) noexcept;
 // V27.6: also runs in Bypass, where only the automatic notch (parameter 46) acts.
 bool processNotch(float* data,unsigned frames) noexcept {return loaded()&&process_(state_,data,frames);}
 bool setAnrValues(int,int,double,double) noexcept;
 bool setEmnrAe(bool) noexcept;
 bool setEmnrMethods(int,int) noexcept;
 bool setFloor(double) noexcept;
 bool setAdvanced(int,double) noexcept;
 bool setParameter(int id,double value) noexcept {return loaded()&&param_(state_,id,value);}
 double parameter(int id) const noexcept {return loaded()&&getParam_?getParam_(state_,id):0;}
 unsigned latencyFrames() const noexcept {return loaded()?latency_(state_):0;}
 const std::string& lastError() const noexcept{return error_;}
 Mode activeMode() const noexcept{return mode_;}
 uint64_t faults() const noexcept{return faults_;}
 bool parallelReady()const noexcept{return loaded()&&parallelStatus_&&parallelStatus_(state_)!=0;}
private:
 void* handle_=nullptr;void* state_=nullptr;
 using Create=void*(*)(int,unsigned);using Destroy=void(*)(void*);
 using SetMode=int(*)(void*,int,int);using Process=int(*)(void*,float*,unsigned);
 using Param=int(*)(void*,int,double);using Latency=unsigned(*)(void*);
 Create create_=nullptr;Destroy destroy_=nullptr;SetMode modeFn_=nullptr;
 Process process_=nullptr;Param param_=nullptr;Latency latency_=nullptr;
 using GetParam=double(*)(void*,int);GetParam getParam_=nullptr;
 using ParallelStatus=int(*)(void*);ParallelStatus parallelStatus_=nullptr;
 Mode mode_=Mode::Bypass;uint64_t faults_=0;std::string error_;
};
