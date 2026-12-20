#include "audioengine.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <chrono>
#include <thread>
#include <fstream>
#include <iostream>
#include <cmath>
static void w16(std::ostream& s,unsigned x){char b[]={char(x),char(x>>8)};s.write(b,2);}static void w32(std::ostream& s,unsigned x){w16(s,x);w16(s,x>>16);}
int main(int argc,char** argv){QCoreApplication app(argc,argv);bool live=argc>1&&std::string(argv[1])=="--live";int base=live?2:1;if(argc<base+2)return 2;QDir dir(QString::fromLocal8Bit(argv[base]));auto engine=std::make_unique<AudioEngine>();auto& e=*engine;
 e.setWdspPath(dir.filePath("wdsp.dll").toStdString());e.setRnnoisePath(dir.filePath("rnnoise.dll").toStdString());e.setSpecbleachPath(dir.filePath("specbleach.dll").toStdString());e.setBandwidth(0);e.setNr5Model(1);e.setMode(DspBackend::Mode::Bypass);if(live){e.setOutputGainDb(-35);e.setMonoInput(true);}
 if(live){if(argc<5||!e.start(std::stoi(argv[3]),std::stoi(argv[4]),48000,256,1024)){std::cerr<<e.lastError();return 3;}}else if(!e.prepareOffline(48000)){std::cerr<<e.lastError();return 3;}
 AgcConfig gc;AutoNrConfig ac;ac.weak=5;ac.strong=2;QJsonArray states;std::vector<float> rendered;double peak=0;uint64_t clips=0;int phase=-1;unsigned long index=0;bool ok=true;
 for(int block=0;block<2250;block++){int p=block/187;if(p>11)p=11;if(p!=phase){phase=p;
  switch(phase){case 1:gc.enabled=true;e.setInputAgc(gc);break;case 2:gc.position=0;e.setInputAgc(gc);break;case 3:gc.enabled=false;e.setInputAgc(gc);break;case 4:ac.enabled=true;e.setAutoNr(ac);break;case 5:e.forceBypass();break;case 6:e.setAutoSuspended(false);break;case 7:gc.enabled=true;gc.position=1;e.setInputAgc(gc);break;case 8:e.setBandwidth(2900);break;case 9:ac.enabled=false;e.setAutoNr(ac);e.setMode(DspBackend::Mode::NR3);break;case 10:e.setMode(DspBackend::Mode::NR4);break;case 11:gc.attack=2;e.setInputAgc(gc);e.setNr5Model(3);e.setMode(DspBackend::Mode::NR5);break;}
 }
 if(live){std::this_thread::sleep_for(std::chrono::microseconds(5333));if(!e.running()||!e.streamsHealthy())return 4;}else{float data[512];for(int i=0;i<256;i++,index++){float x=float(0.20*std::sin(2*3.141592653589793*1000*index/48000));data[2*i]=x;data[2*i+1]=x*0.5f;}e.processOfflineBlock(data,256);for(auto x:data){if(!std::isfinite(x))return 5;peak=std::max(peak,std::abs(double(x)));clips+=std::abs(x)>=1;rendered.push_back(x);}}
 if(block%187==186||block==2249){auto s=e.stats();bool autoExpected=phase>=4&&phase<=8;bool enabledExpected=phase==1||phase==2||phase>=7;
  ok&=s.autoConfigured==autoExpected&&s.agcEnabled==enabledExpected&&e.dspFaults()==0;
  if(phase==2)ok&=s.agcPosition==0;if(phase==5)ok&=s.autoSuspended&&s.activeMode==0;if(phase==6)ok&=!s.autoSuspended&&(s.activeMode==2||s.activeMode==5);
  if(phase==9)ok&=s.activeMode==3;if(phase==10)ok&=s.activeMode==4;if(phase==11)ok&=s.activeMode==5;
  states.append(QJsonObject{{"phase",phase},{"active",s.activeMode},{"auto",s.autoConfigured},{"paused",s.autoSuspended},{"agc",s.agcEnabled},{"position",s.agcPosition},{"algorithm_ms",s.algorithmMs},{"xrun",double(s.outputUnderflowCallbacks+s.portAudioInputOverflowCallbacks+s.portAudioOutputUnderflowCallbacks)},{"faults",double(e.dspFaults())}});
 }}
 if(!live){std::ofstream out(argv[2],std::ios::binary);out.write("RIFF",4);w32(out,36+unsigned(rendered.size()*2));out.write("WAVEfmt ",8);w32(out,16);w16(out,1);w16(out,2);w32(out,48000);w32(out,192000);w16(out,4);w16(out,16);out.write("data",4);w32(out,unsigned(rendered.size()*2));for(auto v:rendered)w16(out,uint16_t(int16_t(std::clamp(v,-1.f,32767.f/32768)*32768)));}
 auto finalStats=e.stats();if(live){clips=finalStats.outputClipSamples;peak=finalStats.outputPeak;}e.stop();std::cout<<QJsonDocument(QJsonObject{{"status",ok?"PASS":"FAIL"},{"live",live},{"peak",peak},{"clip_samples",double(clips)},{"states",states}}).toJson(QJsonDocument::Compact).constData()<<"\n";return ok?0:6;}
