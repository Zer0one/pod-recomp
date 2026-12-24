#pragma once
#include <stdint.h>
#include <stddef.h>
#include "render_scene_state.h"
/* Original renderer block bring-up, not the final Render Style interface.
 * Original PODX3DFX drawing only. No second simulation, window, CLI or clock.
 * The caller holds the guest machine and owns the registered Glide service.
 * All input copies are synchronous; no caller memory is retained. */
typedef struct pod_glide_original pod_glide_original;
/* 44-byte original renderer packet, kept in the POD ABI adapter. */
typedef struct {
    int32_t scratch_x,scratch_y,u,v;
    uint32_t reciprocal_w,projected_u,projected_v;
    int32_t light,depth,x,y;
} pod_glide_original_vertex;
pod_glide_original *pod_glide_original_open(const char *image,char *error,size_t capacity);
void pod_glide_original_close(pod_glide_original *renderer);
uint32_t pod_glide_original_last_failure(const pod_glide_original *renderer);
#ifdef POD_GLIDE_OBJECT_BLOCK
/* Original 4A6287..4A62C8 graphics-state setup, after the host opens its
 * offscreen service. Does not initialize a second game or open a window. */
int pod_glide_original_context_begin(pod_glide_original *renderer);
/* Original view-pass material-cache invalidation at 49D251, before objects. */
int pod_glide_original_frame_begin(pod_glide_original *renderer);
/* Packet mode, blending and depth writes of one pass of the original scene. */
int pod_glide_original_pass(pod_glide_original *renderer,pod_render_pass pass);
/* Sky and horizon of the loaded circuit, over the finished world. CAMERA is a
 * private guest copy. Does nothing for a circuit without them. */
int pod_glide_original_has_sky(const pod_glide_original *renderer);
int pod_glide_original_sky(pod_glide_original *renderer,uint32_t camera);
/* A track mesh may have glossy faces that only their own pass draws: the handle of
 * their record, or zero. Pose, view and lighting are bound as for the mesh. */
uint32_t pod_glide_original_glossy(const pod_glide_original *renderer,uint32_t object);
/* The reflection of a car in the glossy faces of one sector, drawn before
 * them. A group of faces that several sectors share reflects a car once per
 * frame: start each frame with reflections_begin and give each car a bit.
 * center is the middle of the sector mesh, for its visibility test. */
void pod_glide_original_reflections_begin(pod_glide_original *renderer);
int pod_glide_original_reflection(pod_glide_original *renderer,uint32_t sector,
    const int32_t center[3],
    uint32_t object,const pod_render_pose *pose,uint32_t car_bit,
    uint32_t camera,uint32_t light_context);
int pod_glide_original_draw_glossy(pod_glide_original *renderer,uint32_t record,
    uint32_t camera,uint32_t light_context);
int pod_glide_original_lighting(pod_glide_original *renderer,const pod_render_lighting *lighting);
/* Synchronous, read-only resource stream. The shared asset service owns the
 * stream and its position; the original Glide loader owns geometry decoding.
 * Return 0 only after copying all requested bytes. No callback is retained. */
typedef int (*pod_glide_original_reader)(void *opaque,void *destination,size_t bytes);
typedef struct {
    pod_glide_original_reader read;void *opaque;
    uint32_t key; /* Original file key also selects the original model dialect. */
    unsigned face_attributes; /* Original scene's byte at 6DA51A. */
} pod_glide_original_stream;
/* Initialize the original resource cache/TMU policy for a new scene. The
 * registered Glide service must be open. A failed texture load invalidates
 * the scene until resources_clear/begin; it is never drawn partially. */
int pod_glide_original_resources_begin(pod_glide_original *renderer);
int pod_glide_original_textures_load(pod_glide_original *renderer,
    const pod_glide_original_stream *stream,const char *resource_name,
    unsigned group);
int pod_glide_original_model_load(pod_glide_original *renderer,
    const pod_glide_original_stream *stream,const char *resource_name,
    unsigned group,unsigned flags,uint32_t *object);
/* Completed original loads, ordered within the original resource namespace.
 * Scene binding uses these handles once at load time, not per-polygon dispatch.
 * Returned guest objects are invalid after resources_clear/close. */
unsigned pod_glide_original_model_count(const pod_glide_original *renderer,const char *name);
uint32_t pod_glide_original_model_find(const pod_glide_original *renderer,
    const char *name,unsigned ordinal);
/* Scope associations to one whole-file load: different files may reuse an
 * internal model name. Marks are metadata, not guest addresses. */
unsigned pod_glide_original_model_mark(const pod_glide_original *renderer);
unsigned pod_glide_original_models_between(const pod_glide_original *renderer,
    const char *name,unsigned begin,unsigned end);
uint32_t pod_glide_original_model_between(const pod_glide_original *renderer,
    const char *name,unsigned ordinal,unsigned begin,unsigned end);
/* Original car-graphics section loaders, including their model loops and texture
 * reuse policy. Input starts at that original section, not at the file header.
 * Part transforms are later supplied from the shared game via the pose API. */
int pod_glide_original_car_models(pod_glide_original *renderer,
    const pod_glide_original_stream *stream,unsigned file_variant);
/* Full BV4 graphics loading from a decoded stream at file offset zero. Reads
 * static layout values for original part placement; skips the physics table.
 * It runs neither the car simulation nor a second game's initialization. */
int pod_glide_original_car_file(pod_glide_original *renderer,
    const pod_glide_original_stream *stream);
int pod_glide_original_chrome_file(pod_glide_original *renderer,
    const pod_glide_original_stream *stream);
/* True while a renderer call is on some guest thread's stack. */
int pod_glide_original_busy(const pod_glide_original *renderer);
/* Releases the circuit and whatever was loaded after it; the cars stay. */
void pod_glide_original_world_clear(pod_glide_original *renderer);
/* BL4 models, compound graphics, horizon and sky, from decoded file offset
 * zero. Script state and collision/node bookkeeping stay with the MMX game. */
int pod_glide_original_world_file(pod_glide_original *renderer,
    const pod_glide_original_stream *stream);
/* Untextured runtime meshes produced once by the common game (original
 * draw types 0/6). Adapt their model ABI before projection: MMX quads have a
 * 60-byte prefix, Glide retains it in a 68-byte record. No screen polygons,
 * CPU pixels, clipping or raster rules are translated here. Returns 0 for an
 * unsupported layout/failure; never selects a per-polygon software fallback. */
uint32_t pod_glide_original_runtime_model(pod_glide_original *renderer,uint32_t mmx_object);
/* Releases this block's model allocations when leaving a scene. */
void pod_glide_original_resources_clear(pod_glide_original *renderer);
int pod_glide_original_view_from_mmx(pod_glide_original *renderer);
int pod_glide_original_view(pod_glide_original *renderer,const pod_render_view *view);
/* Apply common game pose to this renderer's original resource. Geometry,
 * materials, bounds and renderer caches are deliberately not copied. */
int pod_glide_original_pose(pod_glide_original *renderer,uint32_t object,
    const pod_render_pose *pose);
/* Diagnostic comparison of original projection state/tables with the MMX
 * oracle. No game update or rendering is performed by this check. */
unsigned pod_glide_original_projection_mismatches(const pod_glide_original *renderer);
/* Original object entries above projection/lighting/primitive preparation.
 * Guest pointers belong to renderer-specific resources, not MMX packets.
 * This is a block bring-up ABI; scene and lifecycle integration is pending. */
int pod_glide_original_object(pod_glide_original *renderer,unsigned entry,
    uint32_t object,uint32_t camera,uint32_t light_context);
int pod_glide_original_light_sample(pod_glide_original *renderer,uint32_t list,
    uint32_t position,uint32_t accumulator);
/* Snapshot the common MMX light list, including pointed-to transforms, into
 * renderer-owned drawing state. Never executes or mutates MMX callbacks.
 * light_sample list=0 uses this bound list. Refreshed by the scene owner. */
int pod_glide_original_lights_from_mmx(pod_glide_original *renderer,uint32_t list);
/* Original scene lighting context: +28 neighbor count, +2C neighbor-pointer
 * array, +30 local light list. Snapshot all lists/callbacks/transforms; return
 * a private guest context valid until the next snapshot or scene release. */
int pod_glide_original_light_context_from_mmx(pod_glide_original *renderer,
    uint32_t context,uint32_t *snapshot);
#endif
/* Unscaled original viewport lookup; x indices run from right toward left. */
int pod_glide_original_viewport(pod_glide_original *renderer,
    unsigned width,unsigned height,int origin_x,int origin_y);
/* Enables the original screen clipping routine for unbounded scene packets.
 * UV preparation follows the corresponding original branch; the scene adapter
 * must supply that branch's original fixed-point inputs. */
void pod_glide_original_clip(pod_glide_original *renderer,int enabled);
int pod_glide_original_draw(pod_glide_original *renderer,
    const pod_glide_original_vertex *vertices,unsigned count,unsigned flags,uint32_t resource);
/* Renderer state binding for the original texture selector. Texture upload
 * itself is performed by the existing Glide service, not by this adapter. */
int pod_glide_original_texture(pod_glide_original *renderer,unsigned resource,
    unsigned slot,unsigned tmu,unsigned address,unsigned mask,const uint32_t info[5]);
