#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "win32hle.h"
#include "render_mmx.h"
#include "raster_backend.h"
extern void sub_004980E0(void);
static pod_raster_backend *backend;
static int verification;
static unsigned dispatches, supported_seen, texture_candidates, perspective_candidates, keyed_candidates;
static unsigned candidates, verified, rendered, mismatched, failures;
static unsigned families[256];
pod_render_mmx_stats pod_render_mmx_get_stats(void) {
    return (pod_render_mmx_stats){dispatches,candidates,verified,rendered,mismatched,failures};
}
int pod_render_mmx_init(int verify) {
    char error[256]={0};
    verification=verify;
    dispatches=supported_seen=texture_candidates=perspective_candidates=keyed_candidates=candidates=verified=rendered=mismatched=failures=0;
    memset(families,0,sizeof families);
    backend=pod_raster_open(error,sizeof error);
    if (!backend) {fprintf(stderr,"[raster] %s\n",error);return -1;}
    fprintf(stderr,"[raster] MMX Metal solid/palette/textured spans; %s; other commands retain original software drawing\n",
        verify?"comparison with original drawing":"experimental drawing");
    return 0;
}
int pod_render_mmx_shutdown(void) {
    if (backend) fprintf(stderr,"[raster] dispatches=%u supported=%u candidates=%u verified=%u rendered=%u textures=%u perspective=%u keyed=%u mismatches=%u failures=%u\n",
        dispatches,supported_seen,candidates,verified,rendered,texture_candidates,perspective_candidates,keyed_candidates,mismatched,failures);
    if(backend)for(unsigned i=0;i<256;i++)if(families[i])
        fprintf(stderr,"[raster] flags=%02x commands=%u\n",i,families[i]);
    int failed=backend && verification && (mismatched || failures || !verified);
    pod_raster_close(backend);backend=NULL;
    return failed;
}
/* The original enables perspective correction unless the middle scanline's
 * depth ratio is >=250/256. Short or nearly equal-depth rows still use its
 * affine branch. Decode both paths without changing the game's edge setup. */
static int texture_spans(uint32_t span,unsigned count,const pod_raster_span *edges,
    pod_raster_texture_span *out,int keyed) {
    unsigned middle=count/2;
    uint32_t za=MEM32(span+20+middle*32),zb=MEM32(span+36+middle*32);
    uint32_t maximum=za>zb?za:zb,minimum=za<zb?za:zb;
    if(!maximum)return 0;
    int perspective=((minimum<<8)/maximum)<250;
    for(unsigned y=0;y<count;y++) {
        unsigned n=edges[y].end-edges[y].begin;
        if(n>1024)return 0;
        za=MEM32(span+20+y*32);zb=MEM32(span+36+y*32);
        maximum=za>zb?za:zb;minimum=za<zb?za:zb;
        unsigned ratio=251,bank=0;
        if(perspective && n>=16 &&
            ((za<=0x12c00 && zb<=0x12c00) || n>=42)) {
            if(!maximum)return 0;
            ratio=(minimum<<8)/maximum;
            if(ratio<1)ratio=1;
            if(zb>za)bank=65536;
        }
        int32_t reciprocal=(int32_t)MEM32(0x5EA678+(n+(keyed?0:1))*4);
        uint32_t u=MEM16(span+12+y*32),v=MEM16(span+14+y*32);
        uint32_t ur=MEM16(span+28+y*32),vr=MEM16(span+30+y*32);
        uint32_t du=(uint32_t)((uint64_t)((int64_t)(int32_t)((ur-u)<<9)*reciprocal)>>32);
        uint32_t dv=(uint32_t)((uint64_t)((int64_t)(int32_t)((vr-v)<<9)*reciprocal)>>32);
        uint32_t shade=MEM32(span+16+y*32),right=MEM32(span+32+y*32);
        uint64_t product=(uint64_t)((int64_t)(int32_t)(right-shade)*reciprocal);
        uint16_t raw=(uint16_t)(product>>29);
        out[y]=(pod_raster_texture_span){edges[y].begin,edges[y].end,u<<8,v<<8,
            du,dv,shade,(uint32_t)((int16_t)raw>>2),raw,0,0,0,0,0,0,0,0,(uint32_t)keyed};
        if(ratio<=250) {
            out[y].perspective=1;
            out[y].phase_start=shade<<16;
            out[y].phase_step=((uint32_t)(uint16_t)((int16_t)raw>>2)<<16)|(((uint32_t)reciprocal<<1)>>16);
            out[y].weight_row=bank+ratio*256;
            out[y].left_u=(uint32_t)(int16_t)u;out[y].left_v=(uint32_t)(int16_t)v;
            out[y].delta_u=(uint32_t)(int16_t)(ur-u);out[y].delta_v=(uint32_t)(int16_t)(vr-v);
        }
    }
    return 1;
}
void pod_render_mmx_call(void (*original)(void)) {
    if (!backend || original!=sub_004980E0 || g_cur_func!=0x00498328u) {original();return;}
    dispatches++;
    uint32_t record=g_eax;
    /* Constant/checker, palette shading or opaque indexed texture spans. */
    unsigned flags=MEM16(record+12),color=MEM32(record+8);
    families[flags&255]++;
    int shaded=flags==0x24 && color<=255;
    int keyed=flags==0x65 && color<256;
    int textured=(flags==0x64 || keyed) && color<256;
    if (!textured && !shaded && (flags!=0x14 || color>0xffff)) {
        original();return;
    }
    supported_seen++;
    uint32_t span=MEM32(record),frame=MEM32(0x661BD0);
    unsigned pitch=MEM32(0x6613CC),height=MEM32(0x6613B8);
    unsigned first=MEM32(span),count=MEM32(span+4);
    if (!frame || !pitch || pitch%2 || pitch>8192 || !height || height>2048 ||
        first>=height || !count || count>height-first) {original();return;}
    pod_raster_span edges[2048];
    pod_raster_shade_span lit[2048];
    pod_raster_texture_span tex[2048];
    uint32_t texture=0;
    for(unsigned y=0;y<count;y++) {
        edges[y].begin=MEM32(span+8+y*32);
        edges[y].end=MEM32(span+24+y*32);
        /* The opaque texture rasterizer skips nonpositive signed widths. */
        if(textured && (int32_t)(edges[y].end-edges[y].begin)<=0)
            edges[y]=(pod_raster_span){0,0};
        if(!textured && !shaded && !color && edges[y].begin>edges[y].end) {
            unsigned t=edges[y].begin;edges[y].begin=edges[y].end;edges[y].end=t;
        }
        if(edges[y].begin>edges[y].end || edges[y].end>pitch/2) {original();return;}
    }
    if(textured) {
        uint32_t table=MEM32(0x660008);
        if(!table) {original();return;}
        texture=MEM32(table+12+color*4);
        if(!texture || (texture&65535) || !texture_spans(span,count,edges,tex,keyed)) {original();return;}
        texture_candidates++;
        if(keyed)keyed_candidates++;
        for(unsigned y=0;y<count;y++)if(tex[y].perspective) {perspective_candidates++;break;}
    }
    if(shaded) for(unsigned y=0;y<count;y++) {
        unsigned n=edges[y].end-edges[y].begin;
        uint32_t left=MEM32(span+16+y*32),right=MEM32(span+32+y*32);
        int32_t delta=(int32_t)(right-left);
        int32_t reciprocal=(int32_t)MEM32(0x5EA678+n*4);
        uint32_t step=(uint32_t)((uint64_t)((int64_t)delta*reciprocal)>>32)<<1;
        lit[y]=(pod_raster_shade_span){edges[y].begin,edges[y].end,left,step};
    }
    candidates++;
    size_t bytes=(size_t)pitch*height;
    uint16_t *pixels=hle_ptr(frame),*result=pixels;
    void *comparison=NULL;
    if(verification) {
        comparison=malloc(bytes+8);
        if(!comparison) {failures++;original();return;}
        result=(uint16_t *)((uint8_t *)comparison+((uintptr_t)pixels&7));
        memcpy(result,pixels,bytes);
    }
    int error=textured ? pod_raster_textured(backend,result,pitch/2,height,first,tex,count,
        hle_ptr(texture),hle_ptr(0x674DEC),hle_ptr(0x6042D8)) : shaded ? pod_raster_shaded(backend,result,pitch/2,height,first,lit,count,
        color,hle_ptr(0x674DEC)) : pod_raster_solid(backend,result,pitch/2,height,first,
        edges,count,(uint16_t)color,color==0);
    if(verification) {
        original();
        if(error)failures++;
        else if(memcmp(result,pixels,bytes)) {
            if(mismatched++<1) {
                fprintf(stderr,"[raster] raster mismatch; pitch=%u height=%u first=%u count=%u color=%u\n",
                    pitch,height,first,count,color);
                unsigned printed=0;
                for(unsigned y=0;y<count && printed<24;y++) {
                    fprintf(stderr,"[raster] span %u: %u..%u\n",y,edges[y].begin,edges[y].end);
                    for(unsigned x=edges[y].begin;x<edges[y].end;x++) {
                        unsigned i=(first+y)*(pitch/2)+x;
                        if(result[i]!=pixels[i] && printed++<24) fprintf(stderr,"[raster] pixel %u,%u gpu=%04x cpu=%04x\n",
                            x,first+y,result[i],pixels[i]);
                    }
                }
            }
        } else verified++;
        free(comparison);
    } else if(error) {failures++;original();}
    else {
        /* This call site only consumes restored EDX and its own following
         * tests. The original dispatcher saves all other live registers. */
        rendered++;
        g_esp+=4;
    }
}
