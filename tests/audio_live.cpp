#include "audioengine.h"
#include <QCoreApplication>
#include <QDir>
#include <iostream>
#include <thread>
#include <chrono>
#include <algorithm>
int main(int argc,char** argv){QCoreApplication app(argc,argv);auto engine=std::make_unique<AudioEngine>();auto& audio=*engine;
 for(const auto& d:audio.devices())std::cout<<"DEVICE "<<d.index<<" | "<<d.host<<" | "<<d.name<<" | IN "<<d.inChannels<<" OUT "<<d.outChannels<<'\n';
 if(argc<3)return audio.ready()?0:1;
 const int in=std::stoi(argv[1]),out=std::stoi(argv[2]);const int buffer=argc>3?std::stoi(argv[3]):256;const int prefill=argc>4?std::stoi(argv[4]):1024;
 QDir dir(QCoreApplication::applicationDirPath());if(!dir.exists("wdsp.dll")){QDir portable(dir.filePath("../../Ham-DSP-Studio"));if(portable.exists("wdsp.dll"))dir=portable;}audio.setWdspPath(dir.filePath("wdsp.dll").toUtf8().toStdString());audio.setRnnoisePath(dir.filePath("rnnoise.dll").toUtf8().toStdString());audio.setSpecbleachPath(dir.filePath("specbleach.dll").toUtf8().toStdString());audio.setOutputGainDb(-24);audio.setNr5Model(1);
 const int rate=argc>5?std::stoi(argv[5]):48000;AutoNrConfig ac;ac.enabled=argc>6&&std::stoi(argv[6]);audio.setAutoNr(ac);AgcConfig gc;gc.enabled=argc>7&&std::stoi(argv[7]);audio.setInputAgc(gc);audio.setMonoInput(argc>8&&std::stoi(argv[8]));if(rate==16000)audio.setBandwidth(2900);
 if(!audio.start(in,out,rate,buffer,prefill)){std::cerr<<audio.lastError();return 2;}
 std::this_thread::sleep_for(std::chrono::seconds(1));audio.resetCounters();
 std::cout<<"buffer,requestedMode,activeMode,dspMeanPercent,dspMaxPercent,callbackInputPercent,callbackOutputPercent,inputPeak,outputPeak,estimatedMs,driverInputMs,driverOutputMs,queueMs,xrunTotal,dspFaults,starvation,paInputOverflow,paOutputUnderflow,lostFrames,agcGainDb,detectorDbfs\n";
 for(int m=0;m<6;m++){
   if(m==3&&rate!=48000)continue;
   audio.setMode(static_cast<DspBackend::Mode>(m));double sum=0,max=0;AudioStats s;
   for(int k=0;k<30;k++){std::this_thread::sleep_for(std::chrono::milliseconds(50));s=audio.stats();sum+=s.dspCpuPercent;max=std::max(max,s.dspCpuPercent);if(!audio.streamsHealthy()){std::cerr<<"Stream failed";audio.stop();return 3;}}
   std::cout<<buffer<<','<<m<<','<<int(audio.activeMode())<<','<<sum/30<<','<<max<<','<<s.inputCpuPercent<<','<<s.outputCpuPercent<<','<<s.inputPeak<<','<<s.outputPeak<<','<<s.estimateLatencyMs<<','<<s.driverInputMs<<','<<s.driverOutputMs<<','<<s.inputRingMs+s.outputRingMs<<','<<s.outputUnderflowCallbacks+s.portAudioInputOverflowCallbacks+s.portAudioOutputUnderflowCallbacks<<','<<audio.dspFaults()<<','<<s.outputUnderflowCallbacks<<','<<s.portAudioInputOverflowCallbacks<<','<<s.portAudioOutputUnderflowCallbacks<<','<<s.lostInputFrames<<','<<s.inputAgcGainDb<<','<<s.detectorDbfs<<'\n';
 }
 audio.stop();return 0;}
