#include "renderer_audit.h"
#include "win32hle.h"
#include "render_scene_mmx.h"
#ifdef POD_GLIDE_BOOTSTRAP
#include "glide_bootstrap.h"
#endif
static FILE *output;
static unsigned origin,bucket,samples;
static int started,glide;
static unsigned scene_total,scene_decoded,scene_logged,scene_origin;
static unsigned scene_triangles,scene_quads,scene_clipped;
static unsigned object_owner,object_calls[5],object_polygons[5];
static struct {uint32_t caller;unsigned count;} outside_objects[32];
static unsigned outside_count;
static struct {uint32_t object,vertices,triangles,quads;char name[128];unsigned calls[5];} parsed_models[2048];
static unsigned parsed_count,known_model_calls,unknown_model_calls;
static struct {uint32_t object,caller;unsigned calls;} unknown_models[128];
static unsigned unknown_count;
static unsigned frame_id,frame_objects,frame_events;
static void frame_event(const char *event,uint32_t function,int after,uint32_t caller) {
    if(!output || glide || frame_events>=100)return;
    frame_events++;
    fprintf(output,"{\"frame_event\":\"%s\",\"frame\":%u,\"ticks\":%u,\"thread\":%u,\"function\":%u,\"after\":%d,\"caller\":%u,\"objects\":%u,\"queue_bounds\":[%u,%u],\"framebuffer\":%u,\"pitch\":%u,\"view\":[%u,%u],\"format\":%u,\"raster_mode\":%u}\n",
        event,frame_id,hle_ticks_ms(),hle_thread_id(),function,after,caller,frame_objects,MEM32(0x65b590),MEM32(0x65b594),
        MEM32(0x661bd0),MEM32(0x6613cc),MEM32(0x583374),MEM32(0x583378),MEM8(0x674d34),MEM8(0x674d37));
}
void pod_renderer_audit_fence(uint32_t function,int after,uint32_t caller) {
    if(!output || glide)return;
    if(function==0x490720) {
        if(!after) {
            if(frame_objects)frame_event("reset",function,after,caller);
            frame_id++;frame_objects=0;
        }
    } else if(frame_objects)frame_event("flush",function,after,caller);
}
void pod_renderer_audit_model_created(uint32_t object,uint32_t name) {
    if(!output || glide || !object || !name || parsed_count>=2048)return;
    unsigned index=parsed_count++;
    parsed_models[index].object=object;
    parsed_models[index].vertices=MEM32(object+12);
    parsed_models[index].triangles=MEM32(object+20);parsed_models[index].quads=MEM32(object+24);
    for(unsigned i=0;i<127;i++) {
        char c=(char)MEM8(name+i);parsed_models[index].name[i]=c;if(!c)break;
    }
}
unsigned pod_renderer_audit_object_begin(unsigned entry,uint32_t object,uint32_t caller) {
    unsigned previous=object_owner;
    if(output && !glide && entry && entry<5 && !previous) {
        if(!frame_objects)frame_event("first_object",0,0,caller);
        frame_objects++;
    }
    if(entry<5){object_owner=entry;object_calls[entry]++;}
    if(output && !glide && object && entry<5) {
        unsigned i=parsed_count;
        while(i && parsed_models[i-1].object!=object)i--;
        if(i){known_model_calls++;parsed_models[i-1].calls[entry]++;}
        else {
            unknown_model_calls++;unsigned u=0;
            while(u<unknown_count && unknown_models[u].object!=object)u++;
            if(u<128) {
                if(u==unknown_count) {
                    unknown_count++;unknown_models[u].object=object;unknown_models[u].caller=caller;
                    unsigned alias=parsed_count;
                    while(alias && !(parsed_models[alias-1].vertices==MEM32(object+12) &&
                        parsed_models[alias-1].triangles==MEM32(object+20) && parsed_models[alias-1].quads==MEM32(object+24)))alias--;
                    uint32_t face=MEM16(object+4)?MEM32(object+24):0;
                    unsigned flags=face?MEM8(face+0x34):0;
                    uint32_t uv=face?MEM32(face+0x24):0;
                    fprintf(output,"{\"unregistered_model\":%u,\"caller\":%u,\"entry\":%u,\"vertices\":%u,\"triangles\":%u,\"quads\":%u,\"draw_type\":%u,\"alias_of\":%u,\"quad_flags\":[%u,%u,%u],\"texture\":%u}\n",
                        object,caller,entry,MEM16(object),MEM16(object+2),MEM16(object+4),MEM8(object+6),
                        alias?parsed_models[alias-1].object:0,flags,face?MEM8(face+0x35):0,
                        face?MEM8(face+0x36):0,(flags&0x40) && uv?MEM16(uv):UINT32_MAX);
                }
                unknown_models[u].calls++;
            }
        }
    }
    return previous;
}
void pod_renderer_audit_object_end(unsigned previous){object_owner=previous;}
static uint8_t texture_seen[256];
static unsigned resource_samples;
static void audit_string(FILE *file,uint32_t pointer) {
    for(unsigned i=0;pointer && i<128;i++) {
        unsigned c=MEM8(pointer+i);if(!c)break;
        if(c=='"' || c=='\\')fputc('\\',file);
        fputc(c>=32 && c<127?(int)c:'?',file);
    }
}
void pod_renderer_audit_resource(uint32_t va,uint32_t stream,uint32_t name,
    uint32_t group,uint32_t flags) {
    if(!output || !stream || resource_samples++>=1024)return;
    uint32_t remaining=MEM32(stream+0x128),pointer=MEM32(stream+0x12c);
    uint64_t hash=UINT64_C(14695981039346656037);
    unsigned bytes=remaining<32?remaining:32;
    for(unsigned i=0;i<bytes;i++)hash=(hash^MEM8(pointer+i))*UINT64_C(1099511628211);
    fprintf(output,"{\"variant\":\"%s\",\"resource_entry\":%u,\"key\":%u,\"group\":%u,\"flags\":%u",
        glide?"glide":"mmx",va,MEM32(stream+0x10c),group,flags);
    if(glide)fprintf(output,",\"face_attributes\":%u",MEM8(0x6da51a));
    fputs(",\"file\":\"",output);
    audit_string(output,stream);fputs("\",\"name\":\"",output);audit_string(output,name);
    fprintf(output,"\",\"next_word\":%u,\"peek_bytes\":%u,\"peek_fnv\":\"%016llx\"}\n",
        bytes>=4?MEM32(pointer):0,bytes,(unsigned long long)hash);fflush(output);
}
static void resource_metadata(FILE *file,uint32_t table,unsigned resource) {
    if(!table || resource>=64)return;
    uint32_t descriptor=table+0x10c+resource*12;
    unsigned count=MEM32(descriptor);uint32_t entries=MEM32(descriptor+4);
    if(!count || count>256 || !entries)return;
    fprintf(file,",\"resource_patches_count\":%u,\"resource_patches\":[",count);
    for(unsigned i=0;i<count && i<32;i++) {
        uint32_t entry=entries+i*52;
        fputs(i?",{\"name\":\"":"{\"name\":\"",file);
        for(unsigned k=0;k<32;k++) {
            unsigned c=MEM8(entry+k);if(!c)break;
            if(c=='\"' || c=='\\')fputc('\\',file);
            fputc(c>=32 && c<127?(int)c:'?',file);
        }
        fprintf(file,"\",\"rect\":[%u,%u,%u,%u]}",MEM32(entry+32),MEM32(entry+36),MEM32(entry+40),MEM32(entry+44));
    }
    fputs("]",file);
}
void pod_renderer_audit_output(FILE *file,int hardware) {
    if(output && !glide) {
        fprintf(output,"{\"scene_summary\":true,\"total\":%u,\"decoded\":%u,\"triangles\":%u,\"quads\":%u,\"clipped\":%u}\n",
            scene_total,scene_decoded,scene_triangles,scene_quads,scene_clipped);
        fputs("{\"object_summary\":true,\"calls\":[",output);
        for(unsigned i=0;i<5;i++)fprintf(output,"%s%u",i?",":"",object_calls[i]);
        fputs("],\"polygons\":[",output);
        for(unsigned i=0;i<5;i++)fprintf(output,"%s%u",i?",":"",object_polygons[i]);
        fputs("],\"outside\":[",output);
        for(unsigned i=0;i<outside_count;i++)fprintf(output,"%s{\"caller\":%u,\"count\":%u}",
            i?",":"",outside_objects[i].caller,outside_objects[i].count);
        fputs("]}\n",output);
        fprintf(output,"{\"model_binding_summary\":true,\"parsed\":%u,\"known_calls\":%u,\"unknown_calls\":%u,\"unknown_unique\":%u}\n",
            parsed_count,known_model_calls,unknown_model_calls,unknown_count);
        for(unsigned i=0;i<parsed_count;i++) {
            unsigned calls=0;for(unsigned j=0;j<5;j++)calls+=parsed_models[i].calls[j];
            if(!calls)continue;
            fprintf(output,"{\"parsed_model_calls\":%u,\"name\":\"",parsed_models[i].object);
            for(unsigned j=0;j<127 && parsed_models[i].name[j];j++) {
                unsigned c=(unsigned char)parsed_models[i].name[j];
                if(c=='"' || c=='\\')fputc('\\',output);fputc(c>=32 && c<127?(int)c:'?',output);
            }
            fprintf(output,"\",\"calls\":[%u,%u,%u,%u,%u]}\n",parsed_models[i].calls[0],
                parsed_models[i].calls[1],parsed_models[i].calls[2],parsed_models[i].calls[3],parsed_models[i].calls[4]);
        }
        fflush(output);
    }
    output=file;glide=hardware;started=0;origin=bucket=samples=0;
    resource_samples=0;
    frame_id=frame_objects=frame_events=0;
    object_owner=outside_count=0;memset(object_calls,0,sizeof object_calls);
    memset(object_polygons,0,sizeof object_polygons);memset(outside_objects,0,sizeof outside_objects);
    parsed_count=known_model_calls=unknown_model_calls=unknown_count=0;
    memset(parsed_models,0,sizeof parsed_models);memset(unknown_models,0,sizeof unknown_models);
    scene_total=scene_decoded=scene_logged=scene_origin=0;
    scene_triangles=scene_quads=scene_clipped=0;memset(texture_seen,0,sizeof texture_seen);
}
void pod_renderer_audit_entry(uint32_t va,uint32_t ax,uint32_t bx,
    uint32_t cx,uint32_t dx,uint32_t sp) {
    if(!output || !ax || !dx || dx>16 ||
        va!=(glide?0x00486544u:0x004907F4u))return;
    unsigned now=hle_ticks_ms();
    if(!started){origin=now;started=1;}
    unsigned elapsed=now-origin,current=elapsed/1000;
    if(elapsed>=20000)return;
    if(current!=bucket){bucket=current;samples=0;}
    if(samples>=2)return;
    unsigned words=glide?11:8;
    fprintf(output,"{\"variant\":\"%s\",\"entry\":%u,\"elapsed_ms\":%u,"
        "\"count\":%u,\"flags\":%u,\"resource\":%u,\"depth_register\":%u,\"vertices\":[",
        glide?"glide":"mmx",va,elapsed,dx,glide?bx:cx,glide?cx:MEM32(sp+4),glide?0:bx);
    for(unsigned i=0;i<dx;i++) {
        fputs(i?",[":"[",output);
        for(unsigned j=0;j<words;j++)fprintf(output,"%s%u",j?",":"",MEM32(ax+(i*words+j)*4));
        fputs("]",output);
    }
    fputs("]",output);
#ifdef POD_GLIDE_BOOTSTRAP
    if(glide && (bx&0x40) && cx<2048) {
        unsigned slot=MEM32(0x6af4cc+cx*4);
        if(slot<64) {
            resource_metadata(output,MEM32(0x6ae5c0),cx);
            uint32_t p=0x6aeccc+slot*32;
            uint16_t prefix[8]={0};
            uint64_t hash=pod_glide_texture_fingerprint(MEM32(p+4),MEM32(p+16),MEM32(p+20),MEM32(p+24),prefix);
            fprintf(output,",\"texture_slot\":%u,\"texture_info\":[%u,%u,%u,%u],\"texture_rgb565_fnv\":\"%016llx\"",
                slot,MEM32(p+12),MEM32(p+16),MEM32(p+20),MEM32(p+24),(unsigned long long)hash);
            fputs(",\"texture_rgb565_prefix\":[",output);
            for(unsigned k=0;k<8;k++)fprintf(output,"%s%u",k?",":"",prefix[k]);
            fputs("]",output);
        }
    }
#endif
    fputs("}\n",output);fflush(output);samples++;
}

void pod_renderer_audit_scene(uint32_t caller,uint32_t packet,uint32_t face,
    unsigned count,unsigned flags,uint32_t resource) {
    if(!output || glide)return;
    pod_mmx_scene_polygon polygon;
    int status=pod_mmx_scene_read(caller,packet,face,count,flags,resource,&polygon);
    scene_total++;scene_decoded+=!status;
    object_polygons[object_owner]++;
    if(!object_owner) {
        unsigned i=0;while(i<outside_count && outside_objects[i].caller!=caller)i++;
        if(i<32) {
            if(i==outside_count){outside_count++;outside_objects[i].caller=caller;}
            outside_objects[i].count++;
        }
    }
    scene_triangles+=caller>=0x458280;scene_quads+=caller<0x458280;
    scene_clipped+=!!(flags&4);
    unsigned now=hle_ticks_ms();if(!scene_origin)scene_origin=now;
    /* Keep samples bounded while retaining coverage across menu and race. */
    if(scene_logged>=120 || scene_logged/4>(now-scene_origin)/1000)return;
    fprintf(output,"{\"scene_caller\":%u,\"count\":%u,\"flags\":%u,\"resource\":%u,\"decoded\":%s",
        caller,count,flags,resource,status?"false":"true");
    if(!status) {
        fprintf(output,",\"viewport\":[%u,%u],\"depth\":[",polygon.width,polygon.height);
        for(unsigned i=0;i<count;i++)fprintf(output,"%s%d",i?",":"",polygon.vertices[i].depth);
        fputs("],\"glide_vertices\":[",output);
        for(unsigned i=0;i<count;i++) {
            const pod_glide_original_vertex *v=&polygon.vertices[i];
            const int32_t fields[]={v->scratch_x,v->scratch_y,v->u,v->v,
                (int32_t)v->reciprocal_w,(int32_t)v->projected_u,(int32_t)v->projected_v,
                v->light,v->depth,v->x,v->y};
            fputs(i?",[":"[",output);
            for(unsigned k=0;k<11;k++)fprintf(output,"%s%d",k?",":"",fields[k]);
            fputs("]",output);
        }
        fputs("]",output);
    }
    if(!status && (flags&0x40) && resource<256 && !texture_seen[resource]) {
        uint32_t table=MEM32(0x660008),texture=table?MEM32(table+12+resource*4):0;
        if(texture) {
            texture_seen[resource]=1;
            resource_metadata(output,table,resource);
            fputs(",\"indexed_texture_prefix\":[",output);
            for(unsigned k=0;k<16;k++)fprintf(output,"%s%u",k?",":"",MEM8(texture+k));
            fputs("]",output);
            unsigned palette_count=MEM32(table+8);
            fprintf(output,",\"resource_table_counts\":[%u,%u],\"source_palette_rgb565_fnv\":[",MEM32(table+4),palette_count);
            for(unsigned k=0;k<palette_count && k<16;k++) {
                uint64_t hash=UINT64_C(14695981039346656037);
                for(unsigned i=0;i<65536;i++) {
                    uint32_t color=table+0x40c+k*768+MEM8(texture+i)*3;
                    unsigned rgb=(MEM8(color)>>3)<<11|(MEM8(color+1)>>2)<<5|(MEM8(color+2)>>3);
                    hash=(hash^(rgb&255))*UINT64_C(1099511628211);
                    hash=(hash^(rgb>>8))*UINT64_C(1099511628211);
                }
                fprintf(output,"%s\"%016llx\"",k?",":"",(unsigned long long)hash);
            }
            fputs("]",output);
            const uint32_t palettes[]={0x65eb00,0x65ee01,0x65f102,0x65f403,0x65f704,0x65fa05};
            fputs(",\"texture_palette_rgb565_fnv\":[",output);
            for(unsigned k=0;k<6;k++) {
                uint64_t hash=UINT64_C(14695981039346656037);
                for(unsigned i=0;i<65536;i++) {
                    uint32_t color=palettes[k]+MEM8(texture+i)*3;
                    unsigned rgb=(MEM8(color)>>3)<<11|(MEM8(color+1)>>2)<<5|(MEM8(color+2)>>3);
                    hash=(hash^(rgb&255))*UINT64_C(1099511628211);
                    hash=(hash^(rgb>>8))*UINT64_C(1099511628211);
                }
                fprintf(output,"%s\"%016llx\"",k?",":"",(unsigned long long)hash);
            }
            fputs("]",output);
        }
    }
    fputs("}\n",output);fflush(output);scene_logged++;
}
