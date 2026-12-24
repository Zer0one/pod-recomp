/* Executes extracted ORIGINAL Glide code, with synthetic observation of its
 * service calls. Verifies private data/ABI before binding a live MMX scene. */
#include "glide_original.h"
#include "win32hle.h"
#include "host.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static unsigned failures,triangles,sources;static float emitted[3][15];
static uint32_t texinfo[5],texargs[3];
static unsigned check_bounds,bound_x,bound_y;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);failures++;}}while(0)
static void triangle(void) {
    for(unsigned i=0;i<3;i++)memcpy(emitted[i],hle_ptr(A32(i)),60);
    if(check_bounds)for(unsigned i=0;i<3;i++) {
        CHECK(isfinite(emitted[i][0]) && isfinite(emitted[i][1]));
        CHECK(emitted[i][0]>=0 && emitted[i][0]<=bound_x && emitted[i][1]>=0 && emitted[i][1]<=bound_y);
        CHECK(isfinite(emitted[i][8]) && emitted[i][8]>0);
    }
    triangles++;RET(0,3);
}
static void source(void) {
    for(unsigned i=0;i<3;i++)texargs[i]=A32(i);
    memcpy(texinfo,hle_ptr(A32(3)),sizeof texinfo);sources++;RET(0,4);
}
static void blend(void){RET(0,4);}
static void combine(void){RET(0,7);}
static void constant(void){RET(0,1);}
static void gucombine(void){RET(0,1);}
static void key(void){RET(0,1);}
static void width(void){RET(640,0);}
static void height(void){RET(480,0);}
static void color(void){RET(0,5);}
static const win32hle_shim shims[]={
 {"_grDrawTriangle@12",triangle},{"_grTexSource@16",source},
 {"_grAlphaBlendFunction@16",blend},{"_grTexCombine@28",combine},
 {"_grConstantColorValue@4",constant},{"_guColorCombineFunction@4",gucombine},
 {"_grChromakeyMode@4",key},{"_grColorCombine@20",color},
 {"_grSstScreenWidth@0",width},{"_grSstScreenHeight@0",height},{NULL,NULL}};
static uint32_t read_word(FILE *file,int *ok) {
    unsigned char b[4];if(fread(b,1,4,file)!=4){*ok=0;return 0;}
    return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
}
static void replay(pod_glide_original *r,const char *path) {
    FILE *file=fopen(path,"rb");CHECK(file);if(!file)return;
    int ok=1;uint32_t magic=read_word(file,&ok),count=read_word(file,&ok);
    CHECK(ok && magic==0x31534f50 && count>0 && count<=120);
    if(!ok || magic!=0x31534f50 || !count || count>120){fclose(file);return;}
    unsigned initial=triangles;
    for(unsigned i=0;i<count && ok;i++) {
        unsigned w=read_word(file,&ok),h=read_word(file,&ok),n=read_word(file,&ok);
        unsigned flags=read_word(file,&ok),resource=read_word(file,&ok);
        CHECK(w>0 && w<=1024 && h>0 && h<=1024 && n>=3 && n<=16);
        if(!w || w>1024 || !h || h>1024 || n<3 || n>16)break;
        pod_glide_original_vertex v[16]={0};
        for(unsigned j=0;j<n;j++)for(unsigned k=0;k<11;k++) {
            uint32_t value=read_word(file,&ok);memcpy((char *)&v[j]+k*4,&value,4);
        }
        if(!ok)break;
        CHECK(!pod_glide_original_viewport(r,w,h,0,0));
        pod_glide_original_clip(r,1);bound_x=w;bound_y=h;check_bounds=1;
        if(flags&0x40) {
            /* The mock service observes geometry only: real texture/palette
             * content and material matching are deliberately not certified. */
            uint32_t info[5]={0,0,3,10,0};
            CHECK(!pod_glide_original_texture(r,resource,resource%64,0,0,3,info));
        }
        CHECK(!pod_glide_original_draw(r,v,n,flags,resource));
    }
    CHECK(ok && feof(file)==0);CHECK(fgetc(file)==EOF);CHECK(triangles>initial);
    check_bounds=0;fclose(file);
    fprintf(stderr,"MMX scene replay: %u samples, %u emitted original Glide triangles (geometry/service boundary only)\n",count,triangles-initial);
}
int main(int argc,char **argv) {
    if(argc!=2 && argc!=3)return 2;
    win32hle_register(shims);recomp_host_init();mach_enter();
    char error[160];pod_glide_original *r=pod_glide_original_open(argv[1],error,sizeof error);
    if(!r){fprintf(stderr,"%s\n",error);return 1;}
    uint32_t *canary=hle_alloc(32);for(unsigned i=0;i<8;i++)canary[i]=0xabcdef00+i;
    uint32_t before[8];memcpy(before,canary,sizeof before);
    CHECK(!pod_glide_original_viewport(r,640,480,0,0));
    pod_glide_original_vertex v[4]={0};
    int x[]={100,200,100,200},y[]={100,100,200,200};
    for(unsigned i=0;i<4;i++){v[i].x=x[i];v[i].y=y[i];v[i].depth=65536;v[i].light=0x1040;v[i].u=128;v[i].v=256;}
    pod_glide_original_vertex input[4];memcpy(input,v,sizeof v);
    /* Nontrivial live register/flag/x87 state must survive external drawing. */
    g_eax=11;g_ebx=22;g_ecx=33;g_edx=44;g_esi=55;g_edi=66;g_ebp=77;
    g_flag_k=FK_CMP;g_flag_a=123;g_flag_b=124;g_flag_cf=1;
    g_fp_top=3;for(unsigned i=0;i<8;i++)g_st[i]=i+0.125;
    uint32_t sp=g_esp;
    CHECK(!pod_glide_original_draw(r,v,3,0x10,0x123456));
    CHECK(triangles==1 && emitted[0][0]==100 && emitted[0][1]==100);
    CHECK(emitted[1][0]==200 && emitted[1][1]==100);
    CHECK(emitted[2][0]==100 && emitted[2][1]==200);
    CHECK(emitted[0][8]==1.0f);
    CHECK(g_eax==11 && g_ebx==22 && g_ecx==33 && g_edx==44 && g_esi==55 && g_edi==66 && g_ebp==77 && g_esp==sp);
    CHECK(g_flag_k==FK_CMP && g_flag_a==123 && g_flag_b==124 && g_flag_cf==1 && g_fp_top==3);
    for(unsigned i=0;i<8;i++)CHECK(g_st[i]==i+0.125);
    CHECK(!memcmp(input,v,sizeof v) && !memcmp(before,canary,sizeof before));
    uint32_t info[5]={8,8,3,5,0x12345678};
    CHECK(!pod_glide_original_texture(r,23,7,0,0x1000,3,info));
    CHECK(!pod_glide_original_draw(r,v,4,0x60,23));
    CHECK(triangles==3 && sources==1 && !memcmp(info,texinfo,sizeof info));
    CHECK(texargs[0]==0 && texargs[1]==0x1000 && texargs[2]==3);
    CHECK(isfinite(emitted[0][9]) && isfinite(emitted[0][10]));
    CHECK(pod_glide_original_viewport(r,0,480,0,0)==-1);
    v[0].depth=0;CHECK(pod_glide_original_draw(r,v,3,0x10,0)==-1);
    CHECK(triangles==3);
    /* Exercise ORIGINAL screen clipping, not a replacement clip algorithm.
     * Two corners are beyond the left/top borders; emitted triangles must
     * contain only coordinates inside the original viewport. */
    pod_glide_original_clip(r,1);
    for(unsigned i=0;i<3;i++){v[i].depth=65536;v[i].x=100;v[i].y=100;}
    v[0].x=-100;v[1].x=200;v[2].y=-100;
    CHECK(!pod_glide_original_draw(r,v,3,0x10,0x123456));
    CHECK(triangles>3);
    for(unsigned i=0;i<3;i++)CHECK(emitted[i][0]>=0 && emitted[i][0]<=640 && emitted[i][1]>=0 && emitted[i][1]<=480);
    if(argc==3)replay(r,argv[2]);
    pod_glide_original_close(r);hle_free(canary);mach_leave();
    fprintf(stderr,"original Glide adapter: %u failures, %u triangles, %u texture selections\n",failures,triangles,sources);
    return failures?1:0;
}
