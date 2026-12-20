#pragma once
// V26: keeps two devices with independent clocks in step. The output callback
// measures how full the queues are; the DSP worker resamples by a few parts per
// million so the queue neither empties (clicks) nor grows (delay, then a jump).
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

class ClockTracker {
 // Critically damped PI loop. Fast for the first minute, then slow, so pitch stays steady
 // enough for digital modes as well as for the ear.
 static constexpr double Fast=0.1,Slow=0.03,FastSeconds=60,Limit=0.002,Settle=1.0,Learn=3.0;
 double rate_=48000,mean_=0,target_=0,integral_=0,time_=0,sum_=0;uint64_t count_=0;bool primed_=false;
 std::atomic<double> correction_{0};std::atomic<bool> locked_{false};
public:
 void reset(double rate)noexcept{rate_=rate;integral_=0;correction_=0;relearn();}
 // New queue level after a restart: keep the clock estimate, learn the new level.
 void relearn()noexcept{time_=0;sum_=0;count_=0;primed_=false;locked_=false;correction_=integral_;}
 void observe(double queued,unsigned frames)noexcept{
  const double dt=frames/rate_;time_+=dt;
  if(!primed_){mean_=queued;primed_=true;}else mean_+=(1-std::exp(-dt))*(queued-mean_);
  if(time_<Settle)return;
  if(time_<Settle+Learn){sum_+=queued;++count_;return;}
  if(!locked_.load(std::memory_order_relaxed)){target_=count_?sum_/double(count_):mean_;mean_=target_;locked_=true;}
  const double error=mean_-target_,wn=time_<FastSeconds?Fast:Slow;
  integral_=std::clamp(integral_+wn*wn/rate_*error*dt,-Limit,Limit);
  correction_=std::clamp(integral_+2*wn/rate_*error,-Limit,Limit);
 }
 // Positive: the queue is filling, so consume slightly more input per output frame.
 double correction()const noexcept{return correction_.load(std::memory_order_relaxed);}
 double ppm()const noexcept{return correction()*1e6;}
 bool locked()const noexcept{return locked_.load(std::memory_order_relaxed);}
};

// Windowed-sinc fractional resampler for ratios within 0.2% of one.
// At exactly 1.0 it is a bit-exact 16-frame delay.
class ClockResampler {
public:
 static constexpr int Taps=32,Phases=512,Delay=Taps/2;
 ClockResampler(){
  auto i0=[](double x){double s=1,t=1;for(int k=1;k<40;k++){t*=(x/2/k)*(x/2/k);s+=t;}return s;};
  table_.resize(size_t(Phases+1)*Taps);
  for(int p=0;p<=Phases;p++){double sum=0;const double frac=double(p)/Phases;
   for(int t=0;t<Taps;t++){const double x=t-(Taps/2-1)-frac,u=x/(Taps/2),w=std::abs(u)>=1?0:i0(8*std::sqrt(1-u*u))/i0(8);const double h=(std::abs(x)<1e-12?1:std::sin(3.14159265358979323846*x)/(3.14159265358979323846*x))*w;table_[size_t(p)*Taps+t]=float(h);sum+=h;}
   for(int t=0;t<Taps;t++)table_[size_t(p)*Taps+t]=float(table_[size_t(p)*Taps+t]/sum);}
  reset();
 }
 void reset()noexcept{for(auto& f:history_)f={};position_=0;}
 struct Frame {float l=0,r=0;uint64_t source=UINT64_MAX;};
 // Calls sink(l,r,source) for each output frame. frames must be <= 256.
 template<class Sink> void process(const float* data,const uint64_t* ids,unsigned frames,double correction,Sink sink)noexcept{
  for(unsigned i=0;i<frames;i++)history_[Taps+i]={data[2*i],data[2*i+1],ids[i]};
  const double step=1.0+correction;
  while(position_<double(frames)){
   const int base=int(position_);const double scaled=(position_-base)*Phases;const int phase=int(scaled);const float mix=float(scaled-phase);
   const float* a=&table_[size_t(phase)*Taps];const float* b=a+Taps;const Frame* in=&history_[size_t(base)+1];float l=0,r=0;
   for(int t=0;t<Taps;t++){const float h=a[t]+mix*(b[t]-a[t]);l+=h*in[t].l;r+=h*in[t].r;}
   sink(l,r,in[Taps/2-1+(scaled>=Phases/2?1:0)].source);position_+=step;
  }
  position_-=frames;for(int i=0;i<Taps;i++)history_[size_t(i)]=history_[size_t(i)+frames];
 }
private:
 std::vector<float> table_;std::array<Frame,Taps+256> history_{};double position_=0;
};
