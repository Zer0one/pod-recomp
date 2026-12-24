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
 * executes for a handled object. Failures latch an error for the host. */
int pod_render_pipeline_object(unsigned entry,uint32_t object,uint32_t camera,uint32_t lights);
void pod_render_pipeline_model(uint32_t object,uint32_t name,uint32_t stream);
void pod_render_pipeline_fence(uint32_t function,int after);
/* A newly reached MMX polygon producer outside the selected block is a
 * boundary failure, not a silent per-polygon fallback. Host handles errors. */
void pod_render_pipeline_software_submission(void);
void pod_render_pipeline_counts(unsigned *objects,unsigned *frames);
