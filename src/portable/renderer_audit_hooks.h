#pragma once
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "renderer_audit.h"
#ifdef RECOMP_TRACE
#define POD_RENDERER_AUDIT_TRACE(va) recomp_trace_enter(va)
#else
#define POD_RENDERER_AUDIT_TRACE(va) ((void)0)
#endif
#define POD_RENDERER_ENTER_OBSERVE(va) do { \
    if((va)==0x004907F4u || (va)==0x00486544u) \
        pod_renderer_audit_entry((va),g_eax,g_ebx,g_ecx,g_edx,g_esp); \
    if((va)==0x00460C84u || (va)==0x004A0410u || \
       (va)==0x00465E08u || (va)==0x00464CE4u) \
        pod_renderer_audit_resource((va),g_eax,g_edx,g_ebx,g_ecx); \
} while(0)
#undef RECOMP_ENTER
#define RECOMP_ENTER(va) do { \
    g_cur_func=(va); RECOMP_FLAGS_IN(); POD_RENDERER_AUDIT_TRACE(va); \
    POD_RENDERER_ENTER_OBSERVE(va); \
} while(0)
