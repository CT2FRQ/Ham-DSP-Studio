#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <cstdio>

// Source-compatible, runtime-loaded C interfaces. The third-party libraries are
// never emulated: absent libraries leave a mode unavailable (not falsely active).
// Initial loading precedes audio; replacement models load on a dedicated thread. Processing occurs only
// on the non-callback DSP worker thread.
class RnnoiseBridge {
public:
    ~RnnoiseBridge(){close();}
    RnnoiseBridge()=default;
    RnnoiseBridge(const RnnoiseBridge&)=delete;
    RnnoiseBridge& operator=(const RnnoiseBridge&)=delete;
    unsigned requestTag=0;
    bool open(const std::string& filename,int sampleRate,const std::string& modelPath="");
    void close() noexcept;
    bool loaded() const noexcept {return handle_&&states_[0]&&states_[1];}
    bool process(float* stereo,unsigned frames,float wet) noexcept;
    const std::string& lastError() const noexcept {return error_;}
    unsigned latencyFrames() const noexcept {return 1440;}
    unsigned phase()const noexcept{return fill_;}
    void setInputGainDb(double db) noexcept;
private:
    using Create = void* (*)(void*);
    using Destroy = void (*)(void*);
    using Frame = float (*)(void*,float*,const float*);
    using ModelLoad=void*(*)(void*);using ModelFree=void(*)(void*);
    std::vector<char> modelBytes_; FILE* modelFile_=nullptr;
    void* model_=nullptr;ModelFree modelFree_=nullptr;float inputGain_=1;
    void* handle_=nullptr;
    std::array<void*,2> states_{};
    Create create_=nullptr;Destroy destroy_=nullptr;Frame frame_=nullptr;
    std::string error_;
    std::array<std::array<float,480>,2> in_{};
    std::array<std::array<float,480>,2> out_{};
    unsigned fill_=0,read_=0,remaining_=0,delayIndex_=0,delayFilled_=0;
    std::array<std::array<float,1440>,2> dryDelay_{};
    std::array<std::array<float,480>,2> wetDelay_{};unsigned wetIndex_=0,extraWetDelay_=480;
};
class SpecbleachBridge {
public:
    ~SpecbleachBridge(){close();}
    SpecbleachBridge()=default;
    SpecbleachBridge(const SpecbleachBridge&)=delete;
    SpecbleachBridge& operator=(const SpecbleachBridge&)=delete;
    bool open(const std::string& filename,int sampleRate);
    void close() noexcept;
    bool loaded() const noexcept {return handle_&&states_[0]&&states_[1];}
    bool process(float* stereo,unsigned frames,float wet) noexcept;
    bool setReductionDb(int db) noexcept;
    bool setParameters(double reduction,double smoothing,double whitening,double rescale,int algorithm) noexcept;
    const std::string& lastError() const noexcept {return error_;}
    unsigned latencyFrames() const noexcept {return latency_;}
private:
    using Init = void* (*)(uint32_t,float,uint32_t);
    using Free = void (*)(void*);
    using Process = bool (*)(void*,uint32_t,const float*,float*);
    using Latency = uint32_t (*)(const void*);
    using LoadParams = bool (*)(void*,const void*,uint32_t);
    LoadParams loadParams_=nullptr;
    void* handle_=nullptr;
    std::array<void*,2> states_{};
    Init init_=nullptr;Free free_=nullptr;Process process_=nullptr;Latency latencyFn_=nullptr;
    std::string error_;
    unsigned latency_=0;
    std::array<std::array<float,4096>,2> in_{},out_{};
    std::array<std::array<float,32768>,2> dryDelay_{};
    unsigned delayIndex_=0;
};
