#include "audioengine.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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
 if(argc<6){std::cerr<<"input.wav output.wav mode model dll-dir [auto=0] [agc=0] [position=1] [leveler=0] [bandwidth=10000] [trim=0] [mono=0]\n";return 2;}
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
 auto engine=std::make_unique<AudioEngine>();auto& dsp=*engine;const int mode=std::stoi(argv[3]),model=std::stoi(argv[4]);
 const QDir dlls(QString::fromLocal8Bit(argv[5]));auto filename=[&](const char* f){return dlls.filePath(f).toUtf8().toStdString();};
 dsp.setWdspPath(filename("wdsp.dll"));dsp.setRnnoisePath(filename("rnnoise.dll"));dsp.setSpecbleachPath(filename("specbleach.dll"));dsp.setNr5Model(model);dsp.setMode(static_cast<DspBackend::Mode>(mode));
 AutoNrConfig ac;ac.enabled=argc>6&&std::stoi(argv[6]);ac.method=argc>13?std::stoi(argv[13]):0;ac.smoothingMs=ac.method?100:20;dsp.setAutoNr(ac);
 AgcConfig gc;gc.enabled=argc>7&&std::stoi(argv[7]);gc.position=argc>8?std::stoi(argv[8]):1;gc.strategy=argc>17?std::stoi(argv[17]):0;gc.top=argc>18?std::stod(argv[18]):0;dsp.setInputAgc(gc);
 dsp.setRxLevelerEnabled(argc>9&&std::stoi(argv[9]));dsp.setBandwidth(argc>10?std::stod(argv[10]):10000);
 if(argc>16)dsp.setRxLevelerHang(std::stoi(argv[16]));
 OutputGateConfig gate;gate.enabled=argc>14&&std::stoi(argv[14]);if(argc>15)gate.threshold=std::stod(argv[15]);dsp.setOutputGate(gate);
 if(argc>12)dsp.setMonoInput(std::stoi(argv[12])!=0);
 double trim=argc>11?std::pow(10.0,std::stod(argv[11])/20):1;for(auto& x:data)x=float(x*trim);
 if(!dsp.prepareOffline(rate)){std::cerr<<dsp.lastError();return 6;}
 QJsonArray events;bool wasStrong=false;
 const bool change=false;double cpu=0,worst=0;size_t blocks=0;
 for(size_t offset=0;offset<frames;offset+=256){
    std::array<float,512> block{};unsigned n=unsigned(std::min<size_t>(256,frames-offset));
    std::copy_n(data.data()+2*offset,2*n,block.data());
    if(change)dsp.setMode(static_cast<DspBackend::Mode>((offset/rate)%6));
    auto t=std::chrono::steady_clock::now();dsp.processOfflineBlock(block.data(),256);auto st=dsp.stats();if(st.autoStrong!=wasStrong){wasStrong=st.autoStrong;events.append(QJsonObject{{"seconds",double(offset)/rate},{"strong",wasStrong},{"dbfs",st.detectorDbfs},{"noise_dbfs",st.noiseDbfs},{"threshold_dbfs",st.autoThresholdDbfs}});}
    double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count();cpu+=sec;worst=std::max(worst,sec);++blocks;
    for(unsigned i=0;i<2*n;i++){if(!std::isfinite(block[i]))return 7;data[2*offset+i]=block[i];}
 }
 std::ofstream out(argv[2],std::ios::binary);out.write("RIFF",4);w32(out,36+frames*4);out.write("WAVEfmt ",8);w32(out,16);w16(out,1);w16(out,2);w32(out,rate);w32(out,rate*4);w16(out,4);w16(out,16);out.write("data",4);w32(out,frames*4);
 double sq=0,peak=0;size_t clipping=0;
 for(float x:data){sq+=double(x)*x;peak=std::max(peak,std::abs(double(x)));if(std::abs(x)>=1)++clipping;w16(out,static_cast<uint16_t>(static_cast<int16_t>(std::clamp(x,-1.f,32767.f/32768.f)*32768.f)));}
 auto st=dsp.stats();QJsonObject result{{"agc_strategy",st.agcStrategy},{"agc_release_ms",st.agcEffectiveReleaseMs},{"agc_max_db",st.agcEffectiveMaxDb},{"gate_gain_db",st.gateGainDb},{"noise_dbfs",st.noiseDbfs},{"noise_acquisition",st.noiseAcquisition},{"frames",double(frames)},{"rate",int(rate)},{"seconds",double(frames)/rate},{"rms",std::sqrt(sq/data.size())},{"peak",peak},{"clip_samples",double(clipping)},{"dsp_seconds",cpu},{"realtime_cpu_percent",100*cpu/(double(frames)/rate)},{"worst_block_ms",1000*worst},{"faults",double(dsp.dspFaults())},{"algorithm_ms",st.algorithmMs},{"agc_gain_db",st.inputAgcGainDb},{"events",events}};std::cout<<QJsonDocument(result).toJson(QJsonDocument::Compact).constData()<<"\n";

 return dsp.dspFaults()?8:0;
}
