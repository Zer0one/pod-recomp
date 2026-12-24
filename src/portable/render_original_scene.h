#pragma once
#include "glide_original.h"
#include "resource_stream.h"
/* POD scene/resource binding. The frontend opens the requested guest path and
 * transfers the decoded memory stream; this service closes it after loading.
 * It owns no files, window, CLI, timing or process policy. */
typedef pod_resource_stream *(*pod_scene_asset_open)(void *,const char *guest_path);
typedef struct pod_original_scene pod_original_scene;
pod_original_scene *pod_original_scene_open(pod_glide_original *,pod_scene_asset_open,void *);
void pod_original_scene_close(pod_original_scene *);
int pod_original_scene_model(pod_original_scene *,uint32_t object,uint32_t name,uint32_t stream);
int pod_original_scene_draw(pod_original_scene *,unsigned entry,uint32_t object,
    uint32_t camera,uint32_t light_context);
const char *pod_original_scene_error(const pod_original_scene *);
