#include "thirdparty_nr.h"
#include <array>
#include <cmath>
#include <iostream>
#include <string>
int main(int argc,char** argv){
    if(argc!=3){std::cerr<<"usage test_extra_nr rnnoise-lib specbleach-lib\n";return 2;}
    RnnoiseBridge rn;
    if(!rn.open(argv[1],48000)){std::cerr<<rn.lastError()<<'\n';return 3;}
    if(rn.open(argv[1],44100)){std::cerr<<"RNNoise incorrectly accepted 44.1k\n";return 4;}
    if(!rn.open(argv[1],48000))return 5;
    std::array<float,256*2> data{};
    for(int block=0;block<8;block++){
        data.fill(0.2f);
        if(!rn.process(data.data(),256,1.f))return 6;
        if(block>=3 && (std::abs(data[0]-0.1f)>0.001f)){
            std::cerr<<"Unexpected RNN output "<<data[0]<<'\n';return 7;
        }
    }
    rn.close();
    SpecbleachBridge spec;
    if(!spec.open(argv[2],48000)){std::cerr<<spec.lastError()<<'\n';return 8;}
    if(spec.latencyFrames()!=256 || !spec.setReductionDb(20))return 9;
    data.fill(0.2f);
    if(!spec.process(data.data(),256,1.f))return 10;
    if(std::abs(data[0]-0.05f)>0.001f)return 11;
    spec.close();
    std::cout<<"ABI mock tests NR3/NR4 passed; DSP quality NOT tested.\n";
    return 0;
}
