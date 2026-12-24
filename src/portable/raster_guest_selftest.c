/* Synthetic memory only. Execute POD's untouched lifted raster routines as
 * the oracle, without booting the game or loading disc/codec assets. Test
 * both comparison and actual replacement; reject fallback as a vacuous pass. */
#include <stdio.h>
#include <string.h>
#include "win32hle.h"
#include "render_mmx.h"
extern void sub_004980E0(void);
static void registers(uint32_t record,uint32_t stack) {
    g_eax=record;g_esp=stack+65536-16;MEM32(g_esp)=0;
    g_ebx=0x11223344;g_ecx=0x22334455;g_edx=0x33445566;
    g_esi=0x44556677;g_edi=0x55667788;g_ebp=0x66778899;
    g_cur_func=0x00498328u;
}
static int live_registers(uint32_t stack) {
    return g_esp==stack+65536-12 && g_ebx==0x11223344 && g_ecx==0x22334455 &&
        g_edx==0x33445566 && g_esi==0x44556677 && g_edi==0x55667788 && g_ebp==0x66778899;
}
int main(void) {
    if(hle_vm_reserve(0x400000,0x400000)!=0x400000 ||
        hle_vm_reserve(0x1000000,65536)!=0x1000000)return 1;
    enum {BYTES=192*16*2};
    uint32_t stack=hle_va(hle_alloc(65536)),frame=hle_va(hle_alloc(BYTES+8));
    uint32_t spans=hle_va(hle_alloc(8+8*32)),record=hle_va(hle_alloc(16));
    uint32_t table=hle_va(hle_alloc(12+256*4));
    if(!stack || !frame || !spans || !record || !table)return 1;
    MEM32(0x660008)=table;MEM32(table+12+3*4)=0x1000000;
    MEM64(0x52EBC0)=MEM64(0x52EC40)=255;
    MEM64(0x52EBC8)=MEM64(0x52EC48)=0x01000100u;
    for(unsigned i=0;i<=1100;i++)MEM32(0x5EA678+i*4)=i?0x80000000u/i:0;
    for(unsigned i=0;i<131072;i++)MEM8(0x6042D8+i)=(uint8_t)(i*11+(i>>8)*7+((i&255)*(i&255)>>5));
    for(unsigned i=0;i<65536;i++) {
        MEM32(0x674DEC+i*4)=(i*31&65535)|((i*73&65535)<<16);
        MEM8(0x1000000+i)=i%7?(uint8_t)((i*37)^(i>>8)):0;
    }
    static const unsigned widths[]={0,1,2,3,4,7,8,15,16,17,39,40,41,42,43,63,64,95,127,159};
    uint8_t initial[BYTES+8],expected[BYTES+8];
    for(unsigned i=0;i<sizeof initial;i++)initial[i]=(uint8_t)(i*193);
    unsigned cases=0;
    for(unsigned pass=0;pass<2;pass++) {
        int verify=pass==0;
        if(pod_render_mmx_init(verify))return 77;
        for(unsigned keyed=0;keyed<2;keyed++)
        for(unsigned kind=0;kind<2;kind++)
        for(unsigned buffer_alignment=0;buffer_alignment<4;buffer_alignment++)
        for(unsigned alignment=0;alignment<4;alignment++)
        for(unsigned w=0;w<sizeof widths/sizeof widths[0];w++)
        for(unsigned depth=0;depth<3;depth++) {
            unsigned width=widths[w],pitch=192*2;
            memcpy(hle_ptr(frame),initial,sizeof initial);
            MEM32(0x661BD0)=frame+buffer_alignment*2;MEM32(0x6613CC)=pitch;MEM32(0x6613B8)=16;
            MEM32(spans)=2;MEM32(spans+4)=5;
            for(unsigned y=0;y<5;y++) {
                uint32_t row=spans+8+y*32;
                MEM32(row)=alignment;MEM32(row+16)=alignment+width;
                MEM16(row+4)=(uint16_t)(0x1234+y*703);MEM16(row+6)=(uint16_t)(0x7654-y*611);
                MEM16(row+20)=(uint16_t)(0x7123-y*433);MEM16(row+22)=(uint16_t)(0x2345+y*523);
                MEM32(row+8)=0x7000+y*0x200;
                MEM32(row+24)=kind?0x2500+y*0x310:0xc100-y*0x127;
                MEM32(row+12)=depth==0?0x8000:depth==1?0x14000:0x5000;
                MEM32(row+28)=depth==0?0x8000:depth==1?0x5000:0x14000;
            }
            MEM32(record)=spans;MEM32(record+4)=0;MEM32(record+8)=3;
            MEM16(record+12)=(uint16_t)(0x64+keyed);
            if(!verify) {
                registers(record,stack);sub_004980E0();
                memcpy(expected,hle_ptr(frame),sizeof expected);
                memcpy(hle_ptr(frame),initial,sizeof initial);
            }
            registers(record,stack);
            pod_render_mmx_stats before=pod_render_mmx_get_stats();
            pod_render_mmx_call(sub_004980E0);
            pod_render_mmx_stats after=pod_render_mmx_get_stats();
            if(!live_registers(stack) || after.candidates!=before.candidates+1 ||
                (verify?after.verified!=before.verified+1:after.rendered!=before.rendered+1) ||
                (!verify && memcmp(expected,hle_ptr(frame),sizeof expected))) {
                fprintf(stderr,"[raster-guest-test] failed pass=%u keyed=%u width=%u depth=%u align=%u/%u\n",
                    pass,keyed,width,depth,alignment,buffer_alignment);
                pod_render_mmx_shutdown();return 1;
            }
            cases++;
        }
        if(pod_render_mmx_shutdown())return 1;
    }
    fprintf(stderr,"[raster-guest-test] %u commands matched original drawing and preserved live registers\n",cases);
    return 0;
}
