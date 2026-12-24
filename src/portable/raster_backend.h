#pragma once
#include <stddef.h>
#include <stdint.h>
/* Native raster values only. The caller owns CPU edge setup, clipping and
 * presentation. Checker mode writes only odd (x XOR (y+1)) parity.
 * Successful calls synchronously replace exactly the requested
 * spans; failure leaves caller pixels unchanged. No guest/window ownership. */
typedef struct pod_raster_backend pod_raster_backend;
typedef struct { uint32_t begin, end; } pod_raster_span;
pod_raster_backend *pod_raster_open(char *error, size_t capacity);
int pod_raster_solid(pod_raster_backend *, uint16_t *pixels,
    unsigned pitch_pixels, unsigned height, unsigned first_y,
    const pod_raster_span *spans, unsigned count, uint16_t color, int checker);
void pod_raster_close(pod_raster_backend *);
/* Palette lookup preserves POD's integer lighting and paired-pixel stepping.
 * start/step are unsigned wrapping fixed-point values, already decoded from
 * guest edge setup. Table entries contain two packed native 16-bit pixels. */
typedef struct { uint32_t begin,end,start,step; } pod_raster_shade_span;
int pod_raster_shaded(pod_raster_backend *, uint16_t *pixels,
    unsigned pitch_pixels, unsigned height, unsigned first_y,
    const pod_raster_shade_span *spans, unsigned count, unsigned color,
    const uint32_t palette[65536]);
/* Indexed 256x256 texture, integer lighting, affine and table-weighted
 * perspective span sampling. Perspective fields hold a wrapping packed phase,
 * a bounded table row, and signed 16-bit endpoint/delta values in 32-bit words.
 * The caller decodes policy; the backend copies table/texture bytes per call.
 * Affine coordinates use wrapping 16.16 sampling; du/dv are 32-bit increments.
 * shade_step is the signed 16-bit scalar step, pair_step the original low word
 * used for four-pixel blocks. No guest address is retained by the backend. */
typedef struct {
    uint32_t begin,end,u,v,du,dv,shade,shade_step,pair_step;
    uint32_t perspective,phase_start,phase_step,weight_row;
    uint32_t left_u,left_v,delta_u,delta_v,keyed;
} pod_raster_texture_span;
int pod_raster_textured(pod_raster_backend *,uint16_t *pixels,
    unsigned pitch_pixels,unsigned height,unsigned first_y,
    const pod_raster_texture_span *spans,unsigned count,
    const uint8_t texture[65536],const uint32_t palette[65536],
    const uint8_t perspective_weights[131072]);
