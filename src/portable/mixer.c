/* One mixer with two source lines, CD audio and wave output, each with one
 * volume control. With no mixer POD disables MUSIC, SOUND FX and their - and +
 * buttons (438390). The host's own system volume is never read or changed.
 * Structures: https://learn.microsoft.com/windows/win32/api/mmeapi/ */
#include "mixer.h"
#include <string.h>
enum { HANDLE_ID=1, CONTROL_VOLUME=0x50030001, INVALID_LINE=1024, INVALID_CONTROL=1025 };
static const struct { uint32_t component; const char *name; } lines[POD_MIXER_LINES]={
    {0x1005,"CD Audio"}, {0x1008,"Wave"} };
static uint32_t level[POD_MIXER_LINES]={65535,65535};
unsigned pod_mixer_gain(pod_mixer_line line) { return level[line]; }
void pod_mixer_scale(pod_mixer_line line,void *pcm16,size_t bytes) {
    if (level[line]==65535) return;
    for (size_t i=0;i+1<bytes;i+=2) {
        int16_t v; memcpy(&v,(char *)pcm16+i,2);
        v=(int16_t)((int64_t)v*level[line]/65535); memcpy((char *)pcm16+i,&v,2);
    }
}
static void count(void) { RET(1,0); }
static void get_id(void) { if (!A32(1)) RET(11,3); MEM32(A32(1))=0; RET(0,3); }
static void open_mixer(void) {
    if (A32(1)) RET(2,5); /* MMSYSERR_BADDEVICEID */
    if (A32(0)) MEM32(A32(0))=HANDLE_ID;
    RET(0,5);
}
static void close_mixer(void) { RET(0,1); }
static void caps(void) {
    uint32_t p=A32(1);
    if (!p || A32(2)<48) RET(11,3);
    memset(hle_ptr(p),0,48); strcpy(hle_ptr(p+8),"POD mixer");
    MEM32(p+4)=0x100; MEM32(p+44)=1; RET(0,3);
}
static void line_info(void) {
    uint32_t p=A32(1);
    if (!p || MEM32(p)<0xa8 || (A32(2)&15)!=3) RET(11,3); /* by component type */
    for (unsigned i=0;i<POD_MIXER_LINES;i++) if (MEM32(p+24)==lines[i].component) {
        memset(hle_ptr(p+4),0,0xa4);
        MEM32(p+8)=i; MEM32(p+12)=i+1; MEM32(p+16)=0x80000001; /* source, active */
        MEM32(p+24)=lines[i].component; MEM32(p+28)=2; MEM32(p+36)=1;
        strcpy(hle_ptr(p+40),lines[i].name); strcpy(hle_ptr(p+56),lines[i].name);
        RET(0,3);
    }
    RET(INVALID_LINE,3);
}
static void line_controls(void) {
    uint32_t p=A32(1);
    if (!p || MEM32(p)<24 || (A32(2)&15)!=2) RET(11,3); /* one, by type */
    uint32_t line=MEM32(p+4),c=MEM32(p+20);
    if (line<1 || line>POD_MIXER_LINES) RET(INVALID_LINE,3);
    if (MEM32(p+8)!=CONTROL_VOLUME) RET(INVALID_CONTROL,3);
    if (!c || MEM32(p+16)<0x94) RET(11,3);
    memset(hle_ptr(c),0,0x94);
    MEM32(c)=0x94; MEM32(c+4)=line; MEM32(c+8)=CONTROL_VOLUME; MEM32(c+12)=1; /* uniform */
    strcpy(hle_ptr(c+20),"Volume"); strcpy(hle_ptr(c+36),"Volume");
    MEM32(c+104)=65535; MEM32(c+124)=65536; RET(0,3);
}
static uint32_t *control(uint32_t p) {
    if (!p || MEM32(p)<24 || !MEM32(p+20) || MEM32(p+16)<4) return NULL;
    uint32_t id=MEM32(p+4);
    return id>=1 && id<=POD_MIXER_LINES?&level[id-1]:NULL;
}
static void get_details(void) {
    uint32_t *value=control(A32(1)); if (!value) RET(INVALID_CONTROL,3);
    MEM32(MEM32(A32(1)+20))=*value; RET(0,3);
}
static void set_details(void) {
    uint32_t *value=control(A32(1)); if (!value) RET(INVALID_CONTROL,3);
    uint32_t wanted=MEM32(MEM32(A32(1)+20)); *value=wanted>65535?65535:wanted; RET(0,3);
}
const win32hle_shim pod_mixer_shims[]={
    {"mixerGetNumDevs",count},{"mixerGetID",get_id},{"mixerOpen",open_mixer},
    {"mixerClose",close_mixer},{"mixerGetDevCapsA",caps},{"mixerGetLineInfoA",line_info},
    {"mixerGetLineControlsA",line_controls},{"mixerGetControlDetailsA",get_details},
    {"mixerSetControlDetails",set_details},{NULL,NULL}};
