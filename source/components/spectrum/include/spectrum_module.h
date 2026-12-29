// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_module.h
//      Purpose :   The Spectrum : the state of it, and what each part does for the others.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "z80_module.h"
#include "upd765_module.h"
#include "roms_module.h"

//
//      Time is counted in the Z80's T-states : 3.5MHz for the 16K and 48K, and 3.5469MHz for the others. A frame starts when the
//      interrupt does.
//
#define ZX_DRIVES       (FDC_DRIVES)
#define ZX_MAX_SPEED    (16)
#define ZX_BANK         (0x4000)                                                    // Memory is in pages of 16K
#define ZX_BANKS        (8)
#define ZX_ROMS         (4)

typedef enum { MODEL_16K,MODEL_48K,MODEL_128K,MODEL_PLUS2,MODEL_PLUS2A,MODEL_PLUS3,ZX_MODELS } ZXMODEL;

enum { HAS_128 = 1,HAS_PLUS3 = 2,HAS_DISKS = 4 };                                   // Port 7FFD and the AY ; port 1FFD ; drives

typedef struct {                                                                    // What is different about a model
    const char *name,*option;                                                       // In the menu, and for -model
    int has,banks;
    int clock;                                                                      // Hz
    int line,lines;                                                                 // T-states in one, and how many in a frame
    int irq;                                                                        // How long the interrupt is there for
    int contended;                                                                  // The first T-state that anything has to wait in
    uint8_t waits[8];                                                               // From there
    int fetch;                                                                      // The first that the ULA has a byte of the picture on its bus
    int border;                                                                     // When the first line of the picture's left edge is seen
    const char *roms[ZX_ROMS];
} ZXTYPE;

typedef struct {
    int model;
    const ZXTYPE *type;
    uint8_t *ram;                                                                   // 128K, whatever it has
    const uint8_t *rom[ZX_ROMS];
    uint8_t *screen;                                                                // The bank that is shown
    uint8_t pFE,p7FFD,p1FFD;                                                        // The ports, as they were last written
    bool isLocked;                                                                  // 7FFD can't be written again until a reset
    int frame;                                                                      // T-states in one
    uint32_t frames;                                                                // Since it was turned on
    UPD765 fdc;
} ZXSTATE;

extern ZXSTATE zx;

typedef struct {
    uint64_t busy;                                                                  // Microseconds
    uint32_t frames,drawn;
    int longest,over,elsewhere;                                                     // The longest frame, how many took longer than they should, and the longest between looking for one
    int late,notReady;                                                              // Frames not drawn as it was late, or as the last was still being drawn
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} ZXSTATISTICS;

//      spectrum_roms.c
extern ROMFILE zxROMs[];                                                            // Those on the storage, which are used instead of these
const ZXTYPE *MODType(int model);
const char *MODName(int model);
const char *MODOption(int model);                                                   // For -model
bool MODHas(int model,int what);
const uint8_t *MODROM(const char *name);
//      spectrum_machine.c
bool ZXInitialise(void);                                                            // false if there isn't enough memory
void ZXSetModel(int model);                                                         // From the next reset
int ZXGetModel(void);
void ZXReset(void);                                                                 // Turn it off, and on
void ZXPressReset(void);                                                            // The button : memory is kept
void ZXSetTurbo(bool on);                                                           // The Z80 has all the time there is
bool ZXGetTurbo(void);
void ZXAdjustTurbo(int taken,int most);                                             // After a frame, microseconds
void ZXSetIssue2(bool on);                                                          // The first 48K's EAR hears MIC too
bool ZXGetIssue2(void);
void ZXRunFrame(bool draw);
int ZXTime(void);                                                                   // T-states in this frame, so far
int64_t ZXNow(void);                                                                // and since the start
int64_t ZXMicroseconds(void);
int ZXFrameTime(void);                                                              // Microseconds
uint8_t ZXPeek(uint16_t address);                                                   // As the Z80 sees it
void ZXPoke(uint16_t address,uint8_t data);
void ZXPage(uint8_t p7FFD,uint8_t p1FFD);                                           // Set both, though they are locked (a snapshot)
void ZXSetFrameTime(int time);                                                      // The next frame starts this far into it
bool ZXIsIn48Mode(void);                                                            // It is one, or the paging has been locked
void ZXOut(uint16_t port,uint8_t data);
//      spectrum_turbo.c
int ZXTurboExecute(int cycles);                                                     // As Z80Execute(), with nothing contended
//      spectrum_run.c
bool ZXUpdate(void);                                                                // Run a frame, if it is time for one
void ZXSetSpeed(int times);                                                         // 0 is flat out
int ZXGetSpeed(void);
bool ZXIsFlatOut(void);                                                             // It is, or it is loading fast
void ZXSetFastLoad(bool on);                                                        // Tapes and disks are as fast as they can be
bool ZXGetFastLoad(void);
void ZXPause(bool on);
bool ZXIsPaused(void);
void ZXRunFrames(uint32_t frames);                                                  // Then pause
uint32_t ZXFramesLeft(void);
void ZXDrawNextFrame(void);
ZXSTATISTICS *ZXGetStatistics(void);
//      spectrum_video.c
#define VID_COLUMNS     (32)
#define VID_ROWS        (24)
#define VID_CELLS       (44)                                                        // Across the display, with the border
#define VID_LINES       (240)                                                       // and down it
bool VIDInitialise(void);
bool VIDReady(void);                                                                // The last frame has nearly all been drawn
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of the next
void VIDStartFrame(bool draw);
void VIDScreenTo(int time);                                                         // The screen is about to change : see it as it was, up to now
void VIDBorderTo(int time);                                                         // and the border
void VIDEndFrame(void);
int VIDFetched(int time);                                                           // What the ULA is reading for the picture, or -1 if it isn't
void VIDText(int row,char *text);                                                   // What a row says : 33 bytes
//      spectrum_sound.c
enum { STEREO_NONE,STEREO_ABC,STEREO_ACB,STEREOS };
bool AUDInitialise(int sampleRate);
void AUDSpeaker(uint8_t data,int time);                                             // Port FE
void AUDTape(bool level,int time);                                                  // It can be heard loading
void AUDSelect(uint8_t data);                                                       // The AY's register,
void AUDWrite(uint8_t data,int time);                                               // which is written
uint8_t AUDRead(void);                                                              // or read
uint8_t AUDRegister(int n);
int AUDSelected(void);
void AUDReset(void);
void AUDEndFrame(void);
void AUDFill(int16_t *stereo,int frames);
int AUDGetRanOut(void);                                                             // How often there weren't enough samples
int AUDGetStereo(void);
void AUDSetStereo(int how);
//      spectrum_tape.c
bool TAPInsert(const char *name);                                                   // On the storage, or "" for none
bool TAPInsertData(const char *name,const uint8_t *data,int size);
bool TAPCreate(const char *name);
const char *TAPWhere(void);
void TAPRewind(void);
int TAPPercent(void);                                                               // How far through it is
bool TAPIsMoving(void);                                                             // Something is reading it, or writing
bool TAPIsCode(void);                                                               // It has no program first, and needs LOAD ""CODE
bool TAPNeedsRun(void);                                                             // Its program doesn't start by itself
bool TAPNeeds48K(void);                                                             // Its first code or program can't fit in 16K
void TAPFrame(int frame);                                                           // One has ended
int TAPRead(uint8_t rows,int time);                                                 // 0 or 1, or -1 if it isn't moving
void TAPWrite(bool level,int time);                                                 // MIC
int TAPEdge(void);                                                                  // When its level may next change, in this frame
void TAPPassed(int times,bool hasCounted,int time);                                 // It would have been read so many times more, the last then
bool TAPSkipToLeader(void);                                                         // To the end of the next, if the ROM would hear it
const uint8_t *TAPBytes(int *count);                                                // Those that the ROM is about to hear, or NULL
void TAPSkipBytes(int count);
int TAPHoldBack(int frame);                                                         // Hold it for the odd part of a frame of what was skipped : how long
void TAPSave(void);                                                                 // What was recorded
//      spectrum_keyboard.c
void KEYChanged(uint8_t usbCode,bool isDown);                                       // (From the keyboard's task)
uint8_t KEYRead(uint8_t rows);                                                      // Port FE's low five bits. A row that is wanted is a 0
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
void KEYIgnoreDown(void);                                                           // Until they are let go
bool KEYIsDown(uint8_t usbCode);
void KEYAgain(void);                                                                // A joystick has moved
//      spectrum_joystick.c
enum { JOY_NONE,JOY_KEMPSTON,JOY_SINCLAIR1,JOY_SINCLAIR2,JOY_CURSOR,JOY_TYPES };
#define ZX_PLAYERS      (2)
void JOYUpdate(void);                                                               // Once a frame
void JOYKeys(void (*press)(int row,int bit));                                       // Those that they are pressing
bool JOYIsThere(void);                                                              // There is a Kempston one
uint8_t JOYRead(void);
void JOYSet(int bits);                                                              // As if the first had moved : 1 up, 2 down, 4 left, 8 right, 16 fire
int JOYGetType(int player);
void JOYSetType(int player,int type);
const char *JOYName(int type);
uint8_t MOURead(int n);                                                             // The Kempston mouse : 0 its buttons, 1 across, 2 up
bool MOUIsThere(void);
void MOUSet(bool on);
//      spectrum_snapshot.c
bool SNAIsSnapshot(const char *name);
int SNAModel(const char *name,const uint8_t *data,int size);                        // Which it is of, or -1 if it can't be used
bool SNALoadData(const char *name,const uint8_t *data,int size);                    // The machine is already that model, and has been reset
//      spectrum_disk.c
bool DSKInsert(int drive,const char *name);                                         // On the storage, or "" for none
bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size);        // Or one that has been read
bool DSKCreate(const char *name);                                                   // Make an empty one's file
const char *DSKWhere(int drive);
bool DSKIsBusy(void);
void DSKReset(void);
void DSKSave(void);                                                                 // What was written
void DSKUpdate(void);                                                               // Each frame : saves it, when it is quiet
//      spectrum_file.c
bool FILIsZip(const char *name);
uint8_t *FILFromZip(const uint8_t *data,int size,char *name,int *length);            // The first that can be used in it, malloced. name gets its own
uint8_t *FILRead(const char *name,int most,char *type,int *size);                    // Malloced, or NULL. type gets its name, or that of what was in the .zip
void *FILAllocate(int size);                                                        // PSRAM, on the board
//      spectrum_printer.c
void PRNWrite(uint8_t data);
void PRNUpdate(void);                                                               // Each frame : saves it, when it is quiet
void PRNSave(void);
