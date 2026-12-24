#pragma once
#include "resource_stream.h"
#include <stdint.h>
/* Standalone diagnostic host. Draw original Glide alongside the unchanged
 * software reference; never publish the diagnostic framebuffer. */
int pod_scene_verify_start(const char *,pod_resource_stream *(*open)(void *,const char *),void *,int frames);
void pod_scene_verify_register(void);
void pod_scene_verify_model(uint32_t object,uint32_t name,uint32_t stream);
void pod_scene_verify_draw(unsigned entry,uint32_t object,uint32_t camera,uint32_t lights);
void pod_scene_verify_fence(uint32_t function,int after);
/* Diagnostic image only: never published to the game/window. The standalone
 * may capture this owned RGB565 frame while holding the guest machine. */
const void *pod_scene_verify_frame(unsigned *sequence);
int pod_scene_verify_finish(void);
