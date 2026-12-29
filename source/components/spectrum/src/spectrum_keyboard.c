// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_keyboard.c
//      Purpose :   The keyboard : a PC's, as the Spectrum's 40 keys.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Shift is CAPS SHIFT and Ctrl is SYMBOL SHIFT. The keys that a Spectrum hasn't got press two of its own : the arrows, Backspace
//      (DELETE), Escape (BREAK), Caps Lock, Tab (EXTEND) and ` (EDIT). So does a PC's punctuation : SYMBOL SHIFT and a key, another if
//      Shift is held too, to be what the PC's key shows.
//

#include <string.h>
#include "common_module.h"
#include "usb_keycodes.h"
#include "spectrum_module.h"

#define KEY(row,bit)    ((row) * 5 + (bit) + 1)                                     // 0 is none
#define CAPS            KEY(0,0)
#define SYMBOL          KEY(7,1)

typedef struct {
    uint8_t usb,key,with;
    uint8_t shifted;                                                                // With SYMBOL SHIFT, when Shift is held
} KEYMAP;

//
//      Rows are CAPS-V, A-G, Q-T, 1-5, 0-6, P-Y, ENTER-H, SPACE-B, from the outside in.
//
static const KEYMAP keymap[] = {
    { 0x04,KEY(1,0) },{ 0x05,KEY(7,4) },{ 0x06,KEY(0,3) },{ 0x07,KEY(1,2) },{ 0x08,KEY(2,2) },{ 0x09,KEY(1,3) },    // A-F
    { 0x0A,KEY(1,4) },{ 0x0B,KEY(6,4) },{ 0x0C,KEY(5,2) },{ 0x0D,KEY(6,3) },{ 0x0E,KEY(6,2) },{ 0x0F,KEY(6,1) },    // G-L
    { 0x10,KEY(7,2) },{ 0x11,KEY(7,3) },{ 0x12,KEY(5,1) },{ 0x13,KEY(5,0) },{ 0x14,KEY(2,0) },{ 0x15,KEY(2,3) },    // M-R
    { 0x16,KEY(1,1) },{ 0x17,KEY(2,4) },{ 0x18,KEY(5,3) },{ 0x19,KEY(0,4) },{ 0x1A,KEY(2,1) },{ 0x1B,KEY(0,2) },    // S-X
    { 0x1C,KEY(5,4) },{ 0x1D,KEY(0,1) },                                                                            // Y Z
    { 0x1E,KEY(3,0) },{ 0x1F,KEY(3,1) },{ 0x20,KEY(3,2) },{ 0x21,KEY(3,3) },{ 0x22,KEY(3,4) },                      // 1-5
    { 0x23,KEY(4,4) },{ 0x24,KEY(4,3) },{ 0x25,KEY(4,2) },{ 0x26,KEY(4,1) },{ 0x27,KEY(4,0) },                      // 6-0
    { 0x28,KEY(6,0) },{ 0x58,KEY(6,0) },{ 0x2C,KEY(7,0) },                                                          // ENTER, SPACE
    { 0xE1,CAPS },{ 0xE5,CAPS },{ 0xE0,SYMBOL },{ 0xE4,SYMBOL },                                                    // Shift, Ctrl
    { 0x4F,KEY(4,2),CAPS },{ 0x50,KEY(3,4),CAPS },{ 0x51,KEY(4,4),CAPS },{ 0x52,KEY(4,3),CAPS },                    // Right, left, down, up
    { 0x2A,KEY(4,0),CAPS },{ 0x4C,KEY(4,0),CAPS },{ 0x29,KEY(7,0),CAPS },{ 0x39,KEY(3,1),CAPS },                    // DELETE, BREAK, CAPS LOCK
    { 0x2B,SYMBOL,CAPS },{ 0x35,KEY(3,0),CAPS },                                                                    // EXTEND, EDIT
    { 0x37,KEY(7,2),SYMBOL,KEY(2,4) },{ 0x36,KEY(7,3),SYMBOL,KEY(2,3) },                                            // . , > <
    { 0x34,KEY(4,3),SYMBOL,KEY(5,0) },{ 0x33,KEY(5,1),SYMBOL,KEY(0,1) },                                            // ' ; " :
    { 0x2D,KEY(6,3),SYMBOL,KEY(4,0) },{ 0x2E,KEY(6,1),SYMBOL,KEY(6,2) },{ 0x38,KEY(0,4),SYMBOL,KEY(0,3) }           // - = / _ + ?
};
#define KEYS            ((int)(sizeof(keymap) / sizeof(keymap[0])))

static bool down[256];                                                              // By USB code
static bool ignored[256];                                                           // Held since before a restart
static bool typed[256];
static bool changed = true;                                                         // Since these were worked out :
static uint8_t held[8];                                                             // The rows, 1 for down

void KEYAgain(void) { __atomic_store_n(&changed,true,__ATOMIC_RELEASE); }
void KEYChanged(uint8_t usbCode,bool isDown) { down[usbCode] = isDown;if (!isDown) ignored[usbCode] = false;KEYAgain(); }
bool KEYIsDown(uint8_t usbCode) { return (down[usbCode] && !ignored[usbCode]) || typed[usbCode]; }
void KEYIgnoreDown(void) { memcpy(ignored,down,sizeof(ignored));KEYAgain(); }

static void _Press(int key) { if (key != 0) held[(key - 1) / 5] |= 1 << ((key - 1) % 5); }
static void _PressByJoystick(int row,int bit) { _Press(KEY(row,bit)); }

/**
 * @brief      Work out what is held down.
 */
static void _FindHeld(void) {
    const bool shift = KEYIsDown(KEY_LEFTSHIFT) || KEYIsDown(KEY_RIGHTSHIFT);
    bool isPunctuation = false;
    __atomic_store_n(&changed,false,__ATOMIC_RELEASE);                              // (First, so one going down now isn't missed)
    memset(held,0,sizeof(held));
    for (int i = 0;i < KEYS;i++) {
        const KEYMAP *k = &keymap[i];
        if (!KEYIsDown(k->usb)) continue;
        const bool isOther = k->shifted != 0 && shift;
        isPunctuation |= isOther;
        _Press(isOther ? k->shifted : k->key);_Press(k->with);
    }
    if (isPunctuation) held[0] &= ~1;                                               // Not CAPS SHIFT as well
    JOYKeys(_PressByJoystick);
}

uint8_t KEEPINRAM(KEYRead)(uint8_t rows) {
    uint8_t keys = 0;
    if (__atomic_load_n(&changed,__ATOMIC_ACQUIRE)) _FindHeld();
    for (int i = 0;i < 8;i++) if ((rows & (1 << i)) == 0) keys |= held[i];
    return ~keys & 0x1F;
}

// *******************************************************************************************
//
//                                       Typing by itself
//
// *******************************************************************************************

#define TYPE_SIZE       (1024)                                                      // The most that can be waiting
#define TYPE_DOWN       (4)                                                         // Frames a key is held for,
#define TYPE_FRAMES     (8)                                                         // of these for each
#define TYPE_SLOW       (40)

static char typing[TYPE_SIZE];
static int typeStart = 0,typeLength = 0,typeFrame = 0;

/**
 * @brief      Hold down, or let go of, the keys for a character. The arrows are 8 left, 9 right, 11 up and 12 down, and
 *             BREAK is 27. 14 is both shifts, for the 48K's words that are below the keys or above them.
 */
static void _TypeKey(char c,bool isDown) {
    static const char symbols[] = "!@#$%&'()_<>;\"^-+=:?/*,.",keys[] = "1234567890rtophjklzcvbnm";
    static const uint8_t arrows[] = { KEY_LEFT,KEY_RIGHT,0,KEY_UP,KEY_DOWN };
    const char *symbol = strchr(symbols,c);
    if (c == '\0') return;
    if (symbol != NULL) { typed[KEY_LEFTCTRL] = isDown;c = keys[symbol - symbols]; }
    if (c >= 'A' && c <= 'Z') { typed[KEY_LEFTSHIFT] = isDown;c += 32; }
    if (c >= 'a' && c <= 'z') typed[KEY_A + c - 'a'] = isDown;
    if (c >= '1' && c <= '9') typed[KEY_1 + c - '1'] = isDown;
    if (c >= 8 && c <= 12 && c != '\n') typed[arrows[c - 8]] = isDown;
    if (c == '0') typed[KEY_0] = isDown;
    if (c == '\n') typed[KEY_ENTER] = isDown;
    if (c == ' ') typed[KEY_SPACE] = isDown;
    if (c == 27) typed[KEY_ESC] = isDown;
    if (c == 14) typed[KEY_LEFTSHIFT] = typed[KEY_LEFTCTRL] = isDown;
    KEYAgain();
}

static bool isFirst = true;                                                         // Of a line

/**
 * @brief      Type some text, after any that is waiting. What there is no room for is lost.
 */
void KEYType(const char *text) {
    if (typeStart == typeLength) { typeStart = typeLength = 0;isFirst = true; }
    while (*text != '\0' && typeLength < TYPE_SIZE) typing[typeLength++] = *text++;
}

bool KEYIsTyping(void) { return typeStart != typeLength; }

void KEYUpdate(void) {
    if (typeStart == typeLength) return;
    if (typeFrame == 0) _TypeKey(typing[typeStart],true);
    if (typeFrame == TYPE_DOWN) _TypeKey(typing[typeStart],false);
    const uint8_t key = typing[typeStart];
    const bool isSlow = (zx.type->has & HAS_128) && (key == '\n' || isFirst);       // The 128's editor draws the screen again after these
    if (++typeFrame < (isSlow ? TYPE_SLOW : TYPE_FRAMES)) return;
    typeFrame = 0;typeStart++;
    isFirst = key == '\n';
}
