#pragma once
#include "win32hle.h"
extern const win32hle_shim pod_glide_bootstrap_shims[];
/* Native renderer-block session. It owns no window, presentation surface,
 * frontend clock or process lifetime. Calls require the guest machine lock;
 * it cannot coexist with the legacy full-Glide guest session. */
int pod_glide_offscreen_open(unsigned width,unsigned height,char *error,size_t capacity);
int pod_glide_offscreen_begin(const uint32_t *common_bgra,size_t bytes);
int pod_glide_offscreen_read(uint32_t *bgra,size_t bytes);
/* Original common MMX frame format. Row padding is neither read as pixels nor
 * overwritten; the caller retains ownership of both source and destination. */
int pod_glide_offscreen_begin_rgb565(const void *common,size_t pitch,size_t bytes);
int pod_glide_offscreen_read_rgb565(void *destination,size_t pitch,size_t bytes);
/* Capture original 3D draws while the common CPU background is prepared.
 * Submit seeds that background and executes the owned native commands. */
int pod_glide_offscreen_defer_begin(void);
int pod_glide_offscreen_defer_submit_rgb565(const void *common,size_t pitch,size_t bytes);
int pod_glide_offscreen_defer_cancel(void);
void pod_glide_offscreen_close(void);

/* Read-only diagnostic of uploaded base-level texture colors. The checksum
 * uses canonical RGB565, excluding alpha; zero means invalid/unavailable.
 * Optional prefix receives the first eight canonical RGB565 texels.
 * This neither binds a texture nor reads/copies game assets to disk. */
uint64_t pod_glide_texture_fingerprint(unsigned address,unsigned lod,unsigned aspect,unsigned format,uint16_t prefix[8]);
