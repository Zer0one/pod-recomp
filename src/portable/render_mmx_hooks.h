#pragma once
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "render_mmx.h"
extern void sub_004980E0(void);
/* Preserve the toolkit's guest ABI around the dispatcher. No generated source
 * edits or substitution of the entire game image are needed. */
#undef RECOMP_CALL
#define RECOMP_CALL(func) do { \
    uint32_t _caller = g_cur_func; \
    PUSH32(esp, RECOMP_RETADDR); \
    RECOMP_FLAGS_OUT(); RECOMP_REGS_OUT(); \
    if ((func) == sub_004980E0) pod_render_mmx_call(func); else func(); \
    RECOMP_REGS_IN(); g_cur_func = _caller; \
} while (0)
