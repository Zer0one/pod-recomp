#pragma once
/* Production call gates do not require the diagnostic observer or scene probe.
 * An audit build already installs the corresponding combined call gate. */
#ifndef POD_ORIGINAL_SCENE_AUDIT_CALLS
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "render_original_pipeline.h"
#include "render_style_menu.h"
extern void sub_0042663C(void),sub_00426720(void),sub_00427248(void);
extern void sub_00465E08(void),sub_00490720(void),sub_00498328(void),sub_0049847C(void),sub_00428AD8(void);
#undef RECOMP_CALL
#define RECOMP_CALL(func) do { \
    uint32_t _caller=g_cur_func; \
    PUSH32(esp,RECOMP_RETADDR); RECOMP_FLAGS_OUT(); RECOMP_REGS_OUT(); \
    unsigned _entry=(func)==sub_0042663C?1u:(func)==sub_00426720?2u:(func)==sub_00427248?3u:0u; \
    uint32_t _name=(func)==sub_00465E08?g_edx:0u,_stream=_name?g_eax:0u; \
    uint32_t _fence=(func)==sub_00490720?0x490720u:(func)==sub_00498328?0x498328u: \
        (func)==sub_0049847C?0x49847cu:0u; \
    if(_fence)pod_render_pipeline_fence(_fence,0); \
    if(_entry && pod_render_pipeline_object(_caller,_entry-1,g_eax,g_edx,g_ebx))g_esp+=4; else func(); \
    if(_fence)pod_render_pipeline_fence(_fence,1); \
    if(_name)pod_render_pipeline_model(g_eax,_name,_stream); \
    if((func)==sub_00428AD8)pod_render_style_menu_loaded(); \
    RECOMP_REGS_IN();g_cur_func=_caller; \
} while(0)
#endif
