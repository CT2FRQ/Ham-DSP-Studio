#include "../src/rxleveler.h"
#include <cassert>
#include <iostream>
#include <vector>
int main(){
 constexpr unsigned rate=48000;RxLevelerConfig c;c.enabled=true;c.maxBoostDb=0;c.targetDbfs=-20;c.gateDbfs=-35;c.attackMs=1;c.releaseMs=20;c.hangMs=500;
 auto feed=[&](RxLeveler& l,unsigned frames,float level){std::vector<float> x(frames*2,level);l.process(x.data(),frames,rate,c);for(float v:x)assert(std::isfinite(v)&&std::abs(v)<=.94001f);};
 RxLeveler held,normal;feed(held,rate/2,.8f);c.hangMs=0;feed(normal,rate/2,.8f);float initial=held.gainDb();assert(initial< -10);
 c.hangMs=500;feed(held,rate/4,.00001f);c.hangMs=0;feed(normal,rate/4,.00001f);
 assert(held.gainDb()<normal.gainDb()-10);assert(std::abs(held.gainDb()-initial)<.05);
 c.hangMs=500;feed(held,rate,.00001f);assert(held.gainDb()>-1);
 // Hang never holds positive gain over a noise-only pause.
 c.maxBoostDb=12;c.targetDbfs=-20;c.gateDbfs=-52;RxLeveler boost;feed(boost,rate,.02f);assert(boost.gainDb()>5);feed(boost,rate/2,.000001f);assert(boost.gainDb()<.1);
 std::cout<<"Hang: attenuation held then released; boosted noise not held. PASS\n";
}
