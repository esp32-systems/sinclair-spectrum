// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_machine.c
//      Purpose :   The machine : its memory, its ports, and a frame of it.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The Z80 is built in here, with its memory and ports.
//
//      Memory is four pages of 16K. In the 48K they are the ROM, the RAM that the picture is in, and two more. The others put any of
//      eight banks at C000 and show bank 5 or 7 (port 7FFD). The +2A and +3 can have RAM everywhere, for CP/M (port 1FFD).
//
//      The ULA reads the picture from the same memory, so the Z80 is stopped while it does : it waits for up to 6 T-states when it uses
//      the page that the ULA is on, or one of the ULA's ports, during the picture. Each access has to be right, as games count on how
//      long their loops take to change colours in the middle of a line. The Amstrad ones have a gate array, which only holds up memory,
//      and for up to 7.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "spectrum_module.h"
#include "spectrum_local.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define PICTURE_LINES   (192)
#define FETCHING        (128)                                                       // T-states of a line that it reads in
#define TURBO_MOST      (64)

enum { P7_BANK = 0x07,P7_SCREEN = 0x08,P7_ROM = 0x10,P7_LOCK = 0x20 };              // Port 7FFD
enum { P1_SPECIAL = 0x01,P1_WHICH = 0x06,P1_ROM = 0x04,P1_MOTOR = 0x08,P1_STROBE = 0x10 }; // Port 1FFD

ZXSTATE zx;
uint8_t *zxRead[4],*zxWrite[4];
bool zxIsShown[4];
bool zxIsContended[4];
static unsigned reciprocal;                                                         // 2^24 over the length of a line, rounded up
static uint8_t *nothing,*nowhere;                                                   // Reads as $FF ; writes are lost
static int nextModel = MODEL_48K;
static int at = 0;                                                                  // Where the Z80 started, in this frame
static int64_t base = 0;                                                            // T-states before this frame
static int64_t us = 0;                                                              // and microseconds
static bool isIssue2 = false;
static bool turbo = false;
static int turboRate = 1,rate = 1,rest = 0;                                         // The Z80's T-states in each, now, and those over
static bool isQuick = false;                                                        // Nothing that only waits for a tape is really run
static uint8_t printer = 0;                                                         // What is on its port

int KEEPINRAM(ZXTime)(void) { return at + ((rate == 1) ? z80.elapsed : z80.elapsed / rate); }
int64_t ZXNow(void) { return base + ZXTime(); }
int64_t KEEPINRAM(ZXMicroseconds)(void) { return us + (int64_t)ZXTime() * 1000000 / zx.type->clock; }
int ZXFrameTime(void) { return (int)((int64_t)zx.frame * 1000000 / zx.type->clock); }

// *******************************************************************************************
//
//                                          Memory
//
// *******************************************************************************************

static void KEEPINRAM(_SetBank)(int page,int bank) {
    const int banks = zx.type->banks;
    zxRead[page] = zxWrite[page] = zx.ram + bank * ZX_BANK;
    zxIsShown[page] = zxRead[page] == zx.screen;
    zxIsContended[page] = (zx.type->has & HAS_PLUS3) ? bank >= 4 : (banks == 8) ? (bank & 1) != 0 : bank == 5;
}

/**
 * @brief      What the Z80 sees.
 */
static void KEEPINRAM(_Map)(void) {
    static const uint8_t special[4][4] = { { 0,1,2,3 },{ 4,5,6,7 },{ 4,5,6,3 },{ 4,7,6,3 } };
    const int has = zx.type->has;
    zx.screen = zx.ram + ((zx.p7FFD & P7_SCREEN) ? 7 : 5) * ZX_BANK;
    if ((has & HAS_PLUS3) && (zx.p1FFD & P1_SPECIAL)) {
        for (int i = 0;i < 4;i++) _SetBank(i,special[(zx.p1FFD & P1_WHICH) >> 1][i]);
        return;
    }
    const int rom = ((zx.p7FFD & P7_ROM) ? 1 : 0) | ((zx.p1FFD & P1_ROM) ? 2 : 0);
    zxRead[0] = (uint8_t *)zx.rom[rom];zxWrite[0] = nowhere;zxIsShown[0] = zxIsContended[0] = false;
    _SetBank(1,5);_SetBank(2,2);
    _SetBank(3,(has & HAS_128) ? zx.p7FFD & P7_BANK : 0);
    if (zx.type->banks != 1) return;
    for (int i = 2;i < 4;i++) { zxRead[i] = nothing;zxWrite[i] = nowhere; }         // The 16K has no more
}

uint8_t ZXPeek(uint16_t address) { return zxRead[address / ZX_BANK][address % ZX_BANK]; }
void ZXPoke(uint16_t address,uint8_t data) { zxWrite[address / ZX_BANK][address % ZX_BANK] = data; }
bool ZXIsIn48Mode(void) { return !(zx.type->has & HAS_128) || zx.isLocked; }

/**
 * @brief      Port 7FFD. The picture may be moved, so it is seen as it was up to now.
 */
static void KEEPINRAM(_Write7FFD)(uint8_t data,int time) {
    if (zx.isLocked) return;
    if ((data ^ zx.p7FFD) & P7_SCREEN) VIDScreenTo(time);
    zx.p7FFD = data;zx.isLocked = (data & P7_LOCK) != 0;
    _Map();
}

static void KEEPINRAM(_Write1FFD)(uint8_t data) {
    const uint8_t changed = data ^ zx.p1FFD;
    if ((changed & P1_STROBE) && !(data & P1_STROBE)) PRNWrite(printer);
    if ((changed & P1_MOTOR) && (zx.type->has & HAS_DISKS)) FDCSetMotor(&zx.fdc,(data & P1_MOTOR) != 0,ZXMicroseconds());
    if (zx.isLocked) data = (data & (P1_MOTOR | P1_STROBE)) | (zx.p1FFD & (P1_SPECIAL | P1_WHICH)); // (Only the paging is.)
    zx.p1FFD = data;
    _Map();
}

void ZXPage(uint8_t p7FFD,uint8_t p1FFD) {
    zx.p7FFD = (zx.type->has & HAS_128) ? p7FFD : 0;
    zx.p1FFD = (zx.type->has & HAS_PLUS3) ? p1FFD & ~P1_STROBE : 0;
    zx.isLocked = (zx.p7FFD & P7_LOCK) != 0;
    if (zx.type->has & HAS_DISKS) FDCSetMotor(&zx.fdc,(zx.p1FFD & P1_MOTOR) != 0,ZXMicroseconds());
    _Map();
}

// *******************************************************************************************
//
//                                         The ports
//
// *******************************************************************************************

/**
 * @brief      What a port that isn't there reads : what the ULA has on the bus. On the +2A and +3 only a few ports do, while the paging
 *             isn't locked, and bit 0 is always 1.
 */
static uint8_t KEEPINRAM(_Floating)(uint16_t port,int time) {
    if (!(zx.type->has & HAS_PLUS3)) { const int d = VIDFetched(time);return (d < 0) ? 0xFF : d; }
    if ((port & 0xF003) != 1 || zx.isLocked) return 0xFF;
    const int d = VIDFetched(time);
    return (d < 0) ? 0xFF : d | 1;
}

static uint8_t KEEPINRAM(_ReadULA)(uint8_t rows,int time) {
    const int tape = TAPRead(rows,time);                                            // Or it hears itself : bit 4, or MIC too on the first ones
    if (isQuick && tape >= 0 && QCKIsWanted(time)) z80.stop = true;                 // See _RunTo().
    const uint8_t heard = (zx.type->has & HAS_PLUS3) ? 0 : (isIssue2 && !(zx.type->has & HAS_128)) ? zx.pFE & 0x18 : zx.pFE & 0x10;
    return 0xA0 | KEYRead(rows) | ((tape >= 0 ? tape != 0 : heard != 0) ? 0x40 : 0);
}

uint8_t KEEPINRAM(ZXIn)(uint16_t port) {
    const int time = ZXTime(),has = zx.type->has;
    if ((port & 1) == 0) return _ReadULA(port >> 8,time);
    if ((port & 0xFF) == 0xDF && MOUIsThere()) {                                    // FADF, FBDF and FFDF
        const int high = port >> 8;
        if (high == 0xFA || high == 0xFB || high == 0xFF) return MOURead(high == 0xFA ? 0 : high == 0xFB ? 1 : 2);
    }
    if ((port & 0xE0) == 0 && JOYIsThere()) return JOYRead();
    if ((has & HAS_128) && (port & 0xC002) == 0xC000) return AUDRead();
    if (has & HAS_PLUS3) {
        if ((port & 0xC002) == 0x8000) return AUDRead();
        if ((has & HAS_DISKS) && (port & 0xE002) == 0x2000) return FDCRead(&zx.fdc,(port >> 12) & 1,ZXMicroseconds());
        const uint8_t data = _Floating(port,time);                                  // Bit 0 is the printer's, if it is busy. A program in
        return ((port & 0xF002) == 0 && z80.pc < ZX_BANK) ? data & 0xFE : data;     // RAM wants the bus, as with none : only the ROM sees one.
    }
    const uint8_t data = _Floating(port,time);
    if ((has & HAS_128) && (port & 0x8002) == 0) _Write7FFD(data,time);             // (It can't tell that this isn't a write.)
    return data;
}

void KEEPINRAM(ZXOut)(uint16_t port,uint8_t data) {
    const int time = ZXTime(),has = zx.type->has;
    if ((port & 1) == 0) {
        if ((data ^ zx.pFE) & 7) VIDBorderTo(time);
        if ((data ^ zx.pFE) & 0x18) AUDSpeaker(data,time);
        if ((data ^ zx.pFE) & 0x08) TAPWrite((data & 8) != 0,time);
        zx.pFE = data;
    }
    if (!(has & HAS_128) || (port & 2)) return;
    if ((port & 0xC000) == 0xC000) AUDSelect(data);
    if ((port & 0xC000) == 0x8000) AUDWrite(data,time);
    if (!(has & HAS_PLUS3)) { if ((port & 0x8000) == 0) _Write7FFD(data,time);return; }
    if ((port & 0xC000) == 0x4000) _Write7FFD(data,time);
    if ((port & 0xF000) == 0x1000) _Write1FFD(data);
    if ((port & 0xF000) == 0x3000 && (has & HAS_DISKS)) FDCWrite(&zx.fdc,data,ZXMicroseconds());
    if ((port & 0xF000) == 0x0000) printer = data;
}

// *******************************************************************************************
//
//                                         The Z80
//
// *******************************************************************************************

/**
 * @brief      How long until the ULA lets the Z80 use its memory.
 *
 * @param[in]  time  In the frame
 */
static int KEEPINRAM(_Wait)(int time) {
    const unsigned t = time - zx.type->contended;
    if (t >= (unsigned)(PICTURE_LINES * zx.type->line)) return 0;
    const unsigned x = t - ((t * reciprocal) >> 24) * zx.type->line;                // (A division is slow on the board.)
    return (x < FETCHING) ? zx.type->waits[x & 7] : 0;
}

static int KEEPINRAM(_WaitIdle)(int time,int count) {
    int waits = 0;
    if (zx.type->has & HAS_PLUS3) return 0;
    for (int i = 0;i < count;i++) waits += _Wait(time + waits + i);
    return waits;
}

/**
 * @brief      The last three T-states of using a port. If it is one of the ULA's it waits once, and if only its address looks like the
 *             ULA's memory it may in each.
 */
static int KEEPINRAM(_WaitPort)(int time,uint16_t p) {
    if (zx.type->has & HAS_PLUS3) return 0;
    if ((p & 1) == 0) return _Wait(at + time);
    if (!zxIsContended[p / ZX_BANK]) return 0;
    int waits = 0;
    for (int i = 0;i < 3;i++) waits += _Wait(at + time + waits + i);
    return waits;
}

int KEEPINRAM(ZXWait)(int time) { return _Wait(time); }

/**
 * @brief      When a port is read, if the last four T-states of the instruction that does it start at this time.
 */
int KEEPINRAM(ZXPortTime)(int time,uint16_t port) {
    if (zxIsContended[port / ZX_BANK]) time += _WaitIdle(time,1);
    return time + 1 + _WaitPort(time + 1 - at,port) + 2;
}

static inline void _WriteMemory(uint16_t a,uint8_t d) {
    const int page = a / ZX_BANK,offset = a % ZX_BANK;
    if (zxIsShown[page] && offset < ZX_PICTURE) VIDScreenTo(at + z80.elapsed);
    zxWrite[page][offset] = d;
}

#define Z80_READ(a)             (zxRead[(uint16_t)(a) / ZX_BANK][(a) % ZX_BANK])
#define Z80_WRITE(a,d)          _WriteMemory(a,d)
#define Z80_FETCH(a)            Z80_READ(a)
#define Z80_IN(p)               ZXIn(p)
#define Z80_OUT(p,d)            ZXOut(p,d)
#define Z80_ACKNOWLEDGE()       (0xFF)
#define Z80_CONTEND(t,a)        _Wait(at + (t))
#define Z80_CONTEND_IDLE(t,a,n) _WaitIdle(at + (t),n)
#define Z80_CONTEND_PORT(t,p)   (zxIsContended[(p) / ZX_BANK] ? _WaitIdle(at + (t),1) : 0)
#define Z80_CONTEND_PORT_2(t,p) _WaitPort(t,p)
#define Z80_IS_CONTENDED(a)     (zxIsContended[(a) / ZX_BANK])
#define Z80_SPINS()             (isQuick)
#define Z80_NAME                KEEPINRAM(_Execute)
static int _Execute(int cycles);
#include "z80_execute.h"

/**
 * @brief      Run the Z80. (The debugger's calls this.)
 */
int KEEPINRAM(Z80ExecuteInstructions)(int cycles) { return (rate == 1) ? _Execute(cycles) : ZXTurboExecute(cycles); }

int KEEPINRAM(Z80Execute)(int cycles) {
    #ifdef CPU_DEBUGGER
    return DBGExecute(cycles);
    #else
    return Z80ExecuteInstructions(cycles);
    #endif
}

/**
 * @brief      Run it to a time in this frame.
 *
 * @return     false if it was closed, in the debugger.
 */
static bool KEEPINRAM(_RunTo)(int time) {
    static int waits = 0;                                                           // After part of a tape was skipped
    while (at < time) {
        if (isQuick) waits += QCKWaits(); else waits = 0;
        if (waits > 0) { const int now = (waits < time - at) ? waits : time - at;waits -= now;at += now;continue; }
        const int ran = Z80Execute((time - at) * rate - rest);
        z80.elapsed = 0;
        if (ran == 0) return false;
        rest += ran;
        at += rest / rate;rest %= rate;
        if (z80.stop && isQuick && at < time) at = QCKPassOver(at,time,rate == 1);  // It has just read the tape's level.
    }
    return true;
}

// *******************************************************************************************
//
//                                         The machine
//
// *******************************************************************************************

void KEEPINRAM(ZXRunFrame)(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    rate = turbo ? turboRate : 1;
    if (rest >= rate) rest = 0;
    isQuick = ZXGetFastLoad() && TAPIsMoving();QCKNewFrame();
    zx.fdc.isQuick = ZXGetFastLoad();
    VIDStartFrame(draw);
    Z80SetIRQ(true);
    _RunTo(zx.type->irq);
    Z80SetIRQ(false);
    if (!_RunTo(zx.frame)) return;
    VIDEndFrame();
    TAPFrame(zx.frame);
    AUDEndFrame();
    base += zx.frame;us = base * 1000000 / zx.type->clock;at -= zx.frame;
    zx.frames++;
    JOYUpdate();KEYUpdate();
    DSKUpdate();PRNUpdate();
}

void ZXSetFrameTime(int time) { at = (time >= 0 && time < zx.frame) ? time : 0; }

#ifdef CPU_DEBUGGER
/**
 * @brief      The debugger's four lines about the machine.
 */
static void _Information(int line,char *buffer) {
    static const char *format[4] = { "T\t%d\tLN\t%d","7FF\t%02X\t1FF\t%02X","FE\t%02X\tLK\t%d","AY\t%02X\tTP\t%d%%" };
    const int t = ZXTime();
    const int values[4][2] = { { t,t / zx.type->line },{ zx.p7FFD,zx.p1FFD },{ zx.pFE,zx.isLocked },{ AUDSelected(),TAPPercent() } };
    sprintf(buffer,format[line],values[line][0],values[line][1]);
}
static uint8_t _PeekBank(int page,uint16_t offset) { return zx.ram[page * ZX_BANK + offset % ZX_BANK]; }
#endif

bool ZXInitialise(void) {
    zx.ram = FILAllocate(ZX_BANKS * ZX_BANK);nothing = FILAllocate(ZX_BANK);nowhere = FILAllocate(ZX_BANK);
    if (zx.ram == NULL || nothing == NULL || nowhere == NULL || !VIDInitialise()) return false;
    memset(nothing,0xFF,ZX_BANK);
    zx.type = MODType(nextModel);zx.frame = zx.type->line * zx.type->lines;
    #ifdef CPU_DEBUGGER
    DBGSetMachine(ZXPeek,_Information,ZXPressReset);
    DBGSetPages(_PeekBank,ZX_BANKS,0);
    #endif
    return true;
}

void ZXSetModel(int model) { nextModel = (model < 0 || model >= ZX_MODELS) ? MODEL_48K : model; }
int ZXGetModel(void) { return nextModel; }
void ZXSetTurbo(bool on) { turbo = on; }
bool ZXGetTurbo(void) { return turbo; }
void ZXSetIssue2(bool on) { isIssue2 = on; }
bool ZXGetIssue2(void) { return isIssue2; }

/**
 * @brief      Give the Z80 as much as there is time for.
 */
void ZXAdjustTurbo(int taken,int most) {
    if (!turbo || taken <= 0) return;
    const int could = (int)((int64_t)turboRate * most / taken);
    int next = (could > turboRate) ? turboRate + 1 : (could < turboRate) ? could : turboRate;
    turboRate = (next < 1) ? 1 : (next > TURBO_MOST) ? TURBO_MOST : next;
}

void ZXPressReset(void) {
    zx.p7FFD = zx.p1FFD = zx.pFE = 0;zx.isLocked = false;
    zx.screen = zx.ram + 5 * ZX_BANK;
    _Map();
    Z80Reset();
    AUDReset();DSKReset();
}

void ZXReset(void) {
    zx.model = nextModel;zx.type = MODType(zx.model);reciprocal = (1 << 24) / zx.type->line + 1;
    zx.frame = zx.type->line * zx.type->lines;zx.frames = 0;
    for (int i = 0;i < ZX_ROMS;i++) zx.rom[i] = (zx.type->roms[i] != NULL) ? MODROM(zx.type->roms[i]) : MODROM(zx.type->roms[0]);
    memset(zx.ram,0,ZX_BANKS * ZX_BANK);
    at = rest = 0;us = base * 1000000 / zx.type->clock;
    QCKReset();
    ZXPressReset();
    VIDRedraw();
}
