// Test-only SpecBleach ABI mock. No actual spectral reduction here.
#include <cstdint>
struct State{int rate;};
extern "C" {
void* specbleach_denoiser_initialize(uint32_t r,float,unsigned){return new State{static_cast<int>(r)};}
void specbleach_denoiser_free(void* p){delete static_cast<State*>(p);}
bool specbleach_denoiser_load_parameters(void* s,const void* data,uint32_t size){return s&&data&&size>0;}
bool specbleach_denoiser_process(void* s,uint32_t n,const float* in,float* out){
    if(!s||!n||!in||!out)return false;
    for(uint32_t i=0;i<n;i++)out[i]=in[i]*0.25f;
    return true;
}
uint32_t specbleach_denoiser_get_latency(const void*){return 256;}
}
