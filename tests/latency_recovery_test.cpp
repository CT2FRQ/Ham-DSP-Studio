#include "audioengine.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

struct AudioTestAccess {
 static void queued(AudioEngine& a){a.processQueuedBlock();}
 static void input(AudioEngine& a,unsigned count,uint64_t first=0){for(unsigned i=0;i<count;i++)a.incoming_.push({.1f,-.2f,first+i});}
 static void output(AudioEngine& a,unsigned count){for(unsigned i=0;i<count;i++)a.outgoing_.push({.2f,-.3f,i});}
 static std::vector<StereoFrame> drain(AudioEngine& a){std::vector<StereoFrame> out;StereoFrame f;while(a.outgoing_.pop(f))out.push_back(f);return out;}
 static void play(AudioEngine& a,float* out){AudioEngine::outputCallback(nullptr,out,256,nullptr,0,&a);}
 static unsigned target(AudioEngine& a){return unsigned(a.recoveryTarget());}
 static size_t queuedInput(AudioEngine& a){return a.incoming_.available();}
 static size_t queuedOutput(AudioEngine& a){return a.outgoing_.available();}
 static uint64_t lastSource(AudioEngine& a){return a.lastDelivered_.source;}
 static void gap(AudioEngine& a){a.lastDelivered_={.1f,-.1f,100};for(unsigned i=0;i<256;i++)a.outgoing_.push({.2f,-.3f,5000+i});}
 static void timing(AudioEngine& a,double seconds){a.recordWorkerTime(seconds);}
 static void worker(AudioEngine& a){a.running_=true;a.worker_=std::thread([&a]{a.workerLoop();});}
};
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);if(argc<3)return 2;QDir dll(QString::fromLocal8Bit(argv[1]));QString out=QString::fromLocal8Bit(argv[2]);QDir().mkpath(out);QJsonArray checks;bool pass=true;
 auto check=[&](QString name,bool ok){checks.append(QJsonObject{{"name",name},{"passed",ok}});pass&=ok;std::cout<<(ok?"PASS ":"FAIL ")<<name.toStdString()<<std::endl;};
 auto setup=[&](AudioEngine& a){a.setWdspPath(dll.filePath("wdsp.dll").toStdString());a.setRnnoisePath(dll.filePath("rnnoise.dll").toStdString());a.setSpecbleachPath(dll.filePath("specbleach.dll").toStdString());return a.prepareOffline(48000);};
 {
  auto engine=std::make_unique<AudioEngine>();auto& a=*engine;bool prepared=setup(a);check("Recovery test uses the real prepared AudioEngine",prepared);
  check("Recovery harness loaded the real WDSP and AGC DLL",a.wdspReady()&&a.agcReady());
  if(prepared){
   AudioTestAccess::input(a,16000);AudioTestAccess::queued(a);auto first=AudioTestAccess::drain(a);
   unsigned removed=16000-AudioTestAccess::target(a);check("A near-full input queue is reduced to its configured target",a.stats().recoveredInputFrames==removed&&AudioTestAccess::queuedInput(a)==AudioTestAccess::target(a)-256);
   unsigned delay=unsigned(std::llround(a.stats().algorithmMs*48))-256;
   bool correct=true;std::vector<StereoFrame> delivered=first;
   for(int b=0;b<2;b++){AudioTestAccess::queued(a);auto block=AudioTestAccess::drain(a);delivered.insert(delivered.end(),block.begin(),block.end());}
   for(size_t i=0;i<delivered.size();i++){uint64_t expected=i<delay?UINT64_MAX:removed+i-delay;correct&=delivered[i].source==expected;}
   check("Recording source IDs remain aligned across discarded input",correct);
   for(int i=0;i<16;i++){AudioTestAccess::timing(a,.016);AudioTestAccess::timing(a,.00002);AudioTestAccess::timing(a,.00002);}
   // The 250 ms window ends at a whole audio block, possibly in the middle
   // of a three-block inference cycle. It must still show the sustained load.
   check("Average catches overload hidden between cheap inference blocks",a.stats().dspCpuPercent>100&&a.stats().dspCpuPercent<105&&a.stats().dspLastBlockMs<.1&&a.stats().dspPeakBlockMs>=16);
  }
 }
 {
  auto engine=std::make_unique<AudioEngine>();auto& a=*engine;check("Output recovery engine prepares",setup(a));AudioTestAccess::output(a,12000);std::array<float,512> played{};AudioTestAccess::play(a,played.data());
  check("Old output backlog is discarded by the output consumer",a.stats().recoveredOutputFrames==12000-AudioTestAccess::target(a)&&AudioTestAccess::queuedOutput(a)==AudioTestAccess::target(a)-256);
  check("Recovery crossfade stays finite and reaches independent stereo levels",std::all_of(played.begin(),played.end(),[](float v){return std::isfinite(v)&&std::abs(v)<=.31f;})&&std::abs(played[510]-.2f)<1e-6&&std::abs(played[511]+.3f)<1e-6);
  check("Output recovery keeps the new frame's recording source ID",AudioTestAccess::lastSource(a)==12000-AudioTestAccess::target(a)+255);
  AudioTestAccess::drain(a);AudioTestAccess::gap(a);AudioTestAccess::play(a,played.data());
  check("An input source discontinuity is smoothed when it reaches playback",std::abs(played[0]-.1f)<1e-6&&std::abs(played[1]+.1f)<1e-6&&std::abs(played[510]-.2f)<1e-6&&std::abs(played[511]+.3f)<1e-6);
 }
 {
  auto engine=std::make_unique<AudioEngine>();auto& a=*engine;bool prepared=setup(a);check("Backpressure engine prepares",prepared);
  if(prepared){AudioTestAccess::output(a,16384);AudioTestAccess::input(a,2048);AudioTestAccess::worker(a);std::this_thread::sleep_for(std::chrono::milliseconds(20));check("Worker does not consume input into a full output queue",AudioTestAccess::queuedInput(a)==2048&&a.stats().lostOutputFrames==0);std::array<float,512> played{};AudioTestAccess::play(a,played.data());auto until=std::chrono::steady_clock::now()+std::chrono::seconds(2);while(AudioTestAccess::queuedInput(a)==2048&&std::chrono::steady_clock::now()<until)std::this_thread::sleep_for(std::chrono::milliseconds(1));check("Worker resumes after the output consumer recovers space",AudioTestAccess::queuedInput(a)<2048);a.stop();}
 }
 {
  SpscFrames queue(512);std::atomic<bool> finished=false;std::thread producer([&]{for(uint64_t i=0;i<200000;i++){while(!queue.push({float(i),-float(i),i}))std::this_thread::yield();}finished=true;});
  uint64_t read=0,discarded=0,last=0;bool ordered=true,first=true;while(!finished||queue.available()){auto available=queue.available();if(available>128)discarded+=queue.discardOldest(available-64);StereoFrame f;if(queue.pop(f)){ordered&=first||f.source>last;ordered&=f.l==float(f.source)&&f.r==-float(f.source);first=false;last=f.source;read++;}else std::this_thread::yield();}producer.join();check("Concurrent SPSC discard preserves ordering and accounts for every frame",ordered&&read+discarded==200000);
 }
 QSaveFile file(out+"/latency-recovery.json");if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument(QJsonObject{{"status",pass?"PASS":"FAIL"},{"checks",checks},{"physical_devices_tested",false}}).toJson());file.commit();}return pass?0:1;
}
