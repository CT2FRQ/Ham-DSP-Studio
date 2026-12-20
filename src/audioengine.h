#pragma once
#include <portaudio.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include "dspbackend.h"
#include "rxleveler.h"
#include "outputgate.h"
#include "inputcontrol.h"
#include "agcbridge.h"
#include "audiomonitor.h"
#include "audiorecorder.h"
#include "recordingalignment.h"
#include "audiotimeline.h"
#include "clocksync.h"
#include "notch.h"
#include "ssbtune.h"
#include "impulseblanker.h"
#include "wdspbridge.h"

struct AudioDevice {
    int index = paNoDevice;
    std::string name;
    std::string host;
    int inChannels = 0;
    int outChannels = 0;
    double defaultSampleRate = 0;
};

struct AudioStats {
    double clockPpm=0;bool clockLocked=false,clockActive=false;
    bool nr5StereoParallelReady=false;
    double dspLastBlockMs=0,dspPeakBlockMs=0,dspInFlightMs=0;
    uint64_t recoveredInputFrames=0,recoveredOutputFrames=0,lostOutputFrames=0;
    double inputPeak = 0;
    double outputPeak = 0;
    double portAudioInputCpuPercent = 0,portAudioOutputCpuPercent = 0;
    double inputCpuPercent = 0;
    double outputCpuPercent = 0;
    double dspCpuPercent = 0;
    double estimateLatencyMs = 0;
    double driverInputMs = 0;
    double driverOutputMs = 0;
    double algorithmMs = 0;
    double inputRingMs = 0;
    double outputRingMs = 0;
    double gateGainDb=0,autoLowerDbfs=-28;int noiseAcquisition=0;bool gateEnabled=false,gateOpen=true;
    double agcEffectiveReleaseMs=250,agcEffectiveMaxDb=0;int agcStrategy=0;
    double levelerInputDbfs=-120;
    double levelerGainDb = 0, inputAgcGainDb=0, detectorDbfs=-120,noiseDbfs=-120,autoThresholdDbfs=-24,signalDbfs=-120;
    bool autoStrong=false,autoConfigured=false,autoSuspended=false,agcEnabled=false,agcReady=false;int activeMode=0,agcPosition=1;double bandwidthHz=10000;uint64_t inputOverSamples=0,outputClipSamples=0;
    unsigned prefillFrames = 0;
    uint64_t lostInputFrames = 0;
    uint64_t outputUnderflowCallbacks = 0;
    uint64_t portAudioInputOverflowCallbacks = 0;
    uint64_t portAudioOutputUnderflowCallbacks = 0;
};

struct StereoFrame { float l=0.0f, r=0.0f;uint64_t source=UINT64_MAX; };

// Buffer SPSC fixo, lock-free, pré-alocado; NÃO aloca memória em callbacks.
class SpscFrames {
public:
    explicit SpscFrames(size_t capacity = 16384);
    void clear() noexcept;
    bool push(StereoFrame f) noexcept;
    bool pop(StereoFrame& f) noexcept;
    size_t discardOldest(size_t frames) noexcept; // Consumer thread only.
    size_t available() const noexcept;
    size_t capacity() const noexcept { return capacity_; }
private:
    const size_t capacity_;
    std::vector<StereoFrame> data_;
    std::atomic<uint64_t> read_{0}, written_{0};
};

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool ready() const noexcept { return initialized_; }
    std::string lastError() const;
    std::vector<AudioDevice> devices() const;
    bool start(int inputDevice, int outputDevice, int sampleRate, unsigned bufferFrames, unsigned prefillFrames=1024);
    void stop() noexcept;
    // Same worker pipeline for reproducible offline WAV validation, no device stream.
    bool prepareOffline(int sampleRate);
    void processOfflineBlock(float*,unsigned) noexcept;
    void resetCounters() noexcept;
    bool running() const noexcept { return running_.load(std::memory_order_acquire); }
    void setInputGainDb(double db) noexcept;
    void setOutputGainDb(double db) noexcept;
    void setMonoInput(bool enabled) noexcept {monoInput_.store(enabled);processor_.setWdspParameter(45,enabled?1:0);secondary_.setWdspParameter(45,enabled?1:0);}
    void setMonoOutput(bool enabled) noexcept {monoOutput_.store(enabled);}
    void setRxLevelerEnabled(bool enabled) noexcept {levelerEnabled_.store(enabled);}
    void setRxLevelerTarget(int db) noexcept {levelerTarget_.store(db);}
    void setRxLevelerMaxBoost(int db) noexcept {levelerBoost_.store(db);}
    void setRxLevelerGate(int db) noexcept {levelerGate_.store(db);}
    void setRxLevelerAttack(int ms) noexcept {levelerAttack_.store(ms);}
    void setRxLevelerRelease(int ms) noexcept {levelerRelease_.store(ms);}
    void setRxLevelerHang(int ms) noexcept {levelerHang_.store(ms);}
    void setWdspPath(std::string path) { if(!running())wdspPath_=std::move(path); }
    void setRnnoisePath(std::string path) { if(!running())rnPath_=std::move(path); }
    void setSpecbleachPath(std::string path) { if(!running())specPath_=std::move(path); }
    void setMode(DspBackend::Mode m) noexcept {manualMode_=int(m);}
    void setAutoSuspended(bool suspended)noexcept{autoSuspended_=suspended;}
    void relearnNoise()noexcept{noiseRevision_.fetch_add(1);}
    void setOutputGate(const OutputGateConfig& c)noexcept{gateThreshold_=c.threshold;gateHysteresis_=c.hysteresis;gateHold_=c.holdMs;gateAttack_=c.attackMs;gateRelease_=c.releaseMs;gateDepth_=c.depthDb;gateEnabled_=c.enabled;}
    void setAutoNr(const AutoNrConfig& c) noexcept;
    void forceBypass() noexcept {if(autoEnabled_)autoSuspended_=true;else manualMode_=0;}
    void setInputAgc(const AgcConfig& c) noexcept;
    void setBandwidth(double hz) noexcept {bandwidthHz_=hz;}
    // V27.6 notch before every filter: automatic (WDSP ANF, as in Thetis) and up to 8 manual.
    // V2.7.16: only when something changed. Before, every control in the window sent the ANF values
    // again, and each one restarted its adaptation (a carrier passed at full level for about 1 s).
    void setAutoNotch(bool on,int taps,int delay,double gainMicro,double leakMilli) noexcept {if(anfOn_.load()==on&&anfTaps_.load()==taps&&anfDelay_.load()==delay&&anfGain_.load()==gainMicro&&anfLeak_.load()==leakMilli)return;anfOn_=on;anfTaps_=taps;anfDelay_=delay;anfGain_=gainMicro;anfLeak_=leakMilli;anfRevision_.fetch_add(1);}
    void setManualNotch(int index,double hz,double widthHz) noexcept {notch_.set(index,hz,widthHz);}
    void setManualNotchCount(int n) noexcept {notch_.setCount(n);}
    // V27.7 SSB tuning correction: 0 off, 1 manual, 2 automatic.
    void setSsbTune(int mode,double manualHz,double releaseS=5) noexcept {tune_.setMode(mode);tune_.setManualHz(manualHz);tune_.setReleaseSeconds(releaseS);}
    double ssbTuneApplied() const noexcept {return tune_.appliedHz();}
    double ssbTuneEstimate() const noexcept {return tune_.estimateHz();}
    double ssbTuneConfidence() const noexcept {return tune_.confidence();}
    // V27.8 predictive blanker for repetitive clicks.
    void setBlanker(bool on,double thresholdDb,double widthMs) noexcept {nb_.setEnabled(on);nb_.setThresholdDb(thresholdDb);nb_.setWidthMs(widthMs);}
    const ImpulseBlanker& blanker() const noexcept {return nb_;}
    void setNr6Model(int m)noexcept{processor_.setNr6Model(m);secondary_.setNr6Model(m);}
    void setNr6Parameter(int id,double x)noexcept{processor_.setNr6Parameter(id,x);secondary_.setNr6Parameter(id,x);}
    void setNr5Model(int slot) noexcept {processor_.setModel(slot);secondary_.setModel(slot);}
    void setAnrParams(int taps,int delay,int gainMicro,int leakMilli) noexcept {
        processor_.setAnrParams(taps,delay,gainMicro,leakMilli);secondary_.setAnrParams(taps,delay,gainMicro,leakMilli);
    }
    void setNr2Ae(bool enabled) noexcept {processor_.setNr2Ae(enabled);secondary_.setNr2Ae(enabled);}
    void setNr3Mix(int wet) noexcept {processor_.setNr3Mix(wet);secondary_.setNr3Mix(wet);}
    void setNr4Mix(int wet) noexcept {processor_.setNr4Mix(wet);secondary_.setNr4Mix(wet);}
    void setNr4Reduction(int db) noexcept {processor_.setNr4Reduction(db);secondary_.setNr4Reduction(db);}
    void setNr2Methods(int gain,int npe) noexcept {processor_.setNr2Methods(gain,npe);secondary_.setNr2Methods(gain,npe);}
    void setNr5Floor(int db) noexcept {processor_.setNr5Floor(db);secondary_.setNr5Floor(db);}
    // Pass through NR5 advanced WDSP parameters (ids 31..36). The actual
    // DSP state is updated by DspBackend on its worker thread.
    void setNr5Advanced(int id, double value) noexcept {processor_.setNr5Advanced(id,value);secondary_.setNr5Advanced(id,value);}
    void setWdspParameter(int id,double value) noexcept {processor_.setWdspParameter(id,value);secondary_.setWdspParameter(id,value);}
    void setNr3InputGain(double db) noexcept {processor_.setNr3InputGain(db);secondary_.setNr3InputGain(db);}
    void setNr3ModelPath(std::string path){processor_.setNr3ModelPath(path);secondary_.setNr3ModelPath(path);}
    std::string nr3ModelStatus()const{return processor_.nr3ModelStatus();}
    void setNr4Parameters(double r,double s,double w,double scale,int a) noexcept {processor_.setNr4Parameters(r,s,w,scale,a);secondary_.setNr4Parameters(r,s,w,scale,a);}
    std::vector<float> visualSamples(unsigned count=8192) const;
    std::vector<float> inputVisualSamples(unsigned count=8192,int channel=0)const{return inputMonitor_.snapshot(count,channel);}
    std::vector<float> outputVisualSamples(unsigned count=8192,int channel=0)const{return outputMonitor_.snapshot(count,channel);}
    bool agcReady()const noexcept{return agcReady_.load();}
    int sampleRate() const noexcept {return sampleRate_;}
    bool streamsHealthy() const noexcept {return !running() || (inStream_&&outStream_&&Pa_IsStreamActive(inStream_)==1&&Pa_IsStreamActive(outStream_)==1);}
    bool rescanDevices();   // audio must be stopped
    static bool sameVirtualCable(const std::string& input,const std::string& output);
    bool streamFailed() const noexcept {return streamFailed_.load();}
    DspBackend::Mode activeMode() const noexcept {return static_cast<DspBackend::Mode>(outputActiveMode_.load());}
    bool wdspReady() const noexcept {return processor_.wdspReady();}
    bool rn3Ready() const noexcept {return processor_.rn3Ready();}
    bool nr4Ready() const noexcept {return processor_.nr4Ready();}
    uint64_t dspFaults() const noexcept {return processor_.faults()+(autoEnabled_.load()?secondary_.faults():0)+controlFaults_.load();}
    void setRecordingSync(bool on)noexcept{recordingSync_=on;}void setWasapiExclusive(bool on)noexcept{wasapiExclusive_=on;}
    // V2.7.15: after start, which streams fell back from WASAPI exclusive to shared (1 = input, 2 = output) and why.
    int exclusiveRefused()const noexcept{return exclusiveRefused_;}std::string exclusiveReason()const{return exclusiveReason_;}
    uint64_t alignmentMisses()const noexcept{return alignmentMisses_;}
    AudioRecorder& recorder()noexcept{return recorder_;}
    AudioStats stats() const noexcept;
    std::array<float,256> scope() const noexcept;
private:
    static int inputCallback(const void* input, void*, unsigned long frames,
       const PaStreamCallbackTimeInfo*, PaStreamCallbackFlags, void*) noexcept;
    static int outputCallback(const void*, void* output, unsigned long frames,
       const PaStreamCallbackTimeInfo*, PaStreamCallbackFlags, void*) noexcept;
    void workerLoop() noexcept;
    void error(const std::string& msg);
    AudioTimeline processingTimeline_;
    std::atomic<uint64_t> recoveredInput_{0},recoveredOutput_{0},lostOutput_{0},workerStartedNs_{0};
    std::atomic<double> lastDspBlockMs_{0},peakDspBlockMs_{0};
    double timingElapsed_=0;unsigned timingFrames_=0;
    StereoFrame lastDelivered_{},recoveryFrom_{};unsigned recoveryRemaining_=0;
    // V26: clock tracking and click-free underrun handling (output callback state).
    ClockTracker clock_;ClockResampler resampler_;std::atomic<bool> clockSync_{false};
    bool rebuffering_=false;unsigned fadeOut_=0,fadeIn_=0,extraPrefill_=0;StereoFrame fadeFrom_{};
    unsigned rampFrames()const noexcept{return unsigned(std::max(1,sampleRate_/200));}
    size_t rebufferTarget()const noexcept{return std::min<size_t>({outgoing_.capacity()/2,recoveryTrigger()*2/3,size_t(std::max(512u,prefillFrames_))+extraPrefill_});}
    void* wake_=nullptr;void wakeWorker()noexcept;void waitForWork()noexcept;
    size_t recoveryTarget()const noexcept;
    size_t recoveryTrigger()const noexcept;
    void recoverInputBacklog()noexcept;
    void recordWorkerTime(double seconds)noexcept;
    bool initialized_ = false;
    PaStream* inStream_ = nullptr;
    PaStream* outStream_ = nullptr;
    std::atomic<bool> running_{false};
    std::thread worker_;
    SpscFrames incoming_, outgoing_;
    DspBackend processor_,secondary_;
    NotchBank notch_;SsbTune tune_;ImpulseBlanker nb_;WdspBridge anf_;std::atomic<bool> anfOn_{false};std::atomic<int> anfTaps_{64},anfDelay_{50},anfRevision_{0};std::atomic<double> anfGain_{100},anfLeak_{100};int workerAnf_=-1;
    LiveAgcStage preAgc_,postAgc_;LiveBandwidth bandwidth_;AutoNrDetector detector_;StereoDelay alignWeak_,alignStrong_,alignDry_;
    AudioMonitorRing inputMonitor_,outputMonitor_;
    AudioRecorder recorder_;RecordingAlignment alignment_;uint64_t sourceCounter_=0;std::atomic<uint64_t> sourceCounterSnapshot_{0};std::atomic<bool> recordingSync_{true},wasapiExclusive_{false};std::atomic<uint64_t> alignmentMisses_{0};
 void processQueuedBlock()noexcept;friend struct AudioTestAccess;
    std::atomic<bool> autoEnabled_{false},autoSuspended_{false},agcEnabled_{false},agcReady_{false},autoStrong_{false};
    std::atomic<int> manualMode_{0},outputActiveMode_{0};std::atomic<double> actualBandwidth_{10000};
    std::atomic<int> autoWeak_{5},autoLoud_{2},autoMethod_{0},agcPosition_{1};
    std::atomic<double> autoMargin_{10},autoNoiseMs_{3000},autoSmoothing_{20},autoThreshold_{-24},autoHysteresis_{4},autoAttack_{25},autoRelease_{350},autoFade_{40},autoSnr_{15},signalDb_{-120};
    std::atomic<double> agcEffectiveRelease_{250},agcEffectiveMax_{0};
    std::atomic<int> agcStrategy_{0};std::atomic<double> agcTop_{0};
    std::atomic<double> agcSlope_{0},agcHang_{0},agcHangThreshold_{25},agcFixed_{0};
    std::atomic<double> agcTarget_{-18},agcBoost_{0},agcThreshold_{-55},agcAttack_{1},agcRelease_{250};
    std::atomic<double> agcGainDb_{0},detectorDb_{-120},noiseDb_{-120},effectiveThreshold_{-24};std::atomic<unsigned> controlLatency_{0};
    std::atomic<uint64_t> inputOver_{0},outputClip_{0},controlFaults_{0};
    std::atomic<double> bandwidthHz_{10000};double autoMix_=0,autoWet_=1;bool workerAuto_=false;int workerWeak_=-1,workerStrong_=-1;unsigned autoPrime_=0;
    float inputGainCurrent_=1,outputGainCurrent_=1,gainSmooth_=0.995f;
    OutputGate gate_;std::atomic<bool> gateEnabled_{false},gateOpen_{true};
    std::atomic<double> gateThreshold_{-50},gateHysteresis_{4},gateHold_{180},gateAttack_{5},gateRelease_{180},gateDepth_{18},gateGainDb_{0},autoLowerDb_{-28};
    std::atomic<unsigned> noiseRevision_{0};unsigned workerNoiseRevision_=0;std::atomic<int> noiseAcquisition_{0};
    RxLeveler leveler_;
    std::atomic<bool> levelerEnabled_{false};
    std::atomic<int> levelerTarget_{-20}, levelerBoost_{12}, levelerGate_{-52}, levelerAttack_{25}, levelerRelease_{400};
    std::atomic<int> levelerHang_{0};
    std::atomic<float> levelerGainDb_{0},levelerInputDbfs_{-120};
    unsigned prefillFrames_=1024;
    bool timerRaised_=false;
    std::string lastError_;
    int exclusiveRefused_=0;std::string exclusiveReason_;
    std::string wdspPath_,rnPath_,specPath_;
    int inputChannels_ = 2, outputChannels_ = 2, sampleRate_ = 48000;
    unsigned blockFrames_ = 256;
    double baseInputLatency_ = 0, baseOutputLatency_ = 0;
    std::atomic<bool> monoInput_{false},monoOutput_{false};
    std::atomic<float> inputGain_{1.0f}, outputGain_{1.0f};
    std::atomic<float> inputPeak_{0}, outputPeak_{0}, dspCpu_{0}, inputCallbackCpu_{0},outputCallbackCpu_{0};
    std::atomic<uint64_t> lostInput_{0}, outputUnderflows_{0}, paInputOverflow_{0}, paOutputUnderflow_{0};
    std::array<std::atomic<float>,256> scopeSamples_{};
    
    std::atomic<bool> streamFailed_{false};
};
