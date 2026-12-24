#pragma once
#include "render_original_pipeline.h"
#include "render_style_menu.h"
#define POD_PIPELINE_OBJECT(entry) ((entry) && (entry)<=3 && \
    pod_render_pipeline_object(g_cur_func,(entry)-1,g_eax,g_edx,g_ebx))
#define POD_PIPELINE_MODEL(object,name,stream) pod_render_pipeline_model(object,name,stream)
#define POD_PIPELINE_FENCE(fn,after) pod_render_pipeline_fence(fn,after)
#define POD_PIPELINE_MENU_LOADED() pod_render_style_menu_loaded()
