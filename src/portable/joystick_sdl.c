/* Standalone frontend adapter: SDL devices to the guest's WINMM joysticks. */
#include <SDL2/SDL.h>
#include "joystick.h"
#include "joystick_sdl.h"

enum { SCAN_MS=500, REST=8000, TRIGGER=8000 };
static struct { SDL_Joystick *device; SDL_GameController *pad; } slots[POD_JOYSTICKS];
static uint32_t scanned_at;
static int started;

/* Button 1 accelerates and Button 2 brakes by default. The first ten follow the
 * order in which Windows numbers an Xbox pad; the triggers come after them. */
static const uint8_t pad_buttons[]={
    SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_Y,
    SDL_CONTROLLER_BUTTON_LEFTSHOULDER,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
    SDL_CONTROLLER_BUTTON_BACK,SDL_CONTROLLER_BUTTON_START,
    SDL_CONTROLLER_BUTTON_LEFTSTICK,SDL_CONTROLLER_BUTTON_RIGHTSTICK
};
enum { PAD_BUTTONS=sizeof pad_buttons };

/* A stick at rest is never exactly centred; its travel starts past REST. */
static uint16_t axis(int value,int minus,int plus) {
    if(minus!=plus)return minus?0:65535;
    int size=value<0?-value:value;
    if(size<=REST)return 32768;
    if(size>32767)size=32767;
    int travel=(size-REST)*32767/(32767-REST);
    return (uint16_t)(value<0?32768-travel:32768+travel);
}
static void read_pad(SDL_GameController *pad,pod_joystick *out) {
    #define HELD(button) SDL_GameControllerGetButton(pad,button)
    out->x=axis(SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTX),
        HELD(SDL_CONTROLLER_BUTTON_DPAD_LEFT),HELD(SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    out->y=axis(SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTY),
        HELD(SDL_CONTROLLER_BUTTON_DPAD_UP),HELD(SDL_CONTROLLER_BUTTON_DPAD_DOWN));
    for(unsigned i=0;i<PAD_BUTTONS;i++)if(HELD(pad_buttons[i]))out->buttons|=1u<<i;
    #undef HELD
    if(SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT)>TRIGGER)out->buttons|=1u<<PAD_BUTTONS;
    if(SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERRIGHT)>TRIGGER)out->buttons|=2u<<PAD_BUTTONS;
    out->button_count=PAD_BUTTONS+2;
}
/* A device without an SDL gamepad mapping, such as a wheel: its own order. */
static void read_joystick(SDL_Joystick *device,pod_joystick *out) {
    unsigned hat=SDL_JoystickNumHats(device)>0?SDL_JoystickGetHat(device,0):0;
    out->x=axis(SDL_JoystickGetAxis(device,0),!!(hat&SDL_HAT_LEFT),!!(hat&SDL_HAT_RIGHT));
    out->y=axis(SDL_JoystickGetAxis(device,1),!!(hat&SDL_HAT_UP),!!(hat&SDL_HAT_DOWN));
    int count=SDL_JoystickNumButtons(device);
    out->button_count=count<0?0:count>POD_JOYSTICK_BUTTONS?POD_JOYSTICK_BUTTONS:(unsigned)count;
    for(unsigned i=0;i<out->button_count;i++)
        if(SDL_JoystickGetButton(device,(int)i))out->buttons|=1u<<i;
}
static void release(unsigned slot) {
    if(slots[slot].pad)SDL_GameControllerClose(slots[slot].pad);
    else if(slots[slot].device)SDL_JoystickClose(slots[slot].device);
    slots[slot].pad=NULL;slots[slot].device=NULL;
    pod_joystick_set(slot,NULL);
}
static void scan(void) {
    for(int i=0,count=SDL_NumJoysticks();i<count;i++) {
        SDL_JoystickID id=SDL_JoystickGetDeviceInstanceID(i);
        int unused=-1,known=0;
        for(unsigned s=0;s<POD_JOYSTICKS;s++) {
            if(!slots[s].device){if(unused<0)unused=(int)s;}
            else known|=SDL_JoystickInstanceID(slots[s].device)==id;
        }
        if(known)continue;
        if(unused<0)return;
        if(SDL_IsGameController(i)) {
            slots[unused].pad=SDL_GameControllerOpen(i);
            if(slots[unused].pad)slots[unused].device=SDL_GameControllerGetJoystick(slots[unused].pad);
        } else slots[unused].device=SDL_JoystickOpen(i);
        if(slots[unused].device)fprintf(stderr,"[input] Joy %d: %s\n",unused+1,
            SDL_JoystickName(slots[unused].device)?SDL_JoystickName(slots[unused].device):"unnamed");
    }
}
int pod_gamepad_init(void) {
    if(SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)) {
        fprintf(stderr,"[input] no gamepads: %s\n",SDL_GetError());
        return -1;
    }
    started=1;scanned_at=SDL_GetTicks()-SCAN_MS;
    return 0;
}
void pod_gamepad_pump(void) {
    if(!started)return;
    SDL_GameControllerUpdate(); /* every SDL joystick, mapped or not */
    for(unsigned s=0;s<POD_JOYSTICKS;s++)
        if(slots[s].device && !SDL_JoystickGetAttached(slots[s].device))release(s);
    uint32_t now=SDL_GetTicks();
    if(now-scanned_at>=SCAN_MS){scanned_at=now;scan();}
    for(unsigned s=0;s<POD_JOYSTICKS;s++) {
        if(!slots[s].device)continue;
        pod_joystick state={.present=1,.vendor=SDL_JoystickGetVendor(slots[s].device),
            .product=SDL_JoystickGetProduct(slots[s].device)};
        const char *name=SDL_JoystickName(slots[s].device);
        SDL_strlcpy(state.name,name?name:"Joystick",sizeof state.name);
        if(slots[s].pad)read_pad(slots[s].pad,&state);
        else read_joystick(slots[s].device,&state);
        pod_joystick_set(s,&state);
    }
}
void pod_gamepad_shutdown(void) {
    if(!started)return;
    for(unsigned s=0;s<POD_JOYSTICKS;s++)release(s);
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);started=0;
}
