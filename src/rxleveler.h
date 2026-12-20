#pragma once
// Independent, post-NR AF leveler. No WDSP/Qt dependency and no lookahead latency.
// Modeled on the general receive-leveling function offered by SDR consoles,
// not a copy of the SimpleHPSDR / station-engine implementation.
#include <algorithm>
#include <cmath>
#include <cstddef>

struct RxLevelerConfig {
    bool enabled = false;
    float targetDbfs = -20.0f;     // nominal envelope target
    float maxBoostDb = 12.0f;    // maximum automatic upward gain
    float gateDbfs = -52.0f;     // no upward gain below this input level
    float attackMs = 25.0f;
    float releaseMs = 400.0f;
    float hangMs = 0.0f;        // hold gain reduction before upward recovery
};

class RxLeveler final {
public:
    void reset() noexcept {envelope_=0.0f;gatePower_=0.0f;gain_=1.0f;mix_=0.0f;currentGainDb_=0.0f;hangRemaining_=0;}
    float gainDb() const noexcept {return currentGainDb_;}
    float inputRmsDbfs()const noexcept{return 10.0f*std::log10(std::max(gatePower_,1.e-12f));}
    void process(float* stereo, unsigned frames, unsigned rate, const RxLevelerConfig& cfg) noexcept {
        if(!stereo || !frames || !rate) return;
        const float target=std::pow(10.0f,std::clamp(cfg.targetDbfs,-40.0f,-6.0f)/20.0f);
        const float gate=std::pow(10.0f,std::clamp(cfg.gateDbfs,-85.0f,-20.0f)/20.0f);
        const float maxBoost=std::pow(10.0f,std::clamp(cfg.maxBoostDb,0.0f,30.0f)/20.0f);
        const float attack=std::exp(-1.0f/(std::max(1.0f,cfg.attackMs)*0.001f*rate));
        const float release=std::exp(-1.0f/(std::max(20.0f,cfg.releaseMs)*0.001f*rate));
        const float gateCoeff=std::exp(-1.0f/(0.010f*rate));
        const float mixing=std::exp(-1.0f/(0.012f*rate));
        const auto hangSamples=static_cast<unsigned>(std::clamp(cfg.hangMs,0.0f,3000.0f)*0.001f*rate);
        for(unsigned n=0;n<frames;++n){
            const float left=std::isfinite(stereo[2*n])?stereo[2*n]:0.0f;
            const float right=std::isfinite(stereo[2*n+1])?stereo[2*n+1]:0.0f;
            const float peak=std::max(std::abs(left),std::abs(right));
            const float coeff=peak>envelope_?attack:release;
            envelope_=coeff*envelope_+(1.0f-coeff)*peak;
            // A separate fast RMS detector prevents the slow release envelope
            // from restoring positive gain into noise after speech has ended.
            gatePower_=gateCoeff*gatePower_+(1.0f-gateCoeff)*peak*peak;
            const bool gateOpen=gatePower_>=gate*gate;
            const float desired=gateOpen?std::clamp(target/std::max(envelope_,1.e-8f),0.10f,maxBoost):1.0f;
            const float gainCoeff=desired<gain_?attack:release;
            // Hang holds attenuation only. A boosted gain must still fall back
            // towards unity when speech ends, otherwise it would sustain hiss.
            hangRemaining_=std::min(hangRemaining_,hangSamples);
            if(desired<gain_){gain_=gainCoeff*gain_+(1.0f-gainCoeff)*desired;hangRemaining_=hangSamples;}
            else if(hangRemaining_&&gain_<1.0f){--hangRemaining_;}
            else gain_=gainCoeff*gain_+(1.0f-gainCoeff)*desired;
            mix_=mix_*mixing+(1.0f-mixing)*(cfg.enabled?1.0f:0.0f);
            // Linked stereo preserves imaging; instantaneous ceiling prevents clipping
            // but is NOT a transparent, lookahead broadcast limiter.
            float wl=left*gain_,wr=right*gain_;
            const float maxOut=std::max(std::abs(wl),std::abs(wr));
            if(maxOut>0.94f){const float scale=0.94f/maxOut;wl*=scale;wr*=scale;}
            stereo[2*n]=left+(wl-left)*mix_;
            stereo[2*n+1]=right+(wr-right)*mix_;
        }
        currentGainDb_=20.0f*std::log10(std::max(gain_,1.e-8f));
    }
private:
    float envelope_=0.0f,gatePower_=0.0f,gain_=1.0f,mix_=0.0f,currentGainDb_=0.0f;
    unsigned hangRemaining_=0;
};
