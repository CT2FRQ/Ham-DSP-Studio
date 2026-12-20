/* Diagnostic build only: unity neural gains through the real analysis/pitch/
 * synthesis path. The runtime engine does NOT compile this file. */
#include "rnn.h"
static void nr_probe_gains(const RNNoise* model,RNNState* state,float* gains,float* vad,const float* input,int arch){
 (void)model;(void)state;(void)input;(void)arch;
 for(int i=0;i<32;i++)gains[i]=1;*vad=1;
}
#define compute_rnn nr_probe_gains
#include "../external/rnnoise-modern/src/denoise.c"
