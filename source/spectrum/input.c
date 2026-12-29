// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, and starting things
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Escape     Turn it off and on
//      Ctrl-F12        Turbo
//
//      Typing waits until the machine has started, and each line waits for a tape or a disk to finish.
//

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "spectrum.h"
#include "spectrum_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"

#define CTRL            (0x11)                                                      // Either
#define TAPE_FRAMES     (50)
#define BUSY_FRAMES     (25)                                                        // A disk stops for less than this
#define MOST_PROGRAM    (32 * 1024 * 1024)
#define PAUSE_CODE      ('\x01')                                                    // In what is typed

static volatile bool resetWanted = false,turboWanted = false;
static char *toType = NULL;                                                         // What is left of it
static int frames = 0,quiet = 0,typeAt = -1,wait = 0;
static const int16_t ready[ZX_MODELS] = { 60,110,130,130,190,190 };                 // Frames until each has started

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown) { KEYChanged(code,false);return; }
    if (MENKey(code)) return;
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    else if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
    else KEYChanged(code,true);
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

// *******************************************************************************************
//
//                                         Starting it
//
// *******************************************************************************************

void INPTypeAt(int n) { typeAt = n; }

void INPTypeWhenReady(const char *text) {
    free(toType);
    toType = strdup(text);
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) {
        if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; }
        else if (p[0] == '\\' && p[1] != '\0' && strchr("bludr",p[1]) != NULL) { *to++ = (p[1] == 'b') ? 27 : (p[1] == 'l') ? 8 : (p[1] == 'r') ? 9 : (p[1] == 'u') ? 11 : 12;p++; }
        else if (p[0] == '\\' && p[1] == 'p') { *to++ = PAUSE_CODE;p++; }
        else *to++ = *p;
    }
    if (toType != NULL) *to = '\0';
}

void INPRestart(void) {
    free(toType);toType = NULL;
    frames = quiet = wait = 0;
    ZXReset();
    KEYIgnoreDown();
}

/**
 * @brief      LOAD "" : the 48K has it on a key, and the others in their menus. The +2A and +3 try the disk first, if there is one.
 *             Many of the first games, for a 16K, have no BASIC and need LOAD ""CODE. The later models go to 48 BASIC for that.
 *             A program that was saved with no line to start at is told to RUN.
 */
void INPStartTape(void) {
    if (ZXGetModel() == MODEL_16K && TAPNeeds48K()) ZXSetModel(MODEL_48K);
    if (DSKWhere(0)[0] != '\0') DSKInsert(0,"");
    INPRestart();
    TAPRewind();
    const bool hasMenu = MODHas(ZXGetModel(),HAS_128);
    if (TAPIsCode()) INPTypeWhenReady(hasMenu ? "\\d\\d\\d\\nj\"\"\x0Ei\\n" : "j\"\"\x0Ei\\n"); // (CODE is both shifts, then I.)
    else if (TAPNeedsRun()) {                                                       // (It ends at the menu. The +3's BASIC tries the disk
        INPTypeWhenReady(MODHas(ZXGetModel(),HAS_PLUS3) ? "\\n \\d\\nLOAD \"t:\"\\nRUN\\n" : // for the next part, unless told.)
                         hasMenu ? "\\n \\d\\nRUN\\n" : "j\"\"\\nr\\n");
    }
    else INPTypeWhenReady(hasMenu ? "\\n" : "j\"\"\\n");
}

/**
 * @brief      Start something. The model is changed only if this one can't use it.
 */
bool INPStart(const char *name,const uint8_t *data,int size) {
    if (FILIsZip(name)) {
        char inside[FS_MAXFILENAMESIZE+1];
        int length = 0;
        uint8_t *out = FILFromZip(data,size,inside,&length);
        const bool ok = out != NULL && INPStart(inside,out,length);
        free(out);
        return ok;
    }
    if (SNAIsSnapshot(name)) {
        const int model = SNAModel(name,data,size);
        if (model < 0) return false;
        ZXSetModel(model);
        INPRestart();
        const bool ok = SNALoadData(name,data,size);
        if (!ok) INPRestart();
        return ok;
    }
    if (TAPInsertData(name,data,size)) { INPStartTape();return true; }
    if (!DSKInsertData(0,name,data,size)) return false;
    if (!MODHas(ZXGetModel(),HAS_DISKS)) ZXSetModel(MODEL_PLUS3);
    INPRestart();
    INPTypeWhenReady("\\n");
    return true;
}

/**
 * @brief      The same, for a file on the storage. Its whole name is kept, so that it can be saved, or put in again.
 */
bool INPStartFile(const char *name) {
    int size = 0;
    uint8_t *data = FILRead(name,MOST_PROGRAM,NULL,&size);
    const bool ok = data != NULL && INPStart(name,data,size);
    free(data);
    return ok;
}

/**
 * @brief      Type up to the next pause, or the end of a line : it may use a tape or a disk, which has to finish first.
 */
static void _Type(void) {
    char *end = toType;
    if (*end == PAUSE_CODE) { memmove(toType,toType + 1,strlen(toType));wait = 50;return; }
    while (*end != '\0' && *end != PAUSE_CODE && *end != '\n') end++;
    if (*end == '\n') { end++;wait = (TAPWhere()[0] != '\0') ? TAPE_FRAMES : 0; }        // (LOAD doesn't listen at once.)
    const char was = *end;
    *end = '\0';
    KEYType(toType);
    *end = was;
    memmove(toType,end,strlen(end) + 1);
    if (was == '\0') { free(toType);toType = NULL; }
}

void INPFrame(void) {
    quiet = DSKIsBusy() ? 0 : quiet + 1;
    if (++frames < ((typeAt >= 0) ? typeAt : ready[ZXGetModel()])) return;
    if (KEYIsTyping() || TAPIsMoving() || quiet < BUSY_FRAMES) return;
    if (wait > 0) { wait--;return; }
    if (toType != NULL) _Type();
}

void INPUpdate(void) {
    if (turboWanted) { turboWanted = false;ZXSetTurbo(!ZXGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
