#pragma once
#include "win32hle.h"
/* The WINMM mixer behind POD's MUSIC and SOUND FX volumes in Options. */
typedef enum { POD_MIXER_CD, POD_MIXER_WAVE, POD_MIXER_LINES } pod_mixer_line;
extern const win32hle_shim pod_mixer_shims[];
/* Line volume, 0..65535. Applied where each stream is handed to its output. */
unsigned pod_mixer_gain(pod_mixer_line line);
void pod_mixer_scale(pod_mixer_line line,void *pcm16,size_t bytes);
