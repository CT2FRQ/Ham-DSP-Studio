// Test-only RNNoise ABI mock. No real neural network here.
#include <cstddef>
extern "C" {
void* rnnoise_create(void*) {return new int{1};}
void rnnoise_destroy(void* p){delete static_cast<int*>(p);}
float rnnoise_process_frame(void* state,float* out,const float* in){
    if(!state)return 0;
    for(int i=0;i<480;i++)out[i]=in[i]*0.5f;
    return 0.95f;
}
}
