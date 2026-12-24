#include "scene_verify.h"
#include "render_original_scene.h"
#include "glide_bootstrap.h"
#include "win32hle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static pod_original_scene *scene;
static pod_glide_original *renderer;
static unsigned calls,models,drawn,visible,failed,unique;
static uint32_t seen[4096][5];
static unsigned char *frame;
static unsigned submitted;
static unsigned uploads,sources;
static int frame_mode,frame_pending;
static unsigned frames,frame_draws;
static recomp_func_t original_triangle,original_upload,original_source;
static void observe_upload(void){
    uploads++;
    if(uploads<=32) {
        uint32_t info=A32(3),data=MEM32(info+16);unsigned nonzero=0;
        for(unsigned i=0;data && i<64;i++)nonzero+=MEM8(data+i)!=0;
        fprintf(stderr,"[scene-check] upload=%u address=%u data=%x prefix_nonzero=%u\n",
            uploads,A32(1),data,nonzero);
    }
    original_upload();
}
static void observe_source(void) {
    sources++;
    if(sources<=3) {
        uint32_t info=A32(3);uint16_t prefix[8];
        uint64_t hash=pod_glide_texture_fingerprint(A32(1),MEM32(info+4),MEM32(info+8),MEM32(info+12),prefix);
        fprintf(stderr,"[scene-check] texture source address=%u lod=%u/%u aspect=%u format=%u uploads=%u fingerprint=%llx prefix=%x/%x\n",
            A32(1),MEM32(info),MEM32(info+4),MEM32(info+8),MEM32(info+12),uploads,
            (unsigned long long)hash,prefix[0],prefix[1]);
    }
    original_source();
}
static void observe_triangle(void) {
    submitted++;
    if(submitted<=3) {
        float vertex[15];memcpy(vertex,hle_ptr(A32(0)),sizeof vertex);
        fprintf(stderr,"[scene-check] triangle xy=%g/%g color=%g/%g/%g depth=%g\n",
            vertex[0],vertex[1],vertex[3],vertex[4],vertex[5],vertex[2]);
    }
    original_triangle();
}
void pod_scene_verify_register(void) {
    static win32hle_shim observed[128];unsigned count=0;
    for(const win32hle_shim *p=pod_glide_bootstrap_shims;p->name;p++) {
        if(count==127)hle_fatal("too many scene verification imports");
        observed[count]=*p;
        if(!strcmp(p->name,"_grDrawTriangle@12")) {
            original_triangle=p->fn;observed[count].fn=observe_triangle;
        }
        if(!strcmp(p->name,"_grTexDownloadMipMap@16")) {
            original_upload=p->fn;observed[count].fn=observe_upload;
        }
        if(!strcmp(p->name,"_grTexSource@16")) {
            original_source=p->fn;observed[count].fn=observe_source;
        }
        count++;
    }
    observed[count]=(win32hle_shim){NULL,NULL};
    win32hle_register(observed); /* HLE resolves the first registered name. */
}
int pod_scene_verify_start(const char *image,pod_scene_asset_open open,void *opaque,int whole_frames) {
    char error[256];
    if(scene || renderer)return -1;
    if(pod_glide_offscreen_open(640,480,error,sizeof error)) {
        fprintf(stderr,"[scene-check] %s\n",error);return -1;
    }
    renderer=pod_glide_original_open(image,error,sizeof error);
    if(!renderer){fprintf(stderr,"[scene-check] %s\n",error);goto fail;}
    if(pod_glide_original_context_begin(renderer))goto fail;
    if(pod_glide_original_resources_begin(renderer)) {
        fprintf(stderr,"[scene-check] resource initialization failed at %x\n",pod_glide_original_last_failure(renderer));goto fail;
    }
    scene=pod_original_scene_open(renderer,open,opaque);
    frame=calloc(640*480,2);
    if(!scene || !frame)goto fail;
    frame_mode=whole_frames;
    fprintf(stderr,"[scene-check] live MMX scene -> original Glide -> offscreen Metal (%s); software presentation retained\n",
        frame_mode?"whole frames":"sampled objects");
    return 0;
fail:
    pod_scene_verify_finish();return -1;
}
void pod_scene_verify_model(uint32_t object,uint32_t name,uint32_t stream) {
    if(!scene || failed)return;
    models++;
    if(pod_original_scene_model(scene,object,name,stream)) {
        failed++;fprintf(stderr,"[scene-check] model failure: %s\n",pod_original_scene_error(scene));
    }
}
void pod_scene_verify_draw(unsigned entry,uint32_t object,uint32_t camera,uint32_t lights) {
    if(!scene || failed || entry>=3)return;
    calls++;
    if(frame_mode) {
        if(!frame_pending) {
            if(pod_glide_original_frame_begin(renderer) || pod_glide_offscreen_defer_begin()) {failed++;return;}
            frame_pending=1;frame_draws=0;
        }
        if(pod_original_scene_draw(scene,entry,object,camera,lights)) {
            failed++;fprintf(stderr,"[scene-check] frame object failure object=%x entry=%u: %s (original=%x)\n",
                object,entry,pod_original_scene_error(scene),pod_glide_original_last_failure(renderer));
            pod_glide_offscreen_defer_cancel();frame_pending=0;
        } else frame_draws++;
        return;
    }
    uint32_t vertices=MEM32(object+12),kind=MEM8(object+6);
    uint32_t triangles=MEM32(object+20),quads=MEM32(object+24);
    for(unsigned i=0;i<unique;i++)if(seen[i][0]==vertices && seen[i][1]==kind &&
        seen[i][2]==triangles && seen[i][3]==quads && seen[i][4]==entry)return;
    if(unique==4096){failed++;return;}
    seen[unique][0]=vertices;seen[unique++][1]=kind;
    seen[unique-1][2]=triangles;seen[unique-1][3]=quads;seen[unique-1][4]=entry;
    memset(frame,0,640*480*2);
    unsigned before=submitted;
    fprintf(stderr,"[scene-check] drawing object=%x type=%u entry=%u\n",object,kind,entry);
    if(pod_glide_original_frame_begin(renderer) || pod_glide_offscreen_begin_rgb565(frame,1280,640*480*2) ||
       pod_original_scene_draw(scene,entry,object,camera,lights) ||
       pod_glide_offscreen_read_rgb565(frame,1280,640*480*2)) {
        failed++;fprintf(stderr,"[scene-check] draw failure object=%x entry=%u kind=%u: %s (original=%x)\n",
            object,entry,kind,pod_original_scene_error(scene),pod_glide_original_last_failure(renderer));
    } else {
        unsigned pixels=0;
        for(unsigned i=0;i<640*480;i++){uint16_t color;memcpy(&color,frame+i*2,2);pixels+=color!=0;}
        drawn++;visible+=pixels!=0;
        fprintf(stderr,"[scene-check] drawn ticks=%u object=%x vertices=%x type=%u entry=%u triangles=%u colored_pixels=%u\n",
            hle_ticks_ms(),object,vertices,kind,entry,submitted-before,pixels);
    }
}
void pod_scene_verify_fence(uint32_t function,int after) {
    if(!frame_mode || !frame_pending || failed || after)return;
    if(function==0x490720) {
        fprintf(stderr,"[scene-check] scene queue reset before frame submission\n");
        pod_glide_offscreen_defer_cancel();frame_pending=0;failed++;return;
    }
    if(function!=0x498328)return;
    uint32_t buffer=MEM32(0x661bd0),pitch=MEM32(0x6613cc);
    if(!buffer || pitch<1280 || pitch>4096 || MEM8(0x674d34)!=4) {
        fprintf(stderr,"[scene-check] unsupported frame target: %x pitch=%u format=%u\n",buffer,pitch,MEM8(0x674d34));
        pod_glide_offscreen_defer_cancel();frame_pending=0;failed++;return;
    }
    if(pod_glide_offscreen_defer_submit_rgb565(hle_ptr(buffer),pitch,(size_t)pitch*480) ||
       pod_glide_offscreen_read_rgb565(frame,1280,640*480*2)) {
        failed++;fprintf(stderr,"[scene-check] whole-frame submission failed\n");
        pod_glide_offscreen_defer_cancel();frame_pending=0;return;
    }
    frame_pending=0;frames++;
    unsigned changed=0;
    for(unsigned y=0;y<480;y++)for(unsigned x=0;x<640;x++) {
        uint16_t a,b;memcpy(&a,frame+y*1280+x*2,2);
        memcpy(&b,(const unsigned char *)hle_ptr(buffer)+y*pitch+x*2,2);changed+=a!=b;
    }
    visible+=changed!=0;drawn+=frame_draws;
    if(frames<=3 || !(frames%120))fprintf(stderr,"[scene-check] frame=%u objects=%u triangles=%u changed_background_pixels=%u thread=%u\n",
        frames,frame_draws,submitted,changed,hle_thread_id());
}
const void *pod_scene_verify_frame(unsigned *sequence) {
    if(!frame_mode || !frames)return NULL;
    if(sequence)*sequence=frames;return frame;
}
int pod_scene_verify_finish(void) {
    if(frame_pending)pod_glide_offscreen_defer_cancel();
    if(frame_mode && calls && !frames)failed++;
    if(calls && drawn && !visible)failed++;
    if(renderer)fprintf(stderr,"[scene-check] models=%u object_calls=%u drawn=%u visible=%u frames=%u failures=%u\n",
        models,calls,drawn,visible,frames,failed);
    pod_original_scene_close(scene);scene=NULL;
    pod_glide_original_close(renderer);renderer=NULL;
    pod_glide_offscreen_close();free(frame);frame=NULL;
    int result=failed?-1:0;calls=models=drawn=visible=failed=unique=submitted=0;
    frame_mode=frame_pending=0;frames=frame_draws=0;return result;
}
