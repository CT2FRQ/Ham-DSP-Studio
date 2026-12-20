#include "dspbackend.h"
#include <QCoreApplication>
#include <QDir>
#include <fstream>
#include <vector>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <algorithm>
#include <cstdint>
static uint16_t u16(const unsigned char* p){return p[0]|(uint16_t(p[1])<<8);}
static uint32_t u32(const unsigned char* p){return u16(p)|(uint32_t(u16(p+2))<<16);}
static void w16(std::ostream& s,unsigned v){char b[]={char(v),char(v>>8)};s.write(b,2);}
static void w32(std::ostream& s,unsigned v){w16(s,v);w16(s,v>>16);}
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 if(argc<6){std::cerr<<"input.wav output.wav mode model dll-dir [wet=100] [reduction=20] [switch=0]\n";return 2;}
 std::ifstream input(argv[1],std::ios::binary);std::vector<unsigned char> wav((std::istreambuf_iterator<char>(input)),{});
 if(wav.size()<44||std::memcmp(wav.data(),"RIFF",4)||std::memcmp(wav.data()+8,"WAVE",4))return 3;
 unsigned channels=0,rate=0,bits=0,format=0;size_t pos=12,start=0,bytes=0;
 while(pos+8<=wav.size()){
   unsigned len=u32(wav.data()+pos+4);size_t p=pos+8;if(len>wav.size()-p)return 4;
   if(!std::memcmp(wav.data()+pos,"fmt ",4)&&len>=16){format=u16(wav.data()+p);channels=u16(wav.data()+p+2);rate=u32(wav.data()+p+4);bits=u16(wav.data()+p+14);}
   if(!std::memcmp(wav.data()+pos,"data",4)){start=p;bytes=len;}
   pos=p+len+(len&1);
 }
 if(format!=1||bits!=16||(channels!=1&&channels!=2)||!start||bytes%(2*channels)){
   std::cerr<<"Only PCM16 mono/stereo WAV accepted\n";return 5;
 }
 const size_t frames=bytes/(2*channels);std::vector<float> data(frames*2);
 for(size_t i=0;i<frames;i++)for(unsigned c=0;c<2;c++)data[2*i+c]=int16_t(u16(wav.data()+start+2*(channels*i+std::min(c,channels-1))))/32768.f;
 DspBackend dsp;const int mode=std::stoi(argv[3]),model=std::stoi(argv[4]);
 const QDir dlls(QString::fromLocal8Bit(argv[5]));
 auto filename=[&](const char* f){return dlls.filePath(f).toUtf8().toStdString();};
 dsp.setMode(static_cast<DspBackend::Mode>(mode));dsp.setModel(model);
 dsp.setNr3Mix(argc>6?std::stoi(argv[6]):100);dsp.setNr4Mix(argc>6?std::stoi(argv[6]):100);
 dsp.setNr4Reduction(argc>7?std::stoi(argv[7]):20);
 if(argc>9)dsp.setNr4Parameters(argc>7?std::stoi(argv[7]):20,argc>11?std::stod(argv[11]):39,argc>12?std::stod(argv[12]):0,argc>13?std::stod(argv[13]):10,std::stoi(argv[9]));
 if(argc>10)dsp.setNr3InputGain(std::stod(argv[10]));
 if(!dsp.prepare(filename("wdsp.dll"),filename("rnnoise.dll"),filename("specbleach.dll"),rate)){
    std::cerr<<dsp.setupError()<<'\n';return 6;
 }
 const bool change=argc>8&&std::stoi(argv[8]);double cpu=0,worst=0;size_t blocks=0;
 for(size_t offset=0;offset<frames;offset+=256){
    std::array<float,512> block{};unsigned n=unsigned(std::min<size_t>(256,frames-offset));
    std::copy_n(data.data()+2*offset,2*n,block.data());
    if(change)dsp.setMode(static_cast<DspBackend::Mode>((offset/rate)%6));
    auto t=std::chrono::steady_clock::now();dsp.process(block.data(),256);
    double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count();cpu+=sec;worst=std::max(worst,sec);++blocks;
    for(unsigned i=0;i<2*n;i++){if(!std::isfinite(block[i]))return 7;data[2*offset+i]=block[i];}
 }
 std::ofstream out(argv[2],std::ios::binary);out.write("RIFF",4);w32(out,36+frames*4);out.write("WAVEfmt ",8);w32(out,16);w16(out,1);w16(out,2);w32(out,rate);w32(out,rate*4);w16(out,4);w16(out,16);out.write("data",4);w32(out,frames*4);
 double sq=0,peak=0;size_t clipping=0;
 for(float x:data){sq+=double(x)*x;peak=std::max(peak,std::abs(double(x)));if(std::abs(x)>=1)++clipping;w16(out,static_cast<uint16_t>(static_cast<int16_t>(std::clamp(x,-1.f,32767.f/32768.f)*32768.f)));}
 std::cout<<"{\"frames\":"<<frames<<",\"rate\":"<<rate<<",\"seconds\":"<<double(frames)/rate<<",\"rms\":"<<std::sqrt(sq/data.size())<<",\"peak\":"<<peak<<",\"clip_samples\":"<<clipping<<",\"dsp_seconds\":"<<cpu<<",\"realtime_cpu_percent\":"<<100*cpu/(double(frames)/rate)<<",\"worst_block_ms\":"<<1000*worst<<",\"faults\":"<<dsp.faults()<<",\"reported_latency_frames\":"<<dsp.latencyFrames()<<"}\n";
 return dsp.faults()?8:0;
}
