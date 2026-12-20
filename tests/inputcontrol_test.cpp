#include "inputcontrol.h"
#include "meterballistics.h"
#include <iostream>
int main(){AutoNrDetector d;AutoNrConfig c;c.attackMs=25;c.releaseMs=350;float x[512];auto feed=[&](float a,int n){std::fill_n(x,512,a);for(int i=0;i<n;i++)d.process(x,256,48000,c);};
 feed(0.001f,100);if(d.strong())return 1;feed(0.5f,3);if(d.strong())return 2;feed(0.5f,20);if(!d.strong())return 3;
 feed(float(std::pow(10.0,-26.0/20)),100);if(!d.strong())return 4;feed(0,20);if(!d.strong())return 5;feed(0,150);if(d.strong())return 6;
 // Isolated loud blocks must not switch because their RMS tail persists.
 d.reset();feed(0.001f,100);feed(0.9f,3);feed(0.001f,30);if(d.strong())return 9;
 // Six loud/quiet syllabic blocks: no continuous 25 ms run, but sustained speech.
 d.reset();for(int k=0;k<12;k++){feed(0.12f,3);feed(0.015f,1);}if(!d.strong())return 10;
 feed(0.001f,150);if(d.strong())return 11;
 // Near-boundary syllables: each excursion lasts only 10.7 ms. The original
 // continuous-streak detector never selected strong on this repeated pattern.
 d.reset();for(int k=0;k<30;k++){feed(0.08f,2);feed(0.001f,2);}if(!d.strong())return 17;
 // A sustained signal below the upper boundary must never force a switch.
 d.reset();feed(float(std::pow(10.0,-25.0/20)),400);if(d.strong())return 12;
 // Display averaging is independent of clipping; integer readout updates at 4 Hz.
 MeterBallistics m;m.update(0.1,0,50,true);double initial=m.numberDb;
 m.update(0.01,0,50,true);if(m.numberDb!=initial)return 13;
 m.update(0.01,1,50,true);if(!m.clipped)return 14;
 for(int k=0;k<40;k++)m.update(0.01,1,50,true);
 if(m.clipped||m.numberDb!=std::round(m.numberDb)||m.numberDb> -38)return 15;
 m.update(0,1,50,false);if(m.numberDb!= -120||m.clipped)return 16;
 // Adaptive detection must follow different noise floors and ignore isolated peaks.
 for(float noise:{0.001f,0.01f}){d.reset();c.method=1;c.margin=10;c.smoothingMs=80;c.noiseMs=3000;feed(noise,300);if(d.strong()||std::abs(d.noiseDb()-20*std::log10(noise))>0.1)return 18;double base=d.noiseDb();feed(noise*8,120);if(!d.strong()||std::abs(d.noiseDb()-base)>0.5)return 19;feed(noise,200);if(d.strong())return 20;feed(noise*10,2);feed(noise,120);if(d.strong())return 21;}
 // Digital silence cannot establish a spurious baseline; fixed mode remains selectable.
 d.reset();feed(0,300);feed(0.01f,300);if(d.strong()||std::abs(d.noiseDb()+40)>0.1)return 22;c.method=0;c.threshold=-24;c.smoothingMs=20;feed(0.3f,100);if(!d.strong()||d.thresholdDb()!=-24)return 23;
 // Enabling during speech: no claim that speech is background. A real pause
 // must repair the provisional reference, then the next speech must switch.
 c.method=1;c.margin=10;c.noiseMs=3000;c.smoothingMs=100;d.reset();feed(.08f,600);feed(.001f,200);
 if(std::abs(d.noiseDb()+60)>1)return 24;feed(.08f,100);if(!d.strong())return 25;feed(.001f,400);if(d.strong())return 26;
 // Small margin plus large requested hysteresis used to latch strong forever.
 c.margin=1;c.hysteresis=20;d.reset();feed(.001f,300);feed(.01f,100);if(!d.strong()||d.lowerThresholdDb()<=d.noiseDb())return 27;feed(.001f,400);if(d.strong())return 28;
 // Scan the FULL exposed margin range with a genuinely stronger signal.
 for(double margin:{1.,5.,10.,20.,30.}){c.margin=margin;d.reset();feed(.0001f,300);feed(.1f,100);if(!d.strong())return 29;feed(.0001f,400);if(d.strong())return 30;}
 d.reset();feed(0,300);if(d.acquisition()!=0)return 31;feed(.001f,10);if(d.acquisition()!=1)return 32;feed(.001f,200);if(d.acquisition()!=2)return 33;
 StereoDelay delay;delay.delay(7);float imp[512]{};imp[0]=1;imp[1]=-1;delay.process(imp,256);if(imp[0]!=0||imp[14]!=1||imp[15]!=-1)return 7;
 AudioBandwidth bw;bw.configure(48000,2900);double low=0,high=0;for(int j=0;j<60;j++){for(int i=0;i<256;i++){double t=(j*256+i)/48000.;x[2*i]=float(std::sin(2*3.141592653589793*1000*t));x[2*i+1]=float(std::sin(2*3.141592653589793*10000*t));}bw.process(x,256);if(j>10)for(int i=0;i<256;i++){low+=x[2*i]*x[2*i];high+=x[2*i+1]*x[2*i+1];}}
 if(low<=0||10*std::log10(high/low)>-35)return 8;// Signal-to-noise method: same decision at any volume, quiet in speech pauses, and a
 // louder band noise alone does not stay classified as a strong station.
 for(float gain:{1.f,.03f}){AutoNrDetector s;AutoNrConfig q;q.method=2;q.snr=15;unsigned seed=1;auto play=[&](float level,int blocks){int changes=0;bool last=s.strong();for(int i=0;i<blocks;i++){for(int j=0;j<256;j++){seed=seed*1664525u+1013904223u;x[2*j]=x[2*j+1]=level*gain*(float(seed>>8)/8388608.f-1.f);}if(s.process(x,256,48000,q)!=last){changes++;last=s.strong();}}return changes;};
  play(.01f,600);if(s.strong())return 20;int n=0;for(int i=0;i<40;i++){n+=play(.2f,40);n+=play(.01f,40);}if(!s.strong()||n!=1)return 21;
  play(.01f,1200);if(s.strong())return 22;for(int i=0;i<40;i++){play(.03f,40);play(.01f,40);}if(s.strong())return 23;
  play(.1f,3000);if(s.strong())return 24;}
 std::cout<<"PASS detector syllables/bursts/hysteresis/timing, meter averaging/clipping, linked delay and AF bandwidth\n";return 0;}
