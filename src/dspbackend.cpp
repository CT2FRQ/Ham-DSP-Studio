#include "dspbackend.h"
#include <algorithm>
QString DspBackend::name(Mode mode) {
    switch(mode){
    case Mode::Bypass:return QStringLiteral("BYPASS");
    case Mode::NR1:return QStringLiteral("NR");
    case Mode::NR2:return QStringLiteral("NR2");
    case Mode::NR3:return QStringLiteral("NR3");
    case Mode::NR4:return QStringLiteral("NR4");
    case Mode::NR5:return QStringLiteral("NR5");
    case Mode::NR6:return QStringLiteral("NR5+"); // keys and ids stay "nr6"
    }
    return QStringLiteral("DESCONHECIDO");
}
bool DspBackend::modeReady(Mode m) const noexcept {
    if(m==Mode::Bypass)return true;
    if(m==Mode::NR3)return rn3_.loaded();
    if(m==Mode::NR4)return nr4_.loaded();
    return wdsp_.loaded();
}
unsigned DspBackend::latencyFrames() const noexcept {
    switch(activeMode()){
    case Mode::NR3:return rn3_.latencyFrames();
    case Mode::NR4:return nr4_.latencyFrames();
    case Mode::Bypass:return 0;
    default:return wdspLatency_.load(); // algorithm-reported, not round-trip measured
    }
}
bool DspBackend::prepare(const std::string& wdspPath,const std::string& rnPath,
                         const std::string& specPath,int rate) {
    shutdown();extraDirty_.fetch_or(configuredMask_);setupError_.clear();failures_.store(0);
    workerAnrRevision_=workerNr2Revision_=workerNr4Revision_=-1;
    if(!wdspPath.empty()&&!wdsp_.open(wdspPath,rate,256))setupError_="WDSP: "+wdsp_.lastError();
    if(!rnPath.empty()&&!rn3_.open(rnPath,rate,rnModelPath_))setupError_="RNNoise: "+rn3_.lastError();
    if(!specPath.empty()&&!nr4_.open(specPath,rate))setupError_="libspecbleach: "+nr4_.lastError();
    const auto wanted=requestedMode();
    stereoParallel_=wdsp_.parallelReady();
    if(!modeReady(wanted)){
        if(wanted==Mode::NR3)setupError_="NR3 requer RNNoise e entrada a 48000 Hz. " + rn3_.lastError();
        else if(wanted==Mode::NR4)setupError_="NR4 requer libspecbleach v0.4.1. " + nr4_.lastError();
        else if(wanted!=Mode::Bypass)setupError_="NR / NR2 / NR5 requerem a DLL WDSP 2.11 real. " + wdsp_.lastError();
        return false;
    }
    return true;
}
void DspBackend::shutdown() noexcept {
    stereoParallel_=false;
    wdspLatency_=0;rn3_.close();nr4_.close();wdsp_.close();activeMode_.store(0);
    transitionMode_=0;fadeIn_=false;workerNr5Revision_=-1;
    workerModel_=-1;workerNr6Revision_=-1;workerAnrRevision_=workerNr2Revision_=workerNr4Revision_=-1;
}
void DspBackend::processCore(float* stereo,unsigned frames,Mode asked) noexcept {
    const int model=asked==Mode::NR6?nr6Model_.load():requestedModel_.load(std::memory_order_relaxed);
    const auto previous=activeMode();
    if(asked==Mode::Bypass){
        if(wdsp_.loaded() && previous!=Mode::Bypass && previous!=Mode::NR3 && previous!=Mode::NR4)
            wdsp_.setMode(WdspBridge::Mode::Bypass);
        activeMode_.store(0,std::memory_order_release);return;
    }
    if(!modeReady(asked)){
        if(wdsp_.loaded() && previous!=Mode::NR3 && previous!=Mode::NR4)
            wdsp_.setMode(WdspBridge::Mode::Bypass);
        activeMode_.store(0,std::memory_order_release);return;
    }
    if(asked==Mode::NR3 || asked==Mode::NR4){
        if(wdsp_.loaded() && previous!=Mode::Bypass && previous!=Mode::NR3 && previous!=Mode::NR4)
            wdsp_.setMode(WdspBridge::Mode::Bypass);
        bool ok=false;
        if(asked==Mode::NR3){rn3_.setInputGainDb(rnInputDb_.load());ok=rn3_.process(stereo,frames,std::clamp(nr3Mix_.load(),0,100)*0.01f);}
        else {
            const auto revision=nr4Revision_.load(std::memory_order_acquire);
            if(revision!=workerNr4Revision_){
                if(nr4_.setParameters(nr4Values_[0].load(),nr4Values_[1].load(),nr4Values_[2].load(),nr4Values_[3].load(),static_cast<int>(nr4Values_[4].load())))workerNr4Revision_=revision;
                else failures_.fetch_add(1);
            }
            ok=nr4_.process(stereo,frames,std::clamp(nr4Mix_.load(),0,100)*0.01f);
        }
        if(!ok){failures_.fetch_add(1);activeMode_.store(0);}
        else activeMode_.store(static_cast<int>(asked),std::memory_order_release);
        return;
    }
    if(static_cast<int>(asked)!=static_cast<int>(previous) || ((asked==Mode::NR5||asked==Mode::NR6) && workerModel_!=model)){
        if(!wdsp_.setMode(static_cast<WdspBridge::Mode>(asked),model)){
            activeMode_.store(0);failures_.fetch_add(1);return;
        }
        extraDirty_.fetch_or(configuredMask_);
        workerNr5Revision_=workerNr6Revision_=-1;workerModel_=model;wdspLatency_=wdsp_.latencyFrames();
        activeMode_.store(static_cast<int>(asked),std::memory_order_release);
    }
    if(asked==Mode::NR1){
        const int rev=anrRevision_.load(std::memory_order_acquire);
        if(rev!=workerAnrRevision_){
            if(wdsp_.setAnrValues(anrTaps_.load(),anrDelay_.load(),
                anrGainMicro_.load()*1.0e-6,anrLeakMilli_.load()*1.0e-3))workerAnrRevision_=rev;
        }
    }
    if(asked==Mode::NR2){
        const int rev=nr2Revision_.load(std::memory_order_acquire);
        if(rev!=workerNr2Revision_ && wdsp_.setEmnrAe(nr2Ae_.load()!=0) && wdsp_.setEmnrMethods(nr2Gain_.load(),nr2Npe_.load()))workerNr2Revision_=rev;
    }
    const uint64_t dirty=extraDirty_.exchange(0,std::memory_order_acquire);
    for(int id=0;id<64;id++)if(dirty&(uint64_t(1)<<id)){
        if(!wdsp_.setParameter(id,extra_[id].load()))failures_.fetch_add(1);
        configuredMask_|=uint64_t(1)<<id;
    }
    if(dirty&((uint64_t(1)<<20)|(uint64_t(1)<<21)))wdspLatency_=wdsp_.latencyFrames(); // NR2+ changes the NR2 delay
    if(asked==Mode::NR5){
        const int rev=nr5Revision_.load();
        if(rev!=workerNr5Revision_ || (dirty & UINT64_C(0x3fc0000000))){
            // Registry parameters 30..36 are the original NR5 controls; 37 is the network memory.
            // Reapply them after coming from NR6, even if their values did not change.
            bool ok=true;
            for(int id=30;id<=37;id++)ok=wdsp_.setParameter(id,(configuredMask_&(UINT64_C(1)<<id))?extra_[id].load():id==30?nr5Floor_.load():nr5Advanced_[id-31].load())&&ok;
            if(ok)workerNr5Revision_=rev;else failures_.fetch_add(1);
        }
    }
    if(asked==Mode::NR6){
        const int rev=nr6Revision_.load();
        if(rev!=workerNr6Revision_ || dirty){
            bool ok=true;
            for(int id=30;id<=37;id++)ok=wdsp_.setParameter(id,nr6Values_[id-30].load())&&ok;
            for(int id=50;id<=61;id++)ok=wdsp_.setParameter(id,nr6Values_[id-30].load())&&ok;
            if(ok)workerNr6Revision_=rev;else failures_.fetch_add(1);
        }
    }
    if(!wdsp_.process(stereo,frames))failures_.fetch_add(1,std::memory_order_relaxed);
}

// Deliberate short fade-out/fade-in, rather than discontinuous filter switching.
// A small level dip and algorithm priming remain; this is not latency-aligned crossfade.
void DspBackend::process(float* data,unsigned frames) noexcept {
 if(!data||frames==0||frames>4096)return;
 const int requested=requestedMode_.load();
 const bool change=requested!=transitionMode_;
 if(change){
    processCore(data,frames,static_cast<Mode>(transitionMode_));
    for(unsigned i=0;i<frames;i++)for(int c=0;c<2;c++)data[2*i+c]*=1.f-float(i+1)/frames;
    transitionMode_=requested;fadeIn_=true;return;
 }
 processCore(data,frames,static_cast<Mode>(requested));
 if(fadeIn_){for(unsigned i=0;i<frames;i++)for(int c=0;c<2;c++)data[2*i+c]*=float(i+1)/frames;fadeIn_=false;}
}
