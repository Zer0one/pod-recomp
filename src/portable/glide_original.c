/* POD-specific original renderer ABI and private state. No game engine runs
 * in this image: only the extracted drawing/clipping/lookup routines execute.
 * Original constants are read from the user's pinned executable at runtime. */
#include "glide_original.h"
#include "win32hle.h"
#include "pe_format.h"
#include "glide_renderer_identity.h"
#include "resource_stream.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <setjmp.h>
#include <math.h>

typedef struct pod_glide_allocation {
    struct pod_glide_allocation *next;void *memory;
} pod_glide_allocation;
typedef struct pod_glide_model {
    struct pod_glide_model *next;uint32_t object;unsigned ordinal,serial;char name[256];
} pod_glide_model;
typedef struct pod_glide_runtime_model {
    struct pod_glide_runtime_model *next;
    uint32_t source,object,vertices,normals,quads,lighting;
    unsigned vertex_capacity,quad_capacity;
} pod_glide_runtime_model;
struct pod_glide_original {
    uint8_t *data; uint32_t packet; int screen_clip;
    jmp_buf failure; uint32_t failed_at;
    uint32_t result;
#ifdef POD_GLIDE_OBJECT_BLOCK
    pod_glide_allocation *allocations;
    pod_glide_model *models;
    unsigned model_serial;
    pod_glide_runtime_model *runtime_models;
    uint32_t light_nodes,light_transforms;
    unsigned light_capacity;
    uint32_t light_context;unsigned light_context_capacity;
    int lights_ready;
    pod_glide_original_reader read;void *reader_opaque;uint32_t reader;
    int resources_ready,resources_failed;
    uint32_t sectors,sector_count; /* 58h-byte track records, as at 5BFF78 */
    uint32_t reflected_car,reflected_bit;
    int sky; /* 0 before a circuit is loaded */
    /* What precedes the circuit: the cars, kept from one race to the next. */
    struct {int set;pod_glide_allocation *allocations;pod_glide_model *models;uint32_t counts[3],placements;} before_world;
#endif
};
static pod_glide_original *active;
static void put(pod_glide_original *r,uint32_t va,uint32_t value);
recomp_func_t pod_glide_original_lookup(uint32_t va);
void pod3dfx_sub_00486544(void);
void pod3dfx_sub_00499560(void);
void pod3dfx_sub_00499718(void);
#ifdef POD_GLIDE_OBJECT_BLOCK
void pod3dfx_sub_004267F0(void);
void pod3dfx_sub_004268F8(void);
void pod3dfx_sub_004274D4(void);
void pod3dfx_sub_004DC780(void);
void pod3dfx_sub_00457048(void);
void pod3dfx_sub_00456F2C(void);
void pod3dfx_sub_00460C84(void);
void pod3dfx_sub_004A0E48(void);
void pod3dfx_sub_0049FDF4(void);
void pod3dfx_sub_004A0410(void);
void pod3dfx_sub_00464E4C(void);
void pod3dfx_sub_00464BD0(void);
void pod3dfx_sub_0045E93C(void);
void pod3dfx_sub_00463F60(void);
void pod3dfx_sub_004A0EA8(void);
void pod3dfx_sub_004A0C94(void);
void pod3dfx_sub_004A0370(void);
void pod3dfx_sub_0048E32C(void);
void pod3dfx_sub_004CCD78(void);
void pod3dfx_sub_004A1354(void);
void pod3dfx_sub_004A14A8(void);
void pod3dfx_sub_004A25AC(void);
void pod3dfx_sub_00497E60(void);
void pod3dfx_sub_0048D014(void);
void pod3dfx_sub_0049845C(void);
enum { POD_GLIDE_SKY_LOADED=1,POD_GLIDE_SKY_READY };
#endif
_Static_assert(sizeof(pod_glide_original_vertex)==44,"original Glide packet ABI");
static uint32_t relocated(pod_glide_original *r,uint32_t va) {
    return va>=POD_GLIDE_IMAGE_BASE && va-POD_GLIDE_IMAGE_BASE<POD_GLIDE_IMAGE_SPAN
        ? hle_va(r->data)+(va-POD_GLIDE_IMAGE_BASE) : va;
}
uintptr_t pod_glide_original_address(uint32_t va) {
    if(!active)hle_fatal("original Glide access outside a renderer call");
    return (uintptr_t)hle_ptr(relocated(active,va));
}
_Noreturn void pod_glide_original_failure(uint32_t va) {
    if(!active)hle_fatal("original Glide failure outside a renderer call");
    active->failed_at=va;
    longjmp(active->failure,1);
}
void pod_glide_original_indirect(uint32_t va) {
    recomp_func_t routine=pod_glide_original_lookup(va);
    if(!routine)pod_glide_original_failure(va);
    routine();
}
void pod_glide_original_pow(void) {
    double base=fp_pop_impl(g_st,&g_fp_top),exponent=fp_pop_impl(g_st,&g_fp_top);
    double result=pow(base,exponent);
    if(!isfinite(result))pod_glide_original_failure(0x4d0dda);
    fp_push_impl(g_st,&g_fp_top,result);g_esp+=4;
}
#ifdef POD_GLIDE_OBJECT_BLOCK
static int same_name(const char *a,const char *b) {
    if(!a || !b)return 0;
    for(unsigned i=0;i<256;i++) {
        unsigned x=(unsigned char)a[i],y=(unsigned char)b[i];
        if(x>='A' && x<='Z')x+='a'-'A';
        if(y>='A' && y<='Z')y+='a'-'A';
        if(x!=y)return 0;
        if(!x)return 1;
    }
    return 0;
}
unsigned pod_glide_original_model_count(const pod_glide_original *r,const char *name) {
    unsigned count=0;
    if(r)for(const pod_glide_model *m=r->models;m;m=m->next)count+=same_name(m->name,name);
    return count;
}
uint32_t pod_glide_original_model_find(const pod_glide_original *r,const char *name,unsigned ordinal) {
    if(r)for(const pod_glide_model *m=r->models;m;m=m->next)
        if(m->ordinal==ordinal && same_name(m->name,name))return m->object;
    return 0;
}
unsigned pod_glide_original_model_mark(const pod_glide_original *r){return r?r->model_serial:0;}
unsigned pod_glide_original_models_between(const pod_glide_original *r,const char *name,unsigned begin,unsigned end) {
    unsigned count=0;
    if(r)for(const pod_glide_model *m=r->models;m;m=m->next)
        count+=m->serial>begin && m->serial<=end && same_name(m->name,name);
    return count;
}
uint32_t pod_glide_original_model_between(const pod_glide_original *r,const char *name,
    unsigned ordinal,unsigned begin,unsigned end) {
    unsigned count=pod_glide_original_models_between(r,name,begin,end);
    if(ordinal>=count)return 0;
    for(const pod_glide_model *m=r->models;m;m=m->next)
        if(m->serial>begin && m->serial<=end && same_name(m->name,name) && --count==ordinal)return m->object;
    return 0;
}
void pod_glide_original_model_record(uint32_t object,uint32_t name) {
    if(!active || !object || !name)pod_glide_original_failure(0x460c84);
    pod_glide_model *model=calloc(1,sizeof *model);
    if(!model)pod_glide_original_failure(0x460c84);
    unsigned i=0;
    for(;i<sizeof model->name;i++) {
        model->name[i]=(char)*(const unsigned char *)pod_glide_original_address(name+i);
        if(!model->name[i])break;
    }
    if(i==sizeof model->name){free(model);pod_glide_original_failure(0x460c84);}
    model->object=object;model->ordinal=pod_glide_original_model_count(active,model->name);
    model->serial=++active->model_serial;
    model->next=active->models;active->models=model;
}
static void release_models(pod_glide_original *r,pod_glide_model *stop) {
    while(r->models!=stop) {
        pod_glide_model *model=r->models;r->models=model->next;free(model);
    }
}
static void *scene_allocate(pod_glide_original *r,uint32_t bytes) {
    if(!bytes || bytes>64u*1024u*1024u)return NULL;
    pod_glide_allocation *allocation=calloc(1,sizeof *allocation);
    if(!allocation)return NULL;
    allocation->memory=hle_alloc(bytes);
    if(!allocation->memory){free(allocation);return NULL;}
    memset(allocation->memory,0,bytes);
    allocation->next=r->allocations;r->allocations=allocation;
    return allocation->memory;
}
void pod_glide_original_allocate(void) {
    /* Watcom allocation ABI: EAX=size, EAX=result, caller's other GPRs kept.
     * Ownership belongs to the renderer scene, not the game's arena. */
    if(!active)pod_glide_original_failure(0x468b78);
    void *memory=scene_allocate(active,g_eax);
    if(!memory)pod_glide_original_failure(0x468b78);
    g_eax=hle_va(memory);g_esp+=4;
}
void pod_glide_original_read(void) {
    /* Original EAX=destination, EDX=count, EBX=stream. The host's stream
     * adapter handles I/O/decryption; the original geometry parser is intact. */
    if(!active || !active->read || g_ebx!=active->reader ||
       active->read(active->reader_opaque,
           (void *)pod_glide_original_address(g_eax),g_edx))
        pod_glide_original_failure(0x45f7c8);
    g_eax=0;g_esp+=4;
}
void pod_glide_original_skip(void) {
    /* Watcom skip ABI: EAX=byte count, EDX=stream. No file ownership here. */
    if(!active || !active->read || g_edx!=active->reader)
        pod_glide_original_failure(0x45f77c);
    uint32_t remaining=g_eax;unsigned char scratch[4096];
    while(remaining) {
        size_t bytes=remaining<sizeof scratch?remaining:sizeof scratch;
        if(active->read(active->reader_opaque,scratch,bytes))
            pod_glide_original_failure(0x45f77c);
        remaining-=(uint32_t)bytes;
    }
    g_eax=0;g_esp+=4;
}
static void release_allocations(pod_glide_original *r,pod_glide_allocation *stop) {
    while(r->allocations!=stop) {
        pod_glide_allocation *allocation=r->allocations;
        r->allocations=allocation->next;hle_free(allocation->memory);free(allocation);
    }
}
/* Renderer state that refers to resources about to be released. */
static void forget_scene(pod_glide_original *r) {
    r->light_nodes=r->light_transforms=r->light_capacity=0;r->lights_ready=0;
    r->light_context=r->light_context_capacity=0;
    put(r,0x53d9ac,0);put(r,0x53d9b0,0);
    while(r->runtime_models) {
        pod_glide_runtime_model *model=r->runtime_models;
        r->runtime_models=model->next;free(model);
    }
    /* A new scene may reuse numeric IDs with different resources. Force the
     * original material/texture selectors to rebind their service state. */
    put(r,0x4ef460,UINT32_MAX);put(r,0x5ede3c,UINT32_MAX);
    put(r,0x6885e0,0);r->sky=0;
    r->sectors=r->sector_count=0;put(r,0x5bff74,0);put(r,0x5bff78,0);
}
void pod_glide_original_resources_clear(pod_glide_original *r) {
    if(!r || active)return;
    release_allocations(r,NULL);
    release_models(r,NULL);
    forget_scene(r);r->before_world.set=0;
    put(r,0x6a30d8,0);
    memset(r->data+0x6ae5c0-POD_GLIDE_IMAGE_BASE,0,8);
    r->resources_ready=0;r->resources_failed=0;
}
/* 49B81C keeps the three counts of the texture table (pages and palettes at
 * +4, names at 6AE5C4) once the cars are loaded; 49B7F8 restores them. The
 * list of shared model placements (6A30D8) grows at its head: cut it too. */
void pod_glide_original_world_clear(pod_glide_original *r) {
    if(!r || active || !r->before_world.set)return;
    forget_scene(r);
    release_allocations(r,r->before_world.allocations);
    release_models(r,r->before_world.models);
    uint32_t table;memcpy(&table,r->data+0x6ae5c0-POD_GLIDE_IMAGE_BASE,4);
    memcpy(hle_ptr(table+4),r->before_world.counts,8);
    put(r,0x6ae5c4,r->before_world.counts[2]);
    put(r,0x6a30d8,r->before_world.placements);
    if(r->before_world.placements)MEM32(r->before_world.placements+0x38)=0;
    r->before_world.set=0;
}
static void world_mark(pod_glide_original *r) {
    if(r->before_world.set)return;
    uint32_t table;memcpy(&table,r->data+0x6ae5c0-POD_GLIDE_IMAGE_BASE,4);
    memcpy(r->before_world.counts,hle_ptr(table+4),8);
    memcpy(r->before_world.counts+2,r->data+0x6ae5c4-POD_GLIDE_IMAGE_BASE,4);
    memcpy(&r->before_world.placements,r->data+0x6a30d8-POD_GLIDE_IMAGE_BASE,4);
    r->before_world.allocations=r->allocations;r->before_world.models=r->models;
    r->before_world.set=1;
}
#endif
float pod_glide_original_load_f32(uint32_t va) {
    float value;memcpy(&value,(const void *)pod_glide_original_address(va),sizeof value);return value;
}
double pod_glide_original_load_f64(uint32_t va) {
    double value;memcpy(&value,(const void *)pod_glide_original_address(va),sizeof value);return value;
}
void pod_glide_original_store_f32(uint32_t va,float value) {
    memcpy((void *)pod_glide_original_address(va),&value,sizeof value);
}
void pod_glide_original_store_f64(uint32_t va,double value) {
    memcpy((void *)pod_glide_original_address(va),&value,sizeof value);
}
void pod_glide_original_rep_movs(uint32_t destination,uint32_t source,
    uint32_t count,uint32_t element,int direction) {
    if((element!=1 && element!=2 && element!=4 && element!=8) ||
       (direction!=1 && direction!=-1))hle_fatal("invalid original Glide REP copy");
    for(uint32_t i=0;i<count;i++) {
        uint8_t value[8];
        memcpy(value,(const void *)pod_glide_original_address(source),element);
        memcpy((void *)pod_glide_original_address(destination),value,element);
        source+=(uint32_t)(direction*(int)element);
        destination+=(uint32_t)(direction*(int)element);
    }
}
void pod_glide_original_import(const char *name,unsigned count,unsigned pointer_mask) {
    if(!active || count>8)hle_fatal("invalid original Glide import bridge");
    uint32_t args[8],target=hle_resolve(name);
    if(!target)hle_fatal("original Glide service missing %s",name);
    for(unsigned i=0;i<count;i++) {
        args[i]=MEM32(g_esp+4+i*4);
        if(pointer_mask&(1u<<i))args[i]=relocated(active,args[i]);
    }
    void *texture_info=NULL;
    if(!strcmp(name,"_grTexDownloadMipMap@16")) {
        /* GrTexInfo contains a second guest pointer. The original uploader
         * stages pixels in its fixed 6AFA00 buffer; remapping just GrTexInfo
         * leaves the service reading unrelated MMX image bytes at that VA.
         * Keep the original descriptor intact for subsequent renderer use. */
        texture_info=hle_alloc(20);
        if(!texture_info)pod_glide_original_failure(0x4e3652);
        memcpy(texture_info,hle_ptr(args[3]),20);
        uint32_t data;memcpy(&data,(unsigned char *)texture_info+16,4);
        data=relocated(active,data);memcpy((unsigned char *)texture_info+16,&data,4);
        args[3]=hle_va(texture_info);
    }
    g_eax=hle_call_guest(target,(int)count,args);
    if(texture_info)hle_free(texture_info);
    g_esp+=4+4*count;
}
/* Preserve the game CPU state, including x87 and flags, around renderer-only
 * calls. The original routine may freely mutate its private data and packet. */
static int invoke(pod_glide_original *r,void (*routine)(void),uint32_t ax,
                  uint32_t bx,uint32_t cx,uint32_t dx,uint32_t si,uint32_t di) {
    if(!r || active)return -1;
    uint32_t regs[]={g_eax,g_ebx,g_ecx,g_edx,g_esi,g_edi,g_ebp,g_esp,
                    g_flag_k,g_flag_a,g_flag_b,g_flag_cf,g_cur_func};
    double fp[8];memcpy(fp,g_st,sizeof fp);
    int64_t fp_integer[8];memcpy(fp_integer,g_st_i64,sizeof fp_integer);
    uint64_t mm[8];memcpy(mm,g_mm,sizeof mm);
    xmm_t xmm[8];memcpy(xmm,g_xmm,sizeof xmm);
    int top=g_fp_top;uint16_t cw=g_fpu_cw;
    active=r;r->failed_at=0;
    int balanced=0;
    if(!setjmp(r->failure)) {
        g_eax=ax;g_ebx=bx;g_ecx=cx;g_edx=dx;g_esi=si;g_edi=di;
        PUSH32(g_esp,RECOMP_RETADDR);
        routine();
        balanced=g_esp==regs[7];
        r->result=g_eax;
    }
    active=NULL;
    g_eax=regs[0];g_ebx=regs[1];g_ecx=regs[2];g_edx=regs[3];
    g_esi=regs[4];g_edi=regs[5];g_ebp=regs[6];g_esp=regs[7];
    g_flag_k=regs[8];g_flag_a=regs[9];g_flag_b=regs[10];g_flag_cf=regs[11];g_cur_func=regs[12];
    memcpy(g_st,fp,sizeof fp);g_fp_top=top;g_fpu_cw=cw;
    memcpy(g_st_i64,fp_integer,sizeof fp_integer);
    memcpy(g_mm,mm,sizeof mm);memcpy(g_xmm,xmm,sizeof xmm);
    return balanced?0:-1;
}
static void put(pod_glide_original *r,uint32_t va,uint32_t value) {
    memcpy(r->data+va-POD_GLIDE_IMAGE_BASE,&value,4);
}
pod_glide_original *pod_glide_original_open(const char *path,char *error,size_t cap) {
    FILE *file=fopen(path,"rb");uint8_t *bytes=NULL;pod_glide_original *r=NULL;
    const char *why="cannot read original Glide executable";
    if(!file)goto fail;
    if(fseek(file,0,SEEK_END) || ftell(file)!=POD_GLIDE_IMAGE_SIZE || fseek(file,0,SEEK_SET))goto fail;
    bytes=malloc(POD_GLIDE_IMAGE_SIZE);if(!bytes){why="allocation failed";goto fail;}
    if(fread(bytes,1,POD_GLIDE_IMAGE_SIZE,file)!=POD_GLIDE_IMAGE_SIZE)goto fail;
    uint64_t checksum=UINT64_C(14695981039346656037);
    for(size_t i=0;i<POD_GLIDE_IMAGE_SIZE;i++)checksum=(checksum^bytes[i])*UINT64_C(1099511628211);
    why="unsupported original Glide executable";
    if(checksum!=POD_GLIDE_IMAGE_FNV)goto fail;
    /* Identity is checked before reading packed headers or section bounds. */
    pe_dos_header dos;memcpy(&dos,bytes,sizeof dos);
    if(dos.e_magic!=0x5a4d || dos.e_lfanew<0 || (size_t)dos.e_lfanew+sizeof(pe_nt_headers32)>POD_GLIDE_IMAGE_SIZE)goto fail;
    pe_nt_headers32 nt;memcpy(&nt,bytes+dos.e_lfanew,sizeof nt);
    if(nt.Signature!=0x4550 || nt.OptionalHeader.Magic!=0x10b ||
       nt.OptionalHeader.ImageBase!=POD_GLIDE_IMAGE_BASE || nt.OptionalHeader.SizeOfImage!=POD_GLIDE_IMAGE_SPAN)goto fail;
    size_t sections=(size_t)dos.e_lfanew+24+nt.FileHeader.SizeOfOptionalHeader;
    if(sections+(size_t)nt.FileHeader.NumberOfSections*sizeof(pe_section_header)>POD_GLIDE_IMAGE_SIZE)goto fail;
    r=calloc(1,sizeof *r);if(!r){why="allocation failed";goto fail;}
    r->data=hle_alloc(POD_GLIDE_IMAGE_SPAN);
    r->packet=hle_va(hle_alloc(32*sizeof(pod_glide_original_vertex)));
    if(!r->data || !r->packet){why="guest allocation failed";goto fail;}
    for(unsigned i=0;i<nt.FileHeader.NumberOfSections;i++) {
        pe_section_header s;memcpy(&s,bytes+sections+i*sizeof s,sizeof s);
        /* No executable code, imports, relocation tables or menu resources.
         * DGROUP contains the original renderer's constants and initial data. */
        if(memcmp(s.Name,"DGROUP",6))continue;
        if((uint64_t)s.VirtualAddress+s.SizeOfRawData>POD_GLIDE_IMAGE_SPAN ||
           (uint64_t)s.PointerToRawData+s.SizeOfRawData>POD_GLIDE_IMAGE_SIZE)goto fail;
        memcpy(r->data+s.VirtualAddress,bytes+s.PointerToRawData,s.SizeOfRawData);
    }
    /* Original local jump tables reside in the code section, but are data.
     * Copy only explicitly reviewed tables, not a second executable image. */
    for(unsigned i=0;i<POD_GLIDE_DATA_RANGES;i++) {
        uint32_t va=pod_glide_data_ranges[i].address,off=pod_glide_data_ranges[i].offset;
        uint32_t n=pod_glide_data_ranges[i].size;
        if(va<POD_GLIDE_IMAGE_BASE || (uint64_t)va-POD_GLIDE_IMAGE_BASE+n>POD_GLIDE_IMAGE_SPAN ||
           (uint64_t)off+n>POD_GLIDE_IMAGE_SIZE)goto fail;
        memcpy(r->data+va-POD_GLIDE_IMAGE_BASE,bytes+off,n);
    }
    fclose(file);free(bytes);
    put(r,0x4ef458,0x692e28);put(r,0x4ef45c,0x693e50);
    put(r,0x4ef460,UINT32_MAX);put(r,0x5ede3c,UINT32_MAX);
    return r;
fail:
    if(error && cap)snprintf(error,cap,"%s",why);
    if(file)fclose(file);free(bytes);pod_glide_original_close(r);return NULL;
}
int pod_glide_original_busy(const pod_glide_original *r){return r && active==r;}
void pod_glide_original_close(pod_glide_original *r) {
    if(!r)return;
    if(active==r)hle_fatal("closing active original Glide renderer");
#ifdef POD_GLIDE_OBJECT_BLOCK
    pod_glide_original_resources_clear(r);
#endif
    if(r->packet)hle_free(hle_ptr(r->packet));
#ifdef POD_GLIDE_OBJECT_BLOCK
    if(r->reflected_car)hle_free(hle_ptr(r->reflected_car));
#endif
    if(r->data)hle_free(r->data);
    free(r);
}
int pod_glide_original_viewport(pod_glide_original *r,unsigned w,unsigned h,int x,int y) {
    if(!r || active || !w || !h || w>1024 || h>1024)return -1;
    put(r,0x697214,0);put(r,0x697218,w);
    put(r,0x69721c,0);put(r,0x697220,h);
    put(r,0x697224,(uint32_t)x);put(r,0x697228,(uint32_t)y);
    /* 499560 builds the main view's lookups, left to right. Its sibling
     * 499718 serves only the rear-view mirror pass (4A6B75) and runs X from
     * right to left: using it here would mirror the whole scene. The last
     * parameter is the viewport border in pixels. */
    put(r,0x69722c,0);
    return invoke(r,pod3dfx_sub_00499560,0,0,0,0,0,0);
}
void pod_glide_original_clip(pod_glide_original *r,int enabled) {
    if(!r || active)return;
    r->screen_clip=!!enabled;
    r->data[0x6885d1-POD_GLIDE_IMAGE_BASE]=(uint8_t)r->screen_clip;
}
int pod_glide_original_draw(pod_glide_original *r,const pod_glide_original_vertex *v,
    unsigned count,unsigned flags,uint32_t resource) {
    if(!r || active || !v || count<3 || count>16 || ((flags&0x40) && resource>=64))return -1;
#ifdef POD_GLIDE_OBJECT_BLOCK
    if(r->resources_failed)return -1;
#endif
    for(unsigned i=0;i<count;i++)if(v[i].depth<=0 || (!r->screen_clip &&
        (v[i].x<0 || v[i].x>1023 || v[i].y<0 || v[i].y>1023)))return -1;
    memcpy(hle_ptr(r->packet),v,count*sizeof *v);
    return invoke(r,pod3dfx_sub_00486544,r->packet,flags,resource,count,0,0);
}
uint32_t pod_glide_original_last_failure(const pod_glide_original *r) {
    return r?r->failed_at:0;
}
#ifdef POD_GLIDE_OBJECT_BLOCK
static int reader_begin(pod_glide_original *r,const pod_glide_original_stream *input) {
    if(!r || active || r->resources_failed || r->reader || !input || !input->read ||
       input->face_attributes>1)return -1;
    void *stream=hle_alloc(0x130);if(!stream)return -1;
    memset(stream,0,0x130);r->reader=hle_va(stream);
    MEM32(r->reader+0x10c)=input->key;
    r->read=input->read;r->reader_opaque=input->opaque;return 0;
}
static void reader_end(pod_glide_original *r) {
    if(r->reader)hle_free(hle_ptr(r->reader));
    r->read=NULL;r->reader_opaque=NULL;r->reader=0;
}
static int resource_call(pod_glide_original *r,void (*routine)(void),
    const pod_glide_original_stream *input,const char *resource_name,
    unsigned group,unsigned flags,uint32_t *object) {
    if(!r || active || r->resources_failed || !input || !input->read || flags>255 ||
       !resource_name || strlen(resource_name)>255)return -1;
    void *name=hle_alloc(strlen(resource_name)+1);
    if(!name)return -1;strcpy(name,resource_name);
    if(reader_begin(r,input)){hle_free(name);return -1;}
    pod_glide_allocation *previous=r->allocations;
    pod_glide_model *previous_models=r->models;
    int result=invoke(r,routine,r->reader,group,
        flags,hle_va(name),0,0);
    reader_end(r);
    hle_free(name);
    if(result || (object && !r->result)) {
        if(object){release_models(r,previous_models);release_allocations(r,previous);}
        return -1;
    }
    if(object)*object=r->result;return 0;
}
int pod_glide_original_resources_begin(pod_glide_original *r) {
    if(!r || active || r->resources_ready || r->resources_failed)return -1;
    /* Original single-board policy selected by POD's constructor at 4A6043.
     * This helper is the original no-op selector, not a fabricated converter. */
    put(r,0x6dae84,0x4a5f54);
    put(r,0x6daddc,1); /* Existing service exposes one logical Glide board. */
    /* Original 4276B3 leaves the ordinary scene drawing mode at 4 after
     * its special object pass. Zero is not the initialized scene mode: it
     * selects the generic packed-color path in 4882B4. */
    r->data[0x6dae88-POD_GLIDE_IMAGE_BASE]=4;
    /* Texture-page counters of a new scene, as in the image and at 49FDB4. */
    r->data[0x4ef464-POD_GLIDE_IMAGE_BASE]=1;r->data[0x4ef465-POD_GLIDE_IMAGE_BASE]=1;
    r->data[0x4ef466-POD_GLIDE_IMAGE_BASE]=5;r->data[0x6af5ec-POD_GLIDE_IMAGE_BASE]=0;
    /* 49C131: square root, cosine, reciprocal and square lookup tables. */
    if(invoke(r,pod3dfx_sub_004CCD78,0,0,0,0,0,0) ||
       invoke(r,pod3dfx_sub_004A0E48,0,0,0,0,0,0) ||
       invoke(r,pod3dfx_sub_0049FDF4,0,0,0,0,0,0)) {
        r->resources_failed=1;return -1;
    }
    r->resources_ready=1;return 0;
}
static void context_setup(void) {
    static const struct {const char *name;unsigned count;uint32_t args[3];} calls[]={
        {"_grDepthBufferMode@4",1,{2}}, {"_grDepthBufferFunction@4",1,{3}},
        {"_grDepthMask@4",1,{1}}, {"_guTexCombineFunction@8",2,{0,1}},
        {"_grTexFilterMode@12",3,{0,1,1}}, {"_grTexClampMode@12",3,{0,1,1}},
        {"_grTexMipMapMode@12",3,{0,0,0}}, {"_guAlphaSource@4",1,{1}}
    };
    for(unsigned i=0;i<sizeof calls/sizeof calls[0];i++) {
        uint32_t target=hle_resolve(calls[i].name);
        if(!target)pod_glide_original_failure(0x4a6287);
        hle_call_guest(target,(int)calls[i].count,calls[i].args);
    }
    g_esp+=4;
}
int pod_glide_original_context_begin(pod_glide_original *r) {
    return invoke(r,context_setup,0,0,0,0,0,0);
}
int pod_glide_original_frame_begin(pod_glide_original *r) {
    if(!r || active || r->resources_failed)return -1;
    put(r,0x5ede3c,UINT32_MAX);return 0;
}
/* Every value comes from the original scene routine 49CAB4, or 427544 for the
 * moving objects of a sector. The depth function is LEQUAL (49CC57), except for
 * the "wrong way" sign, which nothing hides (414D0E). */
static const struct { uint8_t mode,depth_write,constant_color;uint32_t color,blend[2],always; }
pass_states[POD_PASS_COUNT]={
    [POD_PASS_SCENE]={4,1,0,0,{4,0}},
    [POD_PASS_REFLECTION]={7,1,0,0,{4,0}},
    [POD_PASS_GLOSSY]={8,1,0,0,{1,5}},
    [POD_PASS_MOVING]={0xa,1,0,0,{4,0}},
    [POD_PASS_CAR]={0,1,0,0,{4,0}},
    [POD_PASS_GHOST]={6,1,0,0,{1,5}},
    [POD_PASS_SHADOW]={2,0,1,0,{0,1}},
    [POD_PASS_SMOKE]={5,1,1,0xffffff,{1,4}},
    [POD_PASS_WRONG_WAY]={0xb,0,0,0,{1,5},1},
};
static void pass_setup(void) {
    unsigned pass=g_eax;
    uint32_t depth=pass_states[pass].always?7:3;
    uint32_t mask=pass_states[pass].depth_write,combine=1,color=pass_states[pass].color;
    uint32_t blend[4]={pass_states[pass].blend[0],pass_states[pass].blend[1],0,0};
    hle_call_guest(hle_resolve("_grDepthMask@4"),1,&mask);
    hle_call_guest(hle_resolve("_grDepthBufferFunction@4"),1,&depth);
    hle_call_guest(hle_resolve("_grAlphaBlendFunction@16"),4,blend);
    if(pass_states[pass].constant_color) {
        hle_call_guest(hle_resolve("_guColorCombineFunction@4"),1,&combine);
        hle_call_guest(hle_resolve("_grConstantColorValue@4"),1,&color);
    }
    g_esp+=4;
}
int pod_glide_original_pass(pod_glide_original *r,pod_render_pass pass) {
    if(!r || active || r->resources_failed || (unsigned)pass>=POD_PASS_COUNT)return -1;
    r->data[0x6dae88-POD_GLIDE_IMAGE_BASE]=pass_states[pass].mode;
    put(r,0x5ede3c,UINT32_MAX);
    return invoke(r,pass_setup,pass,0,0,0,0,0);
}
/* 49CCC1..49CCF9 and, with EAX set, 49CD45..49CD52. */
static void sky_setup(void) {
    static const uint32_t mipmap[]={0,0,0},texture[]={0,1},color[]={4,3,0,1,0};
    uint32_t after=g_eax,mask=!!after,clamp[]={0,!!after,!!after};
    if(!after) {
        hle_call_guest(hle_resolve("_grTexMipMapMode@12"),3,mipmap);
        hle_call_guest(hle_resolve("_guTexCombineFunction@8"),2,texture);
        hle_call_guest(hle_resolve("_grColorCombine@20"),5,color);
    }
    hle_call_guest(hle_resolve("_grTexClampMode@12"),3,clamp);
    hle_call_guest(hle_resolve("_grDepthMask@4"),1,&mask);
    g_esp+=4;
}
int pod_glide_original_has_sky(const pod_glide_original *r) {
    uint32_t enabled=0;
    if(!r || !r->sky)return 0;
    memcpy(&enabled,r->data+0x697750-POD_GLIDE_IMAGE_BASE,4);
    return enabled || r->data[0x696ef9-POD_GLIDE_IMAGE_BASE];
}
int pod_glide_original_sky(pod_glide_original *r,uint32_t camera) {
    if(!r || active || r->resources_failed || !camera)return -1;
    if(!pod_glide_original_has_sky(r))return 0;
    if(r->sky==POD_GLIDE_SKY_LOADED) {
        /* 49B6D1: sky and horizon preparation at the start of a race. The
         * horizon surrounds the bounds of all the track sectors. */
        if(invoke(r,pod3dfx_sub_0048E32C,0,0,0,0,0,0) ||
           (r->data[0x696ef9-POD_GLIDE_IMAGE_BASE] &&
            invoke(r,pod3dfx_sub_00497E60,0,0,0,0,0,0)))return -1;
        r->sky=POD_GLIDE_SKY_READY;
    }
    uint32_t texture,enabled,horizon;
    memcpy(&texture,r->data+0x69774c-POD_GLIDE_IMAGE_BASE,4);
    memcpy(&enabled,r->data+0x697750-POD_GLIDE_IMAGE_BASE,4);
    memcpy(&horizon,r->data+0x6885e0-POD_GLIDE_IMAGE_BASE,4);
    if(pod_glide_original_pass(r,POD_PASS_CAR))return -1;
    if(enabled && (texture==UINT32_MAX || invoke(r,sky_setup,0,0,0,0,0,0) ||
       invoke(r,pod3dfx_sub_004A0370,texture,0,0,0,0,0) ||
       invoke(r,pod3dfx_sub_0048D014,camera,0,0,0,0,0) ||
       invoke(r,sky_setup,1,0,0,0,0,0)))return -1;
    if(horizon && r->data[0x696ef9-POD_GLIDE_IMAGE_BASE]) {
        r->data[0x6dae88-POD_GLIDE_IMAGE_BASE]=1;
        if(invoke(r,pod3dfx_sub_0049845C,camera,0,0,0,0,0))return -1;
    }
    return 0;
}
int pod_glide_original_lighting(pod_glide_original *r,const pod_render_lighting *lighting) {
    if(!r || active || !lighting)return -1;
    /* Original Glide preparers 4267A4/426458 and their MMX counterparts.
     * Distance values come from scene setup, not guessed brightness defaults. */
    put(r,0x53d984,lighting->vertex_bias);put(r,0x53d9b8,lighting->strength);
    for(unsigned i=0;i<3;i++)put(r,0x53d9bc+i*4,lighting->direction[i]);
    put(r,0x6a9184,lighting->distance[0]);put(r,0x6a9188,lighting->distance[1]);
    r->data[0x6aab9f-POD_GLIDE_IMAGE_BASE]=lighting->mode;return 0;
}
int pod_glide_original_textures_load(pod_glide_original *r,
    const pod_glide_original_stream *input,const char *name,unsigned group) {
    if(!r || !r->resources_ready || group>10)return -1;
    int result=resource_call(r,pod3dfx_sub_004A0410,input,name,group,0,NULL);
    if(result)r->resources_failed=1;
    return result;
}
int pod_glide_original_model_load(pod_glide_original *r,
    const pod_glide_original_stream *input,const char *resource_name,
    unsigned group,unsigned flags,uint32_t *object) {
    if(!r || active || !object || !input || input->face_attributes>1)return -1;
    r->data[0x6da51a-POD_GLIDE_IMAGE_BASE]=(uint8_t)input->face_attributes;
    return resource_call(r,pod3dfx_sub_00460C84,input,resource_name,
        group,flags,object);
}
static int car_models_invoke(pod_glide_original *r,void *car,unsigned file_variant) {
    int result=invoke(r,pod3dfx_sub_00464E4C,hle_va(car),file_variant,0,r->reader,0,0);
    /* Original 465274..4652A1 loads the two remaining body models after the
     * part group, using the already loaded texture namespace. */
    for(unsigned i=0;!result && i<2;i++) {
        result=invoke(r,pod3dfx_sub_00464BD0,r->reader,4,0,file_variant,0,0);
        if(!result && r->result) {
            MEM32(hle_va(car)+0x88+i*4)=r->result;MEM8(r->result+6)=2;
        } else result=-1;
    }
    return result;
}
int pod_glide_original_car_models(pod_glide_original *r,const pod_glide_original_stream *input,
    unsigned file_variant) {
    if(!r || !r->resources_ready || file_variant>255 || reader_begin(r,input))return -1;
    /* 464E4C reads the four wheel-layout records at +D8/+DC/+E0 with D8
     * stride, and writes its own part pointers. Keep that context private;
     * never pass the common MMX car instance to the original Glide loader. */
    void *car=scene_allocate(r,0x800);
    if(!car){reader_end(r);return -1;}
    r->data[0x6da51a-POD_GLIDE_IMAGE_BASE]=(uint8_t)input->face_attributes;
    int result=car_models_invoke(r,car,file_variant);
    reader_end(r);
    if(result)r->resources_failed=1;
    return result;
}
static int asset_word(const pod_glide_original_stream *input,uint32_t *word) {
    unsigned char bytes[4];if(input->read(input->opaque,bytes,4))return -1;
    *word=(uint32_t)bytes[0]|(uint32_t)bytes[1]<<8|(uint32_t)bytes[2]<<16|(uint32_t)bytes[3]<<24;
    return 0;
}
static int asset_skip(const pod_glide_original_stream *input,uint64_t bytes) {
    unsigned char scratch[4096];
    while(bytes) {
        size_t count=bytes<sizeof scratch?(size_t)bytes:sizeof scratch;
        if(input->read(input->opaque,scratch,count))return -1;
        bytes-=count;
    }
    return 0;
}
static int asset_name(const pod_glide_original_stream *input,char name[256]) {
    unsigned char size;
    if(input->read(input->opaque,&size,1) || input->read(input->opaque,name,size))return -1;
    for(unsigned i=0;i<size;i++)name[i]=(char)((unsigned char)name[i]^(unsigned char)(255-i));
    name[size]=0;return 0;
}
/* 4621A0 serializes a packed count followed by twelve-byte resource links.
 * Resolve no script/animation pointers here: the common game owns them. */
static int asset_links(const pod_glide_original_stream *input) {
    uint32_t packed;
    if(asset_word(input,&packed))return -1;
    int count=(int16_t)(packed&0xffff);
    return asset_skip(input,count>0?(uint64_t)count*12:0);
}
static int asset_count(const pod_glide_original_stream *input,uint32_t *count) {
    if(asset_word(input,count) || *count>32767)return -1;
    return 0;
}
/* A named texture group is loaded once: 464649..4648E9 and 4649C5..4649E3. */
static int world_texture(pod_glide_original *r,const pod_glide_original_stream *input,
    uint32_t name,unsigned group) {
    memset(r->data+name-POD_GLIDE_IMAGE_BASE,0,256);
    if(asset_name(input,(char *)r->data+name-POD_GLIDE_IMAGE_BASE) ||
       invoke(r,pod3dfx_sub_004A0EA8,name,0,0,0,0,0))return -1;
    if(r->result==UINT32_MAX)return invoke(r,pod3dfx_sub_004A0410,r->reader,group,0,name,0,0);
    return invoke(r,pod3dfx_sub_004A0C94,r->reader,0,0,2,0,0);
}
/* 464806..4649E3: what follows the circuit's graphics up to its horizon and
 * sky. Both belong to the private renderer, with the values of its own file. */
static int world_sky(pod_glide_original *r,const pod_glide_original_stream *input) {
    static const uint32_t parameters[]={0x69777c,0x697780,0x697750,0x697748,
        0x697768,0x697774,0x697778,0x697770};
    uint32_t count,value;char name[256];
    if(asset_name(input,name))return -1;
    if(strcmp(name,"NEANT") && (asset_count(input,&count) ||
       asset_skip(input,(uint64_t)count*56)))return -1; /* 4628F8 */
    if(asset_skip(input,16) || asset_word(input,&value))return -1;
    r->data[0x696ef9-POD_GLIDE_IMAGE_BASE]=(uint8_t)value;
    if(asset_skip(input,4) || world_texture(r,input,0x6a2bb0,1))return -1;
    for(unsigned i=0;i<sizeof parameters/sizeof *parameters;i++) {
        if(asset_word(input,&value))return -1;
        put(r,parameters[i],parameters[i]==0x697770?(uint32_t)((int32_t)value/2):value);
        if(parameters[i]==0x697774)
            r->data[0x696ea0-POD_GLIDE_IMAGE_BASE]=(int32_t)value>=0;
    }
    put(r,0x6885e0,0);r->sky=POD_GLIDE_SKY_LOADED;
    return world_texture(r,input,0x6a2ab0,2);
}
static int world_additional_graphics(pod_glide_original *r,
    const pod_glide_original_stream *input,unsigned nodes) {
    uint32_t count,items,links;char name[256];
    /* Original 464244 neighbor lists. A negative list length means empty. */
    if(asset_count(input,&count) || count>nodes)return -1;
    for(unsigned i=0;i<count;i++) {
        if(asset_word(input,&items) || ((int32_t)items>0 &&
           (items>32767 || asset_skip(input,(uint64_t)items*4))))return -1;
    }
    r->data[0x6da51a-POD_GLIDE_IMAGE_BASE]=0;
    /* 464720..46474A: optional additional mesh definitions, then their
     * instance/link/transform records (4630F8). Only the mesh loader runs in
     * the private renderer; traversal and simulation remain in MMX. */
    if(asset_name(input,name))return -1;
    if(strcmp(name,"NEANT")) {
        if(asset_links(input) || asset_count(input,&count))return -1;
        for(unsigned i=0;i<count;i++) {
            if(asset_name(input,name) ||
               invoke(r,pod3dfx_sub_00464BD0,r->reader,5,1,2,0,0) || !r->result)return -1;
        }
        for(unsigned i=0;i<=nodes;i++) {
            if(asset_count(input,&count))return -1;
            for(unsigned j=0;j<count;j++) {
                if(asset_word(input,&items) || asset_count(input,&links) ||
                   asset_skip(input,(uint64_t)links*8+48))return -1;
            }
        }
    }
    /* 46434C: global light parameters and per-node serialized light records.
     * Live common light contexts are copied at draw time, not reconstructed
     * into another world graph from this file. */
    if(asset_name(input,name))return -1;
    if(strcmp(name,"NEANT")) {
        if(asset_count(input,&count) || count>nodes || asset_skip(input,44))return -1;
        for(unsigned i=0;i<=count;i++) {
            if(asset_count(input,&items) || asset_skip(input,(uint64_t)items*68))return -1;
        }
    }
    /* 46295C / 45E93C load compound graphics (including PAGE meshes) and
     * animation resources. Reuse that whole original resource block, with
     * all of its allocations private; do not load its following game-world
     * instance section or advance a second animation/game state. */
    if(asset_name(input,name))return -1;
    if(strcmp(name,"NEANT")) {
        if(asset_links(input) || asset_count(input,&count))return -1;
        for(unsigned i=0;i<count;i++) {
            if(asset_name(input,name) ||
               (!strcmp(name,"wrongway.ani") && asset_skip(input,8)) ||
               invoke(r,pod3dfx_sub_0045E93C,r->reader,0,0,2,0,0) || !r->result)return -1;
        }
        /* 462A1A..462E89: the instances of those graphics, one list for the
         * whole circuit and one for each node. The common game owns them. */
        if(asset_word(input,&count))return -1;
        for(unsigned i=0;i<=nodes;i++) {
            if(asset_count(input,&count) || asset_word(input,&items))return -1;
            for(unsigned j=0;j<count;j++)
                if(asset_skip(input,20) || asset_count(input,&links) ||
                   asset_skip(input,(uint64_t)links*8+48))return -1;
        }
    }
    return world_sky(r,input);
}
int pod_glide_original_car_file(pod_glide_original *r,const pod_glide_original_stream *input) {
    if(!r || !r->resources_ready || reader_begin(r,input))return -1;
    uint32_t file_size=0,sections=0,table_entries=0;char name[256];int result=-1;
    void *car=scene_allocate(r,0x800);
    /* 46523D..465262 and 464E00: one-section BV4 header/name, fixed car
     * parameters, then a counted DWORD physics table before graphics. */
    if(!car || input->key!=0xf2e || asset_word(input,&file_size) || !file_size ||
       asset_word(input,&sections) || sections!=1 || asset_skip(input,4) ||
       asset_name(input,name) || !name[0] ||
       input->read(input->opaque,(unsigned char *)car+0x90,0x558) ||
       asset_word(input,&table_entries) || table_entries>0x100000 ||
       asset_skip(input,(uint64_t)table_entries*4))goto done;
    /* The omitted physics table pointer is not used by the extracted graphics
     * loaders. The common MMX game retains the authoritative car physics. */
    MEM32(hle_va(car)+0x90+0x43c)=0;
    r->data[0x6da51a-POD_GLIDE_IMAGE_BASE]=0;
    result=car_models_invoke(r,car,2);
done:
    reader_end(r);if(result)r->resources_failed=1;
    return result;
}
int pod_glide_original_chrome_file(pod_glide_original *r,const pod_glide_original_stream *input) {
    uint32_t size,sections;
    if(!r || !input || !r->resources_ready || input->key!=0xdd6 ||
       asset_word(input,&size) || !size || asset_word(input,&sections) || sections!=10 ||
       asset_skip(input,(uint64_t)sections*4))return -1;
    return pod_glide_original_textures_load(r,input,"chrome",10);
}
static void reflect(void) {
    PUSH32(g_esp,active->reflected_bit);PUSH32(g_esp,RECOMP_RETADDR);
    pod3dfx_sub_004A25AC();g_esp+=4;
}
/* Sector record of a track mesh with glossy faces, found by 4A14A8 among those
 * with a group number at +1Fh (triangles) or +39h (quads). */
uint32_t pod_glide_original_glossy(const pod_glide_original *r,uint32_t object) {
    for(uint32_t i=0;r && i<r->sector_count;i++) {
        uint32_t sector=r->sectors+i*0x58;
        if(MEM32(sector)==object)return MEM32(sector+0x3c)?sector:0;
    }
    return 0;
}
/* 4A2B62..4A2BC3: clear the cars already reflected by each group of faces. */
void pod_glide_original_reflections_begin(pod_glide_original *r) {
    uint32_t groups;uint16_t count;
    if(!r || active || !r->sectors)return;
    memcpy(&groups,r->data+0x6da514-POD_GLIDE_IMAGE_BASE,4);
    memcpy(&count,r->data+0x6da518-POD_GLIDE_IMAGE_BASE,2);
    for(unsigned i=0;groups && i<count;i++)MEM32(groups+i*0x34+0x30)=0;
}
int pod_glide_original_reflection(pod_glide_original *r,uint32_t sector,
    const int32_t center[3],
    uint32_t object,const pod_render_pose *pose,uint32_t car_bit,
    uint32_t camera,uint32_t light_context) {
    if(!r || active || r->resources_failed || !sector || !center || !object || !pose || !camera)return -1;
    /* 4A25AC reads the matrix, position and body model of a car, and the middle
     * of the sector mesh through mesh+34h. The bit is its stack argument. */
    if(!r->reflected_car && !(r->reflected_car=hle_va(hle_alloc(0x9c))))return -1;
    uint32_t car=r->reflected_car;
    memset(hle_ptr(car),0,0x9c);
    for(unsigned i=0;i<9;i++)MEM32(car+0x48+i*4)=(uint32_t)pose->matrix[i];
    for(unsigned i=0;i<3;i++)MEM32(car+0x6c+i*4)=(uint32_t)pose->position[i];
    MEM32(car+0x78)=object;MEM8(object+6)=pose->draw_type;
    uint32_t mesh=MEM32(sector),node=car+0x80,previous=MEM32(mesh+0x34);
    for(unsigned i=0;i<3;i++)MEM32(node+0x10+i*4)=(uint32_t)center[i];
    MEM32(mesh+0x34)=node;r->reflected_bit=car_bit;
    int result=invoke(r,reflect,sector,light_context,car,camera,0,0);
    MEM32(mesh+0x34)=previous;return result;
}
int pod_glide_original_draw_glossy(pod_glide_original *r,uint32_t sector,
    uint32_t camera,uint32_t light_context) {
    if(!r || r->resources_failed || !sector || !camera)return -1;
    return invoke(r,pod3dfx_sub_004A1354,sector,light_context,0,camera,0,0);
}
int pod_glide_original_world_file(pod_glide_original *r,const pod_glide_original_stream *input) {
    if(!r || !r->resources_ready || reader_begin(r,input))return -1;
    world_mark(r);
    uint32_t file_size,sections,version,flags,count;char level[256];int result=-1;
    void *name=scene_allocate(r,256);
    if(!name || input->key!=0xf7e || asset_word(input,&file_size) || !file_size ||
       asset_word(input,&sections) || !sections || sections>256 ||
       asset_skip(input,(uint64_t)sections*4) || asset_word(input,&version) || version!=3 ||
       asset_word(input,&flags) || pod_resource_skip_snapshot(input->read,input->opaque) ||
       asset_name(input,level))goto done;
    /* Original BL4 format selector 2 reads this 64-byte renderer record before
     * the geometry namespace. Restore no private copy of script/game globals. */
    if(invoke(r,pod3dfx_sub_00463F60,r->reader,0,0,0,0,0) ||
       asset_name(input,name) || !*(const char *)name)goto done;
    r->data[0x6da51a-POD_GLIDE_IMAGE_BASE]=1;
    if(invoke(r,pod3dfx_sub_004A0410,r->reader,0,0,hle_va(name),0,0) ||
       asset_word(input,&flags) || flags>255 || asset_word(input,&count) || !count || count>32767)goto done;
    void *sectors=scene_allocate(r,count*0x58);if(!sectors)goto done;
    memset(sectors,0,count*0x58);
    r->sectors=hle_va(sectors);r->sector_count=count;
    put(r,0x5bff74,count);put(r,0x5bff78,r->sectors);
    for(unsigned i=0;i<count;i++) {
        if(invoke(r,pod3dfx_sub_00460C84,r->reader,0,flags,hle_va(name),0,0) || !r->result)goto done;
        uint32_t object=r->result;MEM8(object+6)=1;
        unsigned vertices=MEM16(object);
        void *lighting=vertices?scene_allocate(r,vertices):NULL;
        if(vertices && (!lighting || input->read(input->opaque,lighting,vertices)))goto done;
        MEM32(object+0xcc)=lighting?hle_va(lighting):0;
        /* Original 464094..4640A7 follows each mesh with static vertex light
         * bytes and a 24-byte node record. Common MMX traversal owns nodes;
         * its pose is applied to the separate original Glide mesh at draw. */
        uint32_t sector=r->sectors+i*0x58;MEM32(sector)=object;
        if(input->read(input->opaque,hle_ptr(sector+0x10),24))goto done;
        MEM32(sector+0x18)-=0x20000; /* 4640BA */
    }
    result=world_additional_graphics(r,input,count);
    if(!result)result=invoke(r,pod3dfx_sub_004A14A8,0,0,0,0,0,0); /* 49B529 */
done:
    reader_end(r);if(result)r->resources_failed=1;
    return result;
}
uint32_t pod_glide_original_runtime_model(pod_glide_original *r,uint32_t source) {
    if(!r || active || r->resources_failed || !source)return 0;
    unsigned vertices=MEM16(source),triangles=MEM16(source+2),quads=MEM16(source+4);
    unsigned type=MEM8(source+6);
    uint32_t v=MEM32(source+12),n=MEM32(source+16),q=MEM32(source+24);
    if((type!=0 && type!=6) || triangles || vertices>32767 || quads>32767 ||
       (vertices && (!v || !n)) || (quads && !q))return 0;
    for(unsigned i=0;i<quads;i++) {
        uint32_t face=q+i*60;
        /* These are the two original untextured runtime families, evidenced
         * by MMX 45C664/45D1CC and Glide 45AEFC/45BA64 constructors. Their
         * prefix values/indices/flags agree; only the face stride differs. */
        unsigned flags=MEM8(face+0x34);
        if(flags!=0x10 && flags!=0x20)return 0;
        for(unsigned j=0;j<4;j++)if(MEM16(face+0x2c+j*2)>=vertices)return 0;
    }
    pod_glide_runtime_model *model=r->runtime_models;
    while(model && model->source!=source)model=model->next;
    if(!model) {
        model=calloc(1,sizeof *model);if(!model)return 0;
        void *object=scene_allocate(r,0xd0);
        if(!object){free(model);return 0;}
        model->source=source;model->object=hle_va(object);
        model->next=r->runtime_models;r->runtime_models=model;
    }
    if(vertices>model->vertex_capacity) {
        unsigned capacity=model->vertex_capacity?model->vertex_capacity:4;
        while(capacity<vertices)capacity*=2;
        void *positions=scene_allocate(r,capacity*12),*normals=scene_allocate(r,capacity*12);
        void *lighting=scene_allocate(r,capacity);
        if(!positions || !normals || !lighting){r->resources_failed=1;return 0;}
        model->vertices=hle_va(positions);model->normals=hle_va(normals);
        model->lighting=hle_va(lighting);model->vertex_capacity=capacity;
    }
    if(quads>model->quad_capacity) {
        unsigned capacity=model->quad_capacity?model->quad_capacity:1;
        while(capacity<quads)capacity*=2;
        void *faces=scene_allocate(r,capacity*68);
        if(!faces){r->resources_failed=1;return 0;}
        model->quads=hle_va(faces);model->quad_capacity=capacity;
    }
    /* Keep game-generated model values, but none of its mutable mesh buffers.
     * Original renderer-only cache links are reset in the private copy. */
    memcpy(hle_ptr(model->object),hle_ptr(source),0xd0);
    MEM32(model->object+12)=model->vertices;MEM32(model->object+16)=model->normals;
    MEM32(model->object+20)=0;MEM32(model->object+24)=model->quads;
    for(unsigned offset=0xbc;offset<=0xc8;offset+=4)MEM32(model->object+offset)=0;
    if(vertices) {
        memcpy(hle_ptr(model->vertices),hle_ptr(v),vertices*12);
        memcpy(hle_ptr(model->normals),hle_ptr(n),vertices*12);
    }
    uint32_t lighting=MEM32(source+0xcc);
    if(vertices && lighting)memcpy(hle_ptr(model->lighting),hle_ptr(lighting),vertices);
    MEM32(model->object+0xcc)=vertices && lighting?model->lighting:0;
    for(unsigned i=0;i<quads;i++) {
        unsigned char *face=hle_ptr(model->quads+i*68);
        memcpy(face,hle_ptr(q+i*60),60);memset(face+60,0,8);
    }
    return model->object;
}
int pod_glide_original_view_from_mmx(pod_glide_original *r) {
    pod_render_view view;
    if(pod_render_view_from_mmx(&view))return -1;
    return pod_glide_original_view(r,&view);
}
int pod_glide_original_view(pod_glide_original *r,const pod_render_view *view) {
    if(!r || active || !view || !view->width || !view->height || view->width>1024 || view->height>1024 ||
       !view->scale || !view->projection_parameter || !view->distance_parameters[0] ||
       !view->distance_parameters[1] || !view->physical_width || !view->physical_height ||
       view->bounds[0]>view->bounds[1] ||
       view->bounds[2]>view->bounds[3] || view->bounds[1]>1024 || view->bounds[3]>1024)return -1;
    /* This is the game's view-state ABI, not a frontend/window interface.
     * Let the original renderer initialize its own projection tables. */
    put(r,0x587340,0);put(r,0x587358,view->projection_parameter);
    put(r,0x6aab8c,view->distance_parameters[0]);put(r,0x6aab94,view->distance_parameters[1]);
    put(r,0x6970a8,view->physical_width);put(r,0x6970ac,view->physical_height);
    for(unsigned i=0;i<4;i++) {
        put(r,0x697214+i*4,view->bounds[i]);
        put(r,0x696ec4+i*4,view->bounds[i]); /* 49B299: the sky's copy */
    }
    put(r,0x697224,view->origin[0]);put(r,0x697228,view->origin[1]);
    put(r,0x69722c,view->viewport_border);
    /* Camera setup 41DD72..41DD95 / Glide 41DE96..41DEB9 normalizes these
     * four normals. Object culling must use the common camera's current
     * planes rather than the private image's zero-initialized BSS. */
    for(unsigned i=0;i<12;i++)put(r,0x6a2480+i*4,(uint32_t)view->clip_planes[i/3][i%3]);
    if(invoke(r,pod3dfx_sub_00457048,view->width,0,0,view->height,0,0) ||
       invoke(r,pod3dfx_sub_00456F2C,view->scale,0,0,0,0,0))return -1;
    /* 4A6B3C..4A6B75: the mirror has its own tables, filled right to left. */
    put(r,0x4ef458,view->mirrored?0x694e78:0x692e28);
    put(r,0x4ef45c,view->mirrored?0x695ea0:0x693e50);
    return invoke(r,view->mirrored?pod3dfx_sub_00499718:pod3dfx_sub_00499560,0,0,0,0,0,0);
}
int pod_glide_original_pose(pod_glide_original *r,uint32_t object,const pod_render_pose *pose) {
    if(!r || active || !object || !pose || r->resources_failed)return -1;
    unsigned char *target=hle_ptr(relocated(r,object));
    memcpy(target+0x40,pose->matrix,sizeof pose->matrix);
    memcpy(target+0x98,pose->position,sizeof pose->position);
    target[6]=pose->draw_type;return 0;
}
unsigned pod_glide_original_projection_mismatches(const pod_glide_original *r) {
    if(!r)return UINT32_MAX;
    const uint32_t ranges[][3]={{0x587340,0x583340,0x90},{0x5b812c,0x5b412c,0x7e30}};
    unsigned mismatch=0;
    for(unsigned k=0;k<2;k++)for(unsigned i=0;i<ranges[k][2];i++)
        mismatch+=r->data[ranges[k][0]-POD_GLIDE_IMAGE_BASE+i]!=MEM8(ranges[k][1]+i);
    return mismatch;
}
int pod_glide_original_object(pod_glide_original *r,unsigned entry,
    uint32_t object,uint32_t camera,uint32_t light_context) {
    static void (*const entries[])(void)={pod3dfx_sub_004267F0,
        pod3dfx_sub_004268F8,pod3dfx_sub_004274D4};
    if(!r || r->resources_failed || entry>=3 || !object || !camera)return -1;
    return invoke(r,entries[entry],object,light_context,0,camera,0,0);
}
int pod_glide_original_light_sample(pod_glide_original *r,uint32_t list,
    uint32_t position,uint32_t accumulator) {
    if(!r || !position || !accumulator)return -1;
    if(!list) {if(!r->lights_ready)return -1;list=0x53d9ac;}
    return invoke(r,pod3dfx_sub_004DC780,0,0,accumulator,0,list,position);
}
static const uint32_t source_callbacks[]={0x4d58e6,0x4d5438,0x4d5546,
        0x4d567a,0x4d579f,0x4d57ec,0x4d5879,0x4d596b,0x4d5a2e};
static const uint32_t target_callbacks[]={0x4dcc76,0x4dc7c8,0x4dc8d6,
        0x4dca0a,0x4dcb2f,0x4dcb7c,0x4dcc09,0x4dccfb,0x4dcdbe};
static int light_list_valid(pod_glide_original *r,uint32_t list) {
    uint32_t source=MEM32(list),count=MEM32(list+4);
    if(count>4096 || (count && !source)){r->failed_at=list;return -1;}
    for(unsigned i=0;i<count;i++) {
        uint32_t callback=MEM32(source+i*64+60);unsigned kind=0;
        while(kind<9 && source_callbacks[kind]!=callback)kind++;
        if(kind==9 || !MEM32(source+i*64+8)){r->failed_at=callback;return -1;}
    }
    return 0;
}
static void light_nodes_copy(uint32_t source,unsigned count,uint32_t nodes,uint32_t transforms) {
    for(unsigned i=0;i<count;i++) {
        uint32_t from=source+i*64,to=nodes+i*64;
        uint32_t callback=MEM32(from+60),transform=MEM32(from+8);unsigned kind=0;
        while(source_callbacks[kind]!=callback)kind++;
        memcpy(hle_ptr(to),hle_ptr(from),64);
        uint32_t target=transforms+i*48;
        memcpy(hle_ptr(target),hle_ptr(transform),48);MEM32(to+8)=target;
        MEM32(to+60)=target_callbacks[kind];
    }
}
int pod_glide_original_lights_from_mmx(pod_glide_original *r,uint32_t list) {
    if(!r || active || r->resources_failed || !list)return -1;
    uint32_t source=MEM32(list),count=MEM32(list+4);
    /* Validate before replacing the previous snapshot. Only the nine original
     * MMX constructors have a reviewed matching Glide lighting callback. */
    if(light_list_valid(r,list))return -1;
    if(count>r->light_capacity) {
        unsigned capacity=r->light_capacity?r->light_capacity:16;
        while(capacity<count)capacity*=2;
        pod_glide_allocation *before=r->allocations;
        void *nodes=scene_allocate(r,capacity*64),*transforms=scene_allocate(r,capacity*48);
        if(!nodes || !transforms){release_allocations(r,before);return -1;}
        r->light_nodes=hle_va(nodes);r->light_transforms=hle_va(transforms);
        r->light_capacity=capacity;
    }
    light_nodes_copy(source,count,r->light_nodes,r->light_transforms);
    put(r,0x53d9ac,r->light_nodes);put(r,0x53d9b0,count);r->lights_ready=1;
    return 0;
}
int pod_glide_original_light_context_from_mmx(pod_glide_original *r,
    uint32_t context,uint32_t *snapshot) {
    if(!r || active || r->resources_failed || !snapshot)return -1;
    if(!context){*snapshot=0;return 0;}
    /* 425E88 and 426458 consume only these fields. Neighbor contexts are
     * used for their +30 lists, not recursively walked as a graph. */
    uint32_t neighbors=MEM32(context+0x28),array=MEM32(context+0x2c);
    if(neighbors>128 || (neighbors && !array)){r->failed_at=context;return -1;}
    uint32_t inputs[129];inputs[0]=context;unsigned lights=0;
    for(unsigned i=0;i<=neighbors;i++) {
        if(i)inputs[i]=MEM32(array+(i-1)*4);
        if(!inputs[i] || light_list_valid(r,inputs[i]+0x30))return -1;
        unsigned count=MEM32(inputs[i]+0x34);
        if(count>4096-lights){r->failed_at=inputs[i];return -1;}
        lights+=count;
    }
    unsigned bytes=(neighbors+1)*56+neighbors*4+lights*112;
    if(bytes>r->light_context_capacity) {
        unsigned capacity=1024;while(capacity<bytes)capacity*=2;
        void *memory=scene_allocate(r,capacity);if(!memory)return -1;
        r->light_context=hle_va(memory);r->light_context_capacity=capacity;
    }
    uint32_t target=r->light_context,pointers=target+(neighbors+1)*56;
    uint32_t cursor=pointers+neighbors*4;
    memset(hle_ptr(target),0,bytes);
    MEM32(target+0x28)=neighbors;MEM32(target+0x2c)=neighbors?pointers:0;
    for(unsigned i=0;i<=neighbors;i++) {
        uint32_t record=target+i*56,list=inputs[i]+0x30;
        unsigned count=MEM32(list+4);
        if(i)MEM32(pointers+(i-1)*4)=record;
        MEM32(record+0x30)=count?cursor:0;MEM32(record+0x34)=count;
        light_nodes_copy(MEM32(list),count,cursor,cursor+count*64);cursor+=count*112;
    }
    *snapshot=target;return 0;
}
#endif
int pod_glide_original_texture(pod_glide_original *r,unsigned resource,unsigned slot,
    unsigned tmu,unsigned address,unsigned mask,const uint32_t info[5]) {
    /* 64 original texture slots occupy the area before the resource map. */
    if(!r || active || !info || resource>=64 || slot>=64 || tmu)return -1;
    uint32_t p=0x6aeccc+slot*32;
    put(r,0x6af4cc+resource*4,slot);put(r,p,tmu);put(r,p+4,address);put(r,p+8,mask);
    for(unsigned i=0;i<5;i++)put(r,p+12+i*4,info[i]);
    put(r,0x4ef460,UINT32_MAX);return 0;
}
