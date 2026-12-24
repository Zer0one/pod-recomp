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
    if(!result.width || !result.height || !result.scale || !result.projection_parameter ||
       !result.distance_parameters[0] || !result.distance_parameters[1])return -1;
    *view=result;return 0;
}
