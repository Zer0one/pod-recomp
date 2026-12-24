#pragma once
/* Read-only fixture adapter for observed POD encoded resources. Test use only:
 * decoded bytes stay in memory; this is not the standalone asset service. */
#include "glide_original.h"
#include "resource_stream.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {const unsigned char *data;size_t bytes,position;} pod_resource_input;
static int pod_resource_read(void *opaque,void *destination,size_t bytes) {
    pod_resource_input *source=opaque;
    if(source->position>source->bytes || bytes>source->bytes-source->position)return -1;
    memcpy(destination,source->data+source->position,bytes);
    source->position+=bytes;return 0;
}
typedef struct {
    pod_resource_stream *assets;pod_glide_original_stream stream;
} pod_resource_fixture;
static int pod_resource_fixture_open(pod_resource_fixture *f,const char *path,unsigned attributes) {
    memset(f,0,sizeof *f);FILE *file=fopen(path,"rb");if(!file)return -1;
    if(fseek(file,0,SEEK_END)){fclose(file);return -1;}
    long length=ftell(file);rewind(file);
    if(length<=0 || length>64*1024*1024){fclose(file);return -1;}
    unsigned char *raw=malloc((size_t)length);
    if(!raw){fclose(file);return -1;}
    size_t count=fread(raw,1,(size_t)length,file);fclose(file);
    if(count==(size_t)length)f->assets=pod_resource_stream_open(raw,count);
    free(raw);if(!f->assets)return -1;
    f->stream=(pod_glide_original_stream){pod_resource_stream_read,f->assets,
        pod_resource_stream_key(f->assets),attributes};
    return 0;
}
static void pod_resource_fixture_close(pod_resource_fixture *f) {
    pod_resource_stream_close(f->assets);memset(f,0,sizeof *f);
}
static int pod_resource_fixture_load(pod_resource_fixture *f,pod_glide_original *r,
    char **args,uint32_t *object) {
    /* path, texture offset/group, model offset/group/flags, attributes, name.
     * Offsets must be independently observed, unambiguous decoded positions. */
    if(pod_resource_fixture_open(f,args[0],(unsigned)strtoul(args[6],NULL,0)))return -1;
    size_t texture_offset=strtoul(args[1],NULL,0),model_offset=strtoul(args[3],NULL,0);
    if(texture_offset>=pod_resource_stream_size(f->assets) ||
       model_offset>=pod_resource_stream_size(f->assets))return -1;
    pod_glide_original_resources_clear(r);
    if(pod_glide_original_resources_begin(r))return -1;
    if(pod_resource_stream_seek(f->assets,texture_offset))return -1;
    if(pod_glide_original_textures_load(r,&f->stream,args[7],(unsigned)strtoul(args[2],NULL,0)))return -1;
    if(pod_resource_stream_seek(f->assets,model_offset))return -1;
    return pod_glide_original_model_load(r,&f->stream,args[7],(unsigned)strtoul(args[4],NULL,0),
        (unsigned)strtoul(args[5],NULL,0),object);
}
