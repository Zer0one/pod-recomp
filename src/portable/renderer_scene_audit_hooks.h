#pragma once
#define POD_ORIGINAL_SCENE_AUDIT_CALLS 1
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "renderer_audit.h"
#ifdef POD_UNIFIED_RENDERER
#include "render_original_pipeline_hooks.h"
#else
#define POD_PIPELINE_OBJECT(entry) 0
#define POD_PIPELINE_MODEL(object,name,stream) ((void)0)
#define POD_PIPELINE_FENCE(fn,after) ((void)0)
#define POD_PIPELINE_MENU_LOADED() ((void)0)
#endif
#ifdef POD_SCENE_VERIFY
#include "scene_verify.h"
#endif
extern void sub_004907F4(void);
extern void sub_0042663C(void),sub_00426720(void),sub_00427248(void),sub_00427448(void);
extern void sub_00465E08(void);
extern void sub_00490720(void),sub_00498328(void),sub_0049847C(void);
extern void sub_00428AD8(void);
#ifdef POD_SCENE_VERIFY
#define POD_VERIFY_DRAW(entry) do {if(entry)pod_scene_verify_draw((entry)-1,g_eax,g_edx,g_ebx);}while(0)
#define POD_VERIFY_MODEL(object,name,stream) pod_scene_verify_model(object,name,stream)
#define POD_VERIFY_FENCE(fn,after) pod_scene_verify_fence(fn,after)
#else
#define POD_VERIFY_DRAW(entry) ((void)0)
#define POD_VERIFY_MODEL(object,name,stream) ((void)0)
#define POD_VERIFY_FENCE(fn,after) ((void)0)
#endif
#undef RECOMP_CALL
#define RECOMP_CALL(func) do { \
    uint32_t _caller=g_cur_func; \
    PUSH32(esp,RECOMP_RETADDR); \
    RECOMP_FLAGS_OUT(); RECOMP_REGS_OUT(); \
    unsigned _object_entry=(func)==sub_0042663C?1u:(func)==sub_00426720?2u: \
        (func)==sub_00427248?3u:(func)==sub_00427448?4u:0u; \
    unsigned _object_previous=_object_entry?pod_renderer_audit_object_begin(_object_entry,g_eax,_caller):0u; \
    uint32_t _model_name=(func)==sub_00465E08?g_edx:0u; \
    uint32_t _model_stream=_model_name?g_eax:0u; \
    uint32_t _fence=(func)==sub_00490720?0x490720u:(func)==sub_00498328?0x498328u: \
        (func)==sub_0049847C?0x49847cu:0u; \
    if(_fence)pod_renderer_audit_fence(_fence,0,_caller); \
    if(_fence)POD_VERIFY_FENCE(_fence,0); \
    if(_fence)POD_PIPELINE_FENCE(_fence,0); \
    POD_VERIFY_DRAW(_object_entry); \
    if((func)==sub_004907F4) \
        pod_renderer_audit_scene(_caller,g_eax,g_ebp,g_edx,g_ecx,MEM32(g_esp+4)); \
    if(POD_PIPELINE_OBJECT(_object_entry))g_esp+=4; else func(); \
    if(_fence)pod_renderer_audit_fence(_fence,1,_caller); \
    if(_fence)POD_VERIFY_FENCE(_fence,1); \
    if(_fence)POD_PIPELINE_FENCE(_fence,1); \
    if(_model_name)pod_renderer_audit_model_created(g_eax,_model_name); \
    if(_model_name)POD_VERIFY_MODEL(g_eax,_model_name,_model_stream); \
    if(_model_name)POD_PIPELINE_MODEL(g_eax,_model_name,_model_stream); \
    if((func)==sub_00428AD8)POD_PIPELINE_MENU_LOADED(); \
    if(_object_entry)pod_renderer_audit_object_end(_object_previous); \
    RECOMP_REGS_IN(); g_cur_func=_caller; \
} while(0)
