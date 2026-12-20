#include "spectrum.h"
#include <iostream>
int main(){constexpr int n=4096,rate=48000,bin=86;constexpr double pi=3.141592653589793;std::vector<float> data(n);
 for(int i=0;i<n;i++)data[i]=float(0.5*std::sin(2*pi*bin*i/n));
 for(int window=0;window<4;window++){auto spectrum=computeSpectrum(data,rate,n,window);if(std::abs(spectrum.db[bin]-(-6.020599913))>0.02)return 1;auto peak=std::max_element(spectrum.db.begin(),spectrum.db.end())-spectrum.db.begin();if(peak!=bin)return 2;}
 std::cout<<"PASS: Hann/Hamming/Blackman/Rectangular, coherent tone amplitude -6.0206 dBFS, calibrated frequency bin.\n";
}
