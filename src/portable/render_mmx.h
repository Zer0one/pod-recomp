#pragma once
/* PODMMX compatibility policy. The standalone selects the mode; the service
 * owns guest-to-native raster translation, never CLI/window/process lifetime. */
int pod_render_mmx_init(int verify);
/* Returns nonzero when requested verification failed or observed no draws. */
int pod_render_mmx_shutdown(void);
void pod_render_mmx_call(void (*original)(void));
/* Observation of the current session, with no frontend ownership. Read under
 * the same caller serialization used for drawing and lifecycle operations. */
typedef struct {
    unsigned dispatches,candidates,verified,rendered,mismatches,failures;
} pod_render_mmx_stats;
pod_render_mmx_stats pod_render_mmx_get_stats(void);
