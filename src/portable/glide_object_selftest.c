/* Renderer block indirect-lighting oracle: original Glide versus original MMX.
 * Both images supply renderer code/data only; neither game entry is executed. */
#include "glide_original.h"
#include "win32hle.h"
#include "host.h"
#include "glide_object_fixture.h"
#include <stdio.h>
#include <string.h>
static unsigned failures;
static unsigned triangles;
static float last_triangle[3][15];
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);failures++;}}while(0)
static void triangle(void) {
    for(unsigned i=0;i<3;i++)memcpy(last_triangle[i],hle_ptr(A32(i)),60);
    triangles++;RET(0,3);
}
static void blend(void){RET(0,4);}static void combine(void){RET(0,7);}
static void one(void){RET(0,1);}static void color(void){RET(0,5);}
static void source(void){RET(0,4);}
static void width(void){RET(640,0);}static void height(void){RET(480,0);}
static const win32hle_shim shims[]={
 {"_grDrawTriangle@12",triangle},{"_grTexSource@16",source},
 {"_grAlphaBlendFunction@16",blend},{"_grTexCombine@28",combine},
 {"_grConstantColorValue@4",one},{"_guColorCombineFunction@4",one},
 {"_grChromakeyMode@4",one},{"_grColorCombine@20",color},
 {"_grSstScreenWidth@0",width},{"_grSstScreenHeight@0",height},{NULL,NULL}};
static const uint32_t glide_light[]={0x4dcc76,0x4dc7c8,0x4dc8d6,0x4dca0a,
    0x4dcb2f,0x4dcb7c,0x4dcc09,0x4dccfb,0x4dcdbe};
static const uint32_t mmx_light[]={0x4d58e6,0x4d5438,0x4d5546,0x4d567a,
    0x4d579f,0x4d57ec,0x4d5879,0x4d596b,0x4d5a2e};
static int32_t reference(unsigned kind,uint32_t light,uint32_t position) {
    recomp_func_t function=recomp_lookup(mmx_light[kind]);CHECK(function);
    if(!function)return 0;
    uint32_t stack=g_esp;
    g_esi=light;g_edi=position;g_ebx=0;g_fp_top=0;
    PUSH32(g_esp,RECOMP_RETADDR);function();
    CHECK(g_esp==stack && g_esi==light+64);
    return (int32_t)g_ebx;
}
int main(int argc,char **argv) {
    if(argc!=3)return 2;
    win32hle_register(shims);recomp_host_init();if(recomp_host_boot_permissive(argv[1]))return 1;
    mach_enter();char error[192];
    pod_glide_original *r=pod_glide_original_open(argv[2],error,sizeof error);
    if(!r){fprintf(stderr,"%s\n",error);return 1;}
    CHECK(!pod_fixture_view());
    CHECK(!pod_glide_original_view_from_mmx(r));
    unsigned differences=pod_glide_original_projection_mismatches(r);
    fprintf(stderr,"original projection table differing bytes: %u\n",differences);
    CHECK(!differences);
    MEM32(0x6613c4)=0;
    CHECK(!pod_glide_original_view_from_mmx(r)); /* Ordinary rectangular viewport. */
    /* The main view must not use the rear-view mirror's reversed X lookup. */
    pod_glide_original_vertex probe[3]={0};
    for(unsigned i=0;i<3;i++){probe[i].x=100;probe[i].y=60;probe[i].depth=65536;probe[i].light=0x1040;}
    probe[1].x=200;probe[2].y=160;
    CHECK(!pod_glide_original_draw(r,probe,3,0x10,0) && triangles==1);
    CHECK(last_triangle[0][0]==100 && last_triangle[1][0]==200);triangles=0;
    pod_object_fixture model;pod_fixture_object_open(&model);
    CHECK(!pod_glide_original_object(r,2,model.object,model.camera,model.camera));
    fprintf(stderr,"original whole object emitted %u triangles\n",triangles);
    CHECK(triangles==2);
    for(unsigned i=0;i<3;i++) {
        fprintf(stderr,"object vertex %u: %g %g\n",i,last_triangle[i][0],last_triangle[i][1]);
        CHECK(last_triangle[i][0]>0 && last_triangle[i][0]<640 &&
              last_triangle[i][1]>0 && last_triangle[i][1]<480);
    }
    for(unsigned entry=0;entry<2;entry++) {
        CHECK(!pod_glide_original_object(r,entry,model.object,model.camera,model.camera));
        CHECK(triangles==4+entry*2);
    }
    MEM32(model.object+0xa0)=600*65536;
    CHECK(!pod_glide_original_object(r,2,model.object,model.camera,model.camera));
    CHECK(triangles==6); /* Original far-plane culling, no added polygons. */
    pod_fixture_object_close(&model);
    uint32_t list=hle_va(hle_alloc(8)),light=hle_va(hle_alloc(128));
    uint32_t transform=hle_va(hle_alloc(48)),position=hle_va(hle_alloc(12));
    uint32_t accumulated=hle_va(hle_alloc(4));
    const uint32_t context=0x660080,neighbor=0x6600c0;
    unsigned char saved_context[128];memcpy(saved_context,hle_ptr(context),sizeof saved_context);
    memset(hle_ptr(context),0,sizeof saved_context);
    uint32_t neighbor_array=hle_va(hle_alloc(4));MEM32(neighbor_array)=neighbor;
    MEM32(context+0x28)=1;MEM32(context+0x2c)=neighbor_array;
    MEM32(context+0x30)=MEM32(neighbor+0x30)=light;
    MEM32(context+0x34)=MEM32(neighbor+0x34)=1;
    MEM32(list)=light;MEM32(list+4)=1;
    MEM32(transform+12)=65536;MEM32(transform+28)=65536;MEM32(transform+44)=65536;
    const int32_t points[][3]={{0,0,0},{65536,0,0},{0,65536,65536},
        {-65536,32768,65536},{131072,-65536,-131072},{1,2,3}};
    unsigned comparisons=0,nonzero=0,snapshots=0,context_snapshots=0;int32_t last_snapshot_expected=0;
    for(unsigned kind=0;kind<9;kind++)for(unsigned sample=0;sample<6;sample++) {
        memset(hle_ptr(light),0,128);
        MEM32(light+8)=transform;MEM32(light+12)=65536;MEM32(light+16)=4096;
        MEMD(light+40)=1.0;MEMD(light+48)=1.0;
        for(unsigned i=0;i<3;i++)MEM32(position+i*4)=(uint32_t)points[sample][i];
        int32_t expected=reference(kind,light,position);
        nonzero+=expected!=0;
        MEM32(light+60)=glide_light[kind];MEM32(accumulated)=123;
        uint32_t stack=g_esp;g_eax=0x11223344;g_ebx=0x55667788;g_fp_top=0;
        for(unsigned i=0;i<8;i++)g_mm[i]=UINT64_C(0x0123456789abcdef)+i;
        CHECK(!pod_glide_original_light_sample(r,list,position,accumulated));
        int32_t actual=(int32_t)(MEM32(accumulated)-123u);
        if(actual!=expected)fprintf(stderr,"light %u sample %u: MMX=%d Glide=%d\n",kind,sample,expected,actual);
        CHECK(actual==expected);
        CHECK(g_eax==0x11223344 && g_ebx==0x55667788 && g_esp==stack && g_fp_top==0);
        for(unsigned i=0;i<8;i++)CHECK(g_mm[i]==UINT64_C(0x0123456789abcdef)+i);
        comparisons++;
        /* The live game may keep a light transform in its fixed image data.
         * A private renderer must snapshot it, rather than interpreting that
         * same numeric VA as unrelated Glide image state. */
        const uint32_t fixed_transform=0x660000;
        unsigned char saved[48],node_before[64];
        memcpy(saved,hle_ptr(fixed_transform),sizeof saved);
        memcpy(hle_ptr(fixed_transform),hle_ptr(transform),sizeof saved);
        MEM32(light+8)=fixed_transform;MEM32(light+60)=mmx_light[kind];
        memcpy(node_before,hle_ptr(light),sizeof node_before);
        CHECK(!pod_glide_original_lights_from_mmx(r,list));
        last_snapshot_expected=expected;
        MEM32(accumulated)=123;
        CHECK(!pod_glide_original_light_sample(r,0,position,accumulated));
        CHECK((int32_t)(MEM32(accumulated)-123u)==expected);
        CHECK(!memcmp(node_before,hle_ptr(light),sizeof node_before));
        CHECK(!memcmp(hle_ptr(fixed_transform),hle_ptr(transform),sizeof saved));
        uint32_t private_context;
        CHECK(!pod_glide_original_light_context_from_mmx(r,context,&private_context));
        CHECK(private_context!=context && MEM32(private_context+0x28)==1);
        uint32_t private_neighbor=MEM32(MEM32(private_context+0x2c));
        for(unsigned c=0;c<2;c++) {
            MEM32(accumulated)=123;
            CHECK(!pod_glide_original_light_sample(r,(c?private_neighbor:private_context)+0x30,position,accumulated));
            CHECK(MEM32(accumulated)==123u+(uint32_t)expected);context_snapshots++;
        }
        CHECK(!memcmp(node_before,hle_ptr(light),sizeof node_before));
        memcpy(hle_ptr(fixed_transform),saved,sizeof saved);snapshots++;
    }
    CHECK(nonzero>0);
    CHECK(context_snapshots==108);
    memcpy(hle_ptr(context),saved_context,sizeof saved_context);hle_free(hle_ptr(neighbor_array));
    /* Reject an unreviewed callback without replacing the last valid list. */
    MEM32(light+60)=0x42663c;
    CHECK(pod_glide_original_lights_from_mmx(r,list)==-1);
    MEM32(accumulated)=123;
    CHECK(!pod_glide_original_light_sample(r,0,position,accumulated));
    CHECK(MEM32(accumulated)==123u+(uint32_t)last_snapshot_expected);
    MEM32(list+4)=4097;
    CHECK(pod_glide_original_lights_from_mmx(r,list)==-1);
    MEM32(list+4)=0;
    CHECK(!pod_glide_original_lights_from_mmx(r,list));
    MEM32(accumulated)=456;
    CHECK(!pod_glide_original_light_sample(r,0,position,accumulated));
    CHECK(MEM32(accumulated)==456);MEM32(list+4)=1;
    /* A renderer-local function pointer must never enter the MMX dispatch
     * table, even when its numeric VA is valid in the MMX game image. */
    MEM32(light+60)=0x42663c;MEM32(accumulated)=321;
    uint32_t stack=g_esp;
    CHECK(pod_glide_original_light_sample(r,list,position,accumulated)==-1);
    CHECK(pod_glide_original_last_failure(r)==0x42663c && g_esp==stack);
    CHECK(MEM32(accumulated)==321);
    pod_glide_original_close(r);
    hle_free(hle_ptr(accumulated));hle_free(hle_ptr(position));hle_free(hle_ptr(transform));
    hle_free(hle_ptr(light));hle_free(hle_ptr(list));mach_leave();
    fprintf(stderr,"original object block: %u light comparisons, %u common light snapshots, %u failures\n",
        comparisons,snapshots,failures);
    return failures?1:0;
}
