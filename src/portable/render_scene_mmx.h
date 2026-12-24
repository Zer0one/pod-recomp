#pragma once
#include "glide_original.h"
/* Diagnostic boundary, not the production renderer selector. Select whole
 * original 3D subsystems above projection/primitive preparation.
 * Guest ABI observation before MMX screen clipping/queue allocation. These
 * routines read original scene state; they do not draw or select a frontend. */
typedef struct {
    pod_glide_original_vertex vertices[16];
    unsigned count,flags,width,height;
    uint32_t resource;
} pod_mmx_scene_polygon;
/* Supported PODMMX producers: original object quad and triangle loops. The
 * caller is the lifted catalogue entry VA, not a host return address.
 * Returns 0 when decoded, -1 for a different/unverified producer or layout. */
int pod_mmx_scene_read(uint32_t caller,uint32_t packet,uint32_t face,
    unsigned count,unsigned flags,uint32_t resource,pod_mmx_scene_polygon *out);
