#pragma once
/* Synthetic test data in the ORIGINAL POD model/view ABIs. No game assets. */
#include "win32hle.h"
#include <string.h>
typedef struct { uint32_t object,camera,vertices,normals,face,uv; } pod_object_fixture;
static int pod_fixture_call(uint32_t va,uint32_t ax,uint32_t dx) {
    recomp_func_t function=recomp_lookup(va);if(!function)return -1;
    uint32_t stack=g_esp;g_eax=ax;g_edx=dx;g_fp_top=0;
    PUSH32(g_esp,RECOMP_RETADDR);function();return g_esp==stack?0:-1;
}
static int pod_fixture_view(void) {
    MEM32(0x583340)=0;MEM32(0x583358)=65536;
    MEM32(0x674d24)=100*65536;MEM32(0x674d2c)=500*65536;
    MEM32(0x661240)=640;MEM32(0x661244)=480;
    MEM32(0x6613ac)=0;MEM32(0x6613b0)=639;MEM32(0x6613b4)=0;MEM32(0x6613b8)=479;
    MEM32(0x6613bc)=0;MEM32(0x6613c0)=0;MEM32(0x6613c4)=0;
    if(pod_fixture_call(0x456db8,640,480))return -1;
    return pod_fixture_call(0x456c9c,65536,0);
}
static void pod_fixture_object_open(pod_object_fixture *f) {
    f->object=hle_va(hle_alloc(256));f->camera=hle_va(hle_alloc(64));
    f->vertices=hle_va(hle_alloc(48));f->normals=hle_va(hle_alloc(48));
    f->face=hle_va(hle_alloc(68));f->uv=hle_va(hle_alloc(12));
    MEM16(f->object)=4;MEM16(f->object+4)=1;MEM8(f->object+6)=1;
    MEM32(f->object+8)=65536;MEM32(f->object+12)=f->vertices;MEM32(f->object+16)=f->normals;
    MEM32(f->object+24)=f->face;MEM32(f->object+0xa0)=10*65536;
    for(unsigned i=0;i<3;i++){MEM32(f->object+0x40+i*16)=65536;MEM32(f->camera+12+i*16)=65536;}
    const int32_t mesh[4][3]={{-65536,-65536,0},{65536,-65536,0},
        {65536,65536,0},{-65536,65536,0}};
    memcpy(hle_ptr(f->vertices),mesh,sizeof mesh);
    for(unsigned i=0;i<4;i++)MEM32(f->normals+i*12+8)=65536;
    MEM32(f->face+0x24)=f->uv;MEM32(f->face+0x28)=0x00ff0000;
    for(unsigned i=0;i<4;i++)MEM16(f->face+0x2c+i*2)=i;
    MEM8(f->face+0x34)=0x10;MEM8(f->face+0x35)=4;MEM8(f->face+0x36)=1;
}
static void pod_fixture_object_close(pod_object_fixture *f) {
    hle_free(hle_ptr(f->uv));hle_free(hle_ptr(f->face));hle_free(hle_ptr(f->vertices));
    hle_free(hle_ptr(f->normals));
    hle_free(hle_ptr(f->camera));hle_free(hle_ptr(f->object));memset(f,0,sizeof *f);
}
