#ifndef NR6_SPECTRUM_H
#define NR6_SPECTRUM_H
#include <math.h>
static double nr6_ramp(double x){if(x<=0)return 0;if(x>=1)return 1;return x*x*(3-2*x);}
/* Real spectral weights, no dry audio and no new STFT framing. Edge width 100 Hz. */
static double nr6_band_gain(double hz,double low,double high){
 double lo=low<=0?1:nr6_ramp((hz-low+50)/100);
 double hi=high>=8000?1:1-nr6_ramp((hz-high+50)/100);
 return lo*hi;
}
static double nr6_shelf_gain(double hz,double bass,double treble){
 if(bass==0&&treble==0)return 1;
 double db=bass*(1-nr6_ramp(hz/600))+treble*nr6_ramp((hz-1500)/2500);
 return pow(10,db/20);
}
#endif
