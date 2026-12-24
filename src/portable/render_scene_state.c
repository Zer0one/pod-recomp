#include "render_scene_state.h"
#include "win32hle.h"
int pod_render_pose_from_mmx(uint32_t object,pod_render_pose *pose) {
    if(!object || !pose)return -1;
    pod_render_pose result={0};
    for(unsigned i=0;i<9;i++)result.matrix[i]=(int32_t)MEM32(object+0x40+i*4);
    for(unsigned i=0;i<3;i++)result.position[i]=(int32_t)MEM32(object+0x98+i*4);
    result.draw_type=MEM8(object+6);*pose=result;return 0;
}
int pod_render_lighting_from_mmx(pod_render_lighting *lighting) {
    if(!lighting)return -1;
    pod_render_lighting result={0};
    result.vertex_bias=MEM32(0x539984);result.strength=MEM32(0x5399b8);
    for(unsigned i=0;i<3;i++)result.direction[i]=MEM32(0x5399bc+4*i);
    result.distance[0]=MEM32(0x67331c);result.distance[1]=MEM32(0x673320);
    result.mode=MEM8(0x674d37);*lighting=result;return 0;
}
/* 499C0C swaps the two edge offsets of the rasterizer for the length of the
 * mirror pass and restores them at its end. Nothing else writes them. */
int pod_render_mirror_from_mmx(void) {
    return MEM32(0x4eab00)==0 && MEM32(0x62d8e0)==4;
}
/* 4A6970: the Glide mirror grows to 300x100 in a black frame of 5 pixels, below
 * the top of the screen. The MMX border (6613C4, from 5Ch to 0) times it here. */
static void mirror_rectangle(pod_render_view *view) {
    int32_t closed=(int32_t)MEM32(0x6613c4);
    if(closed<0)closed=0;if(closed>0x5c)closed=0x5c;
    uint32_t open=0x5cu-(uint32_t)closed,width=20+280*open/0x5c,height=20+80*open/0x5c;
    view->frame=open/4<5?open/4:5; /* one more pixel each frame */
    view->width=width;view->height=height;
    view->bounds[0]=view->bounds[2]=0;view->bounds[1]=width-1;view->bounds[3]=height-1;
    view->origin[0]=(view->physical_width-width)/2+view->frame;
    view->origin[1]=0x41-height/2+view->frame;
    view->viewport_border=0; /* 499718 has none */
}
static uint32_t mirror_distance;
void pod_render_mirror_distance(uint32_t distance){mirror_distance=distance;}
int pod_render_view_from_mmx(pod_render_view *view) {
    if(!view)return -1;
    pod_render_view result;
    result.width=MEM32(0x583374);result.height=MEM32(0x583378);
    result.scale=MEM32(0x583340);result.projection_parameter=MEM32(0x583358);
    result.distance_parameters[0]=MEM32(0x674d24);
    result.distance_parameters[1]=MEM32(0x674d2c);
    result.physical_width=MEM32(0x661240);result.physical_height=MEM32(0x661244);
    for(unsigned i=0;i<4;i++)result.bounds[i]=MEM32(0x6613ac+i*4);
    result.origin[0]=MEM32(0x6613bc);result.origin[1]=MEM32(0x6613c0);
    /* Original 4965C4 / 49959D viewport-border policy. Zero selects the
     * ordinary rectangular viewport; it is not an invalid aspect ratio. */
    result.viewport_border=MEM32(0x6613c4);
    for(unsigned i=0;i<12;i++)result.clip_planes[i/3][i%3]=(int32_t)MEM32(0x66c618+i*4);
    result.mirrored=(uint8_t)pod_render_mirror_from_mmx();
    if(result.mirrored) {
        if(result.physical_width<310 || result.physical_height<125)return -1;
        mirror_rectangle(&result);
        if(mirror_distance)result.distance_parameters[1]=mirror_distance;
    }
    if(!result.width || !result.height || !result.scale || !result.projection_parameter ||
       !result.distance_parameters[0] || !result.distance_parameters[1])return -1;
    *view=result;return 0;
}
/* 49A148..49A1CE walks the cars of the race; bit 3 marks the time-attack ghost,
 * which the Glide scene blends unless the screen is split. */
static int ghost_car(uint32_t car) {
    if(MEM32(0x5c29f0))return 0;
    uint32_t count=MEM32(0x673344)+MEM32(0x673348)+MEM32(0x67334c);
    for(uint32_t i=0;i<count && i<64;i++) {
        uint32_t entry=0x6745f8+i*0xb0;
        if(MEM32(entry+4)==car)return (MEM8(entry+0x38)&8)!=0;
    }
    return 0;
}
int pod_render_reflected_car_from_mmx(unsigned *index,pod_render_reflected_car *car) {
    uint32_t count=MEM32(0x673344)+MEM32(0x673348)+MEM32(0x67334c);
    while(*index<count && *index<32) {
        uint32_t entry=0x6745f8+(*index)++*0xb0,source=MEM32(entry+4);
        if(!source || (MEM8(entry+0x38)&8) || !MEM32(source+0x78))continue;
        car->object=MEM32(source+0x78);car->pose.draw_type=MEM8(car->object+6);
        for(unsigned i=0;i<9;i++)car->pose.matrix[i]=(int32_t)MEM32(source+0x48+i*4);
        for(unsigned i=0;i<3;i++)car->pose.position[i]=(int32_t)MEM32(source+0x6c+i*4);
        return 1;
    }
    return 0;
}
pod_render_pass pod_render_pass_from_mmx(uint32_t caller,uint32_t object) {
    if(caller==0x45cdec)return POD_PASS_SMOKE;
    if(caller>=0x45d6d0 && caller<0x45d7c0)return POD_PASS_SHADOW; /* skid marks */
    if(caller>=0x4267e4 && caller<0x426f64) {
        /* 4267E4 keeps the car at [esp+114h], here above the return marker.
         * It draws the shadows after the body, from private copies that still
         * point to the geometry of the models listed at car+0Ch. */
        uint32_t car=MEM32(g_esp+0x118),shadows=MEM32(car+8);
        for(uint32_t i=0;i<shadows && i<4;i++) {
            uint32_t model=MEM32(car+0xc+i*4);
            if(model && MEM32(model+0xc)==MEM32(object+0xc))return POD_PASS_SHADOW;
        }
        return ghost_car(car)?POD_PASS_GHOST:POD_PASS_CAR;
    }
    if(caller>=0x4272bc && caller<0x427660) { /* sectors, ahead and in the mirror */
        uint32_t moving=MEM32(0x6612bc);
        if(object>=moving && object-moving<MEM32(0x6612b8)*0xd0)return POD_PASS_MOVING;
    }
    return POD_PASS_SCENE;
}
void pod_render_raise_skid_mark_mmx(void) {
    /* Callers: 41A8FE keeps the wheel in EBP; 41AEDA and 41AF55 keep a small
     * offset there and the wheel at [esp+48h], below the argument and marker.
     * ECX is the unit road normal, EDX the contact point on their stack. */
    uint32_t wheel=g_ebp<0x100?MEM32(g_esp+0x50):g_ebp,normal=g_ecx,point=g_edx;
    int32_t radius=(int32_t)MEM32(wheel+0x54),raise=radius-(radius*5>>3);
    for(uint32_t i=0;i<12;i+=4)
        MEM32(point+i)+=(uint32_t)((int64_t)(int32_t)MEM32(normal+i)*raise>>16);
}
void pod_render_smoke_fade_mmx(uint32_t smoke,int glide) {
    if(smoke)MEM32(smoke+0x55c)=glide?0xec54u:0xd8ccu; /* 45B846, 45CFAE */
}
