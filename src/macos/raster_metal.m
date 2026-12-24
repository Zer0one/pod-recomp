/* Original POD edge setup can feed this compute rasterizer without changing
 * its integer coverage rules. It owns no window, clock or game state. */
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "raster_backend.h"
struct pod_raster_backend {
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLComputePipelineState> solid,shaded,textured;
};
static const char *shader =
    "#include <metal_stdlib>\nusing namespace metal;\n"
    "struct Span { uint begin,end; };\n"
    "struct Args { uint pitch,first,count,color,checker; };\n"
    "kernel void solid(device ushort *pixels [[buffer(0)]],"
    "device const Span *spans [[buffer(1)]],constant Args &a [[buffer(2)]],"
    "uint2 p [[thread_position_in_grid]]) {"
    "if(p.y>=a.count)return; Span s=spans[p.y];"
    "uint x=s.begin+p.x; if(x<s.end && (!a.checker || ((x^(a.first+p.y+1))&1))) pixels[(a.first+p.y)*a.pitch+x]=ushort(a.color); }\n"
    "struct ShadeSpan { uint begin,end,start,step; };\n"
    "kernel void shaded(device ushort *pixels [[buffer(0)]],"
    "device const ShadeSpan *spans [[buffer(1)]],constant Args &a [[buffer(2)]],"
    "device const uint *palette [[buffer(3)]],uint2 p [[thread_position_in_grid]]) {"
    "if(p.y>=a.count)return; ShadeSpan s=spans[p.y]; uint n=s.end-s.begin;"
    "uint dx=p.x;if(dx>=n)return;uint steps=dx+1,hi=0;"
    "if(n>2){uint odd=((a.first+p.y)*a.pitch+s.begin+a.checker)&1;"
    "if(dx>=odd){uint d=dx-odd,m=n-odd;steps=odd+2*(1+d/2);"
    "if(d<(m/2)*2)hi=d&1;else steps=odd+2*(m/2)+1;}}"
    "uint shade=s.start+s.step*steps;uint entry=palette[(shade&0xff00)|(a.color&255)];"
    "pixels[(a.first+p.y)*a.pitch+s.begin+dx]=ushort(entry>>(hi*16));}\n"
    "struct TextureSpan { uint begin,end,u,v,du,dv,shade,shade_step,pair_step,perspective,phase_start,phase_step,weight_row,left_u,left_v,delta_u,delta_v,keyed; };\n"
    "uint2 projected(TextureSpan s,uint phase,device const uchar *weights) {"
    "int w=int(weights[s.weight_row+((phase>>8)&255)]);"
    "return uint2(uint(as_type<int>(s.delta_u)*w+as_type<int>(s.left_u)*256),"
    "uint(as_type<int>(s.delta_v)*w+as_type<int>(s.left_v)*256));}\n"
    "kernel void textured(device ushort *pixels [[buffer(0)]],"
    "device const TextureSpan *spans [[buffer(1)]],constant Args &a [[buffer(2)]],"
    "device const uint *palette [[buffer(3)]],device const uchar *tex [[buffer(4)]],"
    "device const uchar *weights [[buffer(5)]],uint2 p [[thread_position_in_grid]]) {"
    "if(p.y>=a.count)return;TextureSpan s=spans[p.y];uint n=s.end-s.begin,dx=p.x;"
    "if(dx>=n)return;uint prefix=(s.keyed&&!s.perspective&&n<=40)||n<8?n:((4-(((a.first+p.y)*a.pitch+s.begin+a.checker)&3))&3);"
    "uint bulk=(n-prefix)&~3u,pos=dx,shade=s.shade,hi=0;"
    "if(dx>=prefix){uint d=dx-prefix;pos=prefix+uint(prefix!=0)+(d&~1u);"
    "uint group=d<bulk?d/4:bulk/4-1;"
    "shade+=(prefix?prefix+3:2)*s.shade_step+group*s.pair_step;hi=d&1;}"
    "if(s.keyed){if(dx<prefix){pos=dx+1;hi=0;shade=s.shade;}"
    "else {uint d=dx-prefix,offset=prefix?prefix+3:1;"
    "pos=d<bulk?offset+(d&~1u):offset+bulk-1+(d-bulk);"
    "if(d>=bulk)hi=0;}}"
    "uint u=s.u+s.du*pos,v=s.v+s.dv*pos;"
    "if(s.perspective){uint phase=s.phase_start;uint2 uv;"
    "if(dx<prefix){uv=projected(s,phase+dx*s.phase_step,weights);"
    "shade=(phase+(dx+1)*s.phase_step)>>16;hi=0;}"
    "else {uint d=dx-prefix,P=prefix?prefix+1:0;"
    "if(d<bulk){uint g=d/4,current=P+1+g*4;"
    "uint previous=g?current-4:P;"
    "uv=projected(s,phase+current*s.phase_step,weights);"
    "if((d&3)<2)uv=(uv+projected(s,phase+previous*s.phase_step,weights))>>1;"
    "uint light=P+g*4+5;shade=(phase+light*s.phase_step)>>16;}"
    "else {uint current=P+1+bulk;uv=projected(s,phase+current*s.phase_step,weights);"
    "if(d-bulk>=2)uv=(uv+projected(s,phase+(current-4)*s.phase_step,weights))>>1;"
    "shade=(phase+(P+5+bulk)*s.phase_step)>>16;}hi=d&1;}"
    "if(s.keyed){if(dx<prefix){uv=projected(s,phase+(dx+1)*s.phase_step,weights);"
    "shade=(phase+(dx?dx+2:1)*s.phase_step)>>16;hi=0;}"
    "else {uint d=dx-prefix,P=prefix;"
    "if(d<bulk){uint g=d/4,current=P+(g+1)*4;"
    "uv=projected(s,phase+current*s.phase_step,weights);"
    "if((d&3)<2)uv=(uv+projected(s,phase+(current-4)*s.phase_step,weights))>>1;"
    "shade=(phase+(P+(g+2)*4)*s.phase_step)>>16;hi=d&1;}"
    "else {uint tail=d-bulk,current=P+bulk+tail+1;"
    "uv=projected(s,phase+current*s.phase_step,weights);"
    "shade=(phase+(current+uint(tail!=0))*s.phase_step)>>16;hi=0;}}}"
    "u=uv.x;v=uv.y;}"
    "uint index=((u>>16)&255)*256+((v>>16)&255);"
    "uint texel=uint(tex[index]);if(s.keyed&&!texel)return;"
    "uint entry=palette[(shade&0xff00)|texel];"
    "pixels[(a.first+p.y)*a.pitch+s.begin+dx]=ushort(entry>>(hi*16));}\n";
pod_raster_backend *pod_raster_open(char *error, size_t capacity) {
    @autoreleasepool {
        pod_raster_backend *r = calloc(1,sizeof *r);
        if (!r) return NULL;
        r->device = MTLCreateSystemDefaultDevice();
        r->queue = [r->device newCommandQueue];
        NSError *e = nil;
        id<MTLLibrary> library = [r->device newLibraryWithSource:
            [NSString stringWithUTF8String:shader] options:nil error:&e];
        id<MTLFunction> fn = [library newFunctionWithName:@"solid"];
        if (fn) r->solid = [r->device newComputePipelineStateWithFunction:fn error:&e];
        [fn release];
        fn = [library newFunctionWithName:@"shaded"];
        if(fn) r->shaded=[r->device newComputePipelineStateWithFunction:fn error:&e];
        [fn release];
        fn=[library newFunctionWithName:@"textured"];
        if(fn)r->textured=[r->device newComputePipelineStateWithFunction:fn error:&e];
        [fn release]; [library release];
        if (!r->device || !r->queue || !r->solid || !r->shaded || !r->textured) {
            if (error && capacity) snprintf(error,capacity,"%s",e ?
                [[e localizedDescription] UTF8String] : "Metal compute unavailable");
            pod_raster_close(r); return NULL;
        }
        return r;
    }
}
static int encode(pod_raster_backend *r, uint16_t *pixels, unsigned pitch,
    unsigned height,unsigned first,const void *spans,size_t span_bytes,
    unsigned count,unsigned width,unsigned color,int checker,
    const uint32_t *palette,const uint8_t *texture,const uint8_t *weights) {
    @autoreleasepool {
        size_t bytes=(size_t)pitch*height*sizeof *pixels;
        id<MTLBuffer> frame=[r->device newBufferWithBytes:pixels length:bytes
            options:MTLResourceStorageModeShared];
        id<MTLBuffer> edges=[r->device newBufferWithBytes:spans length:span_bytes
            options:MTLResourceStorageModeShared];
        id<MTLBuffer> colors=palette?[r->device newBufferWithBytes:palette
            length:65536*sizeof *palette options:MTLResourceStorageModeShared]:nil;
        id<MTLBuffer> texels=texture?[r->device newBufferWithBytes:texture
            length:65536 options:MTLResourceStorageModeShared]:nil;
        id<MTLBuffer> projection=weights?[r->device newBufferWithBytes:weights
            length:131072 options:MTLResourceStorageModeShared]:nil;
        id<MTLCommandBuffer> command=[r->queue commandBuffer];
        id<MTLComputeCommandEncoder> encoder=[command computeCommandEncoder];
        if (!frame || !edges || !command || !encoder || (palette && !colors) || (texture && !texels) || (weights && !projection)) {
            [encoder endEncoding]; [frame release]; [edges release]; [colors release]; [texels release]; [projection release]; return -1;
        }
        uint32_t args[5]={pitch,first,count,color,(uint32_t)checker};
        [encoder setComputePipelineState:texture?r->textured:(palette?r->shaded:r->solid)];
        [encoder setBuffer:frame offset:0 atIndex:0];
        [encoder setBuffer:edges offset:0 atIndex:1];
        if(colors)[encoder setBuffer:colors offset:0 atIndex:3];
        if(texels)[encoder setBuffer:texels offset:0 atIndex:4];
        if(projection)[encoder setBuffer:projection offset:0 atIndex:5];
        [encoder setBytes:args length:sizeof args atIndex:2];
        [encoder dispatchThreads:MTLSizeMake(width,count,1)
            threadsPerThreadgroup:MTLSizeMake(32,1,1)];
        [encoder endEncoding]; [command commit]; [command waitUntilCompleted];
        int failed=command.status!=MTLCommandBufferStatusCompleted;
        if (!failed) memcpy(pixels,[frame contents],bytes);
        [frame release]; [edges release]; [colors release]; [texels release]; [projection release];
        return failed ? -1 : 0;
    }
}
int pod_raster_solid(pod_raster_backend *r, uint16_t *pixels,
    unsigned pitch, unsigned height, unsigned first,
    const pod_raster_span *spans, unsigned count, uint16_t color, int checker) {
    if (!r || !pixels || !spans || !pitch || pitch>4096 || !height || height>4096 ||
        first>height || count>height-first) return -1;
    unsigned width = 0;
    for (unsigned i=0;i<count;i++) {
        if (spans[i].begin>spans[i].end || spans[i].end>pitch) return -1;
        unsigned n=spans[i].end-spans[i].begin;
        if (n>width) width=n;
    }
    if (!count || !width) return 0;
    return encode(r,pixels,pitch,height,first,spans,count*sizeof *spans,
        count,width,color,checker,NULL,NULL,NULL);
}
int pod_raster_shaded(pod_raster_backend *r,uint16_t *pixels,
    unsigned pitch,unsigned height,unsigned first,const pod_raster_shade_span *spans,
    unsigned count,unsigned color,const uint32_t palette[65536]) {
    if(!r || !pixels || !spans || !palette || !pitch || pitch>4096 || !height ||
        height>4096 || first>height || count>height-first || color>255) return -1;
    unsigned width=0;
    for(unsigned i=0;i<count;i++) {
        if(spans[i].begin>spans[i].end || spans[i].end>pitch)return -1;
        unsigned n=spans[i].end-spans[i].begin;
        if(n>width)width=n;
    }
    if(!count || !width)return 0;
    return encode(r,pixels,pitch,height,first,spans,count*sizeof *spans,
        count,width,color,((uintptr_t)pixels/2)&1,palette,NULL,NULL);
}
int pod_raster_textured(pod_raster_backend *r,uint16_t *pixels,
    unsigned pitch,unsigned height,unsigned first,const pod_raster_texture_span *spans,
    unsigned count,const uint8_t texture[65536],const uint32_t palette[65536],
    const uint8_t weights[131072]) {
    if(!r || !pixels || !spans || !texture || !palette || !weights || !pitch || pitch>4096 ||
        !height || height>4096 || first>height || count>height-first)return -1;
    unsigned width=0;
    for(unsigned i=0;i<count;i++) {
        if(spans[i].begin>spans[i].end || spans[i].end>pitch ||
            spans[i].perspective>1 || spans[i].keyed>1 || spans[i].weight_row>131072-256)return -1;
        unsigned n=spans[i].end-spans[i].begin;
        if(spans[i].perspective && (n<16 ||
            (int32_t)spans[i].left_u < -32768 || (int32_t)spans[i].left_u > 32767 ||
            (int32_t)spans[i].left_v < -32768 || (int32_t)spans[i].left_v > 32767 ||
            (int32_t)spans[i].delta_u < -32768 || (int32_t)spans[i].delta_u > 32767 ||
            (int32_t)spans[i].delta_v < -32768 || (int32_t)spans[i].delta_v > 32767))return -1;
        if(n>width)width=n;
    }
    if(!count || !width)return 0;
    return encode(r,pixels,pitch,height,first,spans,count*sizeof *spans,
        count,width,0,((uintptr_t)pixels/2)&3,palette,texture,weights);
}
void pod_raster_close(pod_raster_backend *r) {
    if (!r) return;
    [r->solid release]; [r->shaded release]; [r->textured release]; [r->queue release]; [r->device release]; free(r);
}
