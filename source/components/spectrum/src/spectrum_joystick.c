// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_joystick.c
//      Purpose :   Joysticks and the Kempston mouse.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The first two USB pads are the two joysticks. Without a pad, the first is also the PC keyboard's numeric pad : 8 4 6 2, with 0 and
//      . to fire. A Kempston joystick has a port, and the others press keys. A pad's Menu button is ENTER, and View is SPACE.
//

#include <string.h>
#include "common_module.h"
#include "hid_module.h"
#include "spectrum_module.h"

#define STICK_PUSHED    (64)                                                        // Of 127
#define MOUSE_DIVISOR   (3)                                                         // USB mice count finer than the Kempston's.

enum { RIGHT = 1,LEFT = 2,DOWN = 4,UP = 8,FIRE = 16,START = 32,VIEW = 64 };         // As the Kempston has the first five

static const struct { uint16_t button;uint8_t is; } buttons[] = {
    { HIDPAD_A,FIRE },{ HIDPAD_B,FIRE },{ HIDPAD_X,FIRE },{ HIDPAD_Y,FIRE },{ HIDPAD_MENU,START },{ HIDPAD_VIEW,VIEW },
    { HIDPAD_UP,UP },{ HIDPAD_DOWN,DOWN },{ HIDPAD_LEFT,LEFT },{ HIDPAD_RIGHT,RIGHT }
};
static const struct { uint8_t usb,is; } numberPad[] = {
    { 0x5C,LEFT },{ 0x5E,RIGHT },{ 0x60,UP },{ 0x5A,DOWN },{ 0x62,FIRE },{ 0x63,FIRE },
    { 0x5F,LEFT | UP },{ 0x61,RIGHT | UP },{ 0x59,LEFT | DOWN },{ 0x5B,RIGHT | DOWN }
};
static const uint8_t keys[JOY_TYPES][5] = {                                         // Right, left, down, up, fire : row x 8 + bit
    [JOY_SINCLAIR1] = { 0x23,0x24,0x22,0x21,0x20 },                                 // 7 6 8 9 0
    [JOY_SINCLAIR2] = { 0x19,0x18,0x1A,0x1B,0x1C },                                 // 2 1 3 4 5
    [JOY_CURSOR] = { 0x22,0x1C,0x24,0x23,0x20 }                                     // 8 5 6 7 0
};
static const char *names[JOY_TYPES] = { "None","Kempston","Sinclair 1","Sinclair 2","Cursor" };

static int types[ZX_PLAYERS] = { JOY_KEMPSTON,JOY_SINCLAIR1 };
static uint8_t state[ZX_PLAYERS];
static uint8_t asIf = 0;                                                            // control.py's
static bool hasMouse = true;

const char *JOYName(int type) { return names[type]; }
int JOYGetType(int player) { return types[player]; }
void JOYSetType(int player,int type) { types[player] = (type < 0 || type >= JOY_TYPES) ? JOY_NONE : type;KEYAgain(); }

static uint8_t _ReadPad(int n) {
    uint8_t now = 0;
    const HIDGAMEPAD *pad = HIDReadGamepad(n);
    if (pad != NULL && pad->connected) {                                            // (Not the letters standing in for one)
        for (unsigned i = 0;i < sizeof(buttons) / sizeof(buttons[0]);i++) if (pad->buttons & buttons[i].button) now |= buttons[i].is;
        now |= (pad->lx < -STICK_PUSHED) ? LEFT : (pad->lx > STICK_PUSHED) ? RIGHT : 0;
        now |= (pad->ly < -STICK_PUSHED) ? UP : (pad->ly > STICK_PUSHED) ? DOWN : 0;
    } else if (n == 0) {
        for (unsigned i = 0;i < sizeof(numberPad) / sizeof(numberPad[0]);i++) if (KEYIsDown(numberPad[i].usb)) now |= numberPad[i].is;
    }
    return now;
}

void JOYUpdate(void) {
    for (int n = 0;n < ZX_PLAYERS;n++) {
        const uint8_t now = _ReadPad(n) | (n == 0 ? asIf : 0);
        if (now != state[n]) { state[n] = now;KEYAgain(); }
    }
}

void JOYSet(int bits) {
    asIf = ((bits & 1) ? UP : 0) | ((bits & 2) ? DOWN : 0) | ((bits & 4) ? LEFT : 0) | ((bits & 8) ? RIGHT : 0) | ((bits & 16) ? FIRE : 0);
}

void JOYKeys(void (*press)(int row,int bit)) {
    for (int n = 0;n < ZX_PLAYERS;n++) {
        for (int b = 0;b < 5 && types[n] >= JOY_SINCLAIR1;b++) if (state[n] & (1 << b)) press(keys[types[n]][b] >> 3,keys[types[n]][b] & 7);
        if (state[n] & START) press(6,0);
        if (state[n] & VIEW) press(7,0);
    }
}

bool JOYIsThere(void) { return types[0] == JOY_KEMPSTON || types[1] == JOY_KEMPSTON; }

uint8_t JOYRead(void) {
    uint8_t data = 0;
    for (int n = 0;n < ZX_PLAYERS;n++) if (types[n] == JOY_KEMPSTON) data |= state[n] & 0x1F;
    return data;
}

// *******************************************************************************************
//
//                                          The mouse
//
// *******************************************************************************************

bool MOUIsThere(void) { return hasMouse; }
void MOUSet(bool on) { hasMouse = on; }

/**
 * @brief      Read one of its ports. (Where it is only counts, and goes round.)
 */
uint8_t MOURead(int n) {
    static int32_t last[2],over[2];                                                 // Where it was, and what hasn't been counted
    static uint8_t position[2];
    int32_t now[2] = { last[0],last[1] },pressed;
    if (n == 0) {
        HIDGetMouseStatus(NULL,NULL,&pressed);
        return ((-HIDGetMouseWheel() & 15) << 4) | 8 | ((pressed & 2) ? 0 : 4) | ((pressed & 1) ? 0 : 2) | ((pressed & 4) ? 0 : 1);
    }
    HIDGetMouseMovement(&now[0],&now[1]);
    for (int i = 0;i < 2;i++) {
        over[i] += (now[i] - last[i]) * 2;last[i] = now[i];
        const int moved = over[i] / MOUSE_DIVISOR;
        over[i] -= moved * MOUSE_DIVISOR;
        position[i] += (i == 0) ? moved : -moved;
    }
    return position[n - 1];
}
