/* Check the producer boundary against a mapped original MMX data layout.
 * No game engine entry point or rasterizer is executed in this test. */
#include "render_scene_mmx.h"
#include "win32hle.h"
#include "host.h"
#include <stdio.h>
#include <string.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static unsigned failures;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);failures++;}}while(0)
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    recomp_host_init();if(recomp_host_boot_permissive(argv[1]))return 1;
    mach_enter();
    uint32_t packet=hle_va(hle_alloc(16*32)),face=hle_va(hle_alloc(64));
    MEM32(0x6613ac)=0;MEM32(0x6613b0)=640;MEM32(0x6613b4)=0;MEM32(0x6613b8)=480;
    for(unsigned i=0;i<4;i++) {
        unsigned idx=100+i;
        MEM16(face+0x2c+i*2)=idx;MEM16(face+0x14+i*2)=idx;
        MEM32(0x596c50+idx*4)=100000+i*10000;
        MEM32(0x5a0890+idx*4)=120+i*20;MEM32(0x5aa4d0+idx*4)=140+i*10;
        MEM32(packet+i*32+20)=120+i*20;MEM32(packet+i*32+28)=140+i*10;
        MEM32(packet+i*32+8)=128+i;MEM32(packet+i*32+12)=256+i;
        MEM32(packet+i*32+24)=4160+i;
        /* In the affine path these packet words have no usable Z. */
        MEM32(packet+i*32+16)=0;
    }
    pod_mmx_scene_polygon p;
    CHECK(!pod_mmx_scene_read(0x457660,packet,face,4,0x60,23,&p));
    CHECK(p.count==4 && p.resource==23 && p.flags==0x60 && p.width==640 && p.height==480);
    for(unsigned i=0;i<4;i++) {
        CHECK(p.vertices[i].depth==(int32_t)(100000+i*10000));
        CHECK(p.vertices[i].x==(int32_t)(120+i*20) && p.vertices[i].y==(int32_t)(140+i*10));
        CHECK(p.vertices[i].u==(int32_t)(128+i) && p.vertices[i].light==(int32_t)(4160+i));
    }
    CHECK(!pod_mmx_scene_read(0x458280,packet,face,3,0x60,23,&p));
    pod_mmx_scene_polygon saved=p;
    MEM16(face+0x14)=105;
    CHECK(pod_mmx_scene_read(0x458280,packet,face,3,0x60,23,&p)==-1);
    CHECK(!memcmp(&p,&saved,sizeof p));
    CHECK(pod_mmx_scene_read(0x400000,packet,face,4,0x60,23,&p)==-1);
    CHECK(pod_mmx_scene_read(0x457660,packet,face,3,0x60,23,&p)==-1);
    /* Near/far clipping supplies new packet Z; original indices no longer
     * describe every resulting vertex and must not be used for this path. */
    for(unsigned i=0;i<5;i++) {
        MEM32(packet+i*32+16)=200000+i*500;
        MEM32(packet+i*32+20)=120;MEM32(packet+i*32+28)=140;
    }
    CHECK(!pod_mmx_scene_read(0x458280,packet,face,5,0x64,23,&p));
    CHECK(p.count==5 && p.vertices[4].depth==202000);
    hle_free(hle_ptr(face));hle_free(hle_ptr(packet));mach_leave();
    fprintf(stderr,"MMX scene adapter: %u failures\n",failures);return failures?1:0;
}
