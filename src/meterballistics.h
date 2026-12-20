#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
// Display ballistics only. Input is the sampled callback peak, NOT RMS audio.
// The DSP detector and cumulative clipping counters are never smoothed here.
class MeterBallistics {
 double power_=0,bar_=0,elapsed_=250,clipMs_=0;uint64_t clips_=0;bool started_=false;
public:
 double numberDb=-120,barDb=-120;bool clipped=false;
 void update(double peak,uint64_t clips,double ms,bool running){
  ms=std::clamp(ms,1.0,1000.0);
  if(!running){power_=bar_=0;numberDb=barDb=-120;elapsed_=250;clipMs_=0;clips_=clips;started_=false;clipped=false;return;}
  peak=std::max(0.0,peak);
  if(!started_){power_=peak*peak;started_=true;}else{double a=std::exp(-ms/300.0);power_=a*power_+(1-a)*peak*peak;}
  bar_=std::max(peak,bar_*std::exp(-ms/250.0));barDb=20*std::log10(std::max(bar_,1e-6));
  elapsed_+=ms;if(elapsed_>=250){numberDb=std::round(10*std::log10(std::max(power_,1e-12)));elapsed_=std::fmod(elapsed_,250.0);}
  clipMs_=std::max(0.0,clipMs_-ms);if(clips>clips_||peak>=1.0)clipMs_=1000;clips_=clips;clipped=clipMs_>0;
 }
};
