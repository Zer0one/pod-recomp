#include "render_original_scene.h"
#include "render_scene_state.h"
#include "win32hle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
typedef struct scene_model {
    struct scene_model *next;
    uint32_t source,target,vertices,triangles,quads;
    char file[256],name[256];unsigned ordinal;
} scene_model;
typedef struct scene_file {
    struct scene_file *next;char name[256];unsigned begin,end;
} scene_file;
struct pod_original_scene {
    pod_glide_original *renderer;pod_scene_asset_open open;void *opaque;
    scene_model *models;scene_file *files;
    void *camera,*light_values;unsigned light_value_capacity;
    scene_model *car_models;scene_file *car_files; /* before the circuit */
    struct {uint32_t object,camera,lights;} glossy[256];unsigned glossy_count;
    int chrome,world;char error[384];
};
static int fail(pod_original_scene *s,const char *what,const char *name) {
    snprintf(s->error,sizeof s->error,"%s: %.255s",what,name?name:"");return -1;
}
static int guest_name(uint32_t p,char out[256]) {
    if(!p)return -1;
    for(unsigned i=0;i<256;i++) {out[i]=(char)MEM8(p+i);if(!out[i])return 0;}
    return -1;
}
static void lower(char *p){for(;*p;p++)*p=(char)tolower((unsigned char)*p);}
pod_original_scene *pod_original_scene_open(pod_glide_original *r,pod_scene_asset_open open,void *opaque) {
    if(!r || !open)return NULL;
    pod_original_scene *s=calloc(1,sizeof *s);if(!s)return NULL;
    s->renderer=r;s->open=open;s->opaque=opaque;s->camera=hle_alloc(48);
    if(!s->camera){free(s);return NULL;}return s;
}
static void release(pod_original_scene *s,scene_model *models,scene_file *files) {
    while(s->models!=models){scene_model *m=s->models;s->models=m->next;free(m);}
    while(s->files!=files){scene_file *f=s->files;s->files=f->next;free(f);}
    s->world=0;s->glossy_count=0;
}
void pod_original_scene_new_race(pod_original_scene *s) {
    if(!s || !s->world)return;
    release(s,s->car_models,s->car_files);pod_glide_original_world_clear(s->renderer);
}
int pod_original_scene_new_cars(pod_original_scene *s) {
    if(!s)return -1;
    release(s,NULL,NULL);s->chrome=0;pod_glide_original_resources_clear(s->renderer);
    if(pod_glide_original_resources_begin(s->renderer))return fail(s,"new cars",NULL);
    return 0;
}
void pod_original_scene_close(pod_original_scene *s) {
    if(!s)return;
    release(s,NULL,NULL);
    hle_free(s->camera);if(s->light_values)hle_free(s->light_values);free(s);
}
const char *pod_original_scene_error(const pod_original_scene *s){return s?s->error:"no scene";}
static int load(pod_original_scene *s,const char *file,scene_file **loaded) {
    *loaded=NULL;
    for(scene_file *f=s->files;f;f=f->next)if(!strcmp(f->name,file)){*loaded=f;return 0;}
    const char *extension=strrchr(file,'.');
    if(!extension || (strcmp(extension,".bv3") && strcmp(extension,".bl3")))return 0;
    char path[384];const char *directory=!strcmp(extension,".bl3")?"CIRCUITS":"VOITURES";
    snprintf(path,sizeof path,"C:\\DATA\\BINARY\\%s\\%s",directory,file);
    path[strlen(path)-1]='4';
    if(!s->chrome) {
        pod_resource_stream *chrome=s->open(s->opaque,"C:\\DATA\\BINARY\\VOITURES\\CHROME.CH4");
        if(!chrome)return fail(s,"missing chrome resource",file);
        pod_glide_original_stream input={pod_resource_stream_read,chrome,pod_resource_stream_key(chrome),0};
        int rc=pod_glide_original_chrome_file(s->renderer,&input);pod_resource_stream_close(chrome);
        if(rc)return fail(s,"chrome load failed",file);
        s->chrome=1;
    }
    pod_resource_stream *asset=s->open(s->opaque,path);
    if(!asset)return fail(s,"missing graphics resource",path);
    pod_glide_original_stream input={pod_resource_stream_read,asset,pod_resource_stream_key(asset),
        !strcmp(extension,".bl3")};
    unsigned begin=pod_glide_original_model_mark(s->renderer);
    if(input.face_attributes && !s->world) {
        s->car_models=s->models;s->car_files=s->files;s->world=1;
    }
    int rc=input.face_attributes?pod_glide_original_world_file(s->renderer,&input):
        pod_glide_original_car_file(s->renderer,&input);
    pod_resource_stream_close(asset);
    if(rc)return fail(s,"graphics load failed",path);
    scene_file *f=calloc(1,sizeof *f);if(!f)return fail(s,"allocation failed",file);
    f->begin=begin;f->end=pod_glide_original_model_mark(s->renderer);
    strcpy(f->name,file);f->next=s->files;s->files=f;*loaded=f;return 0;
}
int pod_original_scene_model(pod_original_scene *s,uint32_t object,uint32_t name,uint32_t stream) {
    if(!s || !object)return -1;
    scene_model *m=calloc(1,sizeof *m);if(!m)return fail(s,"allocation failed",NULL);
    if(guest_name(stream,m->file) || guest_name(name,m->name)) {
        free(m);return fail(s,"invalid resource name",NULL);
    }
    lower(m->file);lower(m->name);
    /* Guest readers currently contain basenames, not frontend paths. Reject
     * traversal/separators before constructing the original POD asset path. */
    if(strpbrk(m->file,"/\\:") || strstr(m->file,"..")) {
        free(m);return fail(s,"invalid resource basename",NULL);
    }
    scene_file *file;
    if(load(s,m->file,&file)){free(m);return -1;}
    for(scene_model *p=s->models;p;p=p->next)
        if(!strcmp(p->file,m->file) && !strcmp(p->name,m->name))m->ordinal++;
    m->source=object;
    unsigned count=file?pod_glide_original_models_between(s->renderer,m->name,file->begin,file->end):0;
    /* Static graphics files are cached once. The common game can reload its
     * arena or load the same car for another opponent: cycle only within that
     * file's original model sequence, never across another file's namespace. */
    if(count)m->target=pod_glide_original_model_between(s->renderer,m->name,m->ordinal%count,file->begin,file->end);
    m->vertices=MEM32(object+12);m->triangles=MEM32(object+20);m->quads=MEM32(object+24);
    m->next=s->models;s->models=m;return 0;
}
static int bind_view(pod_original_scene *s) {
    if(!pod_glide_original_view_from_mmx(s->renderer))return 0;
    snprintf(s->error,sizeof s->error,"view binding failed: %ux%u scale=%u projection=%u distances=%u/%u",
        MEM32(0x583374),MEM32(0x583378),MEM32(0x583340),MEM32(0x583358),
        MEM32(0x674d24),MEM32(0x674d2c));return -1;
}
int pod_original_scene_has_sky(const pod_original_scene *s) {
    return s && pod_glide_original_has_sky(s->renderer);
}
int pod_original_scene_sky(pod_original_scene *s,uint32_t camera) {
    pod_render_lighting lighting;
    if(!s || bind_view(s))return -1;
    if(pod_render_lighting_from_mmx(&lighting) || pod_glide_original_lighting(s->renderer,&lighting))
        return fail(s,"lighting state binding failed",NULL);
    memcpy(s->camera,hle_ptr(camera),48);
    if(pod_glide_original_sky(s->renderer,hle_va(s->camera)))
        return fail(s,"original sky failed",NULL);
    return 0;
}
static uint32_t find_target(pod_original_scene *s,uint32_t object,scene_model **matched) {
    *matched=NULL;
    for(scene_model *m=s->models;m;m=m->next) {
        if(m->source==object || (m->vertices==MEM32(object+12) &&
            m->triangles==MEM32(object+20) && m->quads==MEM32(object+24))) {
            *matched=m;if(m->target)return m->target;
            break;
        }
    }
    return pod_glide_original_runtime_model(s->renderer,object);
}
static int draw(pod_original_scene *s,unsigned entry,uint32_t object,
    uint32_t camera,uint32_t lights,int glossy) {
    if(!s || entry>=3 || !object || !camera)return -1;
    scene_model *matched;
    uint32_t target=find_target(s,object,&matched);
    if(!target) {
        snprintf(s->error,sizeof s->error,"unbound model object=%x type=%u resource=%.140s/%.140s ordinal=%u",
            object,MEM8(object+6),matched?matched->file:"runtime",matched?matched->name:"unknown",
            matched?matched->ordinal:0);return -1;
    }
    pod_render_pose pose;
    if(pod_render_pose_from_mmx(object,&pose) ||
       pod_glide_original_pose(s->renderer,target,&pose))return fail(s,"pose binding failed",NULL);
    if(bind_view(s))return -1;
    if(pod_glide_original_lights_from_mmx(s->renderer,0x5399ac))
        return fail(s,"light binding failed",NULL);
    pod_render_lighting lighting;
    if(pod_render_lighting_from_mmx(&lighting) || pod_glide_original_lighting(s->renderer,&lighting))
        return fail(s,"lighting state binding failed",NULL);
    memcpy(s->camera,hle_ptr(camera),48);
    uint32_t lighting_context=0;
    if(entry==0 && pose.draw_type!=5) {
        if(pod_glide_original_light_context_from_mmx(s->renderer,lights,&lighting_context)) {
            snprintf(s->error,sizeof s->error,"local lighting context binding failed object=%x type=%u context=%x",
                object,pose.draw_type,lights);return -1;
        }
    } else if(entry==2 && lights) {
        /* 427248 / Glide 4274D4 take an optional precomputed per-vertex
         * lighting buffer, not the scene context accepted by entry zero.
         * Null retains the original renderer's preceding scratch values. */
        unsigned count=MEM16(object);
        if(count>s->light_value_capacity) {
            void *memory=hle_alloc(count*4);if(!memory)return fail(s,"lighting allocation failed",NULL);
            if(s->light_values)hle_free(s->light_values);
            s->light_values=memory;s->light_value_capacity=count;
        }
        if(count) {memcpy(s->light_values,hle_ptr(lights),count*4);lighting_context=hle_va(s->light_values);}
    }
    uint32_t faces=entry==0?pod_glide_original_glossy(s->renderer,target):0;
    if(glossy?pod_glide_original_draw_glossy(s->renderer,faces,hle_va(s->camera),lighting_context):
       pod_glide_original_object(s->renderer,entry,target,hle_va(s->camera),lighting_context))
        return fail(s,"original draw failed",NULL);
    if(faces && !glossy) {
        if(s->glossy_count==sizeof s->glossy/sizeof *s->glossy)
            return fail(s,"too many glossy sectors",NULL);
        s->glossy[s->glossy_count].object=object;
        s->glossy[s->glossy_count].camera=camera;
        s->glossy[s->glossy_count++].lights=lights;
    }
    return 0;
}
int pod_original_scene_draw(pod_original_scene *s,unsigned entry,uint32_t object,
    uint32_t camera,uint32_t lights) {
    return draw(s,entry,object,camera,lights,0);
}
int pod_original_scene_has_glossy(const pod_original_scene *s){return s && s->glossy_count;}
static uint32_t glossy_sector(pod_original_scene *s,uint32_t object) {
    scene_model *matched;
    return pod_glide_original_glossy(s->renderer,find_target(s,object,&matched));
}
int pod_original_scene_reflections(pod_original_scene *s) {
    pod_render_lighting lighting;
    if(!s || bind_view(s))return -1;
    if(pod_glide_original_lights_from_mmx(s->renderer,0x5399ac) ||
       pod_render_lighting_from_mmx(&lighting) || pod_glide_original_lighting(s->renderer,&lighting))
        return fail(s,"lighting state binding failed",NULL);
    pod_glide_original_reflections_begin(s->renderer);
    pod_render_reflected_car car;unsigned next=0;
    while(pod_render_reflected_car_from_mmx(&next,&car)) {
        scene_model *matched;uint32_t body=find_target(s,car.object,&matched);
        if(!body)return fail(s,"unbound reflected car",matched?matched->name:NULL);
        for(unsigned i=0;i<s->glossy_count;i++) {
            uint32_t sector,context,node=MEM32(s->glossy[i].object+0x34);int32_t center[3];
            if(!node)continue;
            memcpy(center,hle_ptr(node+0x10),sizeof center);
            memcpy(s->camera,hle_ptr(s->glossy[i].camera),48);
            /* 4A2A8B..4A2B02: only cars near the camera have a reflection. */
            int64_t distance=0;
            for(unsigned j=0;j<3;j++)
                distance+=llabs((int64_t)car.pose.position[j]-((const int32_t *)s->camera)[j]);
            if(distance>=0x460000)break;
            if(!(sector=glossy_sector(s,s->glossy[i].object)) ||
               pod_glide_original_light_context_from_mmx(s->renderer,s->glossy[i].lights,&context) ||
               pod_glide_original_reflection(s->renderer,sector,center,body,&car.pose,
                   1u<<(next-1),hle_va(s->camera),context))
                return fail(s,"car reflection failed",NULL);
        }
    }
    return 0;
}
int pod_original_scene_glossy(pod_original_scene *s) {
    if(!s)return -1;
    unsigned count=s->glossy_count;s->glossy_count=0;
    for(unsigned i=0;i<count;i++)
        if(draw(s,0,s->glossy[i].object,s->glossy[i].camera,s->glossy[i].lights,1))return -1;
    return 0;
}
