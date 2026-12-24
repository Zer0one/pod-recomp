#include "render_original_pipeline.h"
#include "render_original_scene.h"
#include "glide_bootstrap.h"
#include "win32hle.h"
#include <stdio.h>
#include <string.h>
static struct {
    pod_glide_original *renderer;pod_original_scene *scene;
    pod_render_style style;int pending;
    unsigned objects,frames;
    char error[512];
} pipeline;
static void fail(const char *what) {
    if(!pipeline.error[0])snprintf(pipeline.error,sizeof pipeline.error,"%s: %.380s (original=%x)",
        what,pod_original_scene_error(pipeline.scene),pod_glide_original_last_failure(pipeline.renderer));
    if(pipeline.pending)pod_glide_offscreen_defer_cancel();
    pipeline.pending=0;
}
void pod_render_pipeline_close(void) {
    if(pipeline.pending)pod_glide_offscreen_defer_cancel();
    pod_original_scene_close(pipeline.scene);
    if(pipeline.renderer) {
        pod_glide_original_close(pipeline.renderer);pod_glide_offscreen_close();
    }
    memset(&pipeline,0,sizeof pipeline);
}
int pod_render_pipeline_open(const char *image,pod_render_asset_open open,void *opaque) {
    if(pipeline.renderer || !image || !open)return -1;
    if(pod_glide_offscreen_open(640,480,pipeline.error,sizeof pipeline.error))return -1;
    pipeline.renderer=pod_glide_original_open(image,pipeline.error,sizeof pipeline.error);
    if(!pipeline.renderer){pod_glide_offscreen_close();return -1;}
    if(pod_glide_original_context_begin(pipeline.renderer) ||
       pod_glide_original_resources_begin(pipeline.renderer)) {fail("renderer initialization");return -1;}
    pipeline.scene=pod_original_scene_open(pipeline.renderer,open,opaque);
    if(!pipeline.scene){fail("scene allocation");return -1;}
    return 0;
}
int pod_render_pipeline_select(pod_render_style style) {
    if(!pipeline.scene || pipeline.pending || pipeline.error[0] ||
       (style!=POD_RENDER_SOFTWARE && style!=POD_RENDER_3DFX))return -1;
    pipeline.style=style;return 0;
}
pod_render_style pod_render_pipeline_style(void){return pipeline.style;}
const char *pod_render_pipeline_error(void){return pipeline.error[0]?pipeline.error:NULL;}
void pod_render_pipeline_software_submission(void) {
    if(pipeline.scene && pipeline.style==POD_RENDER_3DFX && !pipeline.error[0])
        fail("MMX polygon submission outside selected original Glide block");
}
void pod_render_pipeline_counts(unsigned *objects,unsigned *frames) {
    if(objects)*objects=pipeline.objects;if(frames)*frames=pipeline.frames;
}
void pod_render_pipeline_model(uint32_t object,uint32_t name,uint32_t stream) {
    if(!pipeline.scene || pipeline.error[0])return;
    if(pod_original_scene_model(pipeline.scene,object,name,stream))fail("resource binding");
}
int pod_render_pipeline_object(unsigned entry,uint32_t object,uint32_t camera,uint32_t lights) {
    if(!pipeline.scene || pipeline.style==POD_RENDER_SOFTWARE)return 0;
    if(pipeline.error[0])return 1; /* Host observes error; never mix renderers. */
    if(entry>=3){fail("unsupported object entry");return 1;}
    if(!pipeline.pending) {
        if(pod_glide_original_frame_begin(pipeline.renderer) || pod_glide_offscreen_defer_begin()){
            fail("frame capture");return 1;
        }
        pipeline.pending=1;
    }
    if(pod_original_scene_draw(pipeline.scene,entry,object,camera,lights))fail("object drawing");
    else pipeline.objects++;
    return 1;
}
void pod_render_pipeline_fence(uint32_t function,int after) {
    if(!pipeline.scene || pipeline.error[0] || after || !pipeline.pending)return;
    if(function==0x490720){fail("queue reset before frame completion");return;}
    if(function!=0x498328)return;
    uint32_t buffer=MEM32(0x661bd0),pitch=MEM32(0x6613cc);
    /* Initial verified target. Other sizes/split-screen layouts require a
     * reviewed composition boundary rather than writing past the framebuffer. */
    if(!buffer || pitch!=1280 || MEM8(0x674d34)!=4 ||
       MEM32(0x661240)!=640 || MEM32(0x661244)!=480) {
        fail("unsupported frame target");return;
    }
    if(pod_glide_offscreen_defer_submit_rgb565(hle_ptr(buffer),pitch,(size_t)pitch*480) ||
       pod_glide_offscreen_read_rgb565(hle_ptr(buffer),pitch,(size_t)pitch*480)) {
        fail("frame composition");return;
    }
    pipeline.pending=0;pipeline.frames++;
}
