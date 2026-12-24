/* Integer coverage, pitch padding, odd spans and transactional failure. */
#include <stdio.h>
#include <string.h>
#include "raster_backend.h"
static void project(const pod_raster_texture_span *s,uint32_t phase,
    const uint8_t *weights,uint32_t *u,uint32_t *v) {
    int32_t w=weights[s->weight_row+((phase>>8)&255)];
    *u=(uint32_t)((int32_t)s->delta_u*w+(int32_t)s->left_u*256);
    *v=(uint32_t)((int32_t)s->delta_v*w+(int32_t)s->left_v*256);
}
static uint32_t textured_pixel(uint32_t u,uint32_t v,uint32_t shade,
    const uint8_t *texture,const uint32_t *palette) {
    unsigned index=((u>>16)&255)*256+((v>>16)&255);
    return palette[(shade&0xff00)|texture[index]];
}
int main(void) {
    char error[256]={0};
    pod_raster_backend *r=pod_raster_open(error,sizeof error);
    if (!r) {
        int unavailable=!strcmp(error,"Metal compute unavailable");
        fprintf(stderr,"%s: %s\n",unavailable?"SKIP":"FAIL",error);
        return unavailable?77:1;
    }
    uint16_t image[19*9],expected[19*9];
    for (unsigned i=0;i<19*9;i++) image[i]=expected[i]=(uint16_t)(i*97);
    pod_raster_span spans[]={{1,16},{2,3},{4,4},{0,19},{17,19}};
    for(unsigned y=0;y<5;y++)
        for(unsigned x=spans[y].begin;x<spans[y].end;x++)expected[(y+2)*19+x]=0x35a7;
    int failed=pod_raster_solid(r,image,19,9,2,spans,5,0x35a7,0)!=0;
    failed|=memcmp(image,expected,sizeof image)!=0;
    for(unsigned y=0;y<5;y++)
        for(unsigned x=spans[y].begin;x<spans[y].end;x++)
            if((x^(y+3))&1)expected[(y+2)*19+x]=0;
    failed|=pod_raster_solid(r,image,19,9,2,spans,5,0,1)!=0;
    failed|=memcmp(image,expected,sizeof image)!=0;
    spans[4].end=20;
    failed|=pod_raster_solid(r,image,19,9,2,spans,5,0xffff,0)!=-1;
    failed|=memcmp(image,expected,sizeof image)!=0;
    failed|=pod_raster_solid(r,image,19,9,8,spans,5,0xffff,0)!=-1;
    static uint32_t palette[65536];
    for(unsigned i=0;i<65536;i++)palette[i]=(i*31u&65535u)|((i*73u&65535u)<<16);
    pod_raster_shade_span lit[]={{1,2,0xfffffff0u,19},{1,3,0x00123400,0xfffffe30u},
        {2,5,0x0000ff00,0x120},{1,17,0x4000,0x1af},{0,13,0xf000,0xfffffe00u}};
    for(unsigned offset=0;offset<2;offset++) {
        uint16_t native[19*9+1],reference[19*9+1];
        for(unsigned i=0;i<19*9+1;i++)native[i]=reference[i]=(uint16_t)(i*179);
        for(unsigned y=0;y<5;y++) {
            uint16_t *dest=reference+offset+(y+1)*19+lit[y].begin;
            unsigned n=lit[y].end-lit[y].begin;
            uint32_t shade=lit[y].start,step=lit[y].step;
            if(n>2) {
                if((uintptr_t)dest&3) {
                    shade+=step;*dest++=(uint16_t)palette[(shade&0xff00)|198];n--;
                }
                while(n>=2) {
                    shade+=step*2;
                    uint32_t pair=palette[(shade&0xff00)|198];
                    dest[0]=(uint16_t)pair;dest[1]=(uint16_t)(pair>>16);dest+=2;n-=2;
                }
            }
            while(n--) {shade+=step;*dest++=(uint16_t)palette[(shade&0xff00)|198];}
        }
        failed|=pod_raster_shaded(r,native+offset,19,9,1,lit,5,198,palette)!=0;
        failed|=memcmp(native,reference,sizeof native)!=0;
    }
    static uint8_t texture[65536],weights[131072];
    for(unsigned i=0;i<65536;i++)texture[i]=(uint8_t)((i*37)^(i>>8));
    pod_raster_texture_span tex[]={{1,2,0xffe00000u,0x12300000,0x10001,0xffff89abu,0x3456,17,70},
        {1,8,0x100000,0x200000,0x71234,0xffff1234u,0x7f00,0xffffffe0u,0xff80},
        {0,12,0x1a1234,0xff812345u,0xffff2020u,0x23456,0x4400,33,133},
        {1,18,0x12340000,0x56780000,0xffff0000u,0x12345,0xfedc,0xffffff80u,0xfe00},
        {3,19,0xfffffff0u,0x223344,0x8877,0xffffceffu,0x8900,127,511}};
    for(unsigned offset=0;offset<4;offset++) {
        uint16_t native[19*9+4],reference[19*9+4];
        for(unsigned i=0;i<19*9+4;i++)native[i]=reference[i]=(uint16_t)(i*193);
        for(unsigned y=0;y<5;y++) {
            const pod_raster_texture_span *t=&tex[y];
            uint16_t *dest=reference+offset+(y+1)*19+t->begin;
            unsigned n=t->end-t->begin;
            unsigned prefix=n<8?n:((4-((uintptr_t)dest/2&3))&3);
            for(unsigned x=0;x<prefix;x++) {
                unsigned u=(t->u+t->du*x)>>16&255,v=(t->v+t->dv*x)>>16&255;
                *dest++=(uint16_t)palette[(t->shade&0xff00)|texture[u*256+v]];
            }
            n-=prefix;
            uint32_t shade=t->shade+(prefix?prefix+3:2)*t->shade_step;
            unsigned pos=prefix+(prefix!=0);
            while(n>=4) {
                for(unsigned pair=0;pair<2;pair++) {
                    unsigned u=(t->u+t->du*pos)>>16&255,v=(t->v+t->dv*pos)>>16&255;
                    uint32_t c=palette[(shade&0xff00)|texture[u*256+v]];
                    *dest++=(uint16_t)c;*dest++=(uint16_t)(c>>16);pos+=2;
                }
                n-=4;
                if(n>=4)shade+=t->pair_step;
            }
            while(n) {
                unsigned u=(t->u+t->du*pos)>>16&255,v=(t->v+t->dv*pos)>>16&255;
                uint32_t c=palette[(shade&0xff00)|texture[u*256+v]];
                *dest++=(uint16_t)c;n--;
                if(n){*dest++=(uint16_t)(c>>16);n--;}
                pos+=2;
            }
        }
        failed|=pod_raster_textured(r,native+offset,19,9,1,tex,5,texture,palette,weights)!=0;
        failed|=memcmp(native,reference,sizeof native)!=0;
    }
    for(unsigned i=0;i<131072;i++) {
        unsigned row=i/256,x=i&255;
        weights[i]=(uint8_t)(row*7+x*11+(x*x>>5));
    }
    pod_raster_texture_span projected[4]={0};
    for(unsigned y=0;y<4;y++) {
        projected[y]=(pod_raster_texture_span){.begin=y,.end=18+y*6,
            .perspective=1,.phase_start=0x33880000u+y*0x12340000u,
            .phase_step=0xffe00f31u+y*0x00340998u,.weight_row=65536+(y+210)*256,
            .left_u=(uint32_t)(int32_t)-18500,.left_v=30200,
            .delta_u=27111,.delta_v=(uint32_t)(int32_t)-31011};
    }
    for(unsigned offset=0;offset<4;offset++) {
        uint16_t native[41*7+4],reference[41*7+4];
        for(unsigned i=0;i<41*7+4;i++)native[i]=reference[i]=(uint16_t)(i*731);
        for(unsigned y=0;y<4;y++) {
            const pod_raster_texture_span *t=&projected[y];
            uint16_t *dest=reference+offset+(y+1)*41+t->begin;
            unsigned n=t->end-t->begin,prefix=(4-((uintptr_t)dest/2&3))&3;
            uint32_t phase=t->phase_start,step=t->phase_step,u,v;
            if(prefix) {
                project(t,phase,weights,&u,&v);phase+=step;
                for(unsigned x=0;x<prefix;x++) {
                    uint32_t color=textured_pixel(u,v,phase>>16,texture,palette);
                    project(t,phase,weights,&u,&v);phase+=step;
                    *dest++=(uint16_t)color;
                }
            }
            n-=prefix;
            uint32_t ua,va,ub,vb,light;
            project(t,phase,weights,&ua,&va);phase+=step;
            project(t,phase,weights,&ub,&vb);phase+=step*4;light=phase;
            ua=(ua+ub)>>1;va=(va+vb)>>1;
            while(n>=4) {
                uint32_t pair_a=textured_pixel(ua,va,light>>16,texture,palette);
                uint32_t pair_b=textured_pixel(ub,vb,light>>16,texture,palette);
                dest[0]=(uint16_t)pair_a;dest[1]=(uint16_t)(pair_a>>16);
                dest[2]=(uint16_t)pair_b;dest[3]=(uint16_t)(pair_b>>16);dest+=4;n-=4;
                uint32_t un,vn;project(t,phase,weights,&un,&vn);phase+=step*4;
                light=phase;ua=(ub+un)>>1;va=(vb+vn)>>1;ub=un;vb=vn;
            }
            if(n>=2) {
                uint32_t pair=textured_pixel(ub,vb,light>>16,texture,palette);
                dest[0]=(uint16_t)pair;dest[1]=(uint16_t)(pair>>16);dest+=2;n-=2;
                ub=ua;vb=va;
            }
            if(n)*dest=(uint16_t)textured_pixel(ub,vb,light>>16,texture,palette);
        }
        failed|=pod_raster_textured(r,native+offset,41,7,1,projected,4,texture,palette,weights)!=0;
        failed|=memcmp(native,reference,sizeof native)!=0;
        uint32_t row=projected[0].weight_row;
        projected[0].weight_row=131072;
        failed|=pod_raster_textured(r,native+offset,41,7,1,projected,4,texture,palette,weights)!=-1;
        failed|=memcmp(native,reference,sizeof native)!=0;
        projected[0].weight_row=row;
    }
    pod_raster_close(r);
    if(failed)fprintf(stderr,"FAIL: raster coverage, palette interpolation or failed draw mutation\n");
    return failed;
}
