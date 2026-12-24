/* The mixer calls POD makes, in its order. No game code or data. */
#include "mixer.h"
#include "host.h"
#include <stdio.h>
#include <string.h>
static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c); failures++; } } while(0)
static void nothing(void) { RET(0,0); }
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0x90000000,nothing}};
const uint32_t recomp_dispatch_count=1;
static uint32_t call3(const char *name,uint32_t a,uint32_t b,uint32_t c) {
    uint32_t v[3]={a,b,c}; return hle_call_guest(hle_resolve(name),3,v);
}
int main(void) {
    win32hle_register(pod_mixer_shims); recomp_host_init(); mach_enter();
    uint32_t m=hle_va(hle_alloc(0x400)),open[5]={m,0,0,0,0};
    CHECK(hle_call_guest(hle_resolve("mixerGetNumDevs"),0,NULL)==1);
    CHECK(!hle_call_guest(hle_resolve("mixerOpen"),5,open) && MEM32(m));
    uint32_t h=MEM32(m),line=m+16,query=m+0xc0,control=m+0xe0,details=m+0x180,value=m+0x1a0;
    CHECK(!call3("mixerGetDevCapsA",h,m+0x200,48));
    for (unsigned i=0;i<2;i++) {
        MEM32(line)=0xa8; MEM32(line+24)=i?0x1008:0x1005;
        CHECK(!call3("mixerGetLineInfoA",h,line,0x80000003));
        MEM32(query)=24; MEM32(query+4)=MEM32(line+12); MEM32(query+8)=0x50030001;
        MEM32(query+12)=1; MEM32(query+16)=0x94; MEM32(query+20)=control;
        CHECK(!call3("mixerGetLineControlsA",h,query,0x80000002));
        CHECK(MEM32(control+100)==0 && MEM32(control+104)==65535);
        MEM32(details)=24; MEM32(details+4)=MEM32(control+4); MEM32(details+8)=1;
        MEM32(details+12)=0; MEM32(details+16)=4; MEM32(details+20)=value;
        CHECK(!call3("mixerGetControlDetailsA",h,details,0x80000000) && MEM32(value)==65535);
        MEM32(value)=i?0:32768;
        CHECK(!call3("mixerSetControlDetails",h,details,0x80000000));
    }
    CHECK(pod_mixer_gain(POD_MIXER_CD)==32768 && pod_mixer_gain(POD_MIXER_WAVE)==0);
    int16_t pcm[2]={20000,-20000}; pod_mixer_scale(POD_MIXER_CD,pcm,sizeof pcm);
    CHECK(pcm[0]==10000 && pcm[1]==-10000);
    MEM32(line)=0xa8; MEM32(line+24)=0x1003;
    CHECK(call3("mixerGetLineInfoA",h,line,0x80000003)==1024);
    mach_leave(); fprintf(stderr,"mixer: %d failures\n",failures); return failures!=0;
}
