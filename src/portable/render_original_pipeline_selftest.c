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
    CHECK(!asset_calls);CHECK(!pod_render_pipeline_select(POD_RENDER_SOFTWARE));
    CHECK(pod_render_pipeline_object(2,0,0,0)==0);
    pod_render_pipeline_close();CHECK(!pod_render_pipeline_error());
    pod_fixture_object_close(&object);hle_free(frame);mach_leave();
    fprintf(stderr,"original pipeline indirect entry/composition: %u failures\n",failures);
    return failures?1:0;
}
