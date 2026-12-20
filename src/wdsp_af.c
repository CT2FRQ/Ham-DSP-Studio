/* V08 AF adapter, GPL-2.0-or-later. Original WDSP algorithms (c) Warren Pratt.
 * Compile nnr.c here so its private model array stays private to this TU.
 * No RXA channel, demodulator, AGC, IQ synthesis or receiver threads are used.
 * Call all functions on one owning DSP worker, never on the PortAudio callback.
 */
#include "../external/wdsp_upstream/wdsp 2.11/Source/nnr.c"
#include <process.h>
#include <avrt.h>
#include <xmmintrin.h>
typedef struct NR_AF {
    unsigned frames;
    int mode, model, mono;
    double voice[12];
    double smooth_attack_ms, smooth_release_ms;
    double buf[2][512];
    ANR anr[2]; EMNR emnr[2]; NNR nnr[2]; ANF anf[2]; int anf_run;
    HANDLE right_request, right_done, right_thread;
    volatile LONG right_stop;
    int parallel;
    /* V27.3 NR2+: a second NR2 pass on the output of the first. plus = 0..100 % of the second
     * pass mixed over the first (delayed to match); 0 = original NR2, nothing extra runs. */
    EMNR emnr2[2]; double buf2[2][512]; double* dline[2]; int dlen, dpos, plus_fsize, rate; double plus;
    int pre_anf; /* V27.6: automatic notch (WDSP ANF, as in Thetis) on its own, used by the input stage in mode 0 */
} NR_AF;
/* Two private channel states; this worker only executes channel 1. The owner
 * waits for completion before parameters, model changes or destruction. */
static unsigned __stdcall nr_af_right_worker(void* context) {
    NR_AF* a=(NR_AF*)context;DWORD task_index=0;
    HANDLE task=AvSetMmThreadCharacteristicsW(L"Pro Audio",&task_index);
    unsigned csr=_mm_getcsr();_mm_setcsr(csr|0x8040);
    if(task)AvSetMmThreadPriority(task,AVRT_PRIORITY_HIGH);
    for(;;){
        if(WaitForSingleObject(a->right_request,INFINITE)!=WAIT_OBJECT_0)break;
        if(InterlockedCompareExchange(&a->right_stop,0,0))break;
        xnnr(a->nnr[1],0);SetEvent(a->right_done);
    }
    _mm_setcsr(csr);if(task)AvRevertMmThreadCharacteristics(task);return 0;
}
static void nr_af_stop_right(NR_AF* a){
    if(a->right_thread){InterlockedExchange(&a->right_stop,1);SetEvent(a->right_request);WaitForSingleObject(a->right_thread,INFINITE);CloseHandle(a->right_thread);a->right_thread=0;}
    if(a->right_request){CloseHandle(a->right_request);a->right_request=0;}
    if(a->right_done){CloseHandle(a->right_done);a->right_done=0;}
}
PORT int nr_af_parallel(NR_AF* a,int enabled){if(!a||(enabled!=0&&enabled!=1))return 0;a->parallel=enabled&&a->right_thread!=0;return enabled?a->parallel:1;}
PORT int nr_af_parallel_status(NR_AF* a){return a&&a->right_thread&&a->parallel;}
PORT int nr_af_version(void) { return 0x000C0001; }
PORT void nr_af_destroy(NR_AF* a) {
    if (!a) return;
    nr_af_stop_right(a);
    for (int c=0;c<2;c++) {
        if(a->anf[c]) destroy_anf(a->anf[c]);
        if(a->anr[c]) destroy_anr(a->anr[c]);
        if(a->emnr[c]) destroy_emnr(a->emnr[c]);
        if(a->nnr[c]) destroy_nnr(a->nnr[c]);
        if(a->emnr2[c]) destroy_emnr(a->emnr2[c]);
        free(a->dline[c]);
    }
    free(a);
}
PORT NR_AF* nr_af_create(int rate, unsigned frames) {
    if((rate!=16000 && rate!=32000 && rate!=48000 && rate!=96000) || frames!=256) return 0;
    NR_AF* a=(NR_AF*)calloc(1,sizeof(NR_AF)); if(!a) return 0;
    a->frames=frames; a->voice[0]=45; a->voice[1]=12; a->voice[2]=120; a->voice[3]=80; a->voice[4]=5000; a->voice[5]=25; a->voice[6]=2200; a->voice[10]=100; a->voice[11]=1;
    for(int c=0;c<2;c++) {
        a->anf[c]=create_anf(1,0,frames,a->buf[c],a->buf[c],ANF_DLINE_SIZE,64,16,0.0001,0.1,1.0,0.0,200.0,6.25e-12,6.25e-10,1.0,3.0);
        a->anr[c]=create_anr(1,0,frames,a->buf[c],a->buf[c],ANR_DLINE_SIZE,
            25,7,0.000145,0.013,120.0,120.0,200.0,0.001,6.25e-10,1.0,3.0);
        a->emnr[c]=create_emnr(1,0,frames,a->buf[c],a->buf[c],4096,4,rate,0,1.0,2,1,1);
        a->nnr[c]=create_nnr(1,0,frames,a->buf[c],a->buf[c],rate,-55.0,1);
        a->emnr2[c]=create_emnr(1,0,frames,a->buf2[c],a->buf2[c],1024,4,rate,0,1.0,2,1,1);
        a->dline[c]=(double*)calloc(2*4096,sizeof(double));
        if(!a->emnr2[c]||!a->dline[c]||!a->anr[c]||!a->emnr[c]||!a->nnr[c]||!a->nnr[c]->net || !getRun_nnr(a->nnr[c])) {
            nr_af_destroy(a); return 0;
        }
    }
    {SYSTEM_INFO system;GetSystemInfo(&system);if(system.dwNumberOfProcessors>1){
        a->right_request=CreateEventW(0,FALSE,FALSE,0);a->right_done=CreateEventW(0,FALSE,FALSE,0);
        if(a->right_request&&a->right_done)a->right_thread=(HANDLE)_beginthreadex(0,0,nr_af_right_worker,a,0,0);
        if(!a->right_thread)nr_af_stop_right(a);else a->parallel=1;
    }}
    a->plus_fsize=1024; a->dlen=1024-(int)frames; a->rate=rate;
    return a;
}
static void nr_af_plus_reset(NR_AF* a){for(int c=0;c<2;c++){flush_emnr(a->emnr2[c]);memset(a->dline[c],0,2*4096*sizeof(double));}a->dpos=0;}
PORT int nr_af_mode(NR_AF* a,int mode,int model) {
    if(!a || (mode!=0 && mode!=1 && mode!=2 && mode!=5 && mode!=6) || model<0 || model>3) return 0;
    if(mode==5||mode==6) for(int c=0;c<2;c++) {
        if(!a->nnr[c]->nets[model] || setModel_nnr(a->nnr[c],model)!=model) return 0;
    }
    if(a->mode!=mode) for(int c=0;c<2;c++) {
        flush_anf(a->anf[c]); flush_anr(a->anr[c]); flush_emnr(a->emnr[c]); flush_nnr(a->nnr[c]);
    }
    if(a->mode!=mode)nr_af_plus_reset(a);
    for(int c=0;c<2;c++) NNR_ALL_MODELS(a->nnr[c],setVoice_nnet(n,mode==6?a->voice[0]:0,mode==6?a->voice[1]:12,mode==6?a->voice[2]:0));
    for(int c=0;c<2;c++)NNR_ALL_MODELS(a->nnr[c],setSpectrum_nnet(n,mode==6,a->voice+3));
    a->mode=mode; a->model=model; return 1;
}
PORT unsigned nr_af_latency(NR_AF* a) {
    if(!a)return 0;
    if((a->mode==5||a->mode==6))return getDelay_nnr(a->nnr[0]);
    if(a->mode==2)return a->emnr[0]->fsize-(int)a->frames+(a->plus>0?a->dlen:0); /* measured: first full window minus one block, per pass */
    return 0;
}
extern void post2_calc_w(EMNR a);
PORT int nr_af_parameter(NR_AF* a,int id,double value) {
    if(!a || !isfinite(value)) return 0;
    if(id>=50&&id<=61){
        if((id==50&&(value<0||value>90))||(id==51&&(value<3||value>30))||(id==52&&(value<0||value>1000)))return 0;
        if((id==53&&(value<0||value>500))||(id==54&&(value<1000||value>8000))||(id==55&&(value<0||value>90))||(id==56&&(value<500||value>5000))||(id==57&&(value<0||value>100))||((id==58||id==59)&&(value< -6||value>6))||(id==60&&(value<0||value>100))||(id==61&&value!=0&&value!=1))return 0;
        a->voice[id-50]=value;
        if(a->mode==6)for(int c=0;c<2;c++)NNR_ALL_MODELS(a->nnr[c],setVoice_nnet(n,a->voice[0],a->voice[1],a->voice[2]));
        if(a->mode==6)for(int c=0;c<2;c++)NNR_ALL_MODELS(a->nnr[c],setSpectrum_nnet(n,1,a->voice+3));
        return 1;
    }
    if(id==37){if(value<0||value>120)return 0;for(int c=0;c<2;c++)NNR_ALL_MODELS(a->nnr[c],setMemory_nnet(n,value));return 1;}
    if((id>=31 && id<=36) && (
       (id==31 && (value<0 || value>24)) ||
       (id==32 && (value<0 || value>4)) ||
       (id==33 && (value<0 || value>40)) ||
       (id==34 && (value<0.05 || value>30)) ||
       ((id==35 || id==36) && (value<0 || value>500))))return 0;
    if((id==0 && (value<1||value>2048)) || (id==1 && (value<1||value>2047)) ||
       (id==2 && (value<0.000001||value>0.001)) || (id==3 && (value<0.001||value>1)) ||
       (id==10 && (value<0||value>3)) || (id==11 && (value<0||value>2)) ||
       (id==12 && value!=0 && value!=1) || (id==30 && (value>0||value< -60))) return 0;
    if((id==13&&(value< -30||value>30))||(id==14&&(value<0||value>1))||
       (id==15&&value!=0&&value!=1)||(id==16&&(value<0||value>100))||
       (id==17&&(value<0||value>100))||(id==18&&(value<0.2||value>100))||
       (id==19&&(value<0||value>100))||(id==40&&value!=0&&value!=1)||
       ((id==41||id==42)&&(value<1||value>2047))||
       (id==43&&(value<0.000001||value>0.001))||(id==44&&(value<0.001||value>1)))return 0;
    if(id==20){if(value<0||value>100)return 0;if((a->plus>0)!=(value>0))nr_af_plus_reset(a);a->plus=value;return 1;}
    if(id==21){if(value!=0&&value!=1&&value!=2)return 0;int f=1024<<(int)value; /* 0,1,2 = 1024, 2048, 4096 */if(f!=a->plus_fsize){for(int c=0;c<2;c++){EMNR e=create_emnr(1,0,a->frames,a->buf2[c],a->buf2[c],f,4,a->rate,0,1.0,2,1,1);if(!e)return 0;destroy_emnr(a->emnr2[c]);a->emnr2[c]=e;}a->plus_fsize=f;a->dlen=f-(int)a->frames;nr_af_plus_reset(a);}return 1;}
    if(id==46){if(value!=0&&value!=1)return 0;if(!a->pre_anf&&value)for(int c=0;c<2;c++)flush_anf(a->anf[c]);a->pre_anf=(int)value;return 1;}
    if(id==45){if(value!=0&&value!=1)return 0;if(a->mono&&value==0){flush_anf(a->anf[1]);flush_anr(a->anr[1]);flush_emnr(a->emnr[1]);flush_nnr(a->nnr[1]);}a->mono=(int)value;return 1;}
    for(int c=0;c<2;c++) {
        ANR n=a->anr[c]; EMNR e=a->emnr[c];
        switch(id) {
        case 0:n->n_taps=(int)value;flush_anr(n);break;
        case 1:n->delay=(int)value;flush_anr(n);break;
        case 2:n->two_mu=value;flush_anr(n);break;
        case 3:n->gamma=value;flush_anr(n);break;
        case 10:e->g.gain_method=(int)value;break;
        case 11:e->g.npe_method=(int)value;break;
        case 12:e->g.ae_run=(int)value;break;
        case 13:e->g.zeta_thresh=value;break;
        case 14:e->ae.t2=value;break;
        case 15:e->post2.run=(int)value;break;
        case 16:e->post2.nlevel=value/100.0;break;
        case 17:e->post2.factor=value/100.0;break;
        case 18:e->post2.tc_decay=value;e->post2.rate_decay=exp(-e->fsize/(value*e->rate*e->ovrlp));e->post2.olddmag=0;break;
        case 19:e->post2.taper=value/100.0;post2_calc_w(e);break;
        case 40:a->anf_run=(int)value;break;
        /* V2.7.16, as in WDSP 2.2.0: only new taps or delay start the adaptation again; a new gain or
           leakage acts on the filter as it is, and the same value changes nothing. */
        case 41:if(a->anf[c]->n_taps!=(int)value){a->anf[c]->n_taps=(int)value;flush_anf(a->anf[c]);}break;
        case 42:if(a->anf[c]->delay!=(int)value){a->anf[c]->delay=(int)value;flush_anf(a->anf[c]);}break;
        case 43:a->anf[c]->two_mu=value;break;
        case 44:a->anf[c]->gamma=value;break;
        case 30:a->nnr[c]->mask_floor=value;NNR_ALL_MODELS(a->nnr[c],setFloor_nnet(n,value));break;
        case 31:NNR_ALL_MODELS(a->nnr[c],setMaxGain_nnet(n,value));break;
        case 32:NNR_ALL_MODELS(a->nnr[c],setAlpha_nnet(n,value));break;
        case 33:NNR_ALL_MODELS(a->nnr[c],setKnee_nnet(n,value));break;
        case 34:NNR_ALL_MODELS(a->nnr[c],setTau_nnet(n,value));break;
        case 35:a->smooth_attack_ms=value;NNR_ALL_MODELS(a->nnr[c],setSmooth_nnet(n,value,a->smooth_release_ms));break;
        case 36:a->smooth_release_ms=value;NNR_ALL_MODELS(a->nnr[c],setSmooth_nnet(n,a->smooth_attack_ms,value));break;
        default:return 0;
        }
    }
    return 1;
}
PORT int nr_af_process(NR_AF* a,float* data,unsigned frames) {
    if(!a || !data || frames!=a->frames)return 0;
    if(a->mode==0&&!a->pre_anf)return 1;
    for(int c=0;c<(a->mono?1:2);c++) {
        for(unsigned i=0;i<frames;i++) {
            if(!isfinite(data[2*i+c]))return 0;
            a->buf[c][2*i]=data[2*i+c]; a->buf[c][2*i+1]=0;
        }
    }
    /* Synchronize only on blocks which reach an inference hop. */
    int parallel=(a->mode==5||a->mode==6)&&!a->mono&&a->parallel&&a->right_thread&&
       (a->nnr[0]->nacc+(a->nnr[0]->dcount+(int)frames)/a->nnr[0]->decim>=a->nnr[0]->hop);
    if(parallel){SetEvent(a->right_request);xnnr(a->nnr[0],0);if(WaitForSingleObject(a->right_done,INFINITE)!=WAIT_OBJECT_0)return 0;}
    else for(int c=0;c<(a->mono?1:2);c++) {
        if(a->mode==0&&a->pre_anf)xanf(a->anf[c],0);
        if(a->mode==1){xanr(a->anr[c],0);if(a->anf_run)xanf(a->anf[c],0);}
        if(a->mode==2){
            xemnr(a->emnr[c],0);
            if(a->plus>0){
                const double k=a->plus/100.0;double* d=a->dline[c];const int n=a->dlen;
                memcpy(a->buf2[c],a->buf[c],2*a->frames*sizeof(double));xemnr(a->emnr2[c],0);
                for(unsigned i=0;i<a->frames;i++){
                    const int p=(a->dpos+(int)i)%n;const double first=d[p];d[p]=a->buf[c][2*i];
                    a->buf[c][2*i]=first+k*(a->buf2[c][2*i]-first);
                }
            }
        }
        if((a->mode==5||a->mode==6))xnnr(a->nnr[c],0);
    }
    for(unsigned i=0;i<frames;i++)for(int c=0;c<2;c++) {
        double x=a->buf[a->mono?0:c][2*i]; if(!isfinite(x)||fabs(x)>16)return 0;
    }
    if(a->mode==2&&a->plus>0)a->dpos=(a->dpos+(int)frames)%a->dlen;
    for(unsigned i=0;i<frames;i++)for(int c=0;c<2;c++)data[2*i+c]=(float)a->buf[a->mono?0:c][2*i];
    return 1;
}

// Diagnostic readback from actual DSP objects, not a UI shadow copy.
PORT double nr_af_get_parameter(NR_AF* a,int id) {
 if(!a)return NAN;if(id>=50&&id<=61)return a->voice[id-50]; ANR n=a->anr[0];EMNR e=a->emnr[0];NNET net=a->nnr[0]->nets[a->nnr[0]->model];double att,rel;
 switch(id){
 case 50:return a->voice[0];case 51:return a->voice[1];case 52:return a->voice[2];
 case 0:return n->n_taps;case 1:return n->delay;case 2:return n->two_mu;case 3:return n->gamma;
 case 10:return e->g.gain_method;case 11:return e->g.npe_method;case 12:return e->g.ae_run;
 case 13:return e->g.zeta_thresh;case 14:return e->ae.t2;case 15:return e->post2.run;
 case 16:return e->post2.nlevel*100;case 17:return e->post2.factor*100;
 case 18:return e->post2.tc_decay;case 19:return e->post2.taper*100;
 case 30:return a->nnr[0]->mask_floor;case 31:return getMaxGain_nnet(net);
 case 32:return getAlpha_nnet(net);case 33:return getKnee_nnet(net);case 34:return getTau_nnet(net);
 case 35:getSmooth_nnet(net,&att,&rel);return att;case 36:getSmooth_nnet(net,&att,&rel);return rel;
 case 37:return getMemory_nnet(net);
 case 46:return a->pre_anf;case 20:return a->plus;case 21:return a->plus_fsize==1024?0:a->plus_fsize==2048?1:2;
 case 45:return a->mono;case 40:return a->anf_run;case 41:return a->anf[0]->n_taps;case 42:return a->anf[0]->delay;
 case 43:return a->anf[0]->two_mu;case 44:return a->anf[0]->gamma;
 default:return NAN;
 }
}

/* V12 standalone original WCPAGC. Its two components carry L/R; pmode=0
 * detects max(abs(L),abs(R)), NOT a fabricated RF I/Q signal. */
typedef struct {WCPAGC p;double buf[512];unsigned frames;int preset;} NR_AGC;
PORT void nr_agc_destroy(NR_AGC* a){if(a){if(a->p)destroy_wcpagc(a->p);free(a);}}
PORT NR_AGC* nr_agc_create(int rate,unsigned frames){
 if(rate<8000||rate>96000||frames!=256)return 0;
 NR_AGC* a=(NR_AGC*)calloc(1,sizeof(NR_AGC));if(!a)return 0;a->frames=frames;
 a->p=create_wcpagc(1,3,0,a->buf,a->buf,frames,rate,0.002,0.250,4,1.0,1.0,1.0,1.0,pow(10.0,-18.0/20),0.250,0.005,5.0,0,0.500,0.250,0.250,0.100);
 if(!a->p){nr_agc_destroy(a);return 0;}return a;
}
PORT int nr_agc_configure(NR_AGC* a,double target,double boost,double threshold,double attack,double release){
 if(!a||!isfinite(target)||!isfinite(boost)||!isfinite(threshold)||!isfinite(attack)||!isfinite(release)||target< -40||target> -6||boost<0||boost>120||threshold< -160||threshold>0||attack<0.5||attack>10||release<20||release>3000)return 0;
 WCPAGC p=a->p;double out=pow(10.0,target/20),top=min(pow(10.0,boost/20),out/pow(10.0,threshold/20));
 if(p->out_targ==out&&p->max_gain==top&&p->tau_attack==attack*0.001&&p->tau_decay==release*0.001)return 1;
 p->out_targ=out;p->max_gain=top;p->tau_attack=attack*0.001;p->tau_decay=release*0.001;loadWcpAGC(p);return 1;
}
PORT int nr_agc_process(NR_AGC* a,float* data,unsigned frames){
 if(!a||!data||frames!=a->frames)return 0;for(unsigned i=0;i<2*frames;i++){if(!isfinite(data[i]))return 0;a->buf[i]=data[i];}xwcpagc(a->p);
 for(unsigned i=0;i<2*frames;i++)if(!isfinite(a->buf[i]))return 0;
 for(unsigned i=0;i<2*frames;i++)data[i]=(float)a->buf[i];return 1;
}
PORT double nr_agc_get(NR_AGC* a,int id){if(!a)return NAN;if(id==0)return a->p->mode==0?0:a->p->attack_buffsize;if(id==1)return a->p->mode==0?20*log10(a->p->fixed_gain):-20*log10(max(1e-12,a->p->gain));if(id==2)return 20*log10(a->p->max_gain);if(id==3)return a->p->tau_attack*1000;if(id==4)return a->p->tau_decay*1000;if(id==5)return a->preset;if(id==6)return 200*log10(a->p->var_gain);if(id==7)return a->p->hangtime*1000;if(id==8)return a->p->hang_thresh*100;if(id==9)return 20*log10(a->p->fixed_gain);return NAN;}

PORT int nr_agc_preset(NR_AGC* a,int preset){
 if(!a||preset<0||preset>7)return 0;if(a->preset==preset)return 1;a->preset=preset;
 a->p->mode=preset==1?4:preset==2?2:preset==3||preset==7?5:preset==4?1:preset==5?3:preset==6?0:3;
 a->p->hang_enable=(preset==2||preset==4)?1:0;a->p->hangtime=preset==4?2.0:preset==2?1.0:preset==0?0.250:0.0;a->p->hang_thresh=(preset==0||preset==2||preset==4)?0.250:1.0;loadWcpAGC(a->p);return 1;
}

PORT int nr_agc_advanced(NR_AGC* a,double slope,double hang,double hangThreshold,double fixed){
 if(!a||!isfinite(slope)||!isfinite(hang)||!isfinite(hangThreshold)||!isfinite(fixed)||slope<0||slope>20||hang<0||hang>5000||hangThreshold<0||hangThreshold>100||fixed< -20||fixed>120)return 0;
 WCPAGC p=a->p;double v=pow(10.0,slope/200),h=hang*.001,t=hangThreshold*.01,f=pow(10.0,fixed/20);int enable=hang>0;
 if(p->var_gain==v&&p->hangtime==h&&p->hang_thresh==t&&p->fixed_gain==f&&p->hang_enable==enable)return 1;
 p->var_gain=v;p->hangtime=h;p->hang_thresh=t;p->fixed_gain=f;p->hang_enable=enable;loadWcpAGC(p);return 1;
}
