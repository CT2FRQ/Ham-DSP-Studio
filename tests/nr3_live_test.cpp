#include "rnnoiseswap.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cmath>
#include <array>
int main(int argc,char** argv){
 if(argc!=4)return 2;std::string dll=argv[1],model=argv[2];auto directory=std::filesystem::u8path(argv[3]);std::filesystem::create_directories(directory);
 auto invalid=directory/"incompatible.bin";{std::ofstream f(invalid,std::ios::binary);f<<"RNNOISE binary model incompatible with legacy engine";}
 auto malformed=directory/"bad-dimensions.rnn";{std::ofstream f(malformed);f<<"rnnoise-nu model file version 1\n128 128 0\n";}
 RnnoiseBridge verify;if(!verify.open(dll,48000,model)){std::cerr<<verify.lastError();return 3;}
 if(verify.open(dll,48000,malformed.u8string()))return 4;
 unsigned checks=0;
 for(int session=0;session<8;session++){
  RnnoiseSwap swap;if(!swap.open(dll,48000,""))return 5;
  swap.requestModel(model);
  bool applied=false;
  for(int block=0;block<1200;block++){
   std::array<float,512> x{};for(int i=0;i<256;i++)x[i*2]=x[i*2+1]=float(.1*std::sin((block*256+i)*.13));
   if(!swap.process(x.data(),256,1))return 6;for(float f:x)if(!std::isfinite(f)||std::abs(f)>1)return 7;
   if(swap.lastError().find("aplicado")!=std::string::npos){applied=true;break;}std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  if(!applied){std::cerr<<swap.lastError();return 8;}checks++;
  swap.requestModel(invalid.u8string());
  for(int n=0;n<100&&swap.lastError().find("recusado")==std::string::npos;n++)std::this_thread::sleep_for(std::chrono::milliseconds(2));
  if(swap.lastError().find("recusado")==std::string::npos||!swap.loaded())return 9;
  std::array<float,512> x{};if(!swap.process(x.data(),256,1))return 10;checks++;
  for(int n=0;n<30;n++)swap.requestModel(n%2?model:"");
  // Stop during a pending model load: loader must join before state destruction.
  swap.close();checks++;
 }
 std::cout<<"PASS "<<checks+2<<" checks: actual RNNoise external text model, live transition, invalid format retains active state, repeated shutdown. Modern binary models NOT validated.\n";
 return 0;
}
