#pragma once
#include <vector>
#include <complex>
#include <cmath>
#include <algorithm>
struct SpectrumFrame {std::vector<float> db;int rate=48000,n=4096;};
// One-sided peak amplitude per FFT bin, coherent-gain corrected; not PSD.
inline SpectrumFrame computeSpectrum(const std::vector<float>& samples,int rate,int n,int window){
 n=std::clamp(n,1024,8192);if((n&(n-1))!=0)n=4096;
 std::vector<std::complex<double>> x(n);double sumWindow=0;
 constexpr double pi=3.14159265358979323846;
 for(int i=0;i<n;i++){
   const double phase=2*pi*i/(n-1);
   const double w=window==1?0.54-0.46*std::cos(phase):window==2?0.42-0.5*std::cos(phase)+0.08*std::cos(2*phase):window==3?1.0:0.5-0.5*std::cos(phase);
   const int index=static_cast<int>(samples.size())-n+i;
   x[i]=(index>=0?double(samples[index]):0.0)*w;sumWindow+=w;
 }
 for(int i=1,j=0;i<n;i++){int bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(x[i],x[j]);}
 for(int len=2;len<=n;len<<=1){auto root=std::polar(1.0,-2*pi/len);for(int i=0;i<n;i+=len){std::complex<double> w=1;for(int j=0;j<len/2;j++){auto u=x[i+j],v=x[i+j+len/2]*w;x[i+j]=u+v;x[i+j+len/2]=u-v;w*=root;}}}
 SpectrumFrame result;result.n=n;result.rate=rate;result.db.resize(n/2+1);
 for(int k=0;k<=n/2;k++){double scale=(k==0||k==n/2)?1.0:2.0;result.db[k]=static_cast<float>(20*std::log10(std::max(1e-9,std::abs(x[k])*scale/sumWindow)));}
 return result;
}
