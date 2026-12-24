#include "resource_stream.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned failures;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);failures++;}}while(0)
static void word(unsigned char *p,uint32_t value) {
    for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(value>>(i*8));
}
typedef struct {const unsigned char *data;size_t size,position;} memory_input;
static int read_memory(void *opaque,void *destination,size_t bytes) {
    memory_input *input=opaque;
    if(bytes>input->size-input->position)return -1;
    if(bytes)memcpy(destination,input->data+input->position,bytes);
    input->position+=bytes;return 0;
}
static void snapshot(void) {
    unsigned char bytes[256]={0};size_t size=0;
    word(bytes+size,2);size+=4;word(bytes+size,8);size+=4;
    bytes[size++]=3;bytes[size++]=0x99;bytes[size++]=0x91;bytes[size++]=0x92;
    word(bytes+size,4);size+=4;word(bytes+size,2);size+=4;
    word(bytes+size,0x11223344);size+=4;word(bytes+size,0x55667788);size+=4;
    bytes[size++]=3;bytes[size++]=0x9d;bytes[size++]=0x9f;bytes[size++]=0x8f;
    word(bytes+size,0);size+=4;word(bytes+size,0);size+=4;
    const unsigned widths[]={12,4,4,4,4,8,8};
    for(unsigned i=0;i<7;i++){word(bytes+size,1);size+=4+widths[i];}
    word(bytes+size,0xabcdef01);
    memory_input input={bytes,size+4,0};
    CHECK(!pod_resource_skip_snapshot(read_memory,&input));CHECK(input.position==size);
    unsigned char sentinel[4];CHECK(!read_memory(&input,sentinel,4));
    CHECK(sentinel[0]==1 && sentinel[3]==0xab);
    input=(memory_input){bytes,size-1,0};CHECK(pod_resource_skip_snapshot(read_memory,&input)==-1);
    word(bytes+4,7);input=(memory_input){bytes,size,0};
    CHECK(pod_resource_skip_snapshot(read_memory,&input)==-1);
}
int main(void) {
    enum{BYTES=0x8000,PAYLOAD=0x3ffc};
    unsigned char *raw=malloc(BYTES),*plain=malloc(PAYLOAD*2);
    if(!raw || !plain){free(raw);free(plain);return 1;}
    const uint32_t key=0x5ca8;
    for(unsigned block=0;block<2;block++) {
        uint32_t sum=0;
        for(unsigned i=0;i<PAYLOAD;i+=4) {
            uint32_t value=block*0x12345678u+i*0x1f314159u;
            if(!block && !i)value=BYTES;
            word(plain+block*PAYLOAD+i,value);word(raw+block*0x4000+i,value^key);sum+=value;
        }
        word(raw+block*0x4000+PAYLOAD,sum);
    }
    pod_resource_stream *stream=pod_resource_stream_open(raw,BYTES);CHECK(stream);
    CHECK(pod_resource_stream_key(stream)==key && pod_resource_stream_size(stream)==PAYLOAD*2);
    CHECK(!pod_resource_stream_seek(stream,PAYLOAD-7));
    unsigned char result[20];CHECK(!pod_resource_stream_read(stream,result,sizeof result));
    CHECK(!memcmp(result,plain+PAYLOAD-7,sizeof result));
    CHECK(pod_resource_stream_position(stream)==PAYLOAD+13);
    CHECK(!pod_resource_stream_seek_encoded(stream,0x4000));
    CHECK(pod_resource_stream_position(stream)==PAYLOAD);
    CHECK(pod_resource_stream_seek_encoded(stream,PAYLOAD)==-1);
    CHECK(pod_resource_stream_position(stream)==PAYLOAD);
    CHECK(!pod_resource_stream_seek_encoded(stream,BYTES));
    memset(result,0xa5,sizeof result);
    CHECK(pod_resource_stream_read(stream,result,1)==-1 && result[0]==0xa5);
    CHECK(pod_resource_stream_position(stream)==PAYLOAD*2);
    CHECK(!pod_resource_stream_read(stream,NULL,0));
    CHECK(pod_resource_stream_seek(stream,SIZE_MAX)==-1);
    pod_resource_stream_close(stream);
    raw[0x4000+7]^=1;CHECK(!pod_resource_stream_open(raw,BYTES));raw[0x4000+7]^=1;
    CHECK(!pod_resource_stream_open(NULL,BYTES));CHECK(!pod_resource_stream_open(raw,BYTES-1));
    free(raw);free(plain);snapshot();fprintf(stderr,"asset memory stream: %u failures\n",failures);
    return failures?1:0;
}
