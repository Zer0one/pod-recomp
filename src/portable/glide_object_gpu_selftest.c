/* Original object transform/lighting/drawing block -> Glide -> actual GPU.
 * Synthetic data and optional observed original resources; no game entry. */
#include "glide_original.h"
#include "glide_bootstrap.h"
#include "glide_gpu.h"
#include "glide_object_fixture.h"
#include "glide_resource_fixture.h"
#include "host.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned failures;
static recomp_func_t original_triangle;
static unsigned triangle_calls;
static void observe_triangle(void){triangle_calls++;original_triangle();}
enum { WIDTH=640,HEIGHT=480,PITCH=1296,BYTES=PITCH*HEIGHT };
static uint8_t *common,*result,*result_storage;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);failures++;}}while(0)
static uint32_t call(const char *name,unsigned n,const uint32_t *args) {
    return hle_call_guest(hle_resolve(name),(int)n,args);
}
static unsigned pixel(unsigned x,unsigned y) {
    CHECK(!pod_glide_offscreen_read_rgb565(result,PITCH,BYTES));
    uint16_t value;memcpy(&value,result+y*PITCH+x*2,2);return value;
}
static void clear(void) {CHECK(!pod_glide_offscreen_begin_rgb565(common,PITCH,BYTES));}
static unsigned shared_surface(void) {
    const uint8_t *pixels;int w,h,pitch,bpp;unsigned sequence=0;
    CHECK(hle_gdi_window_frame(&pixels,&w,&h,&pitch,&bpp,&sequence));
    CHECK(pixels==(const uint8_t *)common && w==640 && h==480 && pitch==PITCH && bpp==16);
    return sequence;
}
int main(int argc,char **argv) {
    if(argc!=3 && argc!=11)return 2;
    char error[192];pod_glide_gpu *probe=pod_glide_gpu_open(1,1,error,sizeof error);
    if(!probe){fprintf(stderr,"SKIP: %s\n",error);return 77;}pod_glide_gpu_close(probe);
    win32hle_shim observed_shims[128];unsigned shim_count=0;
    do {
        observed_shims[shim_count]=pod_glide_bootstrap_shims[shim_count];
        if(observed_shims[shim_count].name && !strcmp(observed_shims[shim_count].name,"_grDrawTriangle@12")) {
            original_triangle=observed_shims[shim_count].fn;observed_shims[shim_count].fn=observe_triangle;
        }
    } while(observed_shims[shim_count++].name && shim_count<128);
    if(!original_triangle || shim_count==128)return 1;
    win32hle_register(observed_shims);recomp_host_init();
    if(recomp_host_boot_permissive(argv[1]))return 1;
    mach_enter();common=hle_alloc(BYTES);result_storage=malloc(BYTES+16);
    if(!common || !result_storage)return 1;
    result=result_storage+8;memset(result_storage,0xcd,BYTES+16);memset(common,0xa5,BYTES);
    for(unsigned y=0;y<HEIGHT;y++)for(unsigned x=0;x<WIDTH;x++) {
        uint16_t blue=0x001f;memcpy(common+y*PITCH+x*2,&blue,2);
    }
    hle_gdi_window_surface(common,640,480,PITCH,16);unsigned sequence=shared_surface();
    CHECK(!pod_glide_offscreen_open(640,480,error,sizeof error));
    CHECK(pod_glide_offscreen_open(640,480,error,sizeof error)==-1);
    CHECK(shared_surface()==sequence);
    CHECK(pod_glide_offscreen_begin_rgb565(common,PITCH,BYTES-1)==-1);
    CHECK(pod_glide_offscreen_begin_rgb565(common,WIDTH*2-1,BYTES)==-1);
    pod_glide_original *r=pod_glide_original_open(argv[2],error,sizeof error);
    if(!r){fprintf(stderr,"%s\n",error);return 1;}
    CHECK(!pod_glide_original_context_begin(r));
    CHECK(!pod_fixture_view());CHECK(!pod_glide_original_view_from_mmx(r));
    pod_object_fixture model;pod_fixture_object_open(&model);
    clear();CHECK(!pod_glide_original_object(r,2,model.object,model.camera,model.camera));
    CHECK(pixel(320,240)==0xf800 && pixel(400,400)==0x001f);
    for(unsigned entry=0;entry<2;entry++) {
        clear();CHECK(!pod_glide_original_object(r,entry,model.object,model.camera,model.camera));
        CHECK(pixel(320,240)==0xf800 && pixel(400,400)==0x001f);
    }
    /* Original W-buffer setup must retain the nearer object even when the
     * farther object is emitted last. Defer both until a padded common 2D
     * background becomes available, retaining no caller vertex data. */
    CHECK(!pod_glide_offscreen_defer_begin());
    CHECK(!pod_glide_original_object(r,2,model.object,model.camera,model.camera));
    MEM32(model.object+0xa0)=20*65536;MEM32(model.face+0x28)=0x0000ff00;
    CHECK(!pod_glide_original_object(r,2,model.object,model.camera,model.camera));
    CHECK(pod_glide_offscreen_defer_submit_rgb565(common,PITCH,BYTES-1)==-1);
    CHECK(!pod_glide_offscreen_defer_submit_rgb565(common,PITCH,BYTES));
    CHECK(pixel(320,240)==0xf800 && pixel(400,400)==0x001f);
    CHECK(shared_surface()==sequence);
    MEM32(model.object+0xa0)=10*65536;MEM32(model.face+0x28)=0x00ff0000;
    MEM32(model.object+0x98)=4*65536;
    clear();CHECK(!pod_glide_original_object(r,2,model.object,model.camera,model.camera));
    CHECK(pixel(430,240)==0xf800 && pixel(320,240)==0x001f);
    MEM32(model.object+0x98)=12*65536;
    clear();CHECK(!pod_glide_original_object(r,2,model.object,model.camera,model.camera));
    CHECK(pixel(630,240)==0xf800 && pixel(400,240)==0x001f);
    MEM32(model.object+0x98)=0;MEM32(model.object+0xa0)=600*65536;
    clear();CHECK(!pod_glide_original_object(r,2,model.object,model.camera,model.camera));
    CHECK(pixel(320,240)==0x001f);
    MEM32(model.object+0xa0)=10*65536;
    MEM8(model.object+6)=6;
    uint32_t runtime=pod_glide_original_runtime_model(r,model.object);CHECK(runtime);
    clear();CHECK(!pod_glide_original_object(r,2,runtime,model.camera,model.camera));
    CHECK(pixel(320,240)==0xf800 && pixel(400,400)==0x001f);
    MEM8(model.object+6)=1;
    uint16_t *texture=hle_alloc(8);for(unsigned i=0;i<4;i++)texture[i]=0x07e0;
    uint32_t info[]={7,7,3,10,hle_va(texture)};
    uint32_t descriptor=hle_va(hle_alloc(sizeof info));memcpy(hle_ptr(descriptor),info,sizeof info);
    uint32_t upload[]={0,0x1000,3,descriptor};call("_grTexDownloadMipMap@16",4,upload);
    CHECK(!pod_glide_original_texture(r,23,7,0,0x1000,3,info));
    MEM8(model.face+0x34)=0x40;MEM16(model.uv)=23;
    clear();CHECK(!pod_glide_original_object(r,2,model.object,model.camera,model.camera));
    CHECK(pixel(320,240)==0x07e0 && pixel(400,400)==0x001f);
    uint32_t interval=4;call("_grBufferSwap@4",1,&interval);
    CHECK(pixel(320,240)==0x07e0 && shared_surface()==sequence);
    for(unsigned y=0;y<HEIGHT;y++)for(unsigned x=0;x<WIDTH;x++) {
        uint16_t value;memcpy(&value,common+y*PITCH+x*2,2);CHECK(value==0x001f);
    }
    for(unsigned y=0;y<HEIGHT;y++)for(unsigned i=WIDTH*2;i<PITCH;i++) {
        CHECK(common[y*PITCH+i]==0xa5 && result[y*PITCH+i]==0xcd);
    }
    for(unsigned i=0;i<8;i++)CHECK(result_storage[i]==0xcd && result_storage[BYTES+8+i]==0xcd);
    if(argc==11) {
      for(unsigned scene=0;scene<2;scene++) {
        pod_resource_fixture fixture;uint32_t object=0;
        int loaded=pod_resource_fixture_load(&fixture,r,argv+3,&object);CHECK(!loaded);
        if(!loaded) {
            pod_render_pose pose;
            CHECK(!pod_render_pose_from_mmx(model.object,&pose));
            int32_t minimum[3]={INT32_MAX,INT32_MAX,INT32_MAX};
            int32_t maximum[3]={INT32_MIN,INT32_MIN,INT32_MIN};
            uint32_t vertices=MEM32(object+12);
            for(unsigned i=0;i<MEM16(object);i++)for(unsigned axis=0;axis<3;axis++) {
                int32_t coordinate=(int32_t)MEM32(vertices+i*12+axis*4);
                if(coordinate<minimum[axis])minimum[axis]=coordinate;
                if(coordinate>maximum[axis])maximum[axis]=coordinate;
            }
            int32_t center[3];int64_t extent=0;
            for(unsigned axis=0;axis<3;axis++) {
                center[axis]=(int32_t)(((int64_t)minimum[axis]+maximum[axis])/2);
                int64_t span=(int64_t)maximum[axis]-minimum[axis];if(span>extent)extent=span;
            }
            int64_t distance=extent*2+10*65536;
            unsigned original_calls=triangle_calls;
            unsigned changed=0;
            /* Some observed car parts and road tiles are planar. View both
             * sides at quarter turns; do not override original face culling. */
            const int32_t rotation[4][2]={{65536,0},{0,65536},{-65536,0},{0,-65536}};
            for(unsigned angle=0;angle<4;angle++) {
                pose.matrix[4]=rotation[angle][0];pose.matrix[5]=-rotation[angle][1];
                pose.matrix[7]=rotation[angle][1];pose.matrix[8]=rotation[angle][0];
                pose.position[0]=-center[0];
                pose.position[1]=(int32_t)(-((int64_t)rotation[angle][0]*center[1] -
                    (int64_t)rotation[angle][1]*center[2])/65536);
                pose.position[2]=(int32_t)(distance-((int64_t)rotation[angle][1]*center[1] +
                    (int64_t)rotation[angle][0]*center[2])/65536);
                CHECK(!pod_glide_original_pose(r,object,&pose));
                clear();CHECK(!pod_glide_original_object(r,2,object,model.camera,model.camera));
                CHECK(!pod_glide_offscreen_read_rgb565(result,PITCH,BYTES));
                for(unsigned y=0;y<HEIGHT;y++)for(unsigned x=0;x<WIDTH;x++) {
                    uint16_t value;memcpy(&value,result+y*PITCH+x*2,2);changed+=value!=0x001f;
                }
            }
            fprintf(stderr,"original resource model through Metal: %u triangles, %u changed pixels\n",
                triangle_calls-original_calls,changed);
            CHECK(changed>0 && shared_surface()==sequence);
        }
        pod_resource_fixture_close(&fixture);
      }
    }
    hle_free(hle_ptr(descriptor));hle_free(texture);
    pod_fixture_object_close(&model);pod_glide_original_close(r);
    pod_glide_offscreen_close();CHECK(shared_surface()==sequence);
    CHECK(pod_glide_offscreen_read_rgb565(result,PITCH,BYTES)==-1);
    hle_gdi_window_surface(NULL,0,0,0,0);hle_free(common);free(result_storage);mach_leave();
    fprintf(stderr,"whole original object/GPU: %u failures\n",failures);return failures?1:0;
}
