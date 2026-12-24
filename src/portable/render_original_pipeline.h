#pragma once
#include "resource_stream.h"
#include <stdint.h>
/* Whole original 3D selection. The MMX game/2D and its window stay in place.
 * One guest machine serializes calls; the current Glide service is a singleton.
 * The host owns file access, registration, errors and application lifetime. */
typedef enum { POD_RENDER_SOFTWARE, POD_RENDER_3DFX } pod_render_style;
typedef pod_resource_stream *(*pod_render_asset_open)(void *,const char *);
int pod_render_pipeline_open(const char *glide_image,pod_render_asset_open,void *);
void pod_render_pipeline_close(void);
/* Selection is accepted only outside a pending 3D frame. */
int pod_render_pipeline_select(pod_render_style);
pod_render_style pod_render_pipeline_style(void);
const char *pod_render_pipeline_error(void);
/* Guest call-boundary adapters. A handled object call preserves machine state;
 * the call gate consumes the original return marker. No software polygon path
 * executes for a handled object. The calling MMX routine selects the pass. Failures latch an error for the host. */
int pod_render_pipeline_object(uint32_t caller,unsigned entry,uint32_t object,uint32_t camera,uint32_t lights);
/* The rear-view mirror pass draws each track sector with the body of 42663C
 * repeated inline (427448). Sector: its lighting context. Mesh: its quad and
 * triangle halves; the first draws the whole object, the second is consumed. */
void pod_render_pipeline_mirror_sector(uint32_t lights,uint32_t camera,uint32_t distance);
/* The track in the mirror is complete: its cars come next, or its submission. */
void pod_render_pipeline_mirror_world_drawn(void);
int pod_render_pipeline_mirror_mesh(uint32_t function,uint32_t object,uint32_t camera);
/* MMX draws the skid marks (45D6D0) before the world, for its sorted queue;
 * the original Glide scene draws them over the finished world. The first call
 * of a frame is postponed until the entry of 4568EC, which follows the last
 * track sector. Returns nonzero when the routine must not run yet. */
int pod_render_pipeline_skid_marks(uint32_t camera);
void pod_render_pipeline_world_drawn(void);
/* Wheel effects at the entries of 45D56C and 45CDEC. */
void pod_render_pipeline_skid_mark(void);
/* Entry of 414BE8; nonzero means the original must not draw the animation now. */
int pod_render_pipeline_animation(uint32_t object,uint32_t draw,uint32_t effect,
    uint32_t camera,uint32_t sector);
void pod_render_pipeline_effects_drawn(void);
void pod_render_pipeline_smoke(uint32_t smoke);
/* 4A7710 precedes the loading of all the cars; 496DA8 discards the circuit of
 * the previous race. */
void pod_render_pipeline_new_cars(void);
void pod_render_pipeline_new_race(void);
/* 483BA8 and 4842D8 rasterise the MMX sky and horizon behind the finished
 * frame. Nonzero when the original Glide ones have replaced them. */
int pod_render_pipeline_background(void);
void pod_render_pipeline_model(uint32_t object,uint32_t name,uint32_t stream);
void pod_render_pipeline_fence(uint32_t function,int after);
/* A newly reached MMX polygon producer outside the selected block is a
 * boundary failure, not a silent per-polygon fallback. Host handles errors. */
void pod_render_pipeline_software_submission(void);
void pod_render_pipeline_counts(unsigned *objects,unsigned *frames);
