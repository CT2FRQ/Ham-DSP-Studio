#pragma once
#include <algorithm>
#include <cmath>
#include <array>
// Detector sees input AFTER manual trim and bandwidth filtering, BEFORE AGC/NR/leveler.
struct AutoNrConfig {bool enabled=false;int weak=5,strong=2,method=0;double margin=10,noiseMs=3000,smoothingMs=20;double threshold=-24,hysteresis=4,attackMs=25,releaseMs=350,fadeMs=40,snr=15;};
// Rolling 10th percentile of 50 ms POWER windows. The history runs even in
// manual/OFF, preserving previously observed pauses when AUTO is enabled.
// A causal level-only estimator cannot identify noise under uninterrupted voice.
class AutoNrDetector {
 std::array<double,600> history_{};unsigned cursor_=0,count_=0;
 double bucketPower_=0,bucketMs_=0,validMs_=0,updateMs_=0;
 double power_=0,evidence_=0,gap_=0,release_=0,noise_=-120,threshold_=-24,lower_=-28,signal_=-120;
 bool strong_=false,noiseReady_=false;
public:
 void reset(){history_.fill(0);cursor_=count_=0;bucketPower_=bucketMs_=validMs_=updateMs_=0;power_=evidence_=gap_=release_=0;strong_=noiseReady_=false;noise_=-120;threshold_=-24;lower_=-28;signal_=-120;}
 double levelDb()const{return 10*std::log10(std::max(power_,1e-12));}
 bool strong()const{return strong_;}
 double noiseDb()const{return noise_;}
 double signalDb()const{return signal_;} // method 2: strong part of the last seconds
 double thresholdDb()const{return threshold_;}
 double lowerThresholdDb()const{return lower_;}
 int acquisition()const{return !noiseReady_?0:validMs_<1000?1:2;}
 bool process(const float* x,unsigned frames,int rate,const AutoNrConfig& c){
  double sum=0;for(unsigned i=0;i<frames;i++)sum+=std::max(double(x[2*i])*x[2*i],double(x[2*i+1])*x[2*i+1]);
  const double ms=1000.0*frames/std::max(1,rate),block=sum/std::max(1u,frames),a=std::exp(-ms/std::max(10.0,c.smoothingMs));
  power_=a*power_+(1-a)*block;
  const double db=10*std::log10(std::max(block,1e-12));
  // Digital silence is not evidence of the radio's noise floor.
  if(db> -100){
   if(!noiseReady_){noise_=db;noiseReady_=true;}
   validMs_+=ms;bucketPower_+=block*ms;bucketMs_+=ms;updateMs_+=ms;
   if(bucketMs_>=50){history_[cursor_]=10*std::log10(std::max(bucketPower_/bucketMs_,1e-12));cursor_=(cursor_+1)%600;count_=std::min(600u,count_+1);bucketPower_=bucketMs_=0;}
   if(count_&&updateMs_>=100){
    const unsigned n=std::min(count_,unsigned(std::clamp(c.noiseMs/50.0,10.0,600.0)));
    std::array<double,600> scratch{};for(unsigned i=0;i<n;i++)scratch[i]=history_[(cursor_+599-i)%600];
    unsigned rank=(n-1)/10;std::nth_element(scratch.begin(),scratch.begin()+rank,scratch.begin()+n);double candidate=scratch[rank];
    // Follow new quiet pauses promptly; prevent loud speech from dragging the
    // reference upwards. Small environmental rises track slowly.
    if(candidate<=noise_||(!strong_&&candidate<noise_+std::max(1.0,c.margin*.5))){
     double tau=candidate<noise_?150.0:std::max(1000.0,c.noiseMs*4);
     noise_+=(1-std::exp(-updateMs_/tau))*(candidate-noise_);
    }
    if(c.method==2){
     // 85th percentile of the 50 ms powers: steady through syllables and short pauses,
     // unaffected by isolated static crashes. The short window reacts to a stronger station.
     auto percentile=[&](unsigned size,double p){const unsigned m=std::min(count_,size);for(unsigned i=0;i<m;i++)scratch[i]=history_[(cursor_+599-i)%600];const unsigned r=unsigned((m-1)*p);std::nth_element(scratch.begin(),scratch.begin()+r,scratch.begin()+m);return scratch[r];};
     const double high=percentile(60,.85),low=percentile(60,.10);signal_=std::max(high,percentile(16,.85));
     // Three seconds of steady level is band noise (a new band or antenna), not a voice.
     if(count_>=60&&high-low<2.5)noise_+=(1-std::exp(-updateMs_/1500.0))*(low-noise_);
    }
    updateMs_=0;
   }
  }
  if(c.method==2){
   threshold_=std::clamp((noiseReady_?noise_:-90)+c.snr,-100.0,0.0);lower_=threshold_-std::clamp(c.hysteresis,.5,c.snr*.5);
   if(validMs_<1000)strong_=false;else if(!strong_&&signal_>=threshold_)strong_=true;else if(strong_&&signal_<lower_)strong_=false;
   evidence_=gap_=release_=0;return strong_;
  }
  threshold_=c.method==1?std::clamp((noiseReady_?noise_:-90)+c.margin,-100.0,-3.0):c.threshold;
  // With small adaptive margins, the lower threshold must stay ABOVE noise.
  const double h=c.method==1?std::min(std::max(.5,c.hysteresis),std::max(.5,c.margin*.75)):std::max(.5,c.hysteresis);
  lower_=threshold_-h;
  if(!strong_){
   const bool loud=block>=std::pow(10.0,threshold_/10.0)&&(c.method!=1||validMs_>=500);
   if(loud){gap_=0;evidence_+=ms;}else{gap_+=ms;evidence_=std::max(0.0,evidence_-ms*.25);if(gap_>=30)evidence_=0;}
   if(loud&&levelDb()>=threshold_&&evidence_>=std::max(0.0,c.attackMs)){strong_=true;evidence_=gap_=release_=0;}
  }else{
   if(levelDb()<lower_)release_+=ms;else release_=0;
   if(release_>=std::max(0.0,c.releaseMs)){strong_=false;evidence_=gap_=release_=0;}
  }
  return strong_;
 }
};
class StereoDelay {
 std::array<float,32768> ring_{};unsigned cursor_=0,delay_=0;
public:
 void reset(){ring_.fill(0);cursor_=0;delay_=0;}
 void delay(unsigned d){d=std::min(d,16383u);if(d!=delay_){reset();delay_=d;}}
 void process(float* x,unsigned frames){for(unsigned i=0;i<frames;i++){unsigned r=(cursor_+16384-delay_)%16384;for(int c=0;c<2;c++){float v=x[2*i+c];ring_[2*cursor_+c]=v;x[2*i+c]=delay_?ring_[2*r+c]:v;}cursor_=(cursor_+1)%16384;}}
};
// Fourth order Butterworth low-pass, no resampling and no block lookahead.
class AudioBandwidth {
 struct Section{double b0=1,b1=0,b2=0,a1=0,a2=0,z1[2]{},z2[2]{};};
 std::array<Section,2> s_{};int rate_=0;double cutoff_=-1;
public:
 void reset(){for(auto& s:s_){for(int c=0;c<2;c++)s.z1[c]=s.z2[c]=0;}rate_=0;cutoff_=-1;}
 void configure(int rate,double cutoff){if(rate==rate_&&cutoff==cutoff_)return;rate_=rate;cutoff_=cutoff;const double qs[]={0.541196100146,1.306562964876};for(int j=0;j<2;j++){auto& s=s_[j];s=Section{};if(cutoff<=0)continue;double w=2*3.141592653589793*std::min(cutoff,rate*0.45)/rate,co=std::cos(w),alpha=std::sin(w)/(2*qs[j]),a0=1+alpha;s.b0=(1-co)/(2*a0);s.b1=(1-co)/a0;s.b2=s.b0;s.a1=-2*co/a0;s.a2=(1-alpha)/a0;}}
 void process(float* x,unsigned frames){if(cutoff_<=0)return;for(unsigned i=0;i<frames;i++)for(int c=0;c<2;c++){double v=x[2*i+c];for(auto& s:s_){double y=s.b0*v+s.z1[c];s.z1[c]=s.b1*v-s.a1*y+s.z2[c];s.z2[c]=s.b2*v-s.a2*y;v=y;}x[2*i+c]=float(v);}}
};

// Two preallocated filters; crossfade coefficient changes on the DSP worker.
class LiveBandwidth {
 AudioBandwidth filters_[2];int current_=0;double currentHz_=-1,targetHz_=-1,mix_=1;int rate_=48000;
public:
 void reset(int rate,double hz){rate_=rate;current_=0;currentHz_=targetHz_=hz;mix_=1;filters_[0].reset();filters_[1].reset();filters_[0].configure(rate,hz);filters_[1].configure(rate,hz);}
 void process(float* data,unsigned frames,double requested){
  if(mix_>=1&&requested!=currentHz_){targetHz_=requested;filters_[1-current_].configure(rate_,requested);mix_=0;}
  if(mix_>=1){filters_[current_].process(data,frames);return;}
  std::array<float,512> other{};std::copy_n(data,frames*2,other.data());filters_[current_].process(data,frames);filters_[1-current_].process(other.data(),frames);
  double step=1.0/(0.020*rate_);for(unsigned i=0;i<frames;i++){mix_=std::min(1.0,mix_+step);for(int c=0;c<2;c++)data[2*i+c]=float((1-mix_)*data[2*i+c]+mix_*other[2*i+c]);}
  if(mix_>=1){current_=1-current_;currentHz_=targetHz_;}
 }
 double effectiveHz()const{return mix_<0.5?currentHz_:targetHz_;}
};
