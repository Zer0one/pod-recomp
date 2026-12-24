#pragma once
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "render_original_pipeline.h"
#ifdef RECOMP_TRACE
#define POD_ORIGINAL_TRACE(va) recomp_trace_enter(va)
#else
#define POD_ORIGINAL_TRACE(va) ((void)0)
#endif
#ifndef POD_RENDERER_ENTER_OBSERVE
#define POD_RENDERER_ENTER_OBSERVE(va) ((void)0)
#endif
/* Entry routing also covers indirect calls to the three original object
 * roots. Direct calls are consumed by the outer call gate. Never patch lifts
 * or substitute material/polygon paths inside either original renderer. */
#undef RECOMP_ENTER
#define RECOMP_ENTER(va) do { \
    g_cur_func=(va);RECOMP_FLAGS_IN();POD_ORIGINAL_TRACE(va);POD_RENDERER_ENTER_OBSERVE(va); \
    unsigned _original_entry=(va)==0x42663cu?1u:(va)==0x426720u?2u:(va)==0x427248u?3u:0u; \
    if(_original_entry) { \
        RECOMP_REGS_OUT(); \
        if(pod_render_pipeline_object(0,_original_entry-1,g_eax,g_edx,g_ebx)){g_esp+=4;return;} \
        RECOMP_REGS_IN(); \
    } \
    if((va)==0x45d6d0u) { \
        RECOMP_REGS_OUT(); \
        if(pod_render_pipeline_skid_marks(g_eax)){g_esp+=4;return;} \
        RECOMP_REGS_IN(); \
    } \
    if((va)==0x45d56cu){RECOMP_REGS_OUT();pod_render_pipeline_skid_mark();} \
    if((va)==0x45cdecu)pod_render_pipeline_smoke(g_eax); \
    if((va)==0x4568ecu) { \
        RECOMP_REGS_OUT();pod_render_pipeline_world_drawn();RECOMP_REGS_IN(); \
    } \
    if((va)==0x414be8u) { \
        RECOMP_REGS_OUT(); \
        if(pod_render_pipeline_animation(g_eax,g_edx,g_ebx,g_ecx,MEM32(g_esp+4))){g_esp+=8;return;} \
        RECOMP_REGS_IN(); \
    } \
    if((va)==0x49847cu) { \
        RECOMP_REGS_OUT();pod_render_pipeline_effects_drawn();RECOMP_REGS_IN(); \
    } \
    if((va)==0x4a7710u)pod_render_pipeline_new_cars(); \
    if((va)==0x496da8u)pod_render_pipeline_new_race(); \
    if(((va)==0x483ba8u || (va)==0x4842d8u) && pod_render_pipeline_background()) { \
        RECOMP_REGS_OUT();g_esp+=4;return; \
    } \
    /* The camera is at the bottom of the frame of 499C0C, which keeps the far
     * limit of the main view at +3Ch. */ \
    if((va)==0x427448u)pod_render_pipeline_mirror_sector(g_eax,g_edx,MEM32(g_edx+0x3c)); \
    if((va)==0x4267e4u || (va)==0x49847cu) { \
        RECOMP_REGS_OUT();pod_render_pipeline_mirror_world_drawn();RECOMP_REGS_IN(); \
    } \
    if((va)==0x457660u || (va)==0x458280u) { \
        RECOMP_REGS_OUT(); \
        if(pod_render_pipeline_mirror_mesh(va,g_eax,g_ebx)){g_esp+=4;return;} \
        RECOMP_REGS_IN(); \
    } \
    if((va)==0x4907f4u)pod_render_pipeline_software_submission(); \
} while(0)
