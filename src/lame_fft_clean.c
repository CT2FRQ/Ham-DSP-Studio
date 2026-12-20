/* Independent radix-2 DFT adapter for LAME 3.100. LGPL-2.0-or-later.
 * Mathematical Blackman/Hann windows and H[k]=Re(DFT[k])-Im(DFT[k]).
 * This replaces, and does not include, the upstream Mayer FHT implementation.
 */
#include "lame.h"
#include "machine.h"
#include "encoder.h"
#include "util.h"
#include "fft.h"
#include <math.h>
static void transform(const sample_t* input,FLOAT* output,int count,int offset,int shortWindow){
 double re[BLKSIZE],im[BLKSIZE];const double pi=3.14159265358979323846;
 for(int i=0;i<count;i++){double a=2*pi*(i+.5)/count,w=shortWindow?.5-.5*cos(a):.42-.5*cos(a)+.08*cos(2*a);re[i]=input[offset+i]*w;im[i]=0;}
 for(unsigned i=1,j=0;i<(unsigned)count;i++){unsigned bit=count>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j){double t=re[i];re[i]=re[j];re[j]=t;}}
 for(int span=2;span<=count;span*=2){double angle=-2*pi/span,cr=cos(angle),ci=sin(angle);for(int first=0;first<count;first+=span){double wr=1,wi=0;for(int j=0;j<span/2;j++){int a=first+j,b=a+span/2;double tr=wr*re[b]-wi*im[b],ti=wr*im[b]+wi*re[b];re[b]=re[a]-tr;im[b]=im[a]-ti;re[a]+=tr;im[a]+=ti;double next=wr*cr-wi*ci;wi=wr*ci+wi*cr;wr=next;}}}
 for(int i=0;i<count;i++)output[i]=(FLOAT)(re[i]-im[i]);
}
void fft_long(lame_internal_flags const* gfc,FLOAT x[BLKSIZE],int channel,const sample_t* const data[2]){(void)gfc;transform(data[channel],x,BLKSIZE,0,0);}
void fft_short(lame_internal_flags const* gfc,FLOAT x[3][BLKSIZE_s],int channel,const sample_t* const data[2]){(void)gfc;for(int block=0;block<3;block++)transform(data[channel],x[block],BLKSIZE_s,192*(block+1),1);}
void init_fft(lame_internal_flags* gfc){const double pi=3.14159265358979323846;for(int i=0;i<BLKSIZE;i++){double a=2*pi*(i+.5)/BLKSIZE;gfc->cd_psy->window[i]=(FLOAT)(.42-.5*cos(a)+.08*cos(2*a));}for(int i=0;i<BLKSIZE_s/2;i++)gfc->cd_psy->window_s[i]=(FLOAT)(.5-.5*cos(2*pi*(i+.5)/BLKSIZE_s));gfc->fft_fht=0;}
