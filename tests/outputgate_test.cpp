#include "outputgate.h"
#include <array>
#include <iostream>
int main(){
 OutputGate g;OutputGateConfig c;std::array<float,512>x{},det{};
 auto feed=[&](float a,int blocks,float boost=1){for(int j=0;j<blocks;j++){for(int i=0;i<256;i++){det[2*i]=a;det[2*i+1]=a*.5f;x[2*i]=det[2*i]*boost;x[2*i+1]=det[2*i+1]*boost;}g.process(x.data(),det.data(),256,48000,c);for(int i=0;i<256;i++)if(!std::isfinite(x[2*i])||std::abs(x[2*i+1]-.5f*x[2*i])>1e-6)std::exit(20);}};
 feed(.0001f,600);if(g.gainDb()!=0||x[0]!=.0001f)return 1;
 c.enabled=true;feed(.0001f,600,8);if(g.open()||std::abs(g.gainDb()+18)>.05)return 2;
 feed(.03f,10);if(!g.open()||g.gainDb()<-.1)return 3;
 feed(.0001f,10);if(!g.open())return 4;feed(.0001f,300);if(g.open()||g.gainDb()>-17.9)return 5;
 c.enabled=false;feed(.0001f,25);if(g.gainDb()<-.001)return 6;
 // Weak CW is intentionally preserved when gate disabled; a raised threshold
 // can attenuate it when enabled. Do not present this as speech recognition.
 g.reset();feed(.001f,300);if(g.gainDb()!=0)return 7;
 c.enabled=true;c.depthDb=0;feed(.0001f,500);if(g.gainDb()!=0)return 8;
 c.depthDb=18;feed(.0001f,500);double previous=x[0];feed(.1f,1);if(std::abs(x[0]-previous)>.11)return 9;
 std::cout<<"PASS bypass, pre-Leveler detector independence, stereo link, hold, attack/release, bounded depth and live disable\n";
}
