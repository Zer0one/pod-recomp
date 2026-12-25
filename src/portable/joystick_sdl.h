#pragma once
/* SDL gamepads, wheels and joysticks for the standalone frontend. The first two
 * connected are the game's Joy 1 and Joy 2. */
int pod_gamepad_init(void);
/* Main thread, guest-machine lock held. */
void pod_gamepad_pump(void);
void pod_gamepad_shutdown(void);
