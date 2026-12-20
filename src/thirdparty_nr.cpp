#include "thirdparty_nr.h"
#include "rnnoisemodelcheck.h"
#include "../external/libspecbleach/include/specbleach_denoiser.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif
namespace {
#ifdef _WIN32
void* load(const std::string& path){
  const int len=MultiByteToWideChar(CP_UTF8,0,path.c_str(),-1,nullptr,0);
  if(len<=0)return nullptr;
  std::wstring wide(static_cast<size_t>(len),L'\0');
  MultiByteToWideChar(CP_UTF8,0,path.c_str(),-1,wide.data(),len);
 // Absolute path with backslashes: Windows then also finds fftw3.dll beside the library.
 for(wchar_t& ch:wide)if(ch==L'/')ch=L'\\';
  return reinterpret_cast<void*>(LoadLibraryExW(wide.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH));
}
void* resolve(void* h,const char* name){return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(h),name));}
void unload(void* h){if(h)FreeLibrary(reinterpret_cast<HMODULE>(h));}
#else
void* load(const std::string& path){return dlopen(path.c_str(),RTLD_NOW|RTLD_LOCAL);}
void* resolve(void* h,const char* name){return dlsym(h,name);}
void unload(void* h){if(h)dlclose(h);}
#endif
bool validLegacyModel(const std::vector<char>& bytes){
    std::istringstream stream(std::string(bytes.begin(),bytes.end()));
    std::string header;std::getline(stream,header);if(!header.empty()&&header.back()=='\r')header.pop_back();
    if(header!="rnnoise-nu model file version 1")return false;
    int inputs[6]{},neurons[6]{};
    for(int layer=0;layer<6;layer++){
        int activation=0;if(!(stream>>inputs[layer]>>neurons[layer]>>activation))return false;
        int in=inputs[layer],n=neurons[layer];if(in<1||in>128||n<1||n>128||activation<0||activation>2)return false;
        bool gru=layer>=1&&layer<=3;
        int count=gru?3*(in*n+n*n+n):in*n+n;
        for(int j=0,value;j<count;j++)if(!(stream>>value)||value< -128||value>127)return false;
    }
    std::string trailing;if(stream>>trailing)return false;
    return inputs[0]==42&&inputs[1]==neurons[0]&&inputs[2]==neurons[0]+neurons[1]+42&&inputs[3]==neurons[1]+neurons[2]+42&&inputs[4]==neurons[3]&&neurons[4]==22&&inputs[5]==neurons[1]&&neurons[5]==1;
}
float sane(float x){return std::isfinite(x)?std::clamp(x,-1.0f,1.0f):0.f;}
// Exact C layout from libspecbleach v0.4.1 specbleach_denoiser.h.
// Original API (c) 2022 Luciano Dato; LGPL-2.1-or-later.
// Do not use with older incompatible libspecbleach releases.
using SpecParams = SpecbleachDenoiserParameters;
static SpecParams adaptiveParams() {
    SpecParams p{};
    p.reduction_gain=0.1f; // -20dB floor
    p.smoothing_factor=0.4f;
    p.smoothing_mode=static_cast<SpecbleachSmoothingMode>(0); // temporal
    p.dftt_strength=1.0f;
    p.whitening_factor=0.15f;
    p.adaptive_noise=true; // no manual noise-only capture required
    p.noise_estimation_method=static_cast<SpecbleachNoiseEstimationMethod>(0); // SPP-MMSE
    p.masking_depth=0.6f;
    p.suppression_strength=0.6f;
    p.aggressiveness=0.0f;
    p.tonal_reduction_gain=0.25f;
    p.transient_protection_enable=true;
    p.noise_profile_scale=1.0f;
    p.tonal_noise_profile_scale=1.0f;
    return p;
}
}
bool RnnoiseBridge::open(const std::string& path,int rate,const std::string& modelPath){
    close();
    if(rate!=48000){error_="NR3 / RNNoise exige 48000 Hz (SRC ainda nao implementado)";return false;}
    if(path.empty()){error_="Falta rnnoise.dll (ou .so/.dylib)";return false;}
    std::string engine=path;bool modern=false;
    if(!modelPath.empty()){
        std::ifstream input(std::filesystem::u8path(modelPath),std::ios::binary|std::ios::ate);
        if(!input||input.tellg()<=0||input.tellg()>16*1024*1024){error_="Modelo NR3 inexistente, vazio ou maior que 16 MiB.";return false;}
        modelBytes_.resize(static_cast<size_t>(input.tellg()));input.seekg(0);input.read(modelBytes_.data(),modelBytes_.size());
        if(!input){error_="Leitura incompleta do modelo NR3.";close();return false;}
        modern=modelBytes_.size()>=64&&!std::memcmp(modelBytes_.data(),"DNNw",4);
        if(modern){
            if(!validModernRnnoise(modelBytes_)){error_="Modelo binário NR3 malformado ou com arquitetura diferente (esperado RNNoise moderno 128/384 e saídas 1536).";close();return false;}
            engine=(std::filesystem::u8path(path).parent_path()/"rnnoise-modern.dll").u8string();
        }
    }
    handle_=load(engine);
    if(!handle_){error_="Não foi possível abrir o motor RNNoise: "+engine;close();return false;}
    extraWetDelay_=modern?0:480;wetIndex_=0;for(auto& ring:wetDelay_)ring.fill(0);
    create_=reinterpret_cast<Create>(resolve(handle_,"rnnoise_create"));
    destroy_=reinterpret_cast<Destroy>(resolve(handle_,"rnnoise_destroy"));
    frame_=reinterpret_cast<Frame>(resolve(handle_,"rnnoise_process_frame"));
    auto getFrame=reinterpret_cast<int(*)()>(resolve(handle_,"rnnoise_get_frame_size"));if(getFrame&&getFrame()!=480){error_="Motor NR3 com tamanho de bloco incompatível.";close();return false;}
    if(!create_||!destroy_||!frame_){error_="RNNoise nao exporta create/destroy/process_frame";close();return false;}
    if(!modelPath.empty()){
        auto fromBuffer=reinterpret_cast<void*(*)(const void*,int)>(resolve(handle_,"rnnoise_model_from_buffer"));
        auto fromFile=reinterpret_cast<ModelLoad>(resolve(handle_,"rnnoise_model_from_file"));
        modelFree_=reinterpret_cast<ModelFree>(resolve(handle_,"rnnoise_model_free"));
        bool legacy=modelBytes_.size()>31&&std::string(modelBytes_.data(),31).find("rnnoise-nu model file version 1")==0;
        if(!modelFree_){error_="Motor RN3 sem API de modelos externos.";close();return false;}
        if(fromBuffer&&!legacy)model_=fromBuffer(modelBytes_.data(),static_cast<int>(modelBytes_.size()));
        else if(legacy&&fromFile){
            if(!validLegacyModel(modelBytes_)){error_="Modelo clássico malformado ou de arquitetura incompatível.";close();return false;}
            // Keep FILE and backing buffer alive until both states and model are freed.
#ifdef _WIN32
            modelFile_=_wfopen(std::filesystem::u8path(modelPath).c_str(),L"rb");
#else
            modelFile_=std::fopen(modelPath.c_str(),"rb");
#endif
            if(modelFile_)model_=fromFile(modelFile_);
        }else{error_="Este ficheiro binário requer o motor RNNoise moderno; o motor incluído aceita modelos clássicos rnnoise-nu. O modelo ativo não foi substituído.";close();return false;}
        if(!model_){error_="Modelo NR3 incompatível com a arquitetura deste motor.";close();return false;}
    }
    states_[0]=create_(model_);states_[1]=create_(model_);
    if(!loaded()){error_="RNNoise nao inicializou os modelos";close();return false;}
    fill_=read_=remaining_=delayIndex_=delayFilled_=0;error_.clear();return true;
}
void RnnoiseBridge::close() noexcept {
    if(destroy_){for(auto& s:states_){if(s)destroy_(s);s=nullptr;}}
    states_={};if(model_&&modelFree_)modelFree_(model_);model_=nullptr;modelFree_=nullptr;
    if(modelFile_)std::fclose(modelFile_);modelFile_=nullptr;modelBytes_.clear();
    unload(handle_);handle_=nullptr;create_=nullptr;destroy_=nullptr;frame_=nullptr;
    fill_=read_=remaining_=delayIndex_=delayFilled_=0;
}
bool RnnoiseBridge::process(float* data,unsigned frames,float wet) noexcept {
    if(!loaded()||!data||frames>4096)return false;
    wet=std::clamp(wet,0.f,1.f);
    for(unsigned i=0;i<frames;i++){
        for(unsigned c=0;c<2;c++)in_[c][fill_]=sane(data[i*2+c]*inputGain_)*32768.f;
        for(unsigned c=0;c<2;c++){
            const float current=sane(data[i*2+c]);
            const float dry=delayFilled_<1440 ? 0.f : dryDelay_[c][delayIndex_];
            dryDelay_[c][delayIndex_]=current;
            const float raw=remaining_?sane(out_[c][read_]/(32768.f*inputGain_)):0.f;
            float value=raw;if(extraWetDelay_){value=wetDelay_[c][wetIndex_];wetDelay_[c][wetIndex_]=raw;}
            // Common 1440-sample timeline: modern has two internal frames + framing; classic receives an extra 480-sample delay.
            data[i*2+c]=sane(dry*(1.f-wet)+value*wet);
        }
        delayIndex_=(delayIndex_+1)%1440; if(delayFilled_<1440)++delayFilled_;
        if(extraWetDelay_)wetIndex_=(wetIndex_+1)%extraWetDelay_;
        if(remaining_){++read_;--remaining_;}
        if(++fill_==480){
            for(unsigned c=0;c<2;c++)frame_(states_[c],out_[c].data(),in_[c].data());
            fill_=0;read_=0;remaining_=480;
        }
    }
    return true;
}
void RnnoiseBridge::setInputGainDb(double db) noexcept {inputGain_=std::pow(10.f,static_cast<float>(std::clamp(db,-24.0,24.0))/20.f);}
bool SpecbleachBridge::open(const std::string& path,int rate){
    close();
    if(rate<8000||rate>192000){error_="Taxa NR4 invalida";return false;}
    if(path.empty()){error_="Falta specbleach.dll (ou .so/.dylib)";return false;}
    handle_=load(path);
    if(!handle_){error_="Nao foi possivel abrir libspecbleach: "+path;return false;}
    init_=reinterpret_cast<Init>(resolve(handle_,"specbleach_denoiser_initialize"));
    free_=reinterpret_cast<Free>(resolve(handle_,"specbleach_denoiser_free"));
    process_=reinterpret_cast<Process>(resolve(handle_,"specbleach_denoiser_process"));
    latencyFn_=reinterpret_cast<Latency>(resolve(handle_,"specbleach_denoiser_get_latency"));
    loadParams_=reinterpret_cast<LoadParams>(resolve(handle_,"specbleach_denoiser_load_parameters"));
    if(!init_||!free_||!process_||!latencyFn_||!loadParams_){error_="libspecbleach: API v0.4.x nao encontrada";close();return false;}
    // Full mode is required for genuine Temporal / NLM / NLM+DFTT selection.
    // The library asks for 20-100 ms frames in this mode. 10.7 ms (V25) is the low-latency geometry.
    const float frameMs=46.f;
    states_[0]=init_(static_cast<uint32_t>(rate),frameMs,0u);
    states_[1]=init_(static_cast<uint32_t>(rate),frameMs,0u);
    if(!loaded()){error_="libspecbleach nao inicializou";close();return false;}
    const auto config=adaptiveParams();
    if(!loadParams_(states_[0],&config,static_cast<uint32_t>(sizeof(config)))||
       !loadParams_(states_[1],&config,static_cast<uint32_t>(sizeof(config)))){
        error_="libspecbleach: parametros incompativeis (exige v0.4.1)";close();return false;
    }
    latency_=latencyFn_(states_[0]);
    if(latency_>=32768){error_="NR4: latencia interna inesperada";close();return false;}
    delayIndex_=0;for(auto& ring:dryDelay_)ring.fill(0.f);
    error_.clear();return true;
}
void SpecbleachBridge::close() noexcept {
    if(free_){for(auto& s:states_){if(s)free_(s);s=nullptr;}}
    states_={};unload(handle_);handle_=nullptr;init_=nullptr;free_=nullptr;process_=nullptr;latencyFn_=nullptr;loadParams_=nullptr;latency_=0;delayIndex_=0;
}
bool SpecbleachBridge::process(float* data,unsigned frames,float wet) noexcept {
    if(!loaded()||!data||frames>4096)return false;
    wet=std::clamp(wet,0.f,1.f);
    for(unsigned i=0;i<frames;i++)for(unsigned c=0;c<2;c++)in_[c][i]=sane(data[i*2+c]);
    for(unsigned c=0;c<2;c++)if(!process_(states_[c],frames,in_[c].data(),out_[c].data()))return false;
    for(unsigned i=0;i<frames;i++){
        for(unsigned c=0;c<2;c++){
            const float dry=latency_ ? dryDelay_[c][delayIndex_] : in_[c][i];
            if(latency_)dryDelay_[c][delayIndex_]=in_[c][i];
            data[2*i+c]=sane(dry*(1.f-wet)+sane(out_[c][i])*wet);
        }
        if(latency_)delayIndex_=(delayIndex_+1)%latency_;
    }
    return true;
}
bool SpecbleachBridge::setReductionDb(int db) noexcept {return setParameters(db,39,0,10,2);}
bool SpecbleachBridge::setParameters(double reduction,double smoothing,double whitening,double rescale,int algorithm) noexcept {
    if(!loaded()||!loadParams_||reduction<0||reduction>40||smoothing<0||smoothing>100||whitening<0||whitening>100||rescale< -20||rescale>20||algorithm<0||algorithm>2)return false;
    auto p=adaptiveParams();
    p.reduction_gain=std::pow(10.f,-static_cast<float>(reduction)/20.f);
    p.smoothing_factor=static_cast<float>(smoothing/100.0);
    p.whitening_factor=static_cast<float>(whitening/100.0);
    p.noise_profile_scale=std::pow(10.f,static_cast<float>(rescale)/10.f);
    p.smoothing_mode=static_cast<SpecbleachSmoothingMode>(algorithm);
    return loadParams_(states_[0],&p,static_cast<uint32_t>(sizeof(p))) && loadParams_(states_[1],&p,static_cast<uint32_t>(sizeof(p)));
}
