#include "render_scene_mmx.h"
#include "win32hle.h"
#include <string.h>
int pod_mmx_scene_read(uint32_t caller,uint32_t packet,uint32_t face,
    unsigned count,unsigned flags,uint32_t resource,pod_mmx_scene_polygon *out) {
    unsigned corners,index_offset;
    if(caller>=0x457660 && caller<0x458280){corners=4;index_offset=0x2c;}
    else if(caller>=0x458280 && caller<0x458c3f){corners=3;index_offset=0x14;}
    else return -1;
    if(!packet || !face || !out || count<3 || count>16 || (!(flags&4) && count!=corners))return -1;
    int left=(int32_t)MEM32(0x6613ac),right=(int32_t)MEM32(0x6613b0);
    int top=(int32_t)MEM32(0x6613b4),bottom=(int32_t)MEM32(0x6613b8);
    if(left<0 || top<0 || right<=left || bottom<=top || right>1024 || bottom>1024)return -1;
    pod_mmx_scene_polygon result={0};
    result.count=count;result.flags=flags;result.resource=resource;
    result.width=(unsigned)(right-left);result.height=(unsigned)(bottom-top);
    for(unsigned i=0;i<count;i++) {
        uint32_t p=packet+i*32;
        pod_glide_original_vertex *v=&result.vertices[i];
        int32_t x=(int32_t)MEM32(p+20),y=(int32_t)MEM32(p+28);
        v->u=(int32_t)MEM32(p+8);v->v=(int32_t)MEM32(p+12);
        v->light=(int32_t)MEM32(p+24);
        if(flags&4) {
            /* Depth clipping generated new vertices and retained their Z. */
            v->depth=(int32_t)MEM32(p+16);
        } else {
            int index=(int16_t)MEM16(face+index_offset+i*2);
            if(index<0 || index>=10000)return -1;
            v->depth=(int32_t)MEM32(0x596c50+(uint32_t)index*4);
            /* Prove packet correspondence before attaching a retained Z.
             * Reordered or differently prepared packets must be handled at
             * their own boundary, never guessed from an average depth. */
            if(x!=(int32_t)MEM32(0x5a0890+(uint32_t)index*4) ||
               y!=(int32_t)MEM32(0x5aa4d0+(uint32_t)index*4))return -1;
        }
        if(v->depth<=0)return -1;
        /* The original Glide main-view lookup runs left to right and top to
         * bottom, like the MMX screen coordinates. */
        int64_t gx=(int64_t)x-left,gy=(int64_t)y-top;
        if(gx<INT32_MIN || gx>INT32_MAX || gy<INT32_MIN || gy>INT32_MAX)return -1;
        v->x=(int32_t)gx;v->y=(int32_t)gy;
        v->scratch_x=v->x;v->scratch_y=v->y;
    }
    memcpy(out,&result,sizeof result);return 0;
}
