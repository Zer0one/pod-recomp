#pragma once
/* Optional observation before software polygon dispatch. Generated files and
 * original drawing are unchanged; register/flags/trace entry semantics remain. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
void pod_render_probe_polygon(uint32_t dispatch, uint32_t record);
#ifdef RECOMP_TRACE
#define POD_RENDER_PROBE_TRACE(va) recomp_trace_enter(va)
#else
#define POD_RENDER_PROBE_TRACE(va) ((void)0)
#endif
#undef RECOMP_ENTER
#define RECOMP_ENTER(va) do { \
    g_cur_func = (va); RECOMP_FLAGS_IN(); POD_RENDER_PROBE_TRACE(va); \
    if ((va) == 0x00498388u) \
        pod_render_probe_polygon((va), g_eax); \
} while (0)
