#include "audioengine.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <cassert>
#include <chrono>
#include <thread>
#include <cmath>
struct AudioTestAccess {
 static void block(AudioEngine& a,float* input,float* output){AudioEngine::inputCallback(input,nullptr,256,nullptr,0,&a);a.processQueuedBlock();AudioEngine::outputCallback(nullptr,output,256,nullptr,0,&a);}
};
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);if(argc<3)return 2;QDir dll(argv[1]),out(argv[2]);out.mkpath(".");QJsonArray rows;bool pass=true;
 auto record=[&](int format,int layout,bool sync,int bitrate,int rate=48000,int bits=16,int mode=0,int rnModel=0){auto engine=std::make_unique<AudioEngine>();auto& a=*engine;a.setWdspPath(dll.filePath("wdsp.dll").toStdString());a.setRnnoisePath(dll.filePath("rnnoise.dll").toStdString());a.setSpecbleachPath(dll.filePath("specbleach.dll").toStdString());if(rnModel)a.setNr3ModelPath(dll.filePath(rnModel==2?"models/rnnoise_weights_small.bin":"models/rnnoise_weights_large.bin").toStdString());a.setBandwidth(0);a.setMode(static_cast<DspBackend::Mode>(mode));a.setRecordingSync(sync);bool ready=a.prepareOffline(rate);RecordingOptions options;options.format=format;options.bitrate=bitrate;options.paired=layout==4;options.syncSeparate=layout==3&&sync;options.encoderDirectory=std::filesystem::path(dll.absolutePath().toStdWString());QString name=QString("F%1_L%2_S%3_B%4").arg(format).arg(layout).arg(sync).arg(bitrate);if(rate!=48000||bits!=16||mode)name+=QString("_R%1_D%2_NR%3").arg(rate).arg(bits).arg(mode);if(rnModel)name+=QString("_M%1").arg(rnModel);bool opened=ready&&a.recorder().start(std::filesystem::path(out.absolutePath().toStdWString()),name.toStdString(),layout==4?3:layout,rate,bits,2,options);
  if(opened)for(int block=0;block<600;block++){std::array<float,512> in{},output{};for(int i=0;i<256;i++){int n=block*256+i;in[2*i]=float(.25*std::sin(2*3.141592653589793*700*n/rate));in[2*i+1]=float(.13*std::cos(2*3.141592653589793*1150*n/rate));}AudioTestAccess::block(a,in.data(),output.data());if(block%16==0)std::this_thread::sleep_for(std::chrono::milliseconds(1));if(block==200){a.recorder().pause(true);a.recorder().pause(false);}}
  a.recorder().stop();bool ok=opened&&a.recorder().fault()==0&&a.dspFaults()==0&&a.alignmentMisses()==0;pass&=ok;rows.append(QJsonObject{{"case",name},{"passed",ok},{"opened",opened},{"fault",a.recorder().fault()},{"dspFaults",double(a.dspFaults())},{"alignmentMisses",double(a.alignmentMisses())},{"frames0",double(a.recorder().frames(0))},{"frames1",double(a.recorder().frames(1))},{"path0",QString::fromStdString(a.recorder().path(0))},{"path1",QString::fromStdString(a.recorder().path(1))}});
 };
 for(int format=0;format<3;format++)for(int layout=1;layout<=4;layout++)record(format,layout,true,96);record(0,4,false,96);record(0,3,false,96);record(2,4,true,64);record(2,4,true,192);for(int rate:{16000,32000})for(int format:{1,2})record(format,4,true,96,rate);record(1,4,true,96,48000,24);record(0,4,true,96,48000,16,2);record(0,4,true,96,48000,16,5);record(0,4,true,96,48000,16,6);record(0,4,true,96,48000,16,3,2);record(0,4,true,96,48000,16,3,3);
 {AudioRecorder rec;RecordingOptions o;o.maxSeconds=.1;bool open=rec.start(std::filesystem::path(out.absolutePath().toStdWString()),"time_limit",1,48000,16,2,o);if(open&&rec.beginTap(0)){for(int i=0;i<10000;i++)rec.push(0,.1f,.2f);rec.endTap();}std::this_thread::sleep_for(std::chrono::milliseconds(30));rec.stop();bool ok=open&&rec.frames(0)==4800&&rec.fault()==4;pass&=ok;rows.append(QJsonObject{{"case","exact duration limit"},{"passed",ok}});}
 {AudioRecorder rec;RecordingOptions o;o.minFreeBytes=UINT64_MAX;bool open=rec.start(std::filesystem::path(out.absolutePath().toStdWString()),"disk_reserve",1,48000,16,2,o);bool ok=!open&&rec.fault()==5;pass&=ok;rows.append(QJsonObject{{"case","disk reserve prevents start"},{"passed",ok}});}
 {AudioRecorder rec;RecordingOptions o;o.minFreeBytes=64*1024*1024;std::atomic<int> queries{0};o.spaceProbe=[&](const auto&){bool first=queries.fetch_add(1)==0;return std::filesystem::space_info{1024ULL*1024*1024,first?1024ULL*1024*1024:0,first?1024ULL*1024*1024:0};};bool open=rec.start(std::filesystem::path(out.absolutePath().toStdWString()),"disk_during_record",1,48000,16,2,o);if(open&&rec.beginTap(0)){rec.push(0,.2f,.3f);rec.endTap();}std::this_thread::sleep_for(std::chrono::milliseconds(2200));rec.stop();bool ok=open&&rec.fault()==5&&queries.load()>=2&&rec.frames(0)==1;pass&=ok;rows.append(QJsonObject{{"case","periodic disk reserve closes an existing recording"},{"passed",ok}});}
 QFile file(out.filePath("recording-formats.json"));file.open(QIODevice::WriteOnly);file.write(QJsonDocument(QJsonObject{{"status",pass?"PASS":"FAIL"},{"physical_capture",false},{"checks",rows}}).toJson());return pass?0:1;
}
