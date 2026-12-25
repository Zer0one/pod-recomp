/* joyGetPosEx and joyGetDevCapsA over the state its frontend last set. POD
 * looks for joysticks when a race or its controls menu starts, and gives one up
 * after 400 failed readings. */
#include <string.h>
#include "joystick.h"

enum { UNPLUGGED=167, BAD_PARAMETER=165, POSITION_SIZE=0x34, CAPS_SIZE=0x194 };
static pod_joystick joysticks[POD_JOYSTICKS];

void pod_joystick_set(unsigned index,const pod_joystick *state) {
    if(index>=POD_JOYSTICKS)return;
    if(state)joysticks[index]=*state;
    else memset(&joysticks[index],0,sizeof joysticks[index]);
}
static const pod_joystick *plugged(uint32_t index) {
    return index<POD_JOYSTICKS && joysticks[index].present ? &joysticks[index] : NULL;
}
static void get_position(void) {
    const pod_joystick *joystick=plugged(A32(0));
    uint32_t p=A32(1);
    if(!joystick)RET(UNPLUGGED,2);
    if(!p || MEM32(p)<POSITION_SIZE)RET(BAD_PARAMETER,2);
    uint32_t pressed=0;
    for(uint32_t bits=joystick->buttons;bits;bits&=bits-1)pressed++;
    MEM32(p+8)=joystick->x;MEM32(p+12)=joystick->y;
    for(unsigned i=16;i<32;i+=4)MEM32(p+i)=0x8000; /* Z, R, U, V: at rest */
    MEM32(p+0x20)=joystick->buttons;MEM32(p+0x24)=pressed;
    MEM32(p+0x28)=0xffff; /* hat centred: the frontend adds it to the axes */
    RET(0,2);
}
static void get_caps(void) {
    const pod_joystick *joystick=plugged(A32(0));
    uint32_t p=A32(1);
    if(!joystick)RET(UNPLUGGED,3);
    if(!p || A32(2)<CAPS_SIZE)RET(BAD_PARAMETER,3);
    memset(hle_ptr(p),0,CAPS_SIZE);
    MEM16(p)=joystick->vendor;MEM16(p+2)=joystick->product;
    memcpy(hle_ptr(p+4),joystick->name,sizeof joystick->name-1);
    MEM32(p+0x28)=0xffff;MEM32(p+0x30)=0xffff; /* largest X and Y */
    MEM32(p+0x3c)=joystick->button_count;
    MEM32(p+0x40)=10;MEM32(p+0x44)=1000;       /* polling period, ms */
    MEM32(p+0x64)=2;MEM32(p+0x68)=2;MEM32(p+0x6c)=POD_JOYSTICK_BUTTONS;
    RET(0,3);
}
const win32hle_shim pod_joystick_shims[]={
    {"joyGetPosEx",get_position},{"joyGetDevCapsA",get_caps},{NULL,NULL}
};
