#include "rnnoiseswap.h"
#include "rnnoisemodelcheck.h"
#include <fstream>
#include <filesystem>
#include <iostream>
#include <array>
#include <cmath>
int main(int argc,char** argv){
 if(argc!=5)return 2;std::string dll=argv[1];std::string files[]={"",argv[2],argv[3]};unsigned count=0;
 for(const auto& file:files){
  RnnoiseBridge b;if(!b.open(dll,48000,file)){std::cerr<<b.lastError();return 3;}
  if(b.latencyFrames()!=1440)return 4;
  for(int block=0;block<12;block++){
   float x[512]{};if(block==0){x[400]=.5f;x[401]=-.25f;}
   if(!b.process(x,256,0))return 5;
   for(int i=0;i<256;i++){int n=block*256+i;if(x[2*i]!=(n==1640?.5f:0.f)||x[2*i+1]!=(n==1640?-.25f:0.f))return 6;}
  }count++;
 }
 std::filesystem::path out=std::filesystem::u8path(argv[4]);std::filesystem::create_directories(out);
 std::ifstream f(std::filesystem::u8path(argv[2]),std::ios::binary);std::vector<char> good((std::istreambuf_iterator<char>(f)),{});
 if(!validModernRnnoise(good))return 7;count++;
 for(int kind=0;kind<4;kind++){
  auto bad=good;
  if(kind==0)bad.resize(65);if(kind==1)bad[0]='X';
  if(kind==2){unsigned value=0x7fc00000;std::memcpy(bad.data()+64,&value,4);}
  if(kind==3){unsigned value=0xffffffff;std::memcpy(bad.data()+12,&value,4);}
  if(validModernRnnoise(bad))return 8;count++;
 }
 for(int session=0;session<8;session++){
  RnnoiseSwap b;if(!b.open(dll,48000,""))return 9;
  for(int choice:{1,2,0}){
   b.requestModel(files[choice]);bool changed=false;
   for(int block=0;block<1000;block++){
    float x[512];for(int i=0;i<256;i++){x[2*i]=float(.1*std::sin((block*256+i)*.12));x[2*i+1]=float(.07*std::cos((block*256+i)*.21));}
    if(!b.process(x,256,1))return 10;for(float v:x)if(!std::isfinite(v))return 11;
    if(b.lastError().find("aplicado")!=std::string::npos){changed=true;break;}
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
   }
   if(!changed||b.latencyFrames()!=1440){std::cerr<<b.lastError();return 12;}count++;
  }
  for(int j=0;j<20;j++)b.requestModel(files[1+j%2]);b.close();count++;
 }
 std::cout<<"PASS "<<count<<" checks: classic/small/large common timeline, real live cross-engine swaps, malformed tensors, close during pending load.\n";
 return 0;
}
