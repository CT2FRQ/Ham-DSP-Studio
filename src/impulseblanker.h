#pragma once
// V27.8: predictive noise blanker for repetitive impulses (electric fences, power lines,
// switching supplies). It works on the audio, so it needs no lookahead and adds no delay:
//  1. it finds clicks: 1 ms blocks whose energy jumps well above the recent median;
//  2. it looks for a rhythm: the newest click and the earlier ones must fit one period;
//  3. it predicts the next click of each rhythm found and blanks a short window around it,
//     filling the hole with a linear-prediction continuation of the sound just before it and
//     cross-fading back, so speech does not drop out;
//  4. each rhythm found or lost is reported, so the operator can see what is being cut.
// V2.7.14: the radio's own filter decides where the clicks can be seen. The blanker measures
// the input spectrum (slow average), finds where the audio ends (2.9, 4, 5 kHz…) and looks for
// clicks only inside that band, in its upper part where voice is weaker. Before, it looked at
// the top of the whole 0-24 kHz range, where a narrow radio filter leaves only the sound card's
// floor. The cuts now fade in and out with a 1.5 ms raised cosine, so a cut does not add sound
// above the radio's band, and the threshold starts at 10 dB.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
class ImpulseBlanker final {
public:
 static constexpr int kHistory=64,kSources=3,kSpikes=64,kFillMax=960,kPast=480,kOrder=16,kFadeMax=96,kSpec=2048;
 static constexpr double kMinThresholdDb=10,kMaxThresholdDb=30;
 struct Source {double period=0,next=0,width=0;int hits=0,misses=0;bool active=false,awaiting=false;};
 void setEnabled(bool on) noexcept {enabled_=on;}
 void setThresholdDb(double db) noexcept {threshold_=std::pow(10.0,std::clamp(db,kMinThresholdDb,kMaxThresholdDb)/10.0);}
 void setWidthMs(double ms) noexcept {fixedWidthMs_=std::clamp(ms,0.0,10.0);}
 // Reported to the interface: rate in Hz of each active rhythm (0 = none) and a change counter.
 double sourceHz(int i) const noexcept {return i>=0&&i<kSources?reportHz_[i].load():0;}
 double sourceWidthMs(int i) const noexcept {return i>=0&&i<kSources?reportWidth_[i].load():0;}
 int changes() const noexcept {return changes_.load();}
 std::uint64_t blanked() const noexcept {return blanked_.load();}
 // Band where clicks are looked for, and clicks found in the last second.
 double bandLowHz() const noexcept {return bandLo_.load();}
 double bandHighHz() const noexcept {return bandHi_.load();}
 double inputEdgeHz() const noexcept {return edge_.load();}
 bool bandMeasured() const noexcept {return measured_.load();}
 int clicksPerSecond() const noexcept {return clicksPerSecond_.load();}
 void reset(double rate) noexcept {
  rate_=rate;now_=0;blockLen_=std::max(8,int(std::lround(rate*0.001)));fadeLen_=std::clamp(int(std::lround(rate*0.0015)),8,kFadeMax);
  blockPos_=0;blockEnergy_=0;blockPeak_=0;blockPeakAt_=0;histPos_=0;histCount_=0;spikeCount_=0;lastSpike_=false;tail_=false;
  for(auto& s:src_)s=Source{};for(auto& r:reportHz_)r=0;for(auto& r:reportWidth_)r=0;
  for(auto& c:ch_)c=Channel{};windowStart_=0;windowEnd_=0;
  // Band measurement.
  for(int i=0;i<kSpec;i++)window_[i]=0.5-0.5*std::cos(2*kPi*i/kSpec);
  for(int i=0;i<kSpec/2;i++)twiddle_[i]=std::polar(1.0,-2*kPi*i/kSpec);
  avg_.fill(0);specFill_=0;specFrames_=0;measured_=false;edge_=0;clickCount_=0;secondMark_=0;clicksPerSecond_=0;
  setBand(std::min(4000.0,rate*0.45)); // until the first measurement
 }
 void process(float* stereo,unsigned frames) noexcept {
  const bool on=enabled_.load();
  if(!on&&any_){for(auto& s:src_)s=Source{};publish();any_=false;}
  for(unsigned i=0;i<frames;i++,now_++){
   const double mono=0.5*(double(stereo[2*i])+double(stereo[2*i+1]));
   // The band is measured even when the blanker is off, so it is ready when it is turned on.
   frame_[specFill_++]=mono;if(specFill_==kSpec){measureBand();specFill_=0;}
   if(!on)continue;
   // Detector: only the band the radio lets through.
   double d=mono;for(auto& b:bp_)d=b.run(d);
   blockEnergy_+=d*d;if(std::abs(d)>blockPeak_){blockPeak_=std::abs(d);blockPeakAt_=now_;}
   if(++blockPos_==blockLen_){endBlock();blockPos_=0;blockEnergy_=0;blockPeak_=0;}
   // Blank where a predicted click falls.
   for(int c=0;c<2;c++){Channel& h=ch_[c];
    const double x=stereo[2*i+c];
    if(!h.filling&&windowStart_<=now_&&now_<windowEnd_){startFill(h,int(windowEnd_-now_));}
    double y=x;
    if(h.filling){const double fill=h.fill[h.fillPos];const int left=h.fillLen-h.fillPos;
     // 1.5 ms raised-cosine fade in and out: no step, so nothing is added above the band.
     const double in=h.fillPos<fadeLen_?0.5-0.5*std::cos(kPi*(h.fillPos+1)/fadeLen_):1.0;
     const double out=left<fadeLen_?0.5-0.5*std::cos(kPi*left/fadeLen_):1.0;const double g=in*out;
     y=g*fill+(1-g)*x;if(++h.fillPos>=h.fillLen)h.filling=false;if(c==0)blanked_++;}
    h.past[h.pastPos]=y;h.pastPos=(h.pastPos+1)%kPast;stereo[2*i+c]=float(y);}
  }
 }
private:
 static constexpr double kPi=3.14159265358979323846;
 struct Channel{std::array<double,kPast> past{};int pastPos=0;std::array<double,kFillMax> fill{};int fillLen=0,fillPos=0;bool filling=false;};
 struct Biquad{double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
  double run(double x) noexcept {const double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}
  std::complex<double> response(double w) const noexcept {const auto z=std::polar(1.0,-w);return (b0+b1*z+b2*z*z)/(1.0+a1*z+a2*z*z);}};
 static Biquad design(bool high,double f,double rate) noexcept {
  // RBJ cookbook, Q = 0.7071 (Butterworth); two in a row give a 4th-order slope.
  const double w=2*kPi*f/rate,cs=std::cos(w),al=std::sin(w)/(2*0.7071067811865476),a0=1+al;Biquad b;
  if(high){b.b0=(1+cs)/2/a0;b.b1=-(1+cs)/a0;b.b2=(1+cs)/2/a0;}else{b.b0=(1-cs)/2/a0;b.b1=(1-cs)/a0;b.b2=(1-cs)/2/a0;}
  b.a1=-2*cs/a0;b.a2=(1-al)/a0;return b;}
 void setBand(double edge) noexcept {
  // Upper part of the radio's band: up to just below its edge, from 40 % of it (at least 800 Hz).
  const double hi=std::clamp(0.95*edge,1200.0,rate_*0.45),lo=std::clamp(0.4*hi,800.0,hi*0.7);
  Biquad n[4]={design(true,lo,rate_),design(true,lo,rate_),design(false,hi,rate_),design(false,hi,rate_)};
  for(int k=0;k<4;k++){n[k].z1=bp_[k].z1;n[k].z2=bp_[k].z2;bp_[k]=n[k];}
  // The detector filter delays the click peak a little: take it off the click times.
  const double fc=std::sqrt(lo*hi),w=2*kPi*fc/rate_,dw=1e-4;auto phase=[&](double x){std::complex<double> r=1;for(const auto& b:bp_)r*=b.response(x);return std::arg(r);};
  double dp=phase(w+dw)-phase(w-dw);if(dp>kPi)dp-=2*kPi;else if(dp<-kPi)dp+=2*kPi;
  delay_=std::clamp(-dp/(2*dw),0.0,rate_*0.002);
  fillLp_=design(false,std::clamp(edge,1500.0,rate_*0.45),rate_);
  bandLo_=lo;bandHi_=hi;histCount_=0; // a new band needs a new "normal" level
 }
 void fft() noexcept {
  for(int i=1,j=0;i<kSpec;i++){int bit=kSpec>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(spec_[i],spec_[j]);}
  for(int len=2;len<=kSpec;len<<=1){const int stride=kSpec/len;for(int i=0;i<kSpec;i+=len)for(int j=0;j<len/2;j++){auto u=spec_[i+j],v=spec_[i+j+len/2]*twiddle_[j*stride];spec_[i+j]=u+v;spec_[i+j+len/2]=u-v;}}
 }
 static double percentile(double* v,int n,double p) noexcept {if(n<=0)return -300;const int k=std::clamp(int(p*(n-1)),0,n-1);std::nth_element(v,v+k,v+n);return v[k];}
 void measureBand() noexcept {
  // Slow average of the input spectrum (about 1.5 s), then: where does the radio's audio end?
  for(int k=0;k<kSpec;k++)spec_[k]=frame_[k]*window_[k];fft();
  const double a=1-std::exp(-double(kSpec)/(rate_*1.5));
  for(int k=0;k<=kSpec/2;k++){const double p=std::norm(spec_[k]);avg_[k]=specFrames_?avg_[k]+a*(p-avg_[k]):p;}
  if(++specFrames_<12)return; // about half a second before the first answer
  const double df=rate_/kSpec;const int top=int(rate_*0.45/df);
  for(int k=0;k<=top;k++)db_[k]=10*std::log10(avg_[k]+1e-30);
  // Inside: the 300-2200 Hz range every radio passes. Outside: the top of the sound card's range.
  int n=0;for(int k=int(300/df);k<=int(2200/df);k++)tmp_[n++]=db_[k];const double inside=percentile(tmp_.data(),n,0.75);
  n=0;for(int k=int(rate_*0.30/df);k<=top;k++)tmp_[n++]=db_[k];double outside=percentile(tmp_.data(),n,0.25);
  outside=std::max(outside,inside-70); // digital silence must not pull the threshold down
  double edge=0;
  if(inside-outside>=15){
   const double limit=outside+0.4*(inside-outside);int run=0;
   for(int k=int(1200/df);k<=top;k++){if(db_[k]<limit){if(++run>=5){edge=(k-4)*df;break;}}else run=0;}
   if(edge<=0)edge=top*df; // audio all the way up
  }else edge=std::min(8000.0,rate_*0.45); // no clear edge: a wide radio filter or no signal
  edge=std::clamp(edge,1500.0,rate_*0.45);
  if(!measured_.load()||std::abs(edge-edge_.load())>100){edge_=edge;setBand(edge);}
  measured_=true;
 }
 void startFill(Channel& h,int len) noexcept {
  len=std::clamp(len+fadeLen_,2*fadeLen_,kFillMax); // plus the fade back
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
   p*=std::pow(0.995,n*48000.0/rate_);p=std::clamp(p,-peak,peak);for(int j=kOrder-1;j>0;j--)hist[j]=hist[j-1];hist[0]=p;h.fill[n]=p;}
  // The prediction can ring above the radio's band; filter it forwards and backwards at the band
  // edge (no delay), with the real sound just before as a run-up so the filter starts settled.
  const int total=kPast+len;for(int k=0;k<kPast;k++)work_[k]=x[k];for(int n=0;n<len;n++)work_[kPast+n]=h.fill[n];
  for(int pass=0;pass<2;pass++){Biquad f1=fillLp_,f2=fillLp_;
   if(pass==0)for(int k=0;k<total;k++)work_[k]=f2.run(f1.run(work_[k]));
   else for(int k=total-1;k>=0;k--)work_[k]=f2.run(f1.run(work_[k]));}
  for(int n=0;n<len;n++)h.fill[n]=work_[kPast+n];
  h.fillLen=len;h.fillPos=0;h.filling=true;
 }
 void endBlock() noexcept {
  const double e=blockEnergy_;
  // Median of the recent blocks is the "normal" level; a click is far above it.
  std::array<double,kHistory> sorted=hist_;const int n=std::max(1,histCount_);
  std::nth_element(sorted.begin(),sorted.begin()+n/2,sorted.begin()+n);const double median=sorted[n/2];
  double recent=0;for(int k=1;k<=16;k++)recent+=hist_[(histPos_-k+kHistory)%kHistory];recent/=16;
  const bool spike=histCount_>=16&&e>median*threshold_.load()&&e>recent*threshold_.load()*0.5&&e>1e-12;
  // Clicks do not enter the median, so a dense train cannot raise its own threshold.
  if(!spike){hist_[histPos_]=e;histPos_=(histPos_+1)%kHistory;histCount_=std::min(histCount_+1,kHistory);}
  if(tail_){if(e>median*4){tailBlocks_++;}else{Source& s=src_[tailSource_];const double w=std::clamp((tailBlocks_+1.0)*blockLen_,rate_*0.001,rate_*0.008);s.width=s.width<=0?w:0.8*s.width+0.2*w;tail_=false;}}
  if(spike){
   const double t=double(blockPeakAt_)-delay_;
   if(!lastSpike_||t-lastSpikeAt_>rate_*0.0015){lastSpikeAt_=t;lastSpike_=true;clickCount_++;onSpike(t);}
  }
  if(now_-secondMark_>=std::int64_t(rate_)){clicksPerSecond_=clickCount_;clickCount_=0;secondMark_=now_;}
  // Prediction: schedule the blanking window of the next click of each source.
  // It opens 1.75 ms before the click, so the 1.5 ms fade is complete when the click arrives.
  const double pre=rate_*0.00175;
  for(auto& s:src_)if(s.active){
   const double width=fixedWidthMs_.load()>0?fixedWidthMs_.load()*rate_/1000:s.width;
   if(now_+blockLen_>=s.next-pre&&now_<s.next+width){
    windowStart_=std::int64_t(s.next-pre);windowEnd_=std::int64_t(s.next+width);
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
  // The shortest period that every click fits (50 Hz, not 12.5 or 6.25).
  for(int q=8;q>=2;q--){const double P2=bestP/q;if(P2<rate_*0.015)continue;int hits=0,expect=0;
   double span=0;for(int j=1;j<count;j++){const double dd=t-spikes_[(spikeCount_-1-j)%kSpikes];if(dd>P2*12.5)break;span=dd;const double ph=std::fmod(dd+P2/2,P2)-P2/2;if(std::abs(ph)<=tol)hits++;}
   expect=int(std::lround(span/P2)); // a click at every multiple of P2, not only at every q-th one
   if(hits>=5&&hits>=0.8*expect){bestP=P2;break;}}
  for(auto& s:src_)if(s.active){
   // Same rhythm, or one already followed at a multiple of it: one source, at the shorter period.
   for(int m=1;m<=8;m++){
    if(std::abs(bestP*m-s.period)<tol*2*m){if(m>1){s.period=bestP;s.next=t+bestP;s.misses=0;s.awaiting=false;publish();}return;}
    if(std::abs(s.period*m-bestP)<tol*2*m)return;}
  }
  Source* slot=nullptr;for(auto& s:src_)if(!s.active){slot=&s;break;}if(!slot)return;
  slot->active=true;slot->period=bestP;slot->next=t+bestP;slot->hits=bestHits;slot->misses=0;slot->awaiting=false;
  slot->width=std::clamp(rate_*0.002,rate_*0.001,rate_*0.006); // 2 ms after the peak
  publish();
 }
 void publish() noexcept {
  bool a=false;for(int i=0;i<kSources;i++){const auto& s=src_[i];reportHz_[i]=s.active?rate_/s.period:0;reportWidth_[i]=s.active?1000*(s.width+rate_*0.00175)/rate_:0;a=a||s.active;}
  any_=a;changes_++;
 }
 std::atomic<bool> enabled_{false},measured_{false};std::atomic<double> threshold_{31.6},fixedWidthMs_{0},bandLo_{0},bandHi_{0},edge_{0};
 std::array<std::atomic<double>,kSources> reportHz_{},reportWidth_{};std::atomic<int> changes_{0},clicksPerSecond_{0};std::atomic<std::uint64_t> blanked_{0};
 double rate_=48000,blockEnergy_=0,blockPeak_=0,lastSpikeAt_=0,delay_=0;std::int64_t now_=0,blockPeakAt_=0,windowStart_=0,windowEnd_=0,secondMark_=0;
 int blockLen_=48,fadeLen_=48,tailBlocks_=0,tailSource_=0,blockPos_=0,histPos_=0,histCount_=0,spikeCount_=0,specFill_=0,specFrames_=0,clickCount_=0;bool lastSpike_=false,tail_=false,any_=false;
 std::array<double,kHistory> hist_{};std::array<double,kSpikes> spikes_{};std::array<Source,kSources> src_{};std::array<Channel,2> ch_{};std::array<Biquad,4> bp_{};Biquad fillLp_{};std::array<double,kPast+kFillMax> work_{};
 std::array<double,kSpec> frame_{},window_{};std::array<std::complex<double>,kSpec> spec_{};std::array<std::complex<double>,kSpec/2> twiddle_{};std::array<double,kSpec/2+1> avg_{},db_{},tmp_{};
};
