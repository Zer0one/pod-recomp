#include "resource_stream.h"
#include <stdlib.h>
#include <string.h>
enum {BLOCK=0x4000,PAYLOAD=BLOCK-4};
struct pod_resource_stream {
    unsigned char *data;size_t size,position,encoded_size;uint32_t key;
};
static uint32_t little_word(const unsigned char *p) {
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static void store_word(unsigned char *p,uint32_t word) {
    for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(word>>(i*8));
}
pod_resource_stream *pod_resource_stream_open(const void *encoded,size_t bytes) {
    if(!encoded || !bytes || bytes>UINT32_MAX || bytes%BLOCK)return NULL;
    pod_resource_stream *stream=calloc(1,sizeof *stream);if(!stream)return NULL;
    stream->size=bytes/BLOCK*PAYLOAD;stream->encoded_size=bytes;
    stream->data=malloc(stream->size);
    if(!stream->data){free(stream);return NULL;}
    const unsigned char *input=encoded;
    stream->key=little_word(input)^(uint32_t)bytes;
    for(size_t offset=0,output=0;offset<bytes;offset+=BLOCK) {
        uint32_t sum=0;
        for(size_t i=0;i<PAYLOAD;i+=4) {
            uint32_t word=little_word(input+offset+i)^stream->key;sum+=word;
            store_word(stream->data+output,word);output+=4;
        }
        if(sum!=little_word(input+offset+PAYLOAD)) {
            pod_resource_stream_close(stream);return NULL;
        }
    }
    return stream;
}
void pod_resource_stream_close(pod_resource_stream *stream) {
    if(stream){free(stream->data);free(stream);}
}
uint32_t pod_resource_stream_key(const pod_resource_stream *stream){return stream?stream->key:0;}
size_t pod_resource_stream_size(const pod_resource_stream *stream){return stream?stream->size:0;}
size_t pod_resource_stream_position(const pod_resource_stream *stream){return stream?stream->position:0;}
int pod_resource_stream_read(void *opaque,void *destination,size_t bytes) {
    pod_resource_stream *stream=opaque;
    if(!stream || (bytes && !destination) || bytes>stream->size-stream->position)return -1;
    if(bytes)memcpy(destination,stream->data+stream->position,bytes);
    stream->position+=bytes;return 0;
}
int pod_resource_stream_seek(pod_resource_stream *stream,size_t offset) {
    if(!stream || offset>stream->size)return -1;
    stream->position=offset;return 0;
}
int pod_resource_stream_seek_encoded(pod_resource_stream *stream,size_t offset) {
    if(!stream || offset>stream->encoded_size || offset%BLOCK>=PAYLOAD)return -1;
    return pod_resource_stream_seek(stream,offset-offset/BLOCK*4);
}
static int read_word(pod_resource_reader read,void *opaque,uint32_t *word) {
    unsigned char bytes[4];if(read(opaque,bytes,4))return -1;
    *word=little_word(bytes);return 0;
}
static int discard(pod_resource_reader read,void *opaque,uint64_t bytes) {
    unsigned char scratch[4096];
    while(bytes) {
        size_t count=bytes<sizeof scratch?(size_t)bytes:sizeof scratch;
        if(read(opaque,scratch,count))return -1;
        bytes-=count;
    }
    return 0;
}
int pod_resource_skip_snapshot(pod_resource_reader read,void *opaque) {
    uint32_t fields,payload;
    if(!read || read_word(read,opaque,&fields) || fields>32767 ||
       read_word(read,opaque,&payload))return -1;
    uint64_t total=0;
    for(uint32_t i=0;i<fields;i++) {
        unsigned char length;uint32_t stride,count;
        if(read(opaque,&length,1) || discard(read,opaque,length) ||
           read_word(read,opaque,&stride) || stride>32767 ||
           read_word(read,opaque,&count))return -1;
        uint64_t bytes=(int32_t)count>0?(uint64_t)stride*count:0;
        total+=bytes;
        if(total>payload || discard(read,opaque,bytes))return -1;
    }
    if(total!=payload)return -1;
    /* Original 462290: counted triples, four counted DWORD lists, then two
     * counted DWORD-pair lists. Do not execute or relocate their references. */
    const unsigned widths[]={12,4,4,4,4,8,8};
    for(unsigned i=0;i<sizeof widths/sizeof widths[0];i++) {
        uint32_t count;
        if(read_word(read,opaque,&count) || count>32767 ||
           discard(read,opaque,(uint64_t)count*widths[i]))return -1;
    }
    return 0;
}
