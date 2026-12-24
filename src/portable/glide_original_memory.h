#pragma once
#include <stdint.h>
/* Included only by the extracted original renderer, after recomp_types.h.
 * Addresses in its image refer to isolated renderer data; stack and allocated
 * input packets remain in the shared guest address space. */
uintptr_t pod_glide_original_address(uint32_t va);
void pod_glide_original_import(const char *name,unsigned count,unsigned pointer_mask);
_Noreturn void pod_glide_original_failure(uint32_t va);
void pod_glide_original_indirect(uint32_t va);
void pod_glide_original_pow(void);
void pod_glide_original_allocate(void);
void pod_glide_original_read(void);
void pod_glide_original_skip(void);
void pod_glide_original_model_record(uint32_t object,uint32_t name);
#undef ADDR
#define ADDR(va) pod_glide_original_address((uint32_t)(va))
/* Original POD packs 32-bit fields at two-byte offsets in face records.
 * Tell the C compiler the x86 access alignment instead of promising native
 * uint32_t alignment. The supported portable build uses Clang/GCC already. */
typedef uint16_t pod_glide_guest_u16 __attribute__((aligned(1),may_alias));
typedef uint32_t pod_glide_guest_u32 __attribute__((aligned(1),may_alias));
typedef uint64_t pod_glide_guest_u64 __attribute__((aligned(1),may_alias));
#undef MEM16
#undef MEM32
#undef MEM64
#define MEM16(va) (*(volatile pod_glide_guest_u16 *)ADDR(va))
#define MEM32(va) (*(volatile pod_glide_guest_u32 *)ADDR(va))
#define MEM64(va) (*(volatile pod_glide_guest_u64 *)ADDR(va))
/* Keep renderer-local function pointer values out of the MMX game's global
 * dispatch table: the same original VAs can name unrelated game functions. */
#undef RECOMP_ICALL
#define RECOMP_ICALL(target) do { \
    uint32_t _renderer_target=(uint32_t)(target),_renderer_caller=g_cur_func; \
    PUSH32(esp,RECOMP_RETADDR); RECOMP_FLAGS_OUT(); RECOMP_REGS_OUT(); \
    pod_glide_original_indirect(_renderer_target); \
    RECOMP_REGS_IN(); g_cur_func=_renderer_caller; \
} while(0)
#undef RECOMP_ITAIL
#define RECOMP_ITAIL(target) do { \
    uint32_t _renderer_target=(uint32_t)(target); \
    RECOMP_FLAGS_OUT(); RECOMP_REGS_OUT(); \
    pod_glide_original_indirect(_renderer_target); RECOMP_REGS_IN(); \
} while(0)
/* The toolkit's inline REP helper was compiled before ADDR was specialized.
 * Route that operation through the same private address policy as scalar
 * loads/stores, retaining x86 overlap and direction semantics. */
void pod_glide_original_rep_movs(uint32_t destination,uint32_t source,
    uint32_t count,uint32_t element,int direction);
#define recomp_rep_movs pod_glide_original_rep_movs

float pod_glide_original_load_f32(uint32_t va);
double pod_glide_original_load_f64(uint32_t va);
void pod_glide_original_store_f32(uint32_t va,float value);
void pod_glide_original_store_f64(uint32_t va,double value);
