/* Original model-loader ownership/stream contract, without a game engine. */
#include "glide_original.h"
#include "win32hle.h"
#include "host.h"
#include "glide_resource_fixture.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static unsigned failures;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);failures++;}}while(0)
static unsigned uploads;
static int expected_upload_texel=-1;
static void minimum(void){RET(0,1);}
static void memory_required(void){RET(131072,4);}
static void texture_parameter(void){RET(0,3);}
static void download(void){
    uint32_t info=A32(3);uploads++;CHECK(info && MEM32(info+16));
    CHECK(MEM32(info)<=8 && MEM32(info+4)<=8 && MEM32(info+8)<=6 && MEM32(info+12)<=15);
    if(expected_upload_texel>=0) {
        uint32_t data=MEM32(info+16);
        /* The original loader stages this synthetic page at private 6AFA00.
         * The service must receive its relocated pixel pointer, not the
         * unrelated bytes at the same VA in the common MMX address space. */
        CHECK(data!=0x6afa00);
        for(unsigned i=0;i<8;i++)CHECK(MEM16(data+i*2)==(uint16_t)expected_upload_texel);
    }
    RET(0,4);
}
static const win32hle_shim shims[]={
 {"_grTexMinAddress@4",minimum},{"_grTexCalcMemRequired@16",memory_required},
 {"_grTexFilterMode@12",texture_parameter},{"_grTexClampMode@12",texture_parameter},
 {"_grTexMipMapMode@12",texture_parameter},{"_grTexDownloadTable@12",texture_parameter},
 {"_grTexDownloadMipMap@16",download},{NULL,NULL}};
typedef pod_resource_input input;
#define read_bytes pod_resource_read
static void original_resource(pod_glide_original *r,char **args) {
    pod_resource_fixture f;uint32_t object=0;
    int result=pod_resource_fixture_load(&f,r,args,&object);
    fprintf(stderr,"original resource %s: result=%d uploads=%u position=%zu failure=%x\n",
        args[7],result,uploads,pod_resource_stream_position(f.assets),pod_glide_original_last_failure(r));
    CHECK(!result);
    if(!result) {
        fprintf(stderr,"original model: vertices=%u triangles=%u quads=%u radius=%u\n",
            MEM16(object),MEM16(object+2),MEM16(object+4),MEM32(object+8));
        CHECK(MEM16(object)>0 && MEM32(object+8)>0);
        CHECK(MEM16(object+2)+MEM16(object+4)>0);
    }
    pod_resource_fixture_close(&f);pod_glide_original_resources_clear(r);
}
static void original_car_parts(pod_glide_original *r,char **args) {
    pod_resource_fixture fixture;
    int opened=pod_resource_fixture_open(&fixture,args[0],(unsigned)strtoul(args[2],NULL,0));
    CHECK(!opened);if(opened)return;
    CHECK(!pod_resource_stream_seek(fixture.assets,strtoul(args[1],NULL,0)));
    pod_glide_original_resources_clear(r);CHECK(!pod_glide_original_resources_begin(r));
    int result=pod_glide_original_car_models(r,&fixture.stream,0);CHECK(!result);
    unsigned count=pod_glide_original_model_count(r,args[3]);
    fprintf(stderr,"original car part section: result=%d models=%u position=%zu failure=%x\n",
        result,count,pod_resource_stream_position(fixture.assets),pod_glide_original_last_failure(r));
    if(!result) {
        CHECK(count>0);
        for(unsigned i=0;i<count;i++) {
            uint32_t model=pod_glide_original_model_find(r,args[3],i);CHECK(model);
            if(model)CHECK(MEM16(model)>0 && MEM32(model+12));
        }
    }
    pod_resource_fixture_close(&fixture);pod_glide_original_resources_clear(r);
}
static void original_car_file(pod_glide_original *r,const char *path,const char *name) {
    pod_resource_fixture fixture;
    int opened=pod_resource_fixture_open(&fixture,path,0);CHECK(!opened);if(opened)return;
    pod_glide_original_resources_clear(r);CHECK(!pod_glide_original_resources_begin(r));
    int result=pod_glide_original_car_file(r,&fixture.stream);CHECK(!result);
    unsigned count=pod_glide_original_model_count(r,name);
    fprintf(stderr,"original full car graphics: result=%d models=%u position=%zu failure=%x\n",
        result,count,pod_resource_stream_position(fixture.assets),pod_glide_original_last_failure(r));
    if(!result)CHECK(count==28);
    pod_resource_fixture_close(&fixture);pod_glide_original_resources_clear(r);
}
static void original_world_file(pod_glide_original *r,const char *path,const char *name) {
    pod_resource_fixture fixture;
    int opened=pod_resource_fixture_open(&fixture,path,1);CHECK(!opened);if(opened)return;
    pod_glide_original_resources_clear(r);CHECK(!pod_glide_original_resources_begin(r));
    unsigned begin=pod_glide_original_model_mark(r);
    int result=pod_glide_original_world_file(r,&fixture.stream);CHECK(!result);
    unsigned count=!strcmp(name,"-")?pod_glide_original_model_mark(r)-begin:
        pod_glide_original_model_count(r,name);
    fprintf(stderr,"original world graphics: result=%d models=%u position=%zu failure=%x\n",
        result,count,pod_resource_stream_position(fixture.assets),pod_glide_original_last_failure(r));
    if(!result)CHECK(count>0);
    if(!result && !strcmp(name,"N_BELTAN"))CHECK(pod_glide_original_model_count(r,"PAGE")==8);
    pod_resource_fixture_close(&fixture);pod_glide_original_resources_clear(r);
}
static void runtime_mesh(pod_glide_original *r) {
    uint32_t source=hle_va(hle_alloc(0xd0)),vertices=hle_va(hle_alloc(16*12));
    uint32_t normals=hle_va(hle_alloc(16*12)),faces=hle_va(hle_alloc(2*60));
    MEM16(source)=4;MEM16(source+4)=1;MEM8(source+6)=6;MEM32(source+8)=65536;
    MEM32(source+12)=vertices;MEM32(source+16)=normals;MEM32(source+24)=faces;
    MEM32(source+0xbc)=0x12345678;MEM32(source+0xa0)=10*65536;
    for(unsigned i=0;i<3;i++)MEM32(source+0x40+i*16)=65536;
    for(unsigned face=0;face<2;face++) {
        uint32_t p=faces+face*60;
        MEM32(p+0x28)=face?0x000000ff:0x00ff0000;
        for(unsigned i=0;i<4;i++)MEM16(p+0x2c+i*2)=i;
        MEM8(p+0x34)=0x10;MEM8(p+0x35)=4;MEM8(p+0x36)=1;
    }
    unsigned char before[0xd0];memcpy(before,hle_ptr(source),sizeof before);
    uint32_t object=pod_glide_original_runtime_model(r,source);CHECK(object && object!=source);
    if(object) {
        CHECK(MEM32(object+12)!=vertices && MEM32(object+16)!=normals && MEM32(object+24)!=faces);
        CHECK(!MEM32(object+0xbc) && MEM32(source+0xbc)==0x12345678);
        CHECK(!memcmp(before,hle_ptr(source),sizeof before));
        MEM16(source)=8;MEM16(source+4)=2;MEM32(vertices)=12345;
        CHECK(pod_glide_original_runtime_model(r,source)==object);
        CHECK(MEM16(object)==8 && MEM16(object+4)==2 && MEM32(MEM32(object+12))==12345);
        uint32_t q=MEM32(object+24);
        CHECK(MEM32(q+68+0x28)==0x000000ff && !MEM32(q+60) && !MEM32(q+64));
        MEM8(faces+0x34)=0x40;
        CHECK(!pod_glide_original_runtime_model(r,source));
        CHECK(MEM8(q+0x34)==0x10); /* Rejection preserves the prior private mesh. */
    }
    hle_free(hle_ptr(faces));hle_free(hle_ptr(normals));hle_free(hle_ptr(vertices));hle_free(hle_ptr(source));
}
int main(int argc,char **argv) {
    if(argc!=2 && argc!=4 && argc!=5 && argc!=6 && argc!=10)return 2;
    if(argc==5 && strcmp(argv[4],"world"))return 2;
    win32hle_register(shims);recomp_host_init();mach_enter();char error[192];
    pod_glide_original *r=pod_glide_original_open(argv[1],error,sizeof error);
    if(!r){fprintf(stderr,"%s\n",error);return 1;}
    /* Four vertices, no components, capacity for one triangle/quad, four
     * normals and radius. Loader initializes the original 208-byte object. */
    uint32_t data[29]={4};
    const int32_t vertices[12]={-65536,-65536,0,65536,-65536,0,
        65536,65536,0,-65536,65536,0};
    memcpy(data+1,vertices,sizeof vertices);
    data[13]=0;data[14]=1;data[15]=1;
    for(unsigned i=0;i<4;i++)data[16+i*3+2]=65536;
    data[28]=2*65536;
    input source={(const unsigned char *)data,sizeof data,0};
    pod_glide_original_stream stream={read_bytes,&source,0xf2e};
    uint32_t object=0,stack=g_esp;g_eax=0x12345678;g_edx=0x90abcdef;
    unsigned first_begin=pod_glide_original_model_mark(r);
    CHECK(!pod_glide_original_model_load(r,&stream,"synthetic",0,0,&object));
    unsigned first_end=pod_glide_original_model_mark(r);
    CHECK(object && source.position==sizeof data);
    CHECK(pod_glide_original_model_count(r,"SYNTHETIC")==1);
    CHECK(pod_glide_original_model_find(r,"synthetic",0)==object);
    CHECK(!pod_glide_original_model_find(r,"synthetic",1));
    CHECK(g_esp==stack && g_eax==0x12345678 && g_edx==0x90abcdef);
    if(object) {
        CHECK(MEM16(object)==4 && !MEM16(object+2) && !MEM16(object+4));
        CHECK(MEM32(object+8)==2*65536);
        CHECK(!memcmp(hle_ptr(MEM32(object+12)),vertices,sizeof vertices));
        CHECK(MEM32(object+0x40)==65536 && MEM32(object+0x50)==65536 &&
              MEM32(object+0x60)==65536 && !MEM32(object+0x98));
        uint32_t game_object=hle_va(hle_alloc(256));
        memset(hle_ptr(game_object),0x7b,256);
        for(unsigned i=0;i<9;i++)MEM32(game_object+0x40+i*4)=i*73;
        MEM32(game_object+0x98)=65536;MEM32(game_object+0x9c)=(uint32_t)-131072;
        MEM32(game_object+0xa0)=10*65536;MEM8(game_object+6)=3;
        unsigned char before[256];memcpy(before,hle_ptr(game_object),sizeof before);
        uint32_t geometry=MEM32(object+12),normals=MEM32(object+16),radius=MEM32(object+8);
        pod_render_pose pose;
        CHECK(!pod_render_pose_from_mmx(game_object,&pose));
        CHECK(!pod_glide_original_pose(r,object,&pose));
        CHECK(MEM16(object)==4 && MEM32(object+12)==geometry && MEM32(object+16)==normals);
        CHECK(MEM32(object+8)==radius && MEM8(object+6)==3);
        CHECK(MEM32(object+0x9c)==(uint32_t)-131072 && MEM32(object+0x60)==8*73);
        CHECK(!memcmp(before,hle_ptr(game_object),sizeof before));
        CHECK(pod_glide_original_pose(r,object,NULL)==-1);
        hle_free(hle_ptr(game_object));
    }
    /* A truncated read rolls back new model allocations and leaves an older
     * valid model and the caller's output/CPU state intact. */
    source.bytes=sizeof data-1;source.position=0;uint32_t untouched=0xabcdef01;
    CHECK(pod_glide_original_model_load(r,&stream,"short",0,0,&untouched)==-1);
    CHECK(untouched==0xabcdef01 && pod_glide_original_last_failure(r)==0x45f7c8);
    CHECK(object && MEM16(object)==4 && MEM32(object+8)==2*65536);
    CHECK(pod_glide_original_model_count(r,"synthetic")==1);
    CHECK(g_esp==stack && g_eax==0x12345678 && g_edx==0x90abcdef);
    source.bytes=sizeof data;source.position=0;uint32_t second=0;
    CHECK(!pod_glide_original_model_load(r,&stream,"SYNTHETIC",0,0,&second));
    CHECK(pod_glide_original_model_count(r,"synthetic")==2);
    CHECK(pod_glide_original_model_find(r,"synthetic",1)==second && second!=object);
    unsigned second_end=pod_glide_original_model_mark(r);
    CHECK(pod_glide_original_models_between(r,"synthetic",first_begin,first_end)==1);
    CHECK(pod_glide_original_models_between(r,"synthetic",first_end,second_end)==1);
    CHECK(pod_glide_original_model_between(r,"synthetic",0,first_begin,first_end)==object);
    CHECK(pod_glide_original_model_between(r,"synthetic",0,first_end,second_end)==second);
    CHECK(!pod_glide_original_model_between(r,"synthetic",1,first_end,second_end));
    CHECK(pod_glide_original_model_between(r,"synthetic",1,first_begin,second_end)==second);
    /* Explicit scene release is idempotent; a fresh scene can then load. */
    pod_glide_original_resources_clear(r);pod_glide_original_resources_clear(r);
    CHECK(!pod_glide_original_model_count(r,"synthetic"));
    CHECK(!pod_glide_original_model_find(r,"synthetic",0));
    source.bytes=sizeof data;source.position=0;object=0;
    CHECK(!pod_glide_original_model_load(r,&stream,"reload",0,0,&object));
    runtime_mesh(r);
    pod_glide_original_resources_clear(r);
    CHECK(!pod_glide_original_resources_begin(r));
    CHECK(pod_glide_original_resources_begin(r)==-1);
    /* One original 256-square RGB565 page and its original 52-byte metadata
     * record. No per-polygon/material adapter participates in this test. */
    size_t texture_bytes=8+4+52+131072;
    unsigned char *texture=calloc(1,texture_bytes);CHECK(texture);
    if(texture) {
        uint32_t one=1;memcpy(texture,&one,4);memcpy(texture+8,&one,4);
        strcpy((char *)texture+12,"synthetic.tga");
        uint32_t edge=255;memcpy(texture+12+40,&edge,4);memcpy(texture+12+44,&edge,4);
        for(size_t i=64;i<texture_bytes;i+=2){uint16_t pixel=0x07e0;memcpy(texture+i,&pixel,2);}
        input pixels={texture,texture_bytes,0};pod_glide_original_stream pixel_stream={read_bytes,&pixels,0xf2e};
        expected_upload_texel=0x07e0;
        CHECK(!pod_glide_original_textures_load(r,&pixel_stream,"synthetic",0));
        expected_upload_texel=-1;
        fprintf(stderr,"original texture loader: %u uploads, %zu/%zu bytes\n",uploads,pixels.position,texture_bytes);
        CHECK(uploads==1 && pixels.position==texture_bytes);
        pixels.bytes=7;pixels.position=0;
        CHECK(pod_glide_original_textures_load(r,&pixel_stream,"short",0)==-1);
        CHECK(pod_glide_original_model_load(r,&stream,"invalid scene",0,0,&object)==-1);
        free(texture);
    }
    if(argc==10)original_resource(r,argv+2);
    if(argc==6)original_car_parts(r,argv+2);
    if(argc==4)original_car_file(r,argv[2],argv[3]);
    if(argc==5)original_world_file(r,argv[2],argv[3]);
    pod_glide_original_close(r);mach_leave();
    fprintf(stderr,"original model resource service: %u failures\n",failures);
    return failures?1:0;
}
