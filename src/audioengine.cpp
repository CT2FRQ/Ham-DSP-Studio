#include "audioengine.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cctype>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <pa_win_wasapi.h>
#include <windows.h>
#include <mmsystem.h>
#include <avrt.h>
#include <xmmintrin.h>
#endif

SpscFrames::SpscFrames(size_t cap) : capacity_(cap), data_(cap) {}
void SpscFrames::clear() noexcept {
    read_.store(0,std::memory_order_relaxed);
    written_.store(0,std::memory_order_relaxed);
}
size_t SpscFrames::available() const noexcept {
    const auto w=written_.load(std::memory_order_acquire);
    const auto r=read_.load(std::memory_order_acquire);
    return w>=r?std::min(capacity_,static_cast<size_t>(w-r)):0;
}
bool SpscFrames::push(StereoFrame frame) noexcept {
    const auto w=written_.load(std::memory_order_relaxed);
    const auto r=read_.load(std::memory_order_acquire);
    if (w-r>=capacity_) return false;
    data_[static_cast<size_t>(w%capacity_)] = frame;
    written_.store(w+1,std::memory_order_release);
    return true;
}
bool SpscFrames::pop(StereoFrame& frame) noexcept {
    const auto r=read_.load(std::memory_order_relaxed);
    const auto w=written_.load(std::memory_order_acquire);
    if (r==w) return false;
    frame=data_[static_cast<size_t>(r%capacity_)];
    read_.store(r+1,std::memory_order_release);
    return true;
}
AudioEngine::AudioEngine() : incoming_(16384), outgoing_(16384) {
    for (auto& s : scopeSamples_) s.store(0,std::memory_order_relaxed);
    const PaError err=Pa_Initialize();
    initialized_=(err==paNoError);
    if(!initialized_) error(Pa_GetErrorText(err));
}
size_t SpscFrames::discardOldest(size_t count)noexcept{
    auto r=read_.load(std::memory_order_relaxed),w=written_.load(std::memory_order_acquire);
    auto n=std::min<uint64_t>(count,w-r);read_.store(r+n,std::memory_order_release);return size_t(n);
}
size_t AudioEngine::recoveryTarget()const noexcept{
    return std::min<size_t>(incoming_.capacity()/2,std::max<size_t>({768,prefillFrames_,size_t(blockFrames_)*2}));
}
size_t AudioEngine::recoveryTrigger()const noexcept{
    return std::min<size_t>(incoming_.capacity()-256,std::max<size_t>(sampleRate_/10,recoveryTarget()*3));
}
void AudioEngine::recoverInputBacklog()noexcept{
    const auto queued=incoming_.available();if(queued>recoveryTrigger())recoveredInput_.fetch_add(incoming_.discardOldest(queued-recoveryTarget()),std::memory_order_relaxed);
}
void AudioEngine::recordWorkerTime(double seconds)noexcept{
    const double ms=seconds*1000;lastDspBlockMs_=ms;if(ms>peakDspBlockMs_)peakDspBlockMs_=ms;
    timingElapsed_+=seconds;timingFrames_+=256;
    if(timingFrames_>=unsigned(sampleRate_/4)){dspCpu_=float(100*timingElapsed_*sampleRate_/timingFrames_);timingElapsed_=0;timingFrames_=0;}
}
AudioEngine::~AudioEngine() { stop(); if(initialized_) Pa_Terminate(); }
void AudioEngine::error(const std::string& msg) { lastError_=msg; }
std::string AudioEngine::lastError() const { return lastError_; }
std::vector<AudioDevice> AudioEngine::devices() const {
    std::vector<AudioDevice> result;
    if(!initialized_) return result;
    const int count=Pa_GetDeviceCount();
    if(count<0) return result;
    for(int i=0;i<count;++i) {
        const PaDeviceInfo* d=Pa_GetDeviceInfo(i);
        if(!d) continue;
        const PaHostApiInfo* h=Pa_GetHostApiInfo(d->hostApi);
        result.push_back({i,d->name?d->name:"",h&&h->name?h->name:"",d->maxInputChannels,d->maxOutputChannels,d->defaultSampleRate});
    }
    return result;
}
void AudioEngine::setInputGainDb(double db) noexcept { inputGain_.store(static_cast<float>(std::pow(10.0,db/20.0)),std::memory_order_relaxed); }
void AudioEngine::setOutputGainDb(double db) noexcept { outputGain_.store(static_cast<float>(std::pow(10.0,db/20.0)),std::memory_order_relaxed); }
void AudioEngine::setAutoNr(const AutoNrConfig& c) noexcept {
 autoWeak_=c.weak;autoLoud_=c.strong;autoEnabled_=c.enabled;
 autoMethod_=c.method;autoMargin_=c.margin;autoNoiseMs_=c.noiseMs;autoSmoothing_=c.smoothingMs;autoThreshold_=c.threshold;autoHysteresis_=c.hysteresis;autoAttack_=c.attackMs;autoRelease_=c.releaseMs;autoFade_=c.fadeMs;autoSnr_=c.snr;
}
void AudioEngine::setInputAgc(const AgcConfig& c) noexcept {
 agcSlope_=c.slope;agcHang_=c.hang;agcHangThreshold_=c.hangThreshold;agcFixed_=c.fixed;agcStrategy_=c.strategy;agcTop_=c.top;agcEnabled_=c.enabled;agcPosition_=c.position;agcAttack_=c.attack;
 agcTarget_=c.target;agcBoost_=c.maxBoost;agcThreshold_=c.threshold;agcRelease_=c.release;
}
bool AudioEngine::prepareOffline(int sampleRate){
 if(running())return false;sampleRate_=sampleRate;
    processingTimeline_.reset();recoveredInput_=0;recoveredOutput_=0;lostOutput_=0;workerStartedNs_=0;lastDspBlockMs_=0;peakDspBlockMs_=0;timingElapsed_=0;timingFrames_=0;dspCpu_=0;lastDelivered_={};recoveryFrom_={};recoveryRemaining_=0;
    clock_.reset(sampleRate);resampler_.reset();rebuffering_=false;fadeOut_=0;fadeIn_=0;extraPrefill_=0;fadeFrom_={};
    sourceCounter_=0;alignment_.reset();alignmentMisses_=0;controlFaults_=0;controlLatency_=0;inputOver_=0;outputClip_=0;outputActiveMode_=0;autoMix_=0;autoWet_=0;workerAuto_=false;autoPrime_=0;
    detector_.reset();alignWeak_.reset();alignStrong_.reset();alignDry_.reset();inputMonitor_.reset();outputMonitor_.reset();bandwidth_.reset(sampleRate,bandwidthHz_.load());
    gate_.reset();gateGainDb_=0;leveler_.reset();levelerGainDb_=0;levelerInputDbfs_=-120;agcGainDb_=0;
    if(bandwidthHz_.load()>sampleRate*0.45){error("Largura AF incompatível com a amostragem; escolher uma largura menor.");return false;}
    const auto lastFilter=int(DspBackend::Mode::NR6);
    if(autoEnabled_&&(autoWeak_<1||autoWeak_>lastFilter||autoLoud_<1||autoLoud_>lastFilter)){error("AUTO NR: filtro desconhecido.");return false;}
    if(autoEnabled_&&autoWeak_==autoLoud_){error("AUTO NR exige dois filtros diferentes.");return false;}
    AgcConfig c;c.target=agcTarget_;c.maxBoost=agcBoost_;c.threshold=agcThreshold_;c.attack=agcAttack_;c.release=agcRelease_;
    bool pre=preAgc_.prepare(wdspPath_,sampleRate,c),post=postAgc_.prepare(wdspPath_,sampleRate,c);agcReady_=pre&&post;
    notch_.reset(sampleRate);tune_.reset(sampleRate);nb_.reset(sampleRate);anf_.close();workerAnf_=-1;if(!anf_.open(wdspPath_,sampleRate,256))anf_.close(); // the notch is optional: no error if WDSP is missing
    if(!agcReady_){preAgc_.close();postAgc_.close();if(agcEnabled_){error("AGC WDSP indisponível.");stop();return false;}}
    controlLatency_=preAgc_.latency()+postAgc_.latency();
    processor_.setMode(static_cast<DspBackend::Mode>(autoEnabled_?autoWeak_.load():manualMode_.load()));secondary_.setMode(static_cast<DspBackend::Mode>(autoLoud_.load()));
    bool primary=processor_.prepare(wdspPath_,rnPath_,specPath_,sampleRate);
    bool secondary=secondary_.prepare(wdspPath_,rnPath_,specPath_,sampleRate);
    if(!primary||(autoEnabled_&&!secondary)){error(!primary?processor_.setupError():secondary_.setupError());stop();return false;}
    return true;
}
bool AudioEngine::start(int inputDevice,int outputDevice,int sampleRate,unsigned bufferFrames,unsigned prefillFrames) {
    stop();
    if(!initialized_) {error("PortAudio não foi inicializado"); return false;}
    if(inputDevice<0 || outputDevice<0 || sampleRate<=0 || bufferFrames<32 || bufferFrames>4096) {error("Configuração de áudio inválida"); return false;}
    const auto* in=Pa_GetDeviceInfo(inputDevice);
    const auto* out=Pa_GetDeviceInfo(outputDevice);
    if(!in || !out || in->maxInputChannels<1 || out->maxOutputChannels<1) {error("Dispositivo ou número de canais inválido");return false;}
    std::string inputName=in->name?in->name:"";
    std::transform(inputName.begin(),inputName.end(),inputName.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
    if(inputName.find("loopback")!=std::string::npos || inputName.find("stereo mix")!=std::string::npos ||
       inputName.find("mistura stereo")!=std::string::npos || inputName.find("what u hear")!=std::string::npos){
        error("Entrada de retorno bloqueada para evitar realimentacao. Escolhe VAC de rececao ou captura dedicada.");return false;
    }
    if(sameVirtualCable(in->name?in->name:"",out->name?out->name:"")){
        error("A entrada e a saída são o mesmo cabo virtual: o som voltaria a entrar e entraria em realimentação. Escolhe outra saída.");return false;
    }
    if(!prepareOffline(sampleRate))return false;
    inputChannels_=std::min(2,in->maxInputChannels);
    outputChannels_=std::min(2,out->maxOutputChannels);
    sampleRate_=sampleRate;blockFrames_=bufferFrames;
    prefillFrames_=std::max(std::clamp(prefillFrames,512u,4096u),bufferFrames*2);
    streamFailed_=false;inputGainCurrent_=inputGain_;outputGainCurrent_=outputGain_;gainSmooth_=float(std::exp(-1.0/(0.005*sampleRate_)));
    gate_.reset();gateGainDb_=0;leveler_.reset();levelerGainDb_.store(0);levelerInputDbfs_=-120;
    incoming_.clear();outgoing_.clear();sourceCounter_=0;alignment_.reset();alignmentMisses_=0;
    inputPeak_=0;outputPeak_=0;dspCpu_=0;inputCallbackCpu_=0;outputCallbackCpu_=0;
    lostInput_=0;outputUnderflows_=0;paInputOverflow_=0;paOutputUnderflow_=0;
    PaStreamParameters pIn{},pOut{};
    pIn.device=inputDevice;pIn.channelCount=inputChannels_;pIn.sampleFormat=paFloat32;pIn.suggestedLatency=in->defaultLowInputLatency;
    pOut.device=outputDevice;pOut.channelCount=outputChannels_;pOut.sampleFormat=paFloat32;pOut.suggestedLatency=out->defaultLowOutputLatency;
#ifdef _WIN32
    PaWasapiStreamInfo wasapiIn{},wasapiOut{};
    wasapiIn.size=wasapiOut.size=sizeof(PaWasapiStreamInfo);
    wasapiIn.hostApiType=wasapiOut.hostApiType=paWASAPI;
    wasapiIn.version=wasapiOut.version=1;
    wasapiIn.flags=wasapiOut.flags=wasapiExclusive_.load()?paWinWasapiExclusive:paWinWasapiAutoConvert;
    const auto* inHost=Pa_GetHostApiInfo(in->hostApi);
    const auto* outHost=Pa_GetHostApiInfo(out->hostApi);
    if(inHost&&inHost->type==paWASAPI)pIn.hostApiSpecificStreamInfo=&wasapiIn;
    if(outHost&&outHost->type==paWASAPI)pOut.hostApiSpecificStreamInfo=&wasapiOut;
#endif
    // Dois streams independentes: combina WASAPI/ASIO/ALSA/CoreAudio conforme disponibilidade.
    // Exigem a MESMA taxa de amostragem; relógios independentes podem causar drift.
    // V2.7.15: WASAPI exclusive is refused by many devices and virtual cables (format, channel
    // count, or "allow exclusive control" turned off in Windows). Try the other channel count,
    // then fall back to shared mode and tell the user, instead of not starting at all.
    exclusiveRefused_=0;exclusiveReason_.clear();
    auto openIn=[&](bool exclusive,int channels){
#ifdef _WIN32
        wasapiIn.flags=exclusive?paWinWasapiExclusive:paWinWasapiAutoConvert;
#else
        (void)exclusive;
#endif
        inputChannels_=channels;pIn.channelCount=channels;inStream_=nullptr;
        return Pa_OpenStream(&inStream_,&pIn,nullptr,sampleRate_,blockFrames_,paNoFlag,&AudioEngine::inputCallback,this);};
    auto openOut=[&](bool exclusive,int channels){
#ifdef _WIN32
        wasapiOut.flags=exclusive?paWinWasapiExclusive:paWinWasapiAutoConvert;
#else
        (void)exclusive;
#endif
        outputChannels_=channels;pOut.channelCount=channels;outStream_=nullptr;
        return Pa_OpenStream(&outStream_,nullptr,&pOut,sampleRate_,blockFrames_,paNoFlag,&AudioEngine::outputCallback,this);};
    bool exclusiveIn=false,exclusiveOut=false;
#ifdef _WIN32
    exclusiveIn=wasapiExclusive_.load()&&pIn.hostApiSpecificStreamInfo;exclusiveOut=wasapiExclusive_.load()&&pOut.hostApiSpecificStreamInfo;
#endif
    const int wantIn=inputChannels_,wantOut=outputChannels_;
    PaError e=openIn(exclusiveIn,wantIn);
    if(e!=paNoError&&exclusiveIn){const PaError first=e;
        if(wantIn==2)e=openIn(true,1);else if(in->maxInputChannels>=2)e=openIn(true,2);
        if(e!=paNoError){e=openIn(false,wantIn);if(e==paNoError){exclusiveRefused_|=1;exclusiveReason_=Pa_GetErrorText(first);}}}
    if(e!=paNoError){error(std::string("Entrada: ")+Pa_GetErrorText(e));stop();return false;}
    e=openOut(exclusiveOut,wantOut);
    if(e!=paNoError&&exclusiveOut){const PaError first=e;
        if(wantOut==2)e=openOut(true,1);else if(out->maxOutputChannels>=2)e=openOut(true,2);
        if(e!=paNoError){e=openOut(false,wantOut);if(e==paNoError){exclusiveRefused_|=2;if(exclusiveReason_.empty())exclusiveReason_=Pa_GetErrorText(first);}}}
    if(e!=paNoError){error(std::string("Saída: ")+Pa_GetErrorText(e));stop();return false;}
    if(const auto* si=Pa_GetStreamInfo(inStream_)) baseInputLatency_=si->inputLatency;
    if(const auto* so=Pa_GetStreamInfo(outStream_)) baseOutputLatency_=so->outputLatency;
#ifdef _WIN32
    timerRaised_=timeBeginPeriod(1)==TIMERR_NOERROR;
    wake_=CreateEventW(nullptr,FALSE,FALSE,nullptr); // the callbacks wake the DSP worker; null falls back to polling
#endif
    clockSync_=true;
    running_.store(true,std::memory_order_release);
    worker_=std::thread([this]{workerLoop();});
    // Start capture first and pre-fill playback before starting the output stream.
    // Otherwise the output callback runs before any captured samples exist and
    // reports a burst of startup underruns, especially under Windows MME.
    e=Pa_StartStream(inStream_);
    if(e!=paNoError){error(std::string("Entrada ao iniciar: ")+Pa_GetErrorText(e));stop();return false;}
    // Tunable playback prefill. The older fixed minimum of 2048 frames
    // added >42 ms @48 kHz regardless of driver. Smaller values trade
    // latency for underrun risk, especially with NR5 Premium.
    const auto prefillTarget=std::min<size_t>(outgoing_.capacity()/2,
        std::max<size_t>(prefillFrames_,static_cast<size_t>(bufferFrames)*2));
    const auto prefillDeadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(250);
    while(outgoing_.available()<prefillTarget && std::chrono::steady_clock::now()<prefillDeadline){
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if(outgoing_.available()<256){
        error("Sem amostras da entrada durante o arranque; confirma a rota e a taxa de amostragem");
        stop();return false;
    }
    e=Pa_StartStream(outStream_);
    if(e!=paNoError){error(std::string("Saída ao iniciar: ")+Pa_GetErrorText(e));stop();return false;}
    lastError_.clear();return true;
}
void AudioEngine::resetCounters() noexcept {
    recoveredInput_=0;recoveredOutput_=0;lostOutput_=0;peakDspBlockMs_=0;
    inputOver_=0;outputClip_=0;
    lostInput_.store(0,std::memory_order_relaxed);
    outputUnderflows_.store(0,std::memory_order_relaxed);
    paInputOverflow_.store(0,std::memory_order_relaxed);
    paOutputUnderflow_.store(0,std::memory_order_relaxed);
}
void AudioEngine::stop() noexcept {
    running_.store(false,std::memory_order_release);
    if(inStream_){Pa_AbortStream(inStream_);Pa_CloseStream(inStream_);inStream_=nullptr;}
    if(outStream_){Pa_AbortStream(outStream_);Pa_CloseStream(outStream_);outStream_=nullptr;}
    if(worker_.joinable()) worker_.join();
    recorder_.stop();
    processor_.shutdown();secondary_.shutdown();preAgc_.close();postAgc_.close();agcReady_=false;controlLatency_=0;outputActiveMode_=0;clockSync_=false;
#ifdef _WIN32
    if(wake_){CloseHandle(static_cast<HANDLE>(wake_));wake_=nullptr;}
    if(timerRaised_){timeEndPeriod(1);timerRaised_=false;}
#endif
}
int AudioEngine::inputCallback(const void* input,void*,unsigned long frames,
 const PaStreamCallbackTimeInfo*,PaStreamCallbackFlags flags,void* user) noexcept {
    const auto callbackStart=std::chrono::steady_clock::now();
    auto* a=static_cast<AudioEngine*>(user);
    if(flags & paInputOverflow) a->paInputOverflow_.fetch_add(1,std::memory_order_relaxed);
    const float* p=static_cast<const float*>(input);
    const float targetGain=a->inputGain_.load(std::memory_order_relaxed);
    float peak=0;const bool recording=a->recorder_.beginTap(0);
    for(unsigned long i=0;i<frames;i++){
        float rawL=p&&std::isfinite(p[i*a->inputChannels_])?p[i*a->inputChannels_]:0.f;
        float rawR=p?(a->inputChannels_==1?rawL:(std::isfinite(p[i*a->inputChannels_+1])?p[i*a->inputChannels_+1]:0.f)):0.f;
        if(recording)a->recorder_.push(0,rawL,rawR);
        const uint64_t source=a->sourceCounter_++;a->alignment_.push(source,rawL,rawR);
        a->inputMonitor_.push(rawL,rawR);a->inputGainCurrent_=a->gainSmooth_*a->inputGainCurrent_+(1-a->gainSmooth_)*targetGain;
        float l=rawL*a->inputGainCurrent_,r=rawR*a->inputGainCurrent_;
        if(a->monoInput_.load(std::memory_order_relaxed))l=r=(l+r)*0.5f;
        if(std::abs(l)>=1||std::abs(r)>=1)a->inputOver_.fetch_add(1,std::memory_order_relaxed);
        peak=std::max(peak,std::max(std::abs(l),std::abs(r)));
        if(!a->incoming_.push({l,r,source})) a->lostInput_.fetch_add(1,std::memory_order_relaxed);
    }
    if(recording)a->recorder_.endTap();
    a->sourceCounterSnapshot_.store(a->sourceCounter_,std::memory_order_release);a->inputMonitor_.commit();
    a->inputPeak_.store(peak,std::memory_order_relaxed);
    const float cpu=static_cast<float>(100.0*std::chrono::duration<double>(std::chrono::steady_clock::now()-callbackStart).count()*a->sampleRate_/std::max(1ul,frames));
    a->inputCallbackCpu_.store(0.9f*a->inputCallbackCpu_.load()+0.1f*cpu,std::memory_order_relaxed);
    a->wakeWorker();
    return paContinue;
}
int AudioEngine::outputCallback(const void*,void* output,unsigned long frames,
 const PaStreamCallbackTimeInfo*,PaStreamCallbackFlags flags,void* user) noexcept {
    const auto callbackStart=std::chrono::steady_clock::now();
    auto* a=static_cast<AudioEngine*>(user);
    const auto queued=a->outgoing_.available();
    if(queued>a->recoveryTrigger()){
        a->recoveredOutput_.fetch_add(a->outgoing_.discardOldest(queued-a->recoveryTarget()),std::memory_order_relaxed);
        a->recoveryFrom_=a->lastDelivered_;a->recoveryRemaining_=std::max(1,a->sampleRate_/200);
        a->clock_.relearn();
    }
    // After an underrun wait for the normal queue level again. Restarting with an
    // almost empty queue would click repeatedly.
    if(a->rebuffering_&&!a->fadeOut_&&a->outgoing_.available()>=a->rebufferTarget()){a->rebuffering_=false;a->fadeIn_=a->rampFrames();a->clock_.relearn();}
    else if(!a->rebuffering_)a->clock_.observe(double(a->incoming_.available()+a->outgoing_.available()),unsigned(frames));
    if(flags & paOutputUnderflow) a->paOutputUnderflow_.fetch_add(1,std::memory_order_relaxed);
    auto* p=static_cast<float*>(output);
    const float targetGain=a->outputGain_.load(std::memory_order_relaxed);
    bool underflow=false;float peak=0;const bool recording=a->recorder_.beginTap(1),paired=a->recorder_.beginPair();
    for(unsigned long i=0;i<frames;++i){
        StereoFrame f{};
        if(a->rebuffering_||!a->outgoing_.pop(f)){
            if(!a->rebuffering_){
                underflow=true;a->rebuffering_=true;a->fadeFrom_=a->lastDelivered_;a->fadeOut_=a->rampFrames();a->fadeIn_=0;a->recoveryRemaining_=0;
                a->extraPrefill_=std::min(a->extraPrefill_+256u,2048u); // each underrun asks for a little more margin
            }
            f={};
            if(a->fadeOut_){const float k=float(a->fadeOut_)/a->rampFrames();f.l=a->fadeFrom_.l*k;f.r=a->fadeFrom_.r*k;--a->fadeOut_;}
        }else if(a->fadeIn_){const float k=1.f-float(a->fadeIn_)/a->rampFrames();f.l*=k;f.r*=k;--a->fadeIn_;}
        if(f.source!=UINT64_MAX&&a->lastDelivered_.source!=UINT64_MAX&&(f.source>a->lastDelivered_.source+3||f.source+2<a->lastDelivered_.source)&&!a->recoveryRemaining_){a->recoveryFrom_=a->lastDelivered_;a->recoveryRemaining_=std::max(1,a->sampleRate_/200);}
        if(a->recoveryRemaining_){float amount=1.f-float(a->recoveryRemaining_)/std::max(1,a->sampleRate_/200);f.l=a->recoveryFrom_.l+amount*(f.l-a->recoveryFrom_.l);f.r=a->recoveryFrom_.r+amount*(f.r-a->recoveryFrom_.r);--a->recoveryRemaining_;}
        a->lastDelivered_=f;
        a->outputGainCurrent_=a->gainSmooth_*a->outputGainCurrent_+(1-a->gainSmooth_)*targetGain;const float gain=a->outputGainCurrent_;
        if(std::abs(f.l*gain)>=1||std::abs(f.r*gain)>=1)a->outputClip_.fetch_add(1,std::memory_order_relaxed);
        float l=std::clamp(f.l*gain,-1.0f,1.0f);
        float r=std::clamp(f.r*gain,-1.0f,1.0f);
        if(a->monoOutput_.load(std::memory_order_relaxed))l=r=(l+r)*0.5f;
        if(a->outputChannels_==1){l=r=(l+r)*0.5f;p[i]=l;}
        else {p[i*a->outputChannels_]=l;p[i*a->outputChannels_+1]=r;}
        if(recording)a->recorder_.push(1,l,r);
        if(paired){float rawL=0,rawR=0;uint64_t id=a->recordingSync_.load()?f.source:(a->sourceCounterSnapshot_.load()>=frames-i?a->sourceCounterSnapshot_.load()-frames+i:UINT64_MAX);if(!a->alignment_.readStereo(id,rawL,rawR)&&f.source!=UINT64_MAX)a->alignmentMisses_.fetch_add(1);if(a->recorder_.paired())a->recorder_.push(0,.5f*(rawL+rawR),.5f*(l+r));else{a->recorder_.push(0,rawL,rawR);a->recorder_.push(1,l,r);}}
        peak=std::max(peak,std::max(std::abs(l),std::abs(r)));a->outputMonitor_.push(l,r);
    }
    if(recording||paired)a->recorder_.endTap();
    a->outputMonitor_.commit();
    a->outputPeak_.store(peak,std::memory_order_relaxed);
    const float cpu=static_cast<float>(100.0*std::chrono::duration<double>(std::chrono::steady_clock::now()-callbackStart).count()*a->sampleRate_/std::max(1ul,frames));
    a->outputCallbackCpu_.store(0.9f*a->outputCallbackCpu_.load()+0.1f*cpu,std::memory_order_relaxed);
    if(underflow) a->outputUnderflows_.fetch_add(1,std::memory_order_relaxed);
    a->wakeWorker();
    return paContinue;
}
void AudioEngine::processOfflineBlock(float* data,unsigned frames) noexcept {
 if(!data||frames!=256)return;
    if(!running()){for(unsigned i=0;i<frames;i++)inputMonitor_.push(data[2*i],data[2*i+1]);inputMonitor_.commit();}
    nb_.process(data,frames); // first, as in a receiver: before filters stretch the clicks
    bandwidth_.process(data,frames,std::min(bandwidthHz_.load(),sampleRate_*0.45));actualBandwidth_=bandwidth_.effectiveHz();
    notch_.process(data,frames);
    if(anf_.loaded()){const int rev=anfRevision_.load();if(rev!=workerAnf_){workerAnf_=rev;anf_.setParameter(41,anfTaps_.load());anf_.setParameter(42,anfDelay_.load());anf_.setParameter(43,anfGain_.load()*1e-6);anf_.setParameter(44,anfLeak_.load()*1e-3);anf_.setParameter(46,anfOn_.load()?1:0);}
     if(anfOn_.load()&&!anf_.processNotch(data,frames))controlFaults_++;}
    tune_.process(data,frames);
    AutoNrConfig ac;ac.enabled=autoEnabled_;ac.weak=autoWeak_;ac.strong=autoLoud_;ac.method=autoMethod_;ac.margin=autoMargin_;ac.noiseMs=autoNoiseMs_;ac.smoothingMs=autoSmoothing_;ac.threshold=autoThreshold_;ac.hysteresis=autoHysteresis_;ac.attackMs=autoAttack_;ac.releaseMs=autoRelease_;ac.fadeMs=autoFade_;ac.snr=autoSnr_;
    if(workerNoiseRevision_!=noiseRevision_.load()){detector_.reset();workerNoiseRevision_=noiseRevision_.load();}
    bool loud=detector_.process(data,frames,sampleRate_,ac);detectorDb_=detector_.levelDb();noiseDb_=detector_.noiseDb();signalDb_=detector_.signalDb();effectiveThreshold_=detector_.thresholdDb();autoStrong_=loud;noiseAcquisition_=detector_.acquisition();autoLowerDb_=detector_.lowerThresholdDb();
    AgcConfig gc;gc.target=agcTarget_;gc.maxBoost=agcBoost_;gc.threshold=agcThreshold_;gc.attack=agcAttack_;gc.release=agcRelease_;gc.strategy=agcStrategy_;gc.top=agcTop_;gc.slope=agcSlope_;gc.hang=agcHang_;gc.hangThreshold=agcHangThreshold_;gc.fixed=agcFixed_;
    if(gc.strategy){gc.maxBoost=gc.top;gc.threshold=std::max(-160.,gc.target-gc.top);if(gc.strategy!=7){gc.attack=1;gc.release=gc.strategy==1?50:gc.strategy==2?500:gc.strategy==4?2000:gc.strategy==3?std::clamp(150.+35*std::max(0.,detector_.levelDb()-detector_.noiseDb()),150.,1500.):250;}}

    agcEffectiveRelease_=gc.release;agcEffectiveMax_=gc.maxBoost;
    if(!preAgc_.process(data,frames,sampleRate_,gc,agcEnabled_&&agcPosition_==1))controlFaults_++;
    bool valid=ac.weak!=ac.strong&&ac.weak>0&&ac.weak<7&&ac.strong>0&&ac.strong<7&&processor_.modeReady(static_cast<DspBackend::Mode>(ac.weak))&&secondary_.modeReady(static_cast<DspBackend::Mode>(ac.strong));
    if(ac.enabled&&valid){
      if(!workerAuto_||workerWeak_!=ac.weak||workerStrong_!=ac.strong){autoPrime_=std::max(4096u,unsigned(sampleRate_/10));autoWet_=0;workerWeak_=ac.weak;workerStrong_=ac.strong;}
      processor_.setMode(static_cast<DspBackend::Mode>(ac.weak));secondary_.setMode(static_cast<DspBackend::Mode>(ac.strong));
      std::array<float,512> strong{},dry{};std::copy_n(data,512,strong.data());std::copy_n(data,512,dry.data());processor_.process(data,frames);secondary_.process(strong.data(),frames);
      unsigned weakDelay=processor_.latencyFrames(),strongDelay=secondary_.latencyFrames(),common=std::max(weakDelay,strongDelay);
      alignWeak_.delay(common-weakDelay);alignStrong_.delay(common-strongDelay);alignDry_.delay(common);alignWeak_.process(data,frames);alignStrong_.process(strong.data(),frames);alignDry_.process(dry.data(),frames);
      double step=1.0/std::max(1.0,ac.fadeMs*0.001*sampleRate_);bool wet=!autoSuspended_&&autoPrime_==0;
      for(unsigned i=0;i<frames;i++){autoMix_=std::clamp(autoMix_+(loud?step:-step),0.0,1.0);autoWet_=std::clamp(autoWet_+(wet?step:-step),0.0,1.0);for(int ch=0;ch<2;ch++){double nr=(1-autoMix_)*data[2*i+ch]+autoMix_*strong[2*i+ch];data[2*i+ch]=float(autoWet_*nr+(1-autoWet_)*dry[2*i+ch]);}}
      autoPrime_=autoPrime_>frames?autoPrime_-frames:0;outputActiveMode_=autoWet_>=0.5?(autoMix_>=0.5?ac.strong:ac.weak):0;workerAuto_=true;
    }else{
      processor_.setMode(static_cast<DspBackend::Mode>(manualMode_.load()));processor_.process(data,frames);outputActiveMode_=int(processor_.activeMode());workerAuto_=false;
    }
    if(!postAgc_.process(data,frames,sampleRate_,gc,agcEnabled_&&agcPosition_==0))controlFaults_++;
    controlLatency_=preAgc_.latency()+postAgc_.latency()+tune_.latency();agcGainDb_=preAgc_.gainDb()+postAgc_.gainDb();
        RxLevelerConfig lc;
        lc.enabled=levelerEnabled_.load(std::memory_order_relaxed);
        lc.targetDbfs=static_cast<float>(levelerTarget_.load(std::memory_order_relaxed));
        lc.maxBoostDb=static_cast<float>(levelerBoost_.load(std::memory_order_relaxed));
        lc.gateDbfs=static_cast<float>(levelerGate_.load(std::memory_order_relaxed));
        lc.attackMs=static_cast<float>(levelerAttack_.load(std::memory_order_relaxed));
        lc.releaseMs=static_cast<float>(levelerRelease_.load(std::memory_order_relaxed));
        lc.hangMs=static_cast<float>(levelerHang_.load(std::memory_order_relaxed));
        std::array<float,512> gateDetector{};std::copy_n(data,frames*2,gateDetector.data());
        leveler_.process(data,frames,static_cast<unsigned>(sampleRate_),lc);
        levelerInputDbfs_.store(leveler_.inputRmsDbfs(),std::memory_order_relaxed);
        levelerGainDb_.store(lc.enabled?leveler_.gainDb():0.0f,std::memory_order_relaxed);
        OutputGateConfig gateConfig;gateConfig.enabled=gateEnabled_;gateConfig.threshold=gateThreshold_;gateConfig.hysteresis=gateHysteresis_;gateConfig.holdMs=gateHold_;gateConfig.attackMs=gateAttack_;gateConfig.releaseMs=gateRelease_;gateConfig.depthDb=gateDepth_;
        gate_.process(data,gateDetector.data(),frames,sampleRate_,gateConfig);gateGainDb_=gate_.gainDb();gateOpen_=gate_.open();
        if(!running()){for(unsigned i=0;i<frames;i++)outputMonitor_.push(data[2*i],data[2*i+1]);outputMonitor_.commit();}
}
void AudioEngine::wakeWorker()noexcept{
#ifdef _WIN32
 if(wake_)SetEvent(static_cast<HANDLE>(wake_));
#endif
}
void AudioEngine::waitForWork()noexcept{
#ifdef _WIN32
 // Independent of the system timer, which Windows 11 slows down for minimised windows.
 if(wake_){WaitForSingleObject(static_cast<HANDLE>(wake_),20);return;}
#endif
 std::this_thread::sleep_for(std::chrono::milliseconds(1));
}
bool AudioEngine::rescanDevices(){
 if(running())return false;
 if(initialized_)Pa_Terminate();
 const PaError e=Pa_Initialize();initialized_=e==paNoError;if(!initialized_)error(Pa_GetErrorText(e));
 return initialized_;
}
// "CABLE Output (VB-Audio Virtual Cable)" and "CABLE Input (VB-Audio Virtual Cable)" are
// two ends of one cable; "Line 1 (Virtual Audio Cable)" has the same name on both ends.
// MME shortens names to 31 characters, so compare only the common length.
bool AudioEngine::sameVirtualCable(const std::string& input,const std::string& output){
 auto lower=[](std::string s){for(char& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;};
 const std::string a=lower(input),b=lower(output);
 auto has=[](const std::string& s,const char* t){return s.find(t)!=std::string::npos;};
 auto same=[](const std::string& x,const std::string& y){const size_t n=std::min(x.size(),y.size());return n>0&&x.compare(0,n,y,0,n)==0;};
 if(has(a,"virtual audio c")&&has(b,"virtual audio c"))return same(a,b);
 if(has(a,"cable")&&has(b,"cable")&&has(a,"output")&&has(b,"input")&&has(a,"(vb-")&&has(b,"(vb-")){
  const size_t pa=a.find("output"),pb=b.find("input");
  return a.substr(0,pa)==b.substr(0,pb)&&same(a.substr(a.find('(')),b.substr(b.find('(')));
 }
 return false;
}
void AudioEngine::processQueuedBlock()noexcept{
 recoverInputBacklog();
 constexpr unsigned frames=256;std::array<StereoFrame,frames> staging{};std::array<float,frames*2> dsp{};
 for(unsigned i=0;i<frames;i++){incoming_.pop(staging[i]);dsp[2*i]=staging[i].l;dsp[2*i+1]=staging[i].r;scopeSamples_[i].store(.5f*(staging[i].l+staging[i].r));}
 processOfflineBlock(dsp.data(),frames);
 const unsigned delay=controlLatency_.load()+(workerAuto_?std::max(processor_.latencyFrames(),secondary_.latencyFrames()):processor_.latencyFrames());
 if(!clockSync_){for(unsigned i=0;i<frames;i++){auto id=processingTimeline_.push(staging[i].source,delay);if(!outgoing_.push({dsp[2*i],dsp[2*i+1],id}))lostOutput_.fetch_add(1);}return;}
 std::array<uint64_t,frames> ids;for(unsigned i=0;i<frames;i++)ids[i]=processingTimeline_.push(staging[i].source,delay);
 resampler_.process(dsp.data(),ids.data(),frames,clock_.correction(),[this](float l,float r,uint64_t id){if(!outgoing_.push({l,r,id}))lostOutput_.fetch_add(1);});
}
void AudioEngine::workerLoop() noexcept {
    constexpr unsigned frames=256;
#ifdef _WIN32
    DWORD taskIndex=0;HANDLE task=AvSetMmThreadCharacteristicsW(L"Pro Audio",&taskIndex);
    if(task)AvSetMmThreadPriority(task,AVRT_PRIORITY_HIGH);
    const unsigned csr=_mm_getcsr();_mm_setcsr(csr|0x8040); // FTZ/DAZ, restored on thread exit.
#endif
    while(running_.load(std::memory_order_acquire)) {
        if(incoming_.available()<frames||outgoing_.available()+frames+2>outgoing_.capacity()){waitForWork();continue;}
        const auto start=std::chrono::steady_clock::now();
        workerStartedNs_=std::chrono::duration_cast<std::chrono::nanoseconds>(start.time_since_epoch()).count();
        processQueuedBlock();
        const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        workerStartedNs_=0;recordWorkerTime(elapsed);
        // ClockTracker keeps the queue level steady; queue recovery is only the safety net.
    }
#ifdef _WIN32
    _mm_setcsr(csr);if(task)AvRevertMmThreadCharacteristics(task);
#endif

}
AudioStats AudioEngine::stats() const noexcept {
    AudioStats s;
    s.nr5StereoParallelReady=processor_.stereoParallelReady();s.clockPpm=clock_.ppm();s.clockLocked=clock_.locked();s.clockActive=clockSync_;
    s.dspLastBlockMs=lastDspBlockMs_;s.dspPeakBlockMs=peakDspBlockMs_;s.recoveredInputFrames=recoveredInput_;s.recoveredOutputFrames=recoveredOutput_;s.lostOutputFrames=lostOutput_;
    if(auto start=workerStartedNs_.load()){auto now=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();s.dspInFlightMs=std::max(0.,(double(now)-double(start))*1e-6);}
    s.agcEffectiveReleaseMs=agcEffectiveRelease_;s.agcEffectiveMaxDb=agcEffectiveMax_;s.agcStrategy=agcStrategy_;
    s.inputPeak=inputPeak_.load();s.outputPeak=outputPeak_.load();
    s.autoConfigured=autoEnabled_;s.autoSuspended=autoSuspended_;s.agcEnabled=agcEnabled_;s.agcReady=agcReady_;s.agcPosition=agcPosition_;s.activeMode=outputActiveMode_;s.bandwidthHz=actualBandwidth_;
    s.inputAgcGainDb=agcGainDb_;s.detectorDbfs=detectorDb_;s.noiseDbfs=noiseDb_;s.signalDbfs=signalDb_;s.autoThresholdDbfs=effectiveThreshold_;s.autoStrong=autoStrong_;s.inputOverSamples=inputOver_;s.outputClipSamples=outputClip_;
    s.gateEnabled=gateEnabled_;s.gateOpen=gateOpen_;s.gateGainDb=gateGainDb_;s.noiseAcquisition=noiseAcquisition_;s.autoLowerDbfs=autoLowerDb_;s.levelerInputDbfs=levelerInputDbfs_.load();s.levelerGainDb=levelerGainDb_.load();s.prefillFrames=prefillFrames_;
    s.inputCpuPercent=inputCallbackCpu_.load();s.outputCpuPercent=outputCallbackCpu_.load();
    if(inStream_) s.portAudioInputCpuPercent=100.0*Pa_GetStreamCpuLoad(inStream_);
    if(outStream_) s.portAudioOutputCpuPercent=100.0*Pa_GetStreamCpuLoad(outStream_);
    s.dspCpuPercent=dspCpu_.load();
    s.inputRingMs=1000.0*incoming_.available()/sampleRate_;
    s.outputRingMs=1000.0*outgoing_.available()/sampleRate_;
    s.driverInputMs=baseInputLatency_*1000.0;
    s.driverOutputMs=baseOutputLatency_*1000.0;
    s.algorithmMs=1000.0*(256.0+(clockSync_?ClockResampler::Delay:0)+controlLatency_.load()+(autoEnabled_.load()?std::max(processor_.latencyFrames(),secondary_.latencyFrames()):processor_.latencyFrames()))/sampleRate_;
    s.estimateLatencyMs=s.driverInputMs+s.driverOutputMs+s.inputRingMs+s.outputRingMs+s.algorithmMs;
    s.lostInputFrames=lostInput_.load();s.outputUnderflowCallbacks=outputUnderflows_.load();
    s.portAudioInputOverflowCallbacks=paInputOverflow_.load();
    s.portAudioOutputUnderflowCallbacks=paOutputUnderflow_.load();
    return s;
}
std::array<float,256> AudioEngine::scope() const noexcept {
    std::array<float,256> samples{};
    for(size_t i=0;i<samples.size();++i) samples[i]=scopeSamples_[i].load(std::memory_order_relaxed);
    return samples;
}

std::vector<float> AudioEngine::visualSamples(unsigned count)const{return outputMonitor_.snapshot(count);}
