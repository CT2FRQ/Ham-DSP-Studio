#pragma once
#include <algorithm>
#include <cmath>
// Stereo-linked, causal expander after Leveler. Detector sees BEFORE Leveler,
// so automatic boost cannot keep the gate open. No lookahead or audio delay.
struct OutputGateConfig {bool enabled=false;double threshold=-50,hysteresis=4,holdMs=180,attackMs=5,releaseMs=180,depthDb=18;};
class OutputGate {
 double power_=0,gain_=1,hold_=0;bool open_=true;
public:
 void reset(){power_=hold_=0;gain_=1;open_=true;}
 double gainDb()const{return 20*std::log10(std::max(gain_,1e-12));}
 bool open()const{return open_;}
 void process(float* data,const float* detector,unsigned frames,int rate,const OutputGateConfig& c){
  const double smooth=std::exp(-1.0/(0.010*std::max(1,rate))),dt=1000.0/std::max(1,rate);
  const double upper=std::pow(10.0,c.threshold/10),lower=std::pow(10.0,(c.threshold-std::max(.5,c.hysteresis))/10);
  const double floor=std::pow(10.0,-std::clamp(c.depthDb,0.0,60.0)/20);
  for(unsigned i=0;i<frames;i++){
   const double p=std::max(double(detector[2*i])*detector[2*i],double(detector[2*i+1])*detector[2*i+1]);
   power_=smooth*power_+(1-smooth)*p;
   if(power_>=upper){open_=true;hold_=std::max(0.0,c.holdMs);}
   else if(power_<lower){hold_=std::max(0.0,hold_-dt);if(hold_<=0)open_=false;}
   const double target=(!c.enabled||open_)?1:floor;
   const double tau=target>gain_?std::max(1.0,c.attackMs):std::max(1.0,c.releaseMs);
   gain_+=(1-std::exp(-dt/tau))*(target-gain_);
   data[2*i]*=float(gain_);data[2*i+1]*=float(gain_);
  }
 }
};
