#include "../src/audiorecorder.h"
#include <cassert>
#include <iostream>
#include <iterator>
static uint32_t read32(const std::vector<unsigned char>& b,int i){return b[i]|uint32_t(b[i+1])<<8|uint32_t(b[i+2])<<16|uint32_t(b[i+3])<<24;}
int main(int argc,char** argv){
 auto directory=std::filesystem::path(argc>1?argv[1]:"recorder-tests");std::filesystem::create_directories(directory);
 const std::string token=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());AudioRecorder rec;unsigned cases=0;
 for(int bits:{16,24})for(int channels:{1,2})for(int mask:{1,2,3}){
  auto stamp="2026-11-15_07-00-00-"+token+"_"+std::to_string(bits)+std::to_string(channels)+std::to_string(mask);
  assert(rec.start(directory,stamp,mask,48000,bits,channels));
  auto feed=[&](int tap,int frames,float l,float r){if(rec.beginTap(tap)){for(int i=0;i<frames;i++)rec.push(tap,l,r);rec.endTap();}};
  feed(0,3000,.2f,.4f);feed(1,3000,-.1f,.3f);rec.pause(true);assert(rec.paused());assert(!rec.beginTap(0)&&!rec.beginTap(1));rec.pause(false);feed(0,4001,.2f,.4f);feed(1,4001,-.1f,.3f);rec.stop();assert(!rec.active()&&rec.fault()==0&&rec.dropped()==0);
  for(int tap=0;tap<2;tap++){if(!(mask&(1<<tap))){assert(rec.frames(tap)==0);continue;}assert(rec.frames(tap)==7001);std::ifstream file(std::filesystem::u8path(rec.path(tap)),std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});assert(read32(bytes,24)==48000&&read32(bytes,40)==7001*channels*(bits/8));assert(bytes.size()==44+read32(bytes,40)+(read32(bytes,40)&1)&&read32(bytes,4)==bytes.size()-8);int32_t sample=bytes[44]|int32_t(bytes[45])<<8;if(bits==24)sample|=int32_t(bytes[46])<<16;if(sample&(1<<(bits-1)))sample-=1<<bits;double expected=channels==1?(tap==0?.3:.1):(tap==0?.2:-.1);assert(std::abs(sample/double(1<<(bits-1))-expected)<.0001);}
  if(mask==3){auto in=std::filesystem::u8path(rec.path(0)).filename().string(),out=std::filesystem::u8path(rec.path(1)).filename().string();assert(in.substr(3)==out.substr(4));}
  // Existing recordings must never be overwritten.
  assert(!rec.start(directory,stamp,mask,48000,bits,channels));++cases;
 }
 // Two callback-like producers, independent clocks and live pause transitions.
 assert(rec.start(directory,"concurrent_"+token,3,32000,24,2));std::atomic<unsigned> accepted[2]{};
 std::thread in([&]{for(int n=0;n<1500;n++){if(rec.beginTap(0)){for(int i=0;i<64;i++)rec.push(0,.1f,.2f);rec.endTap();accepted[0]+=64;}}});
 std::thread out([&]{for(int n=0;n<1500;n++){if(rec.beginTap(1)){for(int i=0;i<64;i++)rec.push(1,-.2f,.1f);rec.endTap();accepted[1]+=64;}}});
 for(int n=0;n<30;n++){rec.pause(true);std::this_thread::yield();rec.pause(false);}in.join();out.join();rec.stop();assert(rec.fault()==0&&rec.dropped()==0&&rec.frames(0)==accepted[0]&&rec.frames(1)==accepted[1]);
 for(int n=0;n<20;n++){assert(rec.start(directory,"tail_"+token+"_"+std::to_string(n),1,48000,24,1));assert(rec.beginTap(0));rec.push(0,.1f,.1f);rec.endTap();rec.stop();assert(rec.frames(0)==1&&rec.fault()==0);assert(std::filesystem::file_size(std::filesystem::u8path(rec.path(0)))==48);}
 {// A crash before Stop must leave a playable WAV: read the file while still recording.
  assert(rec.start(directory,"crash_"+token,1,48000,16,2));auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(2600);unsigned sent=0;
  while(std::chrono::steady_clock::now()<until){if(rec.beginTap(0)){for(int i=0;i<480;i++)rec.push(0,.1f,-.1f);rec.endTap();sent+=480;}std::this_thread::sleep_for(std::chrono::milliseconds(5));}
  std::ifstream file(std::filesystem::u8path(rec.path(0)),std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});const uint32_t data=read32(bytes,40);assert(data>0&&data%4==0&&bytes.size()>=44+data);
  rec.stop();assert(rec.fault()==0&&rec.frames(0)==sent);}
 std::cout<<"PASS "<<cases<<" WAV cases plus concurrent taps/pause/stop and 20 immediate final-frame flushes: IN/OUT/both, PCM16/24, mono/stereo, paired names and no overwrite\n";
}
