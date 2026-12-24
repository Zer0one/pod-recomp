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
    uint8_t mirrored; /* Rear-view mirror pass: X runs right to left. */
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
/* The rear-view mirror pass 499C0C is drawing. */
int pod_render_mirror_from_mmx(void);
/* The mirror opens from its centre; at first it has no visible area. */
int pod_render_mirror_closed_from_mmx(void);
/* The MMX mirror stops at the nearer of the two distances (499CA2). The Glide
 * one goes as far as the main view: give it that limit for the pass. */
void pod_render_mirror_distance(uint32_t distance);
int pod_render_lighting_from_mmx(pod_render_lighting *lighting);
/* The original Glide scene (49CAB4) draws in passes, each with its own packet
 * mode and blending. MMX draws the same objects without that state, so the
 * pass follows from the MMX routine that submits the object. Call it at the
 * object entry, before the caller's frame changes. */
typedef enum {
    POD_PASS_SCENE,POD_PASS_REFLECTION,POD_PASS_GLOSSY,POD_PASS_MOVING,POD_PASS_CAR,POD_PASS_GHOST,
    POD_PASS_SHADOW,POD_PASS_SMOKE,POD_PASS_WRONG_WAY,POD_PASS_COUNT
} pod_render_pass;
pod_render_pass pod_render_pass_from_mmx(uint32_t caller,uint32_t object);
/* The cars of the race that have a reflection: every one but the time-attack
 * ghost (4A2BA2). Returns 0 past the last; *index goes to the next one. */
typedef struct {
    uint32_t object; /* simple body model, at car+78h */
    pod_render_pose pose;
} pod_render_reflected_car;
int pod_render_reflected_car_from_mmx(unsigned *index,pod_render_reflected_car *car);
/* Two values the Glide game changes in the wheel effects. At the entry of
 * 45D56C: a depth-tested skid mark lies 3/8 of the wheel radius above the
 * contact point, which MMX uses as it is. At 45CDEC: how slowly smoke fades. */
void pod_render_raise_skid_mark_mmx(void);
void pod_render_smoke_fade_mmx(uint32_t smoke,int glide);
