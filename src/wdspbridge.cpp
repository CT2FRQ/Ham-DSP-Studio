#include "wdspbridge.h"
#include <algorithm>
#include <cmath>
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
void* loadLib(const std::string& path) {
    int n=MultiByteToWideChar(CP_UTF8,0,path.c_str(),-1,nullptr,0);
    if(n<=0) return nullptr;
    std::wstring w(static_cast<size_t>(n),L'\0');
    MultiByteToWideChar(CP_UTF8,0,path.c_str(),-1,w.data(),n);
 // Absolute path with backslashes: Windows then also finds fftw3.dll beside the library.
 for(wchar_t& ch:w)if(ch==L'/')ch=L'\\';
    return reinterpret_cast<void*>(LoadLibraryExW(w.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH));
}
void* sym(void* h, const char* n) {return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(h),n));}
void unload(void* h) {if(h) FreeLibrary(reinterpret_cast<HMODULE>(h));}
#else
void* loadLib(const std::string& path) {return dlopen(path.c_str(),RTLD_NOW|RTLD_LOCAL);}
void* sym(void* h, const char* n) {return dlsym(h,n);}
void unload(void* h) {if(h) dlclose(h);}
#endif
}


bool WdspBridge::open(const std::string& path,int rate,unsigned frames) {
 close(); handle_=loadLib(path);
 if(!handle_){error_="Nao foi possivel carregar WDSP AF: "+path;return false;}
 auto version=reinterpret_cast<int(*)()>(sym(handle_,"nr_af_version"));
 if(!version || version()!=0x000C0001){error_="Exige WDSP AF V12; DLL RXA antiga nao aceite";close();return false;}
#define NRLOAD(field,name) field=reinterpret_cast<decltype(field)>(sym(handle_,name)); if(!field){error_=name;close();return false;}
 NRLOAD(create_,"nr_af_create"); NRLOAD(destroy_,"nr_af_destroy");
 NRLOAD(modeFn_,"nr_af_mode"); NRLOAD(process_,"nr_af_process");
 NRLOAD(getParam_,"nr_af_get_parameter");
 NRLOAD(param_,"nr_af_parameter"); NRLOAD(latency_,"nr_af_latency");
#undef NRLOAD
 parallelStatus_=reinterpret_cast<ParallelStatus>(sym(handle_,"nr_af_parallel_status"));
 state_=create_(rate,frames);
 if(!state_){error_="WDSP AF exige 16000/32000/48000/96000 Hz, 256 frames e modelos validos";close();return false;}
 error_.clear();faults_=0;return true;
}
void WdspBridge::close() noexcept {
 if(state_&&destroy_)destroy_(state_);state_=nullptr;
 unload(handle_);handle_=nullptr;parallelStatus_=nullptr;mode_=Mode::Bypass;
 create_=nullptr;destroy_=nullptr;modeFn_=nullptr;process_=nullptr;param_=nullptr;latency_=nullptr;
}
bool WdspBridge::setMode(Mode mode,int model) noexcept {
 if(!loaded())return false;
 if(!modeFn_(state_,static_cast<int>(mode),model))return false;
 mode_=mode;return true;
}
bool WdspBridge::process(float* data,unsigned frames) noexcept {
 if(!loaded() || mode_==Mode::Bypass)return false;
 if(!process_(state_,data,frames)){++faults_;return false;}return true;
}
bool WdspBridge::setAnrValues(int taps,int delay,double gain,double leak) noexcept {
 return loaded()&&param_(state_,0,taps)&&param_(state_,1,delay)&&param_(state_,2,gain)&&param_(state_,3,leak);
}
bool WdspBridge::setEmnrAe(bool enabled) noexcept {return loaded()&&param_(state_,12,enabled?1:0);}
bool WdspBridge::setEmnrMethods(int gain,int npe) noexcept {return loaded()&&param_(state_,10,gain)&&param_(state_,11,npe);}
bool WdspBridge::setFloor(double db) noexcept {return loaded()&&param_(state_,30,db);}
bool WdspBridge::setAdvanced(int id,double value) noexcept {return loaded()&&id>=31&&id<=36&&param_(state_,id,value);}
