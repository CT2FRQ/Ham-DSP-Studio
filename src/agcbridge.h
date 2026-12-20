#pragma once
#include <string>
#include "dynlib.h"
#include "inputcontrol.h"
struct AgcConfig {bool enabled=false;int position=1;double target=-18,maxBoost=0,threshold=-55,attack=1,release=250;int strategy=0;double top=0,slope=0,hang=0,hangThreshold=25,fixed=0;};
// Original WDSP WCPAGC; L/R mapped to its two components in peak mode, shared gain.
class AgcBridge {
 DynamicLibrary lib_;void* state_=nullptr;
 using Create=void*(*)(int,unsigned);using Destroy=void(*)(void*);using Configure=int(*)(void*,double,double,double,double,double);using Preset=int(*)(void*,int);using Process=int(*)(void*,float*,unsigned);using Get=double(*)(void*,int);
 using Advanced=int(*)(void*,double,double,double,double);Advanced advanced_=nullptr;Preset preset_=nullptr;Create create_=nullptr;Destroy destroy_=nullptr;Configure configure_=nullptr;Process process_=nullptr;Get get_=nullptr;
 AgcConfig config_;
public:
 ~AgcBridge(){close();}
 bool open(const std::string& path,int rate){close();if(!lib_.load(path))return false;
 advanced_=reinterpret_cast<Advanced>(lib_.resolve("nr_agc_advanced"));preset_=reinterpret_cast<Preset>(lib_.resolve("nr_agc_preset"));create_=reinterpret_cast<Create>(lib_.resolve("nr_agc_create"));destroy_=reinterpret_cast<Destroy>(lib_.resolve("nr_agc_destroy"));configure_=reinterpret_cast<Configure>(lib_.resolve("nr_agc_configure"));process_=reinterpret_cast<Process>(lib_.resolve("nr_agc_process"));get_=reinterpret_cast<Get>(lib_.resolve("nr_agc_get"));
 if(!advanced_||!preset_||!create_||!destroy_||!configure_||!process_||!get_){close();return false;}state_=create_(rate,256);return state_!=nullptr;}
 void close(){if(state_&&destroy_)destroy_(state_);state_=nullptr;lib_.unload();}
 bool configure(const AgcConfig& c){if(!state_)return false;config_=c;if(preset_&&!preset_(state_,c.strategy))return false;double hang=c.strategy==2?1000:c.strategy==4?2000:(c.strategy==0||c.strategy==7)?c.hang:0;if(!advanced_(state_,c.slope,hang,c.hangThreshold,c.fixed))return false;return configure_(state_,c.target,c.maxBoost,c.threshold,c.attack,c.release)!=0;}
 bool process(float* data,unsigned frames){return state_&&process_(state_,data,frames)!=0;}
 unsigned latency()const{return state_?unsigned(get_(state_,0)):0;}
 double gainDb()const{return state_?get_(state_,1):0;}
};

// Keep the original AGC and a matching dry delay warm; enable/disable is a ramp.
// Two stages (before and after NR) allow live ordering without reallocating a DSP.
class LiveAgcStage {
 AgcBridge agc_;StereoDelay dry_;bool ready_=false;double mix_=0;unsigned delay_=0;
public:
 bool prepare(const std::string& path,int rate,const AgcConfig& c){close();ready_=agc_.open(path,rate)&&agc_.configure(c);delay_=ready_?agc_.latency():0;dry_.delay(delay_);return ready_;}
 void close(){agc_.close();dry_.reset();ready_=false;mix_=0;delay_=0;}
 bool ready()const{return ready_;}unsigned latency()const{return delay_;}
 double gainDb()const{return ready_?20*std::log10(std::max(1e-9,(1-mix_)+mix_*std::pow(10.0,agc_.gainDb()/20))):0;}
 bool process(float* data,unsigned frames,int rate,const AgcConfig& c,bool enabled){
  if(!ready_)return !enabled;std::array<float,512> wet{};std::copy_n(data,2*frames,wet.data());
  if(!agc_.configure(c)||!agc_.process(wet.data(),frames))return false;
  delay_=agc_.latency();dry_.delay(delay_);dry_.process(data,frames);
  const double step=1.0/(0.020*rate);for(unsigned i=0;i<frames;i++){mix_=std::clamp(mix_+(enabled?step:-step),0.0,1.0);for(int ch=0;ch<2;ch++)data[2*i+ch]=float((1-mix_)*data[2*i+ch]+mix_*wet[2*i+ch]);}
  return true;
 }
};
