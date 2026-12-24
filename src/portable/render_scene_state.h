#pragma once
#include <stdint.h>
/* POD scene values shared by whole renderer blocks. Fixed-point units and
 * guest object policy stay here, without a frontend, window or graphics API. */
typedef struct {
    int32_t matrix[9],position[3]; /* Original 16.16 POD transform. */
    uint8_t draw_type;
} pod_render_pose;
typedef struct {
    uint32_t width,height,scale,projection_parameter,distance_parameters[2];
    uint32_t physical_width,physical_height,bounds[4],origin[2],viewport_border;
    int32_t clip_planes[4][3]; /* Common camera frustum normals, original 16.16. */
} pod_render_view;
/* Original fixed-point lighting inputs set by the common scene/object owner.
 * These are values, not the renderer's output vertex-packet scratch area. */
typedef struct {
    uint32_t vertex_bias,strength,direction[3],distance[2];
    uint8_t mode;
} pod_render_lighting;
/* Call while owning the guest machine, with a live MMX object. These copy
 * game values only; they do not run physics, transform or draw a mesh. */
int pod_render_pose_from_mmx(uint32_t object,pod_render_pose *pose);
int pod_render_view_from_mmx(pod_render_view *view);
int pod_render_lighting_from_mmx(pod_render_lighting *lighting);
