#include "audiomonitor.h"
#include "spectrum.h"
#include <iostream>
#include <memory>
int main(){auto ring=std::make_unique<AudioMonitorRing>();constexpr int rate=48000,n=4096,k=85,j=173;for(int i=0;i<50000;i++){ring->push(float(.3*std::sin(2*3.141592653589793*k*i/n)),float(.2*std::sin(2*3.141592653589793*j*i/n)));if(i%256==255)ring->commit();}ring->commit();
 auto l=computeSpectrum(ring->snapshot(n,1),rate,n,0),r=computeSpectrum(ring->snapshot(n,2),rate,n,0),m=computeSpectrum(ring->snapshot(n,0),rate,n,0);
 if(std::abs(l.db[k]-20*std::log10(.3))>.02||std::abs(r.db[j]-20*std::log10(.2))>.02)return 1;
 if(l.db[n/2-k]>-110||r.db[n/2-j]>-110)return 2;
 if(l.db[j]>-90||r.db[k]>-90)return 3;
 if(std::abs(m.db[k]-20*std::log10(.15))>.03||std::abs(m.db[j]-20*std::log10(.1))>.03)return 4;
 for(int window=0;window<4;window++){auto fft=computeSpectrum(ring->snapshot(n,1),rate,n,window);if(fft.db[n/2-k]>-100)return 5;}
 std::cout<<"PASS real stereo deinterleave, amplitude calibration and no Nyquist mirror\n";return 0;}
