// V26: two devices with different clocks, driven through the real callbacks with a
// simulated clock. No sound card is used.
#include "audioengine.h"
#include <QCoreApplication>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
struct AudioTestAccess{
 static void in(AudioEngine& a,const float* p,unsigned n){AudioEngine::inputCallback(p,nullptr,n,nullptr,0,&a);}
 static void out(AudioEngine& a,float* p,unsigned n){AudioEngine::outputCallback(nullptr,p,n,nullptr,0,&a);}
 static size_t input(AudioEngine& a){return a.incoming_.available();}
 static size_t output(AudioEngine& a){return a.outgoing_.available();}
 static void work(AudioEngine& a){a.processQueuedBlock();}
 static void live(AudioEngine& a,unsigned prefill){a.prefillFrames_=prefill;a.blockFrames_=256;a.gainSmooth_=.99f;a.inputGainCurrent_=a.outputGainCurrent_=1;a.inputChannels_=a.outputChannels_=2;a.clockSync_=true;}
};
using T=AudioTestAccess;
struct Result{uint64_t underruns=0,discarded=0;double largestStep=0;bool locked=false;};
static const double Pi=3.14159265358979323846,Tone=700,Level=.25;
static Result run(double ppm,double minutes,double stallAt=-1){
 auto engine=std::make_unique<AudioEngine>();auto& a=*engine;Result r;if(!a.prepareOffline(48000)){r.underruns=999;return r;}
 T::live(a,1024);a.setMode(DspBackend::Mode::Bypass);
 std::mt19937 random(1);std::uniform_real_distribution<double> jitter(0,.002);const unsigned n=256;const double period=n/48000.;
 std::vector<float> x(2*n),y(2*n);uint64_t inputs=0,outputs=0;double phase=0,last=0,nextIn=period,nextOut=1e18,begin=0;bool started=false;
 while(true){const double now=std::min(nextIn,nextOut);if(now>minutes*60)break;
  if(nextIn<=nextOut){for(unsigned i=0;i<n;i++){x[2*i]=x[2*i+1]=float(Level*std::sin(phase));phase=std::fmod(phase+2*Pi*Tone/48000,2*Pi);}T::in(a,x.data(),n);
   if(!(stallAt>0&&now>stallAt&&now<stallAt+.05))while(T::input(a)>=256)T::work(a);
   nextIn=(++inputs+1)*period*(1+ppm*1e-6)+jitter(random);if(!started&&T::output(a)>=1024){started=true;begin=now;nextOut=now;}}
  else{T::out(a,y.data(),n);for(unsigned i=0;i<n;i++){if(now>1)r.largestStep=std::max(r.largestStep,std::abs(double(y[2*i])-last));last=y[2*i];}nextOut=begin+(++outputs)*period+jitter(random);}
 }
 const auto s=a.stats();r.underruns=s.outputUnderflowCallbacks;r.discarded=s.recoveredOutputFrames;r.locked=s.clockLocked;return r;
}
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);bool pass=true;auto check=[&](const char* name,bool ok){pass&=ok;std::printf("%s %s\n",ok?"PASS":"FAIL",name);};
 const double smooth=Level*2*Pi*Tone/48000*1.05;
 for(double ppm:{0.,100.,-100.,300.,-300.}){const auto r=run(ppm,20);std::printf("%+.0f ppm: underruns %llu, discarded %llu, largest step %.4f\n",ppm,(unsigned long long)r.underruns,(unsigned long long)r.discarded,r.largestStep);check("No underrun, no discard and no click with different clocks",r.underruns==0&&r.discarded==0&&r.largestStep<=smooth&&r.locked);}
 {const auto r=run(0,2,60);check("A 50 ms stall is counted once and fades instead of clicking",r.underruns==1&&r.largestStep<=smooth);}
 check("Both ends of one virtual cable are detected",AudioEngine::sameVirtualCable("CABLE Output (VB-Audio Virtual Cable)","CABLE Input (VB-Audio Virtual Cable)")&&AudioEngine::sameVirtualCable("CABLE Output (VB-Audio Virtual ","CABLE Input (VB-Audio Virtual C")&&AudioEngine::sameVirtualCable("Line 1 (Virtual Audio Cable)","Line 1 (Virtual Audio Cable)"));
 check("Different cables and real devices are allowed",!AudioEngine::sameVirtualCable("CABLE-A Output (VB-Audio Cable A)","CABLE-B Input (VB-Audio Cable B)")&&!AudioEngine::sameVirtualCable("CABLE Output (VB-Audio Virtual Cable)","CABLE-A Input (VB-Audio Cable A)")&&!AudioEngine::sameVirtualCable("Line 1 (Virtual Audio Cable)","Line 2 (Virtual Audio Cable)")&&!AudioEngine::sameVirtualCable("Microphone (USB Audio CODEC)","Speakers (USB Audio CODEC)"));
 return pass?0:1;
}
