// Dummy C ABI used ONLY for automated bridge testing.
// This is NOT the WDSP DSP library and must never ship as a production DLL.
static int selected=0,model=0;
extern "C" {
void OpenChannel(int,int,int,int,int,int,int,int,double,double,double,double,int){}
void CloseChannel(int){}
int SetChannelState(int,int,int){return 0;}
void SetRXAMode(int,int){}
void SetRXAAGCMode(int,int){}
void SetRXABandpassRun(int,int){}
void SetRXAPanelGain1(int,double){}
void SetRXAANRRun(int,int x){if(x)selected=1;else if(selected==1)selected=0;}
void SetRXAEMNRRun(int,int x){if(x)selected=2;else if(selected==2)selected=0;}
void SetRXANNRRun(int,int x){if(x)selected=5;else if(selected==5)selected=0;}
int SetRXANNRModel(int,int m){model=m;return 0;}
int GetRXANNRModel(int){return model;}
void SetRXAEMNRgainMethod(int,int){}
void SetRXAEMNRnpeMethod(int,int){}
void SetRXAEMNRaeRun(int,int){}
void fexchange0(int,double* in,double* out,int* error){
  *error=0;
  const double mul=selected==1?0.8:selected==2?0.65:selected==5?(0.50+0.05*model):1.0;
  for(int i=0;i<256;i++){out[i*2]=in[i*2]*mul;out[i*2+1]=in[i*2]*mul;}
}
}
