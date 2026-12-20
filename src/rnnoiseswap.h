#pragma once
#include "thirdparty_nr.h"
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <memory>
#include <algorithm>

// Model construction/destruction is owned by a loader, never a PortAudio callback.
// The DSP worker owns current_/next_ until it hands the old state back via retired_.
class RnnoiseSwap {
    RnnoiseBridge *current_=nullptr,*next_=nullptr;
    std::atomic<RnnoiseBridge*> pending_{nullptr},retired_{nullptr};
    std::atomic<bool> ready_{false};std::thread loader_;
    mutable std::mutex mutex_;std::condition_variable changed_;
    bool stop_=false;unsigned revision_=0;std::string library_,requested_,status_;int rate_=48000;
    unsigned warm_=0,fade_=0;std::atomic<unsigned> appliedRevision_{0};
    void loadLoop(){
        unsigned seen=0;
        for(;;){
            delete retired_.exchange(nullptr,std::memory_order_acq_rel);
            std::string path;unsigned revision;
            {std::unique_lock<std::mutex> lock(mutex_);changed_.wait_for(lock,std::chrono::milliseconds(30),[&]{return stop_||revision_!=seen;});
             if(stop_)break;if(revision_==seen)continue;path=requested_;revision=revision_;seen=revision;}
            auto candidate=std::make_unique<RnnoiseBridge>();bool ok=candidate->open(library_,rate_,path);
            {std::lock_guard<std::mutex> lock(mutex_);if(stop_||revision!=revision_)continue;
             if(!ok){status_="Modelo recusado; o modelo ativo foi mantido. "+candidate->lastError();continue;}
             candidate->requestTag=revision;status_="Modelo preparado; a aguardar transição no áudio.";}
            delete pending_.exchange(candidate.release(),std::memory_order_acq_rel);
        }
        delete retired_.exchange(nullptr);
    }
public:
    ~RnnoiseSwap(){close();}
    bool open(const std::string& library,int rate,const std::string& model){
        close();library_=library;rate_=rate;requested_=model;revision_=0;appliedRevision_=0;stop_=false;
        auto p=std::make_unique<RnnoiseBridge>();
        if(!p->open(library,rate,model)){status_=p->lastError();return false;}
        current_=p.release();ready_=true;status_=model.empty()?"NR3: modelo clássico integrado ativo.":"NR3: modelo externo ativo.";
        loader_=std::thread([this]{loadLoop();});return true;
    }
    void requestModel(const std::string& path){
        std::lock_guard<std::mutex> lock(mutex_);if(!loader_.joinable()||path==requested_)return;
        requested_=path;++revision_;status_="A validar e preparar o modelo NR3 em segundo plano…";changed_.notify_one();
    }
    void close()noexcept{
        {std::lock_guard<std::mutex> lock(mutex_);stop_=true;changed_.notify_one();}
        if(loader_.joinable())loader_.join();
        delete pending_.exchange(nullptr);delete retired_.exchange(nullptr);delete next_;delete current_;
        next_=current_=nullptr;ready_=false;warm_=fade_=0;
    }
    bool loaded()const noexcept{return ready_.load(std::memory_order_acquire);}
    std::string lastError()const{std::lock_guard<std::mutex> lock(mutex_);return revision_&&appliedRevision_.load()==revision_?"NR3: modelo aplicado sem parar o áudio.":status_;}
    unsigned latencyFrames()const noexcept{return 1440;}
    void setInputGainDb(double db)noexcept{if(current_)current_->setInputGainDb(db);if(next_)next_->setInputGainDb(db);gainDb_=db;}
    double gainDb_=0;
    bool process(float* data,unsigned frames,float wet)noexcept{
        if(!current_||frames>4096)return false;
        if(!next_&&!retired_.load(std::memory_order_acquire)){
            next_=pending_.exchange(nullptr,std::memory_order_acq_rel);
            if(next_){float zeros[960]{};next_->setInputGainDb(gainDb_);unsigned phase=current_->phase();if(phase)next_->process(zeros,phase,wet);warm_=2400;fade_=960;}
        }
        std::array<float,8192> fresh{};if(next_)std::copy(data,data+frames*2,fresh.begin());
        if(!current_->process(data,frames,wet))return false;
        if(!next_)return true;
        if(!next_->process(fresh.data(),frames,wet))return false;
        for(unsigned i=0;i<frames;i++){
            if(warm_){--warm_;continue;}
            float mix=fade_?1.f-float(--fade_)/960.f:1.f;
            for(int c=0;c<2;c++)data[i*2+c]+=(fresh[i*2+c]-data[i*2+c])*mix;
        }
        if(!warm_&&!fade_){retired_.store(current_,std::memory_order_release);current_=next_;appliedRevision_=current_->requestTag;next_=nullptr;}
        return true;
    }
};
