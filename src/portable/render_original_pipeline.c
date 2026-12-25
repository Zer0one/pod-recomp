#include "render_original_pipeline.h"
#include "render_original_scene.h"
#include "render_scene_state.h"
#include "glide_bootstrap.h"
#include "win32hle.h"
#include <stdio.h>
#include <string.h>
static struct {
    pod_glide_original *renderer;pod_original_scene *scene;
    pod_render_style style;int pending;
    unsigned objects,frames;
    uint32_t mirror_lights;
    uint32_t mirror_camera; /* its track is being drawn, or 0 */
    uint32_t mirror_effects; /* its cars are being drawn, or 0 */
    int pass; /* pass whose state is bound, or -1 */
    uint32_t skid_camera; /* postponed skid-mark pass, or 0 */
    int sky; /* drawn in the pending frame */
    /* Postponed "wrong way" sign: arguments of its drawing routine. */
    struct {uint32_t object,draw,effect,camera,sector;uint8_t attached;} sign;
    int sign_drawing;
    char error[512];
} pipeline;
static void fail(const char *what) {
    if(!pipeline.error[0])snprintf(pipeline.error,sizeof pipeline.error,"%s: %.380s (original=%x)",
        what,pod_original_scene_error(pipeline.scene),pod_glide_original_last_failure(pipeline.renderer));
    if(pipeline.pending)pod_glide_offscreen_defer_cancel();
    pipeline.pending=0;
}
void pod_render_pipeline_close(void) {
    /* The process can end while another guest thread is loading a circuit:
     * nothing it still uses may be freed then. */
    if(pod_glide_original_busy(pipeline.renderer))return;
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
static int begin_frame(void) {
    if(pipeline.pending)return 0;
    if(pod_glide_original_frame_begin(pipeline.renderer) || pod_glide_offscreen_defer_begin()){
        fail("frame capture");return -1;
    }
    pipeline.pending=1;pipeline.pass=-1;pipeline.sky=0;return 0;
}
void pod_render_pipeline_new_cars(void) {
    if(!pipeline.scene || pipeline.error[0])return;
    if(pipeline.pending || pod_original_scene_new_cars(pipeline.scene))fail("new cars");
}
void pod_render_pipeline_new_race(void) {
    if(!pipeline.scene || pipeline.error[0])return;
    if(pipeline.pending)fail("new race before frame completion");
    else pod_original_scene_new_race(pipeline.scene);
}
int pod_render_pipeline_background(void) {
    return pipeline.scene && pipeline.style!=POD_RENDER_SOFTWARE &&
        (pipeline.error[0] || (pipeline.pending && pipeline.sky));
}
int pod_render_pipeline_object(uint32_t caller,unsigned entry,uint32_t object,uint32_t camera,uint32_t lights) {
    if(!pipeline.scene || pipeline.style==POD_RENDER_SOFTWARE)return 0;
    if(pipeline.error[0])return 1; /* Host observes error; never mix renderers. */
    if(entry>=3){fail("unsupported object entry");return 1;}
    if(begin_frame())return 1;
    int pass=pipeline.sign_drawing?POD_PASS_WRONG_WAY:pod_render_pass_from_mmx(caller,object);
    if(pass!=pipeline.pass) {
        if(pod_glide_original_pass(pipeline.renderer,pass)){fail("scene pass");return 1;}
        pipeline.pass=pass;
    }
    if(pod_original_scene_draw(pipeline.scene,entry,object,camera,lights))fail("object drawing");
    else pipeline.objects++;
    return 1;
}
int pod_render_pipeline_skid_marks(uint32_t camera) {
    if(!pipeline.scene || pipeline.style==POD_RENDER_SOFTWARE || pipeline.error[0])return 0;
    if(!pipeline.skid_camera)return pipeline.skid_camera=camera,1;
    pipeline.skid_camera=0;return 0;
}
void pod_render_pipeline_skid_mark(void) {
    if(pipeline.scene && pipeline.style!=POD_RENDER_SOFTWARE)pod_render_raise_skid_mark_mmx();
}
/* 414648 of the Glide game leaves the sign out of the track, and 49CAB4 draws
 * it last of all, half transparent, in the main view only (49D038..49D0D5). */
int pod_render_pipeline_animation(uint32_t object,uint32_t draw,uint32_t effect,
    uint32_t camera,uint32_t sector) {
    if(!pipeline.scene || pipeline.style==POD_RENDER_SOFTWARE || pipeline.error[0] ||
       pipeline.sign_drawing || object!=MEM32(0x779360))return 0;
    if(!pod_render_mirror_from_mmx()) {
        pipeline.sign.object=object;pipeline.sign.draw=draw;pipeline.sign.effect=effect;
        pipeline.sign.camera=camera;pipeline.sign.sector=sector;
        pipeline.sign.attached=MEM8(0x5332e8);
    }
    return 1;
}
/* Runs an MMX routine that draws skid marks (45D6D0) or one smoke (45CDEC). */
static void wheel_effect(uint32_t address,uint32_t argument,uint32_t camera) {
    if(pipeline.error[0])return;
    recomp_func_t routine=recomp_lookup(address);
    if(!routine){fail("wheel effect");return;}
    /* They preserve every register except EAX, EDX and the flags, which mean
     * nothing at the function entry this runs from. */
    uint32_t function=g_cur_func,eax=g_eax,edx=g_edx;
    g_eax=argument;g_edx=camera;PUSH32(g_esp,RECOMP_RETADDR);routine();
    g_eax=eax;g_edx=edx;g_cur_func=function;
}
static void mirror_smoke(void) {
    uint32_t camera=pipeline.mirror_effects,cars=MEM32(0x673344);
    pipeline.mirror_effects=0;
    if(!camera || pipeline.style==POD_RENDER_SOFTWARE)return;
    for(uint32_t i=0;i<cars*4 && i<32;i++) /* 49A1DC..49A202 */
        wheel_effect(0x45cdec,MEM32(0x6613e0+i*4),camera);
}
void pod_render_pipeline_effects_drawn(void) {
    uint32_t object=pipeline.sign.object,function=g_cur_func;
    if(pod_render_mirror_from_mmx()){mirror_smoke();return;}
    if(!object)return;
    pipeline.sign.object=0;
    if(pipeline.style==POD_RENDER_SOFTWARE || pipeline.error[0])return;
    recomp_func_t routine=recomp_lookup(0x414be8);
    if(!routine){fail("wrong way sign");return;}
    uint32_t eax=g_eax,ebx=g_ebx,ecx=g_ecx,edx=g_edx;uint8_t attached=MEM8(0x5332e8);
    MEM8(0x5332e8)=pipeline.sign.attached;pipeline.sign_drawing=1;
    g_eax=object;g_edx=pipeline.sign.draw;g_ebx=pipeline.sign.effect;g_ecx=pipeline.sign.camera;
    PUSH32(g_esp,pipeline.sign.sector);PUSH32(g_esp,RECOMP_RETADDR);routine();
    pipeline.sign_drawing=0;MEM8(0x5332e8)=attached;
    /* 49D0C6..49D0DC: the state the next frame starts from. */
    if(pipeline.pass==POD_PASS_WRONG_WAY && !pipeline.error[0]) {
        if(pod_glide_original_pass(pipeline.renderer,POD_PASS_CAR))fail("scene pass");
        pipeline.pass=POD_PASS_CAR;
    }
    g_eax=eax;g_ebx=ebx;g_ecx=ecx;g_edx=edx;g_cur_func=function;
}
void pod_render_pipeline_smoke(uint32_t smoke) {
    if(pipeline.scene)pod_render_smoke_fade_mmx(smoke,pipeline.style!=POD_RENDER_SOFTWARE);
}
/* What the Glide scene draws around the track before the cars and the effects,
 * ahead and in the rear-view mirror (49CAB4 draws both). */
static void glossy_and_sky(uint32_t camera) {
    if(!pipeline.scene || pipeline.style==POD_RENDER_SOFTWARE || pipeline.error[0])return;
    if(pod_original_scene_has_glossy(pipeline.scene) && !begin_frame()) {
        /* The Glide scene reflects the cars first of all (49CACA). The depth
         * buffer gives the same picture here, before the faces cover them. */
        if(pod_glide_original_pass(pipeline.renderer,POD_PASS_REFLECTION) ||
           pod_original_scene_reflections(pipeline.scene)){fail("car reflections");return;}
        if(pod_glide_original_pass(pipeline.renderer,POD_PASS_GLOSSY) ||
           pod_original_scene_glossy(pipeline.scene)){fail("glossy faces");return;}
        pipeline.pass=-1;
    }
    if(!pipeline.error[0] && pod_original_scene_has_sky(pipeline.scene) && !begin_frame()) {
        /* 49CCC1..49CD66: after the world, before anything blended over it. */
        if(pod_original_scene_sky(pipeline.scene,camera)){fail("sky");return;}
        pipeline.pass=-1;pipeline.sky=1;
    }
}
void pod_render_pipeline_world_drawn(void) {
    glossy_and_sky(0x66191c);
    if(pipeline.skid_camera)wheel_effect(0x45d6d0,pipeline.skid_camera,0);
    pipeline.skid_camera=0;
}
void pod_render_pipeline_mirror_sector(uint32_t lights,uint32_t camera,uint32_t distance) {
    pod_render_mirror_distance(distance);
    pipeline.mirror_lights=lights;pipeline.mirror_camera=camera;
}
void pod_render_pipeline_mirror_world_drawn(void) {
    uint32_t camera=pipeline.mirror_camera;
    if(!camera || !pod_render_mirror_from_mmx())return;
    pipeline.mirror_camera=0;pipeline.mirror_effects=camera;
    if(pipeline.style==POD_RENDER_SOFTWARE)return;
    /* 49CAB4 gives the mirror the skid marks and smoke too; MMX does not. */
    glossy_and_sky(camera);
    pipeline.skid_camera=camera;wheel_effect(0x45d6d0,camera,0);pipeline.skid_camera=0;
}
int pod_render_pipeline_mirror_mesh(uint32_t function,uint32_t object,uint32_t camera) {
    if(!pipeline.scene || pipeline.style==POD_RENDER_SOFTWARE || !pod_render_mirror_from_mmx())return 0;
    if(function!=0x457660)return 1;
    return pod_render_pipeline_object(function,0,object,camera,pipeline.mirror_lights);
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
    /* The Glide scene starts from a black buffer (49CA3E); without the MMX sky
     * nothing else clears what the previous frame left here. The mirror starts
     * from a black rectangle, which shows around it as its frame (4A6AE2). */
    uint32_t left=0,top=0,width=640,height=480;
    int mirror=pod_render_mirror_from_mmx(),split=!mirror && MEM32(0x673344)>1;
    if(mirror || split) {
        pod_render_view view;
        if(pod_render_view_from_mmx(&view)){fail("view area");return;}
        if(mirror) {
            left=view.origin[0]-view.frame;width=view.width+2*view.frame;
            top=view.origin[1]-view.frame;height=view.height+2*view.frame;
        } else { /* Each player's view must keep those already drawn. */
            left=view.origin[0]+view.bounds[0];width=view.bounds[1]-view.bounds[0]+1;
            top=view.origin[1]+view.bounds[2];height=view.bounds[3]-view.bounds[2]+1;
        }
        if(left>640 || width>640-left || top>480 || height>480-top) {
            fail("view area");return;
        }
    }
    if(mirror || pipeline.sky)
        for(uint32_t y=top;y<top+height;y++)
            memset((uint8_t *)hle_ptr(buffer)+y*pitch+left*2,0,width*2);
    if(pod_glide_offscreen_defer_submit_rgb565(hle_ptr(buffer),pitch,(size_t)pitch*480) ||
       pod_glide_offscreen_read_rgb565(hle_ptr(buffer),pitch,(size_t)pitch*480)) {
        fail("frame composition");return;
    }
    pipeline.pending=0;pipeline.frames++;
}
