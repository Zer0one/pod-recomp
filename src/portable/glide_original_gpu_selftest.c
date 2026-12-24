/* Original POD drawing -> existing Glide service -> actual GPU, with only
 * synthetic geometry/textures. Not an MMX game integration or visual oracle. */
#include "glide_original.h"
#include "glide_bootstrap.h"
#include "glide_gpu.h"
#include "host.h"
#include <stdio.h>
#include <string.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static unsigned failures;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);failures++;}}while(0)
static uint32_t call(const char *name,unsigned count,const uint32_t *args) {
    return hle_call_guest(hle_resolve(name),(int)count,args);
}
static unsigned pixel(unsigned x,unsigned y) {
    uint32_t info=hle_va(hle_alloc(20));MEM32(info)=20;
    uint32_t a[]={0,1,0,0,0,info};CHECK(call("_grLfbLock@24",6,a)==1);
    unsigned value=MEM16(MEM32(info+4)+y*MEM32(info+8)+x*2);
    uint32_t unlock[]={0,1};CHECK(call("_grLfbUnlock@8",2,unlock)==1);
    hle_free(hle_ptr(info));return value;
}
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    char error[192];pod_glide_gpu *probe=pod_glide_gpu_open(1,1,error,sizeof error);
    if(!probe){fprintf(stderr,"SKIP: %s\n",error);return 77;}pod_glide_gpu_close(probe);
    win32hle_register(pod_glide_bootstrap_shims);recomp_host_init();mach_enter();
    call("_grGlideInit@0",0,NULL);
    uint32_t mode[]={0,7,0,0,0,2,1};CHECK(call("_grSstWinOpen@28",7,mode)==1);
    pod_glide_original *r=pod_glide_original_open(argv[1],error,sizeof error);
    if(!r){fprintf(stderr,"%s\n",error);return 1;}
    CHECK(!pod_glide_original_viewport(r,640,480,0,0));
    uint32_t clear[]={0,255,65535};call("_grBufferClear@12",3,clear);
    pod_glide_original_vertex v[3]={0};
    for(unsigned i=0;i<3;i++){v[i].depth=65536;v[i].x=60;v[i].y=60;v[i].light=0x1040;}
    v[1].x=260;v[2].y=260;
    CHECK(!pod_glide_original_draw(r,v,3,0x10,0x00ff0000));
    unsigned red=pixel(100,100),black=pixel(400,400);
    fprintf(stderr,"original constant color pixels: %04x %04x\n",red,black);
    CHECK(red==0xf800 && black==0);
    call("_grBufferClear@12",3,clear);
    pod_glide_original_clip(r,1);
    v[0].x=-100;v[0].y=100;v[1].x=200;v[1].y=100;v[2].x=100;v[2].y=-100;
    CHECK(!pod_glide_original_draw(r,v,3,0x10,0x00ff0000));
    CHECK(pixel(50,50)==0xf800 && pixel(400,400)==0);
    pod_glide_original_clip(r,0);
    v[0].x=60;v[0].y=60;v[1].x=260;v[1].y=60;v[2].x=60;v[2].y=260;
    uint16_t *texture=hle_alloc(8);for(unsigned i=0;i<4;i++)texture[i]=0x07e0;
    uint32_t info[]={7,7,3,10,hle_va(texture)};
    uint32_t descriptor=hle_va(hle_alloc(sizeof info));memcpy(hle_ptr(descriptor),info,sizeof info);
    uint32_t upload[]={0,0x1000,3,descriptor};call("_grTexDownloadMipMap@16",4,upload);
    CHECK(!pod_glide_original_texture(r,23,7,0,0x1000,3,info));
    call("_grBufferClear@12",3,clear);
    CHECK(!pod_glide_original_draw(r,v,3,0x40,23));
    unsigned green=pixel(100,100);fprintf(stderr,"original textured pixel: %04x\n",green);
    CHECK(green==0x07e0 && pixel(400,400)==0);
    pod_glide_original_close(r);hle_free(hle_ptr(descriptor));hle_free(texture);
    call("_grSstWinClose@0",0,NULL);call("_grGlideShutdown@0",0,NULL);mach_leave();
    fprintf(stderr,"original Glide/GPU: %u failures\n",failures);return failures?1:0;
}
