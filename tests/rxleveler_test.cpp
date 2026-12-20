#include "../src/rxleveler.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
int main(){
 constexpr unsigned rate=48000;
 RxLeveler l; RxLevelerConfig c;
 std::vector<float> stereo(rate*2);
 for(unsigned n=0;n<rate;++n){const float s=0.02f*std::sin(2.f*3.14159265358979323846f*700.f*n/rate);stereo[n*2]=s;stereo[n*2+1]=s*0.5f;}
 const auto original=stereo;
 l.process(stereo.data(),rate,rate,c);
 for(size_t n=0;n<stereo.size();++n)assert(stereo[n]==original[n]);
 c.enabled=true;l.reset();l.process(stereo.data(),rate,rate,c);
 float maxout=0;for(float f:stereo){assert(std::isfinite(f));maxout=std::max(maxout,std::abs(f));}
 assert(maxout>0.02f && maxout<=0.940001f);
 for(unsigned n=0;n<rate;++n){if(std::abs(stereo[n*2])>0.0001f) assert(std::abs(stereo[n*2+1]/stereo[n*2]-0.5f)<0.005f);}
 // Quiet signals below the gate should never be raised significantly.
 l.reset();std::fill(stereo.begin(),stereo.end(),1.e-6f);l.process(stereo.data(),rate,rate,c);
 for(float f:stereo)assert(std::abs(f)<1.01e-6f);
 // After a boosted voice, noise below threshold must return to unity promptly.
 l.reset();std::fill(stereo.begin(),stereo.end(),0.02f);l.process(stereo.data(),rate,rate,c);
 std::fill(stereo.begin(),stereo.end(),1.e-6f);l.process(stereo.data(),rate,rate,c);
 for(unsigned n=rate/4;n<rate;n++)assert(std::abs(stereo[2*n])<1.02e-6f);
 assert(l.inputRmsDbfs()< -100);
 std::fill(stereo.begin(),stereo.end(),0.01f);l.process(stereo.data(),rate,rate,c);assert(std::abs(l.inputRmsDbfs()+40)<0.02f);
 // A background above the gate is amplified too; moving the threshold above it
 // suppresses upward gain without muting that same background.
 l.reset();c.gateDbfs=-52;c.maxBoostDb=12;c.targetDbfs=-20;std::fill(stereo.begin(),stereo.end(),0.01f);l.process(stereo.data(),rate,rate,c);assert(l.gainDb()>8);
 l.reset();c.gateDbfs=-35;std::fill(stereo.begin(),stereo.end(),0.01f);l.process(stereo.data(),rate,rate,c);assert(std::abs(l.gainDb())<0.01f);for(auto v:stereo)assert(std::abs(v-0.01f)<1.e-6f);
 std::cout<<"RX Leveler standalone tests passed, including measured RMS and noise-threshold gain behavior\n";
}
