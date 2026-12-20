#pragma once
// V27.8: predictive noise blanker for repetitive impulses (electric fences, power lines,
// switching supplies). It works on the audio, so it needs no lookahead and adds no delay:
//  1. it finds clicks: 1 ms blocks whose high-frequency energy jumps well above the recent median;
//  2. it looks for a rhythm: the newest click and the earlier ones must fit one period;
//  3. it predicts the next click of each rhythm found and blanks a short window around it,
//     filling the hole with a linear-prediction continuation of the sound just before it and
//     cross-fading back, so speech does not drop out;
//  4. each rhythm found or lost is reported, so the operator can see what is being cut.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
class ImpulseBlanker final {
public:
 static constexpr int kBlock=48,kHistory=64,kSources=3,kSpikes=64,kFillMax=480,kPast=480,kOrder=16;
 struct Source {double period=0,next=0,width=0;int hits=0,misses=0;bool active=false,awaiting=false;};
 void setEnabled(bool on) noexcept {enabled_=on;}
 void setThresholdDb(double db) noexcept {threshold_=std::pow(10.0,std::clamp(db,4.0,30.0)/10.0);}
 void setWidthMs(double ms) noexcept {fixedWidthMs_=std::clamp(ms,0.0,10.0);}
 // Reported to the interface: rate in Hz of each active rhythm (0 = none) and a change counter.
 double sourceHz(int i) const noexcept {return i>=0&&i<kSources?reportHz_[i].load():0;}
 double sourceWidthMs(int i) const noexcept {return i>=0&&i<kSources?reportWidth_[i].load():0;}
 int changes() const noexcept {return changes_.load();}
 std::uint64_t blanked() const noexcept {return blanked_.load();}
 void reset(double rate) noexcept {
  rate_=rate;now_=0;prevMono2_=0;blockPos_=0;blockEnergy_=0;blockPeak_=0;blockPeakAt_=0;histPos_=0;histCount_=0;spikeCount_=0;
  for(auto& s:src_)s=Source{};for(auto& r:reportHz_)r=0;for(auto& r:reportWidth_)r=0;
  for(auto& c:ch_)c=Channel{};prevMono_=0;inWindow_=false;
 }
 void process(float* stereo,unsigned frames) noexcept {
  if(!enabled_.load()){if(any_){for(auto& s:src_)s=Source{};publish();any_=false;}now_+=frames;return;}
  for(unsigned i=0;i<frames;i++,now_++){
   const double mono=0.5*(double(stereo[2*i])+double(stereo[2*i+1]));
   const double d=mono-2*prevMono_+prevMono2_;prevMono2_=prevMono_;prevMono_=mono;
   blockEnergy_+=d*d;if(std::abs(d)>blockPeak_){blockPeak_=std::abs(d);blockPeakAt_=now_;}
   if(++blockPos_==kBlock){endBlock();blockPos_=0;blockEnergy_=0;blockPeak_=0;}
   // Blank where a predicted click falls.
   for(int c=0;c<2;c++){Channel& h=ch_[c];
    const double x=stereo[2*i+c];
    if(!h.filling&&windowStart_<=now_&&now_<windowEnd_){startFill(h,int(windowEnd_-now_));}
    double y=x;
    if(h.filling){const double fill=h.fill[h.fillPos];const int left=h.fillLen-h.fillPos;
     // 0.25 ms fade in, 1 ms fade back out to the real signal.
     const double in=std::min(1.0,(h.fillPos+1)/12.0),out=left<48?left/48.0:1.0;const double g=in*out;
     y=g*fill+(1-g)*x;if(++h.fillPos>=h.fillLen)h.filling=false;if(c==0)blanked_++;}
    h.past[h.pastPos]=y;h.pastPos=(h.pastPos+1)%kPast;stereo[2*i+c]=float(y);}
  }
 }
private:
 struct Channel{std::array<double,kPast> past{};int pastPos=0;std::array<double,kFillMax> fill{};int fillLen=0,fillPos=0;bool filling=false;};
 void startFill(Channel& h,int len) noexcept {
  len=std::clamp(len+48,48,kFillMax); // plus the 1 ms fade back
  // Linear prediction (autocorrelation + Levinson) on the last 10 ms, then extrapolate.
  std::array<double,kPast> x{};for(int k=0;k<kPast;k++)x[k]=h.past[(h.pastPos+k)%kPast];
  std::array<double,kOrder+1> r{},a{},tmp{};
  for(int l=0;l<=kOrder;l++){double s=0;for(int k=l;k<kPast;k++)s+=x[k]*x[k-l];r[l]=s;}
  r[0]*=1.0001;double err=r[0];a[0]=1;
  if(err>1e-12)for(int m=1;m<=kOrder;m++){double acc=r[m];for(int j=1;j<m;j++)acc+=a[j]*r[m-j];const double k=-acc/err;tmp=a;for(int j=1;j<m;j++)a[j]=tmp[j]+k*tmp[m-j];a[m]=k;err*=(1-k*k);if(err<=1e-12)break;}
  double peak=0;for(double v:x)peak=std::max(peak,std::abs(v));
  std::array<double,kOrder> hist{};for(int j=0;j<kOrder;j++)hist[j]=x[kPast-1-j];
  for(int n=0;n<len;n++){double p=0;for(int j=1;j<=kOrder;j++)p-=a[j]*hist[j-1];
   // The prediction fades towards silence, so a long gap never grows.
   p*=std::pow(0.995,n);p=std::clamp(p,-peak,peak);for(int j=kOrder-1;j>0;j--)hist[j]=hist[j-1];hist[0]=p;h.fill[n]=p;}
  h.fillLen=len;h.fillPos=0;h.filling=true;
 }
 void endBlock() noexcept {
  const double e=blockEnergy_;
  // Median of the recent blocks is the "normal" level; a click is far above it.
  std::array<double,kHistory> sorted=hist_;const int n=std::max(1,histCount_);
  std::nth_element(sorted.begin(),sorted.begin()+n/2,sorted.begin()+n);const double median=sorted[n/2];
  double recent=0;for(int k=1;k<=16;k++)recent+=hist_[(histPos_-k+kHistory)%kHistory];recent/=16;
  const bool spike=histCount_>=16&&e>median*threshold_.load()&&e>recent*threshold_.load()*0.5&&e>1e-10;
  // Clicks do not enter the median, so a dense train cannot raise its own threshold.
  if(!spike){hist_[histPos_]=e;histPos_=(histPos_+1)%kHistory;histCount_=std::min(histCount_+1,kHistory);}
  if(tail_){if(e>median*4){tailBlocks_++;}else{Source& s=src_[tailSource_];const double w=std::clamp((tailBlocks_+1.0)*kBlock,rate_*0.001,rate_*0.008);s.width=s.width<=0?w:0.8*s.width+0.2*w;tail_=false;}}
  if(spike){
   const double t=double(blockPeakAt_);
   if(!lastSpike_||t-lastSpikeAt_>rate_*0.0015){lastSpikeAt_=t;lastSpike_=true;onSpike(t);}
  }
  // Prediction: schedule the blanking window of the next click of each source.
  for(auto& s:src_)if(s.active){
   const double width=fixedWidthMs_.load()>0?fixedWidthMs_.load()*rate_/1000:s.width;
   if(now_+kBlock>=s.next-rate_*0.001&&now_<s.next+width){
    windowStart_=std::int64_t(s.next-rate_*0.001);windowEnd_=std::int64_t(s.next+width);
    if(s.awaiting&&++s.misses>12){s.active=false;publish();continue;} // the rhythm stopped
    s.awaiting=true;s.next+=s.period;
   }
  }
 }
 void onSpike(double t) noexcept {
  // Does it belong to a known rhythm? Then correct its timing.
  const double tol=rate_*0.0006;
  for(auto& s:src_)if(s.active){
   double phase=std::fmod(t-(s.next-s.period),s.period);if(phase>s.period/2)phase-=s.period;
   if(std::abs(phase)<=tol){tail_=true;tailBlocks_=0;tailSource_=int(&s-&src_[0]);s.next+=0.3*phase;s.period+=0.02*phase;s.hits++;s.misses=0;s.awaiting=false;return;}
  }
  spikes_[spikeCount_%kSpikes]=t;spikeCount_++;
  const int count=std::min(spikeCount_,kSpikes);if(count<6)return;
  // Candidate periods: distance to each earlier click, divided by 1..6.
  double bestP=0;int bestHits=0;
  for(int k=1;k<count;k++){const double d=t-spikes_[(spikeCount_-1-k)%kSpikes];if(d>rate_*2.5)break;
   for(int m=1;m<=6;m++){const double P=d/m;if(P<rate_*0.015||P>rate_*1.5)continue;int hits=0; // 0.7..66 Hz: faster trains are a buzz, and voice pitch lives there
    for(int j=1;j<count;j++){const double dd=t-spikes_[(spikeCount_-1-j)%kSpikes];if(dd>P*12.5)break;const double ph=std::fmod(dd+P/2,P)-P/2;if(std::abs(ph)<=tol)hits++;}
    if(hits>bestHits||(hits==bestHits&&P>bestP)){bestHits=hits;bestP=P;}}}
  if(bestHits<5)return;
  for(int q=3;q>=2;q--){const double P2=bestP/q;if(P2<rate_*0.015)continue;int hits=0,expect=0;
   double span=0;for(int j=1;j<count;j++){const double dd=t-spikes_[(spikeCount_-1-j)%kSpikes];if(dd>P2*12.5)break;span=dd;const double ph=std::fmod(dd+P2/2,P2)-P2/2;if(std::abs(ph)<=tol)hits++;}
   expect=int(std::lround(span/P2)); // a click at every multiple of P2, not only at every q-th one
   if(hits>=5&&hits>=0.8*expect){bestP=P2;break;}}
  for(auto& s:src_)if(s.active&&std::abs(s.period-bestP)<tol*2)return;
  Source* slot=nullptr;for(auto& s:src_)if(!s.active){slot=&s;break;}if(!slot)return;
  slot->active=true;slot->period=bestP;slot->next=t+bestP;slot->hits=bestHits;slot->misses=0;slot->awaiting=false;
  slot->width=std::clamp(rate_*0.002,rate_*0.001,rate_*0.006); // 2 ms after the peak
  publish();
 }
 void publish() noexcept {
  bool a=false;for(int i=0;i<kSources;i++){const auto& s=src_[i];reportHz_[i]=s.active?rate_/s.period:0;reportWidth_[i]=s.active?1000*(s.width+rate_*0.001)/rate_:0;a=a||s.active;}
  any_=a;changes_++;
 }
 std::atomic<bool> enabled_{false};std::atomic<double> threshold_{31.6},fixedWidthMs_{0};
 std::array<std::atomic<double>,kSources> reportHz_{},reportWidth_{};std::atomic<int> changes_{0};std::atomic<std::uint64_t> blanked_{0};
 double rate_=48000,prevMono_=0,prevMono2_=0,blockEnergy_=0,blockPeak_=0,lastSpikeAt_=0;std::int64_t now_=0,blockPeakAt_=0,windowStart_=0,windowEnd_=0;
 int tailBlocks_=0,tailSource_=0,blockPos_=0,histPos_=0,histCount_=0,spikeCount_=0;bool lastSpike_=false,tail_=false,inWindow_=false,any_=false;
 std::array<double,kHistory> hist_{};std::array<double,kSpikes> spikes_{};std::array<Source,kSources> src_{};std::array<Channel,2> ch_{};
};
