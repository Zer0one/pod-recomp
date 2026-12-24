#pragma once
#include <stdint.h>
#include <stdio.h>
/* Bounded observation of original renderer inputs. FILE lifetime belongs to
 * the standalone; this observer never replaces or mutates guest drawing. */
void pod_renderer_audit_output(FILE *output,int glide);
void pod_renderer_audit_entry(uint32_t va,uint32_t ax,uint32_t bx,
    uint32_t cx,uint32_t dx,uint32_t sp);

void pod_renderer_audit_scene(uint32_t caller,uint32_t packet,uint32_t face,
    unsigned count,unsigned flags,uint32_t resource);
void pod_renderer_audit_resource(uint32_t va,uint32_t stream,uint32_t name,
    uint32_t group,uint32_t flags);
unsigned pod_renderer_audit_object_begin(unsigned entry,uint32_t object,uint32_t caller);
void pod_renderer_audit_object_end(unsigned previous);
void pod_renderer_audit_model_created(uint32_t object,uint32_t name);
void pod_renderer_audit_fence(uint32_t function,int after,uint32_t caller);
