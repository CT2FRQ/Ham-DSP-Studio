#pragma once
// V27.6: manual notches. Up to 8 narrow IIR notches (RBJ biquad), stereo, no added delay.
// Frequencies and widths are written by the interface and read by the audio worker through
// a revision counter; the filter state survives coefficient changes, so moving a notch is silent.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
// Visual Studio does not define M_PI unless asked; use our own constant.
static constexpr double kNotchPi=3.14159265358979323846;
class NotchBank final {
public:
 static constexpr int kMax=8;
 void set(int index,double hz,double widthHz) noexcept {if(index<0||index>=kMax)return;hz_[index]=hz;width_[index]=widthHz;revision_.fetch_add(1,std::memory_order_release);}
 void setCount(int n) noexcept {count_=std::clamp(n,0,kMax);revision_.fetch_add(1,std::memory_order_release);}
 void reset(double rate) noexcept {rate_=rate;z_={};seen_=-1;}
 void process(float* stereo,unsigned frames) noexcept {
  const int rev=revision_.load(std::memory_order_acquire);
  if(rev!=seen_){seen_=rev;active_=0;for(int i=0;i<count_.load();i++){const double f=hz_[i].load(),w=width_[i].load();if(f<=20||f>=rate_*0.45||w<=0)continue;
    const double w0=2*kNotchPi*f/rate_,q=std::clamp(f/w,0.5,200.0),alpha=std::sin(w0)/(2*q),c=std::cos(w0),a0=1+alpha;
    auto& k=k_[active_++];k={1/a0,-2*c/a0,1/a0,-2*c/a0,(1-alpha)/a0};}}
  for(int n=0;n<active_;n++){const auto& k=k_[n];
   for(int ch=0;ch<2;ch++){double z1=z_[n][ch][0],z2=z_[n][ch][1];
    for(unsigned i=0;i<frames;i++){const double x=stereo[2*i+ch],y=k[0]*x+z1;z1=k[1]*x-k[3]*y+z2;z2=k[2]*x-k[4]*y;stereo[2*i+ch]=float(y);}
    z_[n][ch][0]=std::isfinite(z1)?z1:0;z_[n][ch][1]=std::isfinite(z2)?z2:0;}}
 }
 int active() const noexcept {return active_;}
private:
 std::array<std::atomic<double>,kMax> hz_{},width_{};std::atomic<int> count_{0},revision_{0};
 int seen_=-1,active_=0;double rate_=48000;
 std::array<std::array<double,5>,kMax> k_{};std::array<std::array<std::array<double,2>,2>,kMax> z_{};
};
