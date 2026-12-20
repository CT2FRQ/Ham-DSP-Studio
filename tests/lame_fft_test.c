#include "lame.h"
#include "machine.h"
#include "encoder.h"
#include "util.h"
#include "fft.h"
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
int main(void){
 lame_internal_flags* g=(lame_internal_flags*)calloc(1,sizeof(*g));g->cd_psy=calloc(1,sizeof(*g->cd_psy));init_fft(g);sample_t input[1152];const sample_t* data[2]={input,input};FLOAT longResult[BLKSIZE],shortResult[3][BLKSIZE_s];unsigned random=123;double worst=0,pi=3.14159265358979323846;
 for(int kind=0;kind<4;kind++){for(int i=0;i<1152;i++){random=random*1664525u+1013904223u;input[i]=kind==0?(i==400?1.f:0.f):kind==1?.7f:kind==2?(FLOAT)sin(2*pi*73*i/BLKSIZE):(int)(random>>16)/65536.f-.5f;}fft_long(g,longResult,0,data);fft_short(g,shortResult,0,data);
  for(int sizeIndex=0;sizeIndex<4;sizeIndex++){int n=sizeIndex?BLKSIZE_s:BLKSIZE,offset=sizeIndex?192*sizeIndex:0;FLOAT* result=sizeIndex?shortResult[sizeIndex-1]:longResult;for(int k=0;k<n;k++){double expected=0;for(int i=0;i<n;i++){double a=2*pi*(i+.5)/n,w=sizeIndex?.5-.5*cos(a):.42-.5*cos(a)+.08*cos(2*a),phase=2*pi*k*i/n;expected+=input[offset+i]*w*(cos(phase)+sin(phase));}double error=fabs(result[k]-expected)/fmax(1.,fabs(expected));if(error>worst)worst=error;}}
 }
 printf("Independent direct DHT oracle: max normalized error %.9g\n",worst);free(g->cd_psy);free(g);return worst<.0001?0:1;
}
