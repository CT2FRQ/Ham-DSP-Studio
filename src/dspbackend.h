#pragma once
#include <QString>
#include <atomic>
#include <array>
#include <string>
#include "wdspbridge.h"
#include "thirdparty_nr.h"
#include "rnnoiseswap.h"

// All DSP state is mutated by the worker, never by the PortAudio callback.
// Dynamic libraries are opened during start(), before threads are launched.
class DspBackend {
public:
    enum class Mode { Bypass=0, NR1, NR2, NR3, NR4, NR5, NR6 };
    static constexpr int ModeCount=7;
    static QString name(Mode mode);
    void setMode(Mode mode) noexcept {requestedMode_.store(static_cast<int>(mode),std::memory_order_relaxed);}
    void setModel(int model) noexcept {requestedModel_.store(model,std::memory_order_relaxed);}
    void setAnrParams(int taps,int delay,int gainMicro,int leakMilli) noexcept {
        anrTaps_.store(taps);anrDelay_.store(delay);anrGainMicro_.store(gainMicro);
        anrLeakMilli_.store(leakMilli);anrRevision_.fetch_add(1,std::memory_order_release);
    }
    void setNr2Ae(bool enabled) noexcept {nr2Ae_.store(enabled?1:0,std::memory_order_release);nr2Revision_.fetch_add(1,std::memory_order_release);}
    void setNr3Mix(int percent) noexcept {nr3Mix_.store(percent,std::memory_order_release);}
    void setNr4Mix(int percent) noexcept {nr4Mix_.store(percent,std::memory_order_release);}
    void setNr4Reduction(int db) noexcept {nr4Reduction_.store(db,std::memory_order_release);nr4Values_[0]=db;nr4Revision_.fetch_add(1,std::memory_order_release);}
    void setNr2Methods(int gain,int npe) noexcept {nr2Gain_=gain;nr2Npe_=npe;nr2Revision_.fetch_add(1);}
    void setNr6Model(int m)noexcept{nr6Model_=m;}
    void setNr6Parameter(int id,double x)noexcept{if(id>=30&&id<=61){nr6Values_[id-30]=x;nr6Revision_.fetch_add(1);}}
    void setNr5Floor(int db) noexcept {nr5Floor_=db;nr5Revision_.fetch_add(1);}
    void setNr5Advanced(int id,double value) noexcept {
        if(id>=31&&id<=37){nr5Advanced_[id-31].store(value);nr5Revision_.fetch_add(1,std::memory_order_release);}
    }
    void setWdspParameter(int id,double value) noexcept {
        if(id>=0&&id<64){const auto bit=uint64_t(1)<<id;const double before=extra_[id].exchange(value);const auto seen=requestedMask_.fetch_or(bit);if(!(seen&bit)||before!=value)extraDirty_.fetch_or(bit,std::memory_order_release);}
    }
    void setNr3InputGain(double db) noexcept {rnInputDb_=db;}
    void setNr3ModelPath(std::string path){rn3_.requestModel(path);rnModelPath_=std::move(path);}
    void setNr4Parameters(double reduction,double smoothing,double whitening,double rescale,int algorithm) noexcept {
       bool changed=nr4Values_[0].exchange(reduction)!=reduction;changed=(nr4Values_[1].exchange(smoothing)!=smoothing)||changed;changed=(nr4Values_[2].exchange(whitening)!=whitening)||changed;changed=(nr4Values_[3].exchange(rescale)!=rescale)||changed;changed=(nr4Values_[4].exchange(algorithm)!=algorithm)||changed;
       if(changed)nr4Revision_.fetch_add(1);
    }
    Mode requestedMode() const noexcept {return static_cast<Mode>(requestedMode_.load());}
    Mode activeMode() const noexcept {return static_cast<Mode>(activeMode_.load());}
    bool prepare(const std::string& wdspPath,const std::string& rnPath,const std::string& specPath,int rate);
    void shutdown() noexcept;
    bool modeReady(Mode mode) const noexcept;
    bool wdspReady() const noexcept {return wdsp_.loaded();}
    bool stereoParallelReady()const noexcept{return stereoParallel_.load();}
    std::string nr3ModelStatus()const{return rn3_.lastError();}
    bool rn3Ready() const noexcept {return rn3_.loaded();}
    bool nr4Ready() const noexcept {return nr4_.loaded();}
    std::string setupError() const {return setupError_;} // only before worker starts
    uint64_t faults() const noexcept {return failures_.load(std::memory_order_relaxed);}
    unsigned latencyFrames() const noexcept;
    void process(float* interleavedStereo,unsigned frames) noexcept;
private:
    void processCore(float*,unsigned,Mode) noexcept;
    std::array<std::atomic<double>,64> extra_{};
    std::atomic<uint64_t> extraDirty_{0},requestedMask_{0};uint64_t configuredMask_=0;
    std::array<std::atomic<double>,5> nr4Values_{{16,39,0,2,2}};
    std::atomic<double> rnInputDb_{0};std::string rnModelPath_;
    WdspBridge wdsp_;
    std::atomic<bool> stereoParallel_{false};
    RnnoiseSwap rn3_;
    SpecbleachBridge nr4_;
    std::atomic<int> requestedMode_{0},requestedModel_{1},activeMode_{0};
    std::atomic<uint64_t> failures_{0};
    std::atomic<int> nr6Model_{1},nr6Revision_{1};int workerNr6Revision_=-1;
    std::array<std::atomic<double>,32> nr6Values_{{-55,6,1,10,2.25,0,0,3,0,0,0,0,0,0,0,0,0,0,0,0,45,12,120,80,5000,25,2200,0,0,0,100,1}};
    int workerModel_=-1;
    std::atomic<int> anrTaps_{25},anrDelay_{7},anrGainMicro_{145},anrLeakMilli_{13};
    std::atomic<int> anrRevision_{1},nr2Ae_{1},nr2Revision_{1};
    std::atomic<int> nr3Mix_{100},nr4Mix_{100},nr4Reduction_{20},nr4Revision_{1};
    int workerAnrRevision_=-1,workerNr2Revision_=-1,workerNr4Revision_=-1;
    std::atomic<unsigned> wdspLatency_{0};
    std::atomic<int> nr2Gain_{2},nr2Npe_{1},nr5Floor_{-55},nr5Revision_{1};
    std::array<std::atomic<double>,7> nr5Advanced_{{19.0,1.15,10.0,2.25,0.0,0.0,0.0}}; // NR5 = original WDSP: no memory decay;
    int workerNr5Revision_=-1,transitionMode_=0;
    bool fadeIn_=false;
    std::string setupError_;
};
