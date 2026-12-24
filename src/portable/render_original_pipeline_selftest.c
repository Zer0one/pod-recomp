/* Whole-block entry/late composition check. No game entry or asset loads.
 * Call through the guest dispatch table, exercising the indirect entry gate. */
#include "render_original_pipeline.h"
#include "glide_bootstrap.h"
#include "glide_gpu.h"
#include "glide_object_fixture.h"
#include "host.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned failures,asset_calls;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);failures++;}}while(0)
static pod_resource_stream *no_assets(void *opaque,const char *name) {
    (void)opaque;(void)name;asset_calls++;return NULL;
}
static void dispatch(pod_object_fixture *f) {
    recomp_func_t original_entry=recomp_lookup(0x427248);CHECK(original_entry);
    uint32_t stack=g_esp;g_eax=f->object;g_edx=f->camera;g_ebx=0;
    g_esi=0x11223344;g_edi=0x55667788;g_ebp=0x99aabbcc;
    for(unsigned i=0;i<8;i++)g_mm[i]=UINT64_C(0x0123456789abcdef)+i;
    PUSH32(g_esp,RECOMP_RETADDR);original_entry();
    CHECK(g_esp==stack && g_eax==f->object && g_edx==f->camera && !g_ebx);
    CHECK(g_esi==0x11223344 && g_edi==0x55667788 && g_ebp==0x99aabbcc);
    for(unsigned i=0;i<8;i++)CHECK(g_mm[i]==UINT64_C(0x0123456789abcdef)+i);
}
/* Rear-view mirror pass: 499C0C's state, then the quad half of a sector. */
static void mirror(pod_object_fixture *f,uint16_t *frame,uint32_t border) {
    for(unsigned i=0;i<640*480;i++)frame[i]=0x001f;
    MEM32(0x4eab00)=0;MEM32(0x62d8e0)=4;
    MEM32(0x6613b0)=0x11f;MEM32(0x6613b8)=0x5f;MEM32(0x6613bc)=176;MEM32(0x6613c4)=border;
    CHECK(!pod_fixture_call(0x456db8,0x120,0x60));
    recomp_func_t quads=recomp_lookup(0x457660),triangles=recomp_lookup(0x458280);
    CHECK(quads && triangles);uint32_t stack=g_esp;
    void *lights=hle_alloc(64);CHECK(lights);memset(lights,0,64);
    pod_render_pipeline_mirror_sector(hle_va(lights),f->camera,MEM32(0x674d2c));
    g_eax=f->object;g_ebx=f->camera;PUSH32(g_esp,RECOMP_RETADDR);quads();
    g_eax=f->object;g_ebx=f->camera;PUSH32(g_esp,RECOMP_RETADDR);triangles();
    CHECK(g_esp==stack);pod_render_pipeline_fence(0x498328,0);hle_free(lights);
    MEM32(0x4eab00)=4;MEM32(0x62d8e0)=0;MEM32(0x6613c4)=0;
    CHECK(!pod_render_pipeline_error());
}
static unsigned red(const uint16_t *frame,unsigned left,unsigned right,unsigned top,unsigned bottom) {
    unsigned n=0;
    for(unsigned y=top;y<bottom;y++)for(unsigned x=left;x<right;x++)n+=(frame[y*640+x]&0xf800) && !(frame[y*640+x]&0x07ff);
    return n;
}
int main(int argc,char **argv) {
    if(argc!=3)return 2;
    char error[192];pod_glide_gpu *probe=pod_glide_gpu_open(1,1,error,sizeof error);
    if(!probe){fprintf(stderr,"SKIP: %s\n",error);return 77;}pod_glide_gpu_close(probe);
    win32hle_register(pod_glide_bootstrap_shims);recomp_host_init();
    if(recomp_host_boot_permissive(argv[1]))return 1;
    mach_enter();CHECK(!pod_fixture_view());
    pod_object_fixture object;pod_fixture_object_open(&object);MEM8(object.object+6)=6;
    uint16_t *frame=hle_alloc(640*480*2);CHECK(frame);
    CHECK(!pod_render_pipeline_open(argv[2],no_assets,NULL));
    CHECK(!pod_render_pipeline_select(POD_RENDER_3DFX));
    CHECK(pod_render_pipeline_select((pod_render_style)99)==-1);
    for(unsigned phase=0;phase<2;phase++) {
        for(unsigned i=0;i<640*480;i++)frame[i]=0x001f;
        MEM32(0x661bd0)=0;MEM8(0x674d34)=4;
        MEM32(object.face+0x28)=phase?0x0000ff00:0x00ff0000;
        dispatch(&object);
        unsigned draws,frames;pod_render_pipeline_counts(&draws,&frames);
        CHECK(draws==phase+1 && frames==phase);
        CHECK(pod_render_pipeline_select(POD_RENDER_SOFTWARE)==-1);
        MEM32(0x661bd0)=hle_va(frame);MEM32(0x6613cc)=1280;
        pod_render_pipeline_fence(0x498328,0);
        CHECK(!pod_render_pipeline_error());
        fprintf(stderr,"pipeline phase %u center=%04x\n",phase,frame[240*640+320]);
        CHECK(frame[240*640+320]==(phase?0x07e0:0xf800));
        CHECK(frame[400*640+400]==0x001f);
        pod_render_pipeline_counts(&draws,&frames);CHECK(frames==phase+1);
    }
    /* Skid marks and smoke, by their MMX callers: one halves the backdrop,
     * the other adds to it. The next plain object must be opaque again. */
    static const uint32_t callers[]={0x45d6d0,0x45cdec,0};
    for(unsigned i=0;i<3;i++) {
        for(unsigned j=0;j<640*480;j++)frame[j]=0x001f;
        CHECK(pod_render_pipeline_object(callers[i],2,object.object,object.camera,0)==1);
        pod_render_pipeline_fence(0x498328,0);CHECK(!pod_render_pipeline_error());
        unsigned centre=frame[240*640+320];fprintf(stderr,"pipeline pass %u center=%04x\n",i,centre);
        if(!i)CHECK(centre>=0x000e && centre<=0x0010);
        if(i==1)CHECK((centre&0x1f)==0x1f && (centre>>11)==((centre>>6)&0x1f));
        if(i==2)CHECK(centre==0x07e0);
        CHECK(frame[400*640+400]==0x001f);
    }
    /* Skid marks wait for the finished world, once per frame. */
    CHECK(pod_render_pipeline_skid_marks(object.camera)==1);
    CHECK(!pod_render_pipeline_skid_marks(object.camera));
    CHECK(pod_render_pipeline_skid_marks(object.camera)==1);
    MEM8(0x674d35)=0;pod_render_pipeline_world_drawn();
    CHECK(!pod_render_pipeline_error() && pod_render_pipeline_skid_marks(object.camera)==1);
    pod_render_pipeline_world_drawn();
    unsigned before,after,composed;pod_render_pipeline_counts(&before,&composed);
    /* The same off-centre object, ahead and in the mirror: opposite sides. */
    for(unsigned i=0;i<640*480;i++)frame[i]=0x001f;
    MEM32(object.object+0x98)=3*65536;MEM32(object.face+0x28)=0x00ff0000;
    dispatch(&object);pod_render_pipeline_fence(0x498328,0);
    unsigned ahead_left=red(frame,0,320,0,480),ahead_right=red(frame,320,640,0,480);
    CHECK(!ahead_left != !ahead_right);before++;
    mirror(&object,frame,0);pod_render_pipeline_counts(&after,&composed);
    unsigned left=red(frame,175,325,20,120),right=red(frame,325,475,20,120),all=red(frame,0,640,0,480);
    fprintf(stderr,"ahead left=%u right=%u mirror left=%u right=%u all=%u\n",
        ahead_left,ahead_right,left,right,all);
    CHECK(after==before+1 && all==left+right);
    CHECK(!!left==!!ahead_right && !!right==!!ahead_left);
    CHECK(!frame[15*640+170] && !frame[124*640+479]); /* its black frame */
    CHECK(frame[14*640+170]==0x001f && frame[125*640+479]==0x001f);
    /* It opens from 20x20 pixels, without a frame. */
    mirror(&object,frame,0x5c);
    CHECK(!frame[55*640+310] && !frame[74*640+329]);
    CHECK(frame[54*640+310]==0x001f && frame[74*640+330]==0x001f);
    CHECK(!asset_calls);CHECK(!pod_render_pipeline_select(POD_RENDER_SOFTWARE));
    CHECK(pod_render_pipeline_object(0,2,0,0,0)==0);
    pod_render_pipeline_close();CHECK(!pod_render_pipeline_error());
    pod_fixture_object_close(&object);hle_free(frame);mach_leave();
    fprintf(stderr,"original pipeline indirect entry/composition: %u failures\n",failures);
    return failures?1:0;
}
