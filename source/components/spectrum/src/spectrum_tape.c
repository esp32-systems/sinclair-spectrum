// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_tape.c
//      Purpose :   Tapes : .tap, .tzx, .csw and .wav files, and recording on a .tap.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .tzx is blocks, which say how long each half of each wave is, in T-states. The other kinds are made into one as they are put
//      in. (This is the Spectrum Next emulator's, and the Amstrad CPC emulator's before that.)
//
//      The 128K's clock is 1.3% quicker than the 48K's, which the T-states are of, but they aren't made longer for it : a few files,
//      such as Ace of Aces', have waves that are only just short enough as it is, and none was found that needs it.
//      Which way up it is matters to a few loaders, such as Dark Star's. After silence the level is low, and so is the first half wave :
//      each one after that is the other way up from the last.
//
//      A Spectrum can't start or stop a tape : someone presses the keys. Here it moves while a program listens to it. That is when an
//      instruction reads port $FE again and again, with the same rows of the keyboard, and has counted one more in some register each
//      time. What waits for a key doesn't count.
//
//      When it doesn't, the tape stops at once if it is between two blocks. But if the program doesn't look at the keyboard either, it is
//      busy, and the silence there goes on to its end, as it would : Dark Star's listens for a moment, and then starts itself again.
//
//      Recording : MIC's changes are turned back into bytes, if they are as long as the ROM makes them. Each block goes on the end of the
//      tape that is in, if it is a .tap, or of saved.tap.
//

#include <string.h>
#include <stdlib.h>
#include <strings.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "archive_module.h"
#include "spectrum_module.h"

#define MOST_TAPE       (4 * 1024 * 1024)
#define MOST_WAV        (32 * 1024 * 1024)
#ifdef RUNTIME
#define SAVED           "/saved.tap"
#else
#define SAVED           "/software/sinclair-spectrum/saved.tap"
#endif
#define HEADER          (10)                                                        // A .tzx's
#define MILLISECOND     (3500)                                                      // T-states, whatever the model's clock is
#define TAPE_CLOCK      (3500000)
#define LISTENING       (60)                                                        // Counts in a frame. The ROM does about 1100
#define NEAR            (600)                                                       // T-states between two, at the most
#define QUIET_FRAMES    (2)                                                         // Then it stops, between blocks
#define QUIET_INSIDE    (120)                                                       // In one. (The ROM waits a second when it hears a leader.)
#define STOP_FRAMES     (50)                                                        // A stop, if something is still listening
#define BLANK           (200 * MILLISECOND)                                         // At the start
#define PAUSE_MS        (1000)                                                      // After each block of a .tap

typedef enum { AT_BLOCK,AT_LEADER,AT_LENGTHS,AT_DATA,AT_SAMPLES,AT_RUNS,AT_SYMBOLS,AT_PAUSE } STAGE;

static uint8_t *tape = NULL;                                                        // The whole file
static int size = 0;
static char where[FS_MAXFILENAMESIZE+1] = "";
static bool isMoving = false,isHalted = false,level = false;
static int reads = 0,quiet = 0,stopped = 0;                                         // In this frame ; frames without enough ; since a stop
static bool isLooked = false;                                                       // Port $FE has been read in this frame
static int64_t moved = 0,edge = 0;                                                  // Where the tape is, and when the level next changes
static int64_t skipped = 0;                                                         // T-states of it that were gone past
static int seen = 0;                                                                // The time in the frame that moved is for

static struct {
    STAGE stage;
    int block,next;                                                                 // Where they are in the file
    int leader,leaderLength,sync[2],syncs;                                          // Pulses still to go
    int zero,one,bits,bitsLeft,at,half;                                             // The data : at is a byte
    int pause;                                                                      // Milliseconds after it
    bool isSilent;                                                                  // The next half wave is low, whatever was before it
    int ended;                                                                      // Nothing comes next : 1 as the last half wave ends, 2 when it has
    int64_t sampleLength,over;                                                      // 65536ths of a T-state, and those left from the last
    int loopTo,loops;
    int calls,call,callFrom;                                                        // Of a list of them, which, and the block it is in
    int tables,symbolsLeft,repeat,symbol,part;                                      // A generalized block
} t;

static inline int _Word(int p) { return (p + 2 <= size) ? tape[p] | (tape[p + 1] << 8) : 0; }
static inline int _Three(int p) { return (p + 3 <= size) ? tape[p] | (tape[p + 1] << 8) | (tape[p + 2] << 16) : 0; }
static inline int _Long(int p) { return (p + 4 <= size) ? (_Three(p) | (tape[p + 3] << 24)) & 0x7FFFFFFF : 0; }

// *******************************************************************************************
//
//                                          Blocks
//
// *******************************************************************************************

static void _SetData(int at,int bytes,int usedOfLast,int zero,int one) {
    t.at = at;t.half = 0;t.zero = zero;t.one = one;
    if (at + bytes > size) bytes = size - at;
    t.bitsLeft = (bytes <= 0) ? 0 : bytes * 8 - ((usedOfLast >= 1 && usedOfLast <= 8) ? 8 - usedOfLast : 0);
    t.bits = 0;
}

static void _SetLeader(int count,int length,int sync1,int sync2) {
    t.leader = count;t.leaderLength = length;t.sync[0] = sync1;t.sync[1] = sync2;t.syncs = 0;t.stage = AT_LEADER;
}

/**
 * @brief      A generalized block has a table of symbols, each being a few lengths, for its leader, and one for its data.
 */
static bool _Generalized(int p) {
    const int leaders = _Long(p + 6),most = (p + 18 <= size) ? tape[p + 10] : 0,kinds = (p + 18 <= size) ? (tape[p + 11] ? tape[p + 11] : 256) : 0;
    t.pause = _Word(p + 4);
    t.tables = p + 18;t.part = 0;t.symbol = -1;t.repeat = 0;
    t.symbolsLeft = leaders;
    t.at = t.tables + ((leaders > 0) ? kinds * (most * 2 + 1) : 0);
    t.stage = AT_SYMBOLS;t.half = 0;
    return true;
}

/**
 * @brief      Where the block after one is.
 */
static int _After(int p) {
    const int d = p + 1,first = (d < size) ? tape[d] : 0;
    switch (tape[p]) {
        case 0x10:                      return d + 4 + _Word(d + 2);
        case 0x11:                      return d + 18 + _Three(d + 15);
        case 0x12:                      return d + 4;
        case 0x13:                      return d + 1 + first * 2;
        case 0x14:                      return d + 10 + _Three(d + 7);
        case 0x15:                      return d + 8 + _Three(d + 5);
        case 0x16: case 0x17:           return d + _Long(d);
        case 0x20: case 0x23: case 0x24: return d + 2;
        case 0x21: case 0x30:           return d + 1 + first;
        case 0x22: case 0x25: case 0x27: return d;
        case 0x26:                      return d + 2 + _Word(d) * 2;
        case 0x28: case 0x32:           return d + 2 + _Word(d);
        case 0x31:                      return d + 2 + ((d + 1 < size) ? tape[d + 1] : 0);
        case 0x33:                      return d + 1 + first * 3;
        case 0x34:                      return d + 8;
        case 0x35:                      return d + 20 + _Long(d + 16);
        case 0x5A:                      return d + 9;                               // Two files that were joined
        default:                        return d + 4 + _Long(d);                    // 18, 19, 2A, 2B, and any new ones
    }
}

/**
 * @brief      Jumps and calls count blocks : which one this is, and where another is.
 */
static int _Number(int p) {
    int n = 0;
    for (int at = HEADER;at < p && at >= HEADER && at < size;at = _After(at)) n++;
    return n;
}
static int _Block(int n) {
    int at = HEADER;
    if (n < 0) return size;
    while (n-- > 0 && at >= HEADER && at < size) at = _After(at);
    return at;
}

static int _NextCall(void) {
    if (t.call < t.calls) return _Block(_Number(t.callFrom) + (int16_t)_Word(t.callFrom + 3 + t.call++ * 2));
    t.calls = 0;
    return _After(t.callFrom);
}

/**
 * @brief      Start the next block that makes a sound.
 *
 * @return     false if there isn't one : it is the end.
 */
static bool _StartBlock(void) {
    if (isHalted) return false;
    int backwards = 0;
    for (int tries = 0;tries < 4096;tries++) {
        const int p = t.block = t.next;
        if (p >= size) return false;
        const int d = p + 1;
        int n;
        switch (tape[p]) {
            case 0x10:                                                              // The Spectrum's own
                n = _Word(d + 2);t.pause = _Word(d);t.next = d + 4 + n;
                _SetLeader((d + 4 < size && tape[d + 4] < 128) ? 8063 : 3223,2168,667,735);_SetData(d + 4,n,8,855,1710);
                return true;
            case 0x11:                                                              // Data, at any speed
                n = _Three(d + 15);t.pause = _Word(d + 13);t.next = d + 18 + n;
                _SetLeader(_Word(d + 10),_Word(d),_Word(d + 2),_Word(d + 4));
                _SetData(d + 18,n,(d + 12 < size) ? tape[d + 12] : 8,_Word(d + 6),_Word(d + 8));
                return true;
            case 0x12:                                                              // A leader
                t.next = d + 4;t.pause = 0;_SetLeader(_Word(d + 2),_Word(d),0,0);_SetData(d,0,8,0,0);
                return true;
            case 0x13:                                                              // Lengths
                if (d >= size) return false;
                t.symbolsLeft = tape[d];t.at = d + 1;t.next = d + 1 + t.symbolsLeft * 2;t.pause = 0;t.stage = AT_LENGTHS;
                return true;
            case 0x14:                                                              // Data without a leader
                n = _Three(d + 7);t.pause = _Word(d + 5);t.next = d + 10 + n;
                _SetLeader(0,0,0,0);_SetData(d + 10,n,(d + 4 < size) ? tape[d + 4] : 8,_Word(d),_Word(d + 2));
                return true;
            case 0x15:                                                              // Samples
                n = _Three(d + 5);t.pause = _Word(d + 2);t.next = d + 8 + n;t.sampleLength = (int64_t)_Word(d) << 16;t.over = 0;
                _SetData(d + 8,n,(d + 4 < size) ? tape[d + 4] : 8,0,0);t.stage = AT_SAMPLES;
                return true;
            case 0x18:                                                              // How long each part is, in samples
                n = _Long(d);t.next = d + 4 + n;t.pause = _Word(d + 4);
                if (d + 14 > size || tape[d + 9] != 1 || _Three(d + 6) == 0) { LOG("A part of the tape is packed, and can't be read");break; }
                t.sampleLength = ((int64_t)TAPE_CLOCK << 16) / _Three(d + 6);t.over = 0;t.at = d + 14;t.stage = AT_RUNS;
                return true;
            case 0x19:
                t.next = d + 4 + _Long(d);
                if (_Generalized(d)) return true;
                break;
            case 0x20:                                                              // Silence. 0 is to stop the tape
                t.next = d + 2;t.pause = _Word(d);
                if (t.pause == 0) { isHalted = true;return false; }
                t.stage = AT_PAUSE;t.half = 0;
                return true;
            case 0x23:                                                              // A jump
                t.next = _Block(_Number(p) + (int16_t)_Word(d));
                if (t.next <= p && ++backwards > 64) return false;                  // (Round and round, with nothing in it)
                break;
            case 0x26:                                                              // Calls of some others
                t.calls = _Word(d);t.call = 0;t.callFrom = p;t.next = _NextCall();break;
            case 0x27:   t.next = (t.calls > 0) ? _NextCall() : d;break;
            case 0x2A:                                                              // Stop, in 48K mode
                t.next = d + 4;
                if (ZXIsIn48Mode()) { isHalted = true;return false; }
                break;
            case 0x24:   t.next = d + 2;t.loops = _Word(d);t.loopTo = t.next;break;
            case 0x25:   t.next = (--t.loops > 0) ? t.loopTo : d;break;
            case 0x2B:   t.next = d + 5;t.isSilent = false;if (d + 4 < size) level = !(tape[d + 4] & 1);break; // (It changes as the next one starts.)
            default:     t.next = _After(p);break;                                  // The rest say something about it, or are a choice
        }
        if (t.next < HEADER) return false;
    }
    return false;
}

static inline void _Change(void) { if (t.isSilent) t.isSilent = false; else level = !level; }
static inline int _Bit(void) {                                                      // The next, without taking it
    return (tape[t.at] >> (7 - t.bits)) & 1;
}
static inline void _TakeBit(void) { t.bitsLeft--;if (++t.bits == 8) { t.bits = 0;t.at++; } }

/**
 * @brief      The next length of a generalized block, or 0 when there are no more.
 */
static int _Symbols(bool *changes) {
    const int p = t.block + 1,mostLeader = tape[p + 10],most = tape[p + 16],kinds = tape[p + 17] ? tape[p + 17] : 256;
    while (true) {
        const int width = (t.part == 0) ? mostLeader : most;
        if (t.symbol >= 0) {
            const int table = t.tables + t.symbol * (width * 2 + 1);
            const int length = (t.half < width) ? _Word(table + 1 + t.half * 2) : 0;
            if (length > 0) {
                *changes = true;
                if (t.half == 0 && table < size) {                                  // Which way the first one goes
                    const int way = tape[table] & 3;
                    if (way == 1) *changes = false; else if (way == 2) level = true; else if (way == 3) level = false;
                }
                t.half++;
                return length;
            }
            t.symbol = -1;t.half = 0;
        }
        if (t.part == 0) {
            if (t.repeat > 0) { t.repeat--;t.symbol = t.zero;continue; }
            if (t.symbolsLeft > 0) {
                if (t.at + 3 > size) return 0;
                t.symbolsLeft--;t.zero = tape[t.at];t.repeat = _Word(t.at + 1);t.at += 3;
                continue;
            }
            t.part = 1;t.tables = t.at;t.at = t.tables + ((_Long(p + 12) > 0) ? kinds * (most * 2 + 1) : 0);t.bits = 0;t.symbolsLeft = _Long(p + 12);
            continue;
        }
        if (t.symbolsLeft == 0) return 0;
        t.symbolsLeft--;
        int wide = 0;
        while ((1 << wide) < kinds) wide++;
        t.symbol = 0;
        for (int i = 0;i < wide;i++) {
            if (t.at >= size) return 0;
            t.symbol = (t.symbol << 1) | _Bit();
            if (++t.bits == 8) { t.bits = 0;t.at++; }
        }
    }
}

/**
 * @brief      What comes next on the tape. The level is changed.
 *
 * @return     How long it lasts, in ticks. 0 at the end.
 */
static int _Next(void) {
    while (true) {
        int length = 0;
        bool changes = true;
        switch (t.stage) {
            case AT_BLOCK:
                if (!_StartBlock()) {                                               // The end, or a stop : the last half wave has to end, and then it is low.
                    if (t.ended == 2) return 0;
                    if (t.ended++ == 0) _Change(); else { level = false;t.isSilent = true; }
                    return MILLISECOND;
                }
                t.ended = 0;
                continue;
            case AT_LEADER:
                if (t.leader > 0) { t.leader--;length = t.leaderLength;break; }
                if (t.syncs < 2) { length = t.sync[t.syncs++];if (length == 0) continue;break; }
                t.stage = AT_DATA;
                continue;
            case AT_DATA:
                if (t.bitsLeft <= 0) { t.stage = AT_PAUSE;t.half = 0;continue; }
                length = _Bit() ? t.one : t.zero;
                if (t.half ^= 1) break;
                _TakeBit();
                break;
            case AT_LENGTHS:
                if (t.symbolsLeft == 0 || t.at + 2 > size) { t.stage = AT_BLOCK;continue; }
                t.symbolsLeft--;length = _Word(t.at);t.at += 2;
                break;
            case AT_SAMPLES: {
                if (t.bitsLeft <= 0) { t.stage = AT_PAUSE;t.half = 0;continue; }
                const int is = _Bit();
                int64_t most = t.over;
                while (t.bitsLeft > 0 && _Bit() == is && most < (1ll << 40)) { most += t.sampleLength;_TakeBit(); }
                length = (int)(most >> 16);t.over = most & 0xFFFF;
                level = is;changes = false;t.isSilent = false;
                break;
            }
            case AT_RUNS: {
                if (t.at >= t.next || t.at >= size) { t.stage = AT_PAUSE;t.half = 0;continue; }
                int n = tape[t.at++];
                if (n == 0) { n = _Long(t.at);t.at += 4; }
                _Change();
                const int64_t most = n * t.sampleLength + t.over;
                t.over = most & 0xFFFF;
                if (most >> 16 == 0) continue;
                return (most >> 16 > 0x10000000) ? 0x10000000 : (int)(most >> 16);
            }
            case AT_SYMBOLS:
                t.isSilent = false;length = _Symbols(&changes);                     // (They say themselves.)
                if (length == 0) { t.stage = AT_PAUSE;t.half = 0;continue; }
                break;
            case AT_PAUSE:                                                          // The last half wave has to end, and then it is low.
                if (t.pause == 0) { t.stage = AT_BLOCK;continue; }
                if (t.half == 0) { t.half = 1;_Change();return MILLISECOND; }
                t.stage = AT_BLOCK;t.ended = 2;level = false;t.isSilent = true;
                return t.pause * MILLISECOND;
        }
        if (length == 0) continue;
        if (changes) _Change();
        return length;
    }
}

// *******************************************************************************************
//
//                                         Listening
//
// *******************************************************************************************

static void KEEPINRAM(_Run)(int now) {
    if (now > seen) { moved += now - seen;seen = now; }
    while (edge <= moved) {
        const int length = _Next();
        if (length == 0) { edge = moved + MILLISECOND;return; }                     // The end, or a stop
        edge += length;
    }
}

//
//      Recording. A leader is at least so many half waves of 2168, then there are two short ones, and two for each bit.
//
#define LEADERS         (250)                                                       // Half waves
#define IS_LEADER(n)    ((n) > 1800 && (n) < 2600)
#define IS_SYNC(n)      ((n) > 300 && (n) < 1000)
#define LONGEST         (4000)                                                      // Then it has ended
#define ONE             (2565)                                                      // Two half waves of more than this are a 1

static uint8_t *block = NULL;                                                       // Its length, and then what has been recorded
static int blockBits = 0,leaders = 0,first = 0;
static enum { REC_LEADER,REC_SYNC,REC_DATA } recording = REC_LEADER;
static bool isRecording = false;
static int lastEdge = 0;                                                            // In this frame, or before it
static bool _AddBlock(const uint8_t *data,int length);

static void _EndBlock(void) {
    const int length = blockBits / 8;
    if (recording == REC_DATA && length > 1) {
        block[0] = length;block[1] = length >> 8;
        if (!_AddBlock(block,length + 2)) LOG("The recording can't be written");
    }
    recording = REC_LEADER;leaders = blockBits = first = 0;isRecording = false;
}

void KEEPINRAM(TAPWrite)(bool isHigh,int time) {
    const int n = time - lastEdge;
    lastEdge = time;
    if (n > LONGEST) { _EndBlock();return; }
    switch (recording) {
        case REC_LEADER:
            leaders = IS_LEADER(n) ? leaders + 1 : 0;
            if (leaders < LEADERS) return;
            if (block == NULL) block = FILAllocate(0x10002);
            if (block == NULL) return;
            recording = REC_SYNC;isRecording = true;
            return;
        case REC_SYNC:
            if (IS_LEADER(n)) return;
            if (!IS_SYNC(n)) { _EndBlock();return; }
            if (++first == 2) { recording = REC_DATA;first = 0; }
            return;
        case REC_DATA:
            if (first == 0) { first = n;return; }
            if (blockBits < 0xFFFF * 8) { uint8_t *p = &block[2 + blockBits / 8];*p = (*p << 1) | (first + n > ONE);blockBits++; }
            first = 0;
            return;
    }
}

static void _EndRecording(int frame) {                                              // A frame has ended
    lastEdge -= frame;
    if (lastEdge < -LONGEST * 100) lastEdge = -LONGEST * 100;
    if (isRecording && lastEdge < -LONGEST * 2) _EndBlock();
}

static uint8_t lastRows = 0,last[6];                                                // At the last read : what was read, B C D E H and L,
static int lastTime = 0;                                                            // and when

/**
 * @brief      Is this a program that is listening ? See the start of this file.
 */
static void KEEPINRAM(_Listen)(uint8_t rows,int time) {
    const uint8_t now[6] = { z80.bc.b.h,z80.bc.b.l,z80.de.b.h,z80.de.b.l,z80.hl.b.h,z80.hl.b.l };
    bool hasCounted = false;
    for (int i = 0;i < 6;i++) { const uint8_t by = now[i] - last[i];hasCounted |= by == 1 || by == 0xFF;last[i] = now[i]; }
    const int since = time - lastTime;
    if (hasCounted && rows == lastRows && since > 0 && since < NEAR) reads++;
    lastRows = rows;lastTime = time;
}

int KEEPINRAM(TAPRead)(uint8_t rows,int time) {
    if (tape == NULL) return -1;
    isLooked = true;
    _Listen(rows,time);
    if (!isMoving) return -1;
    _Run(time);
    AUDTape(level,time);
    return level;
}

// *******************************************************************************************
//
//                              For spectrum_quick.c, just after TAPRead()
//
// *******************************************************************************************

#define ENOUGH          (2140 * 2168)                                               // T-states of a leader : it waits a second, then counts 512
#define LEFT            (16)                                                        // Half waves that are left for it to hear
#define MOST_PAUSES     (64)

int KEEPINRAM(TAPEdge)(void) { return seen + (int)(edge - moved); }

void KEEPINRAM(TAPPassed)(int times,bool hasCounted,int time) {
    const uint8_t now[6] = { z80.bc.b.h,z80.bc.b.l,z80.de.b.h,z80.de.b.l,z80.hl.b.h,z80.hl.b.l };
    if (hasCounted) reads += times;
    for (int i = 0;i < 6;i++) last[i] = now[i];
    lastTime = time;
}

/**
 * @brief      Go past the silence, and nearly all of the leader after it.
 *
 * @return     false if there isn't one that the ROM would hear. The silence may have gone.
 */
bool TAPSkipToLeader(void) {
    if (!isMoving) return false;
    for (int i = 0;i < MOST_PAUSES && (t.stage == AT_BLOCK || t.stage == AT_PAUSE);i++) {
        const int length = _Next();
        skipped += edge - moved;edge = moved + (length ? length : MILLISECOND);
        if (length == 0) return false;
    }
    if (t.stage != AT_LEADER || !IS_LEADER(t.leaderLength) || (int64_t)t.leader * t.leaderLength < ENOUGH) return false;
    const int left = LEFT + (t.leader & 1);
    skipped += edge - moved + (int64_t)(t.leader - left - 1) * t.leaderLength;
    t.leader = left;                                                                // (Which way up the data is stays as it was.)
    edge = moved + t.leaderLength;
    return true;
}

/**
 * @brief      What the ROM is about to read, if it has just heard the start of a byte, and the waves are of lengths that it can.
 *
 * @param[out] count  How many can be skipped. There is always one more after them
 */
const uint8_t *TAPBytes(int *count) {
    const bool isSlow = t.zero >= 600 && t.zero <= 1100 && t.one >= 1300 && t.one <= 2600; // (It says 1 from about 2400, for the two halves.)
    if (!isMoving || t.stage != AT_DATA || !isSlow || t.half != 1 || t.bits != 0) return NULL;
    *count = t.bitsLeft / 8 - 1;
    return tape + t.at;
}

void TAPSkipBytes(int count) {
    const int was = _Bit() ? t.one : t.zero;
    for (int i = 0;i < count;i++) {
        const int ones = __builtin_popcount(tape[t.at + i]);
        skipped += 2 * (ones * t.one + (8 - ones) * t.zero);
    }
    t.at += count;t.bitsLeft -= count * 8;
    edge += (_Bit() ? t.one : t.zero) - was;                                        // It is as far into the first bit of another
}

/**
 * @brief      Hold the tape for what is left of a frame, after all of those that were gone past.
 *
 * @return     How long that is. If the Z80 waits for it too, it goes on at the same place in a frame as if nothing was gone past.
 */
int TAPHoldBack(int frame) {
    const int held = (int)(skipped % frame);
    skipped = 0;edge += held;
    return held;
}

/**
 * @brief      A frame has ended.
 */
void TAPFrame(int frame) {
    _EndRecording(frame);
    if (tape == NULL) return;
    if (isMoving) { _Run(frame);seen -= frame; }
    quiet = (reads >= LISTENING) ? 0 : quiet + 1;reads = 0;
    if (!isMoving && quiet == 0) { isMoving = true;seen = ZXTime() - frame;if (seen < 0) seen = 0; }
    const bool isBetween = t.stage == AT_BLOCK || t.stage == AT_PAUSE;
    stopped = isHalted ? stopped + 1 : 0;
    if (stopped > STOP_FRAMES) isHalted = false;                                    // Someone presses PLAY again
    const bool isSilent = isBetween && !isLooked && edge - moved > frame;
    isLooked = false;
    if (isMoving && !isSilent && quiet >= (isBetween ? QUIET_FRAMES : QUIET_INSIDE)) { isMoving = isHalted = false;AUDTape(false,frame); }
}

bool TAPIsMoving(void) { return isRecording || (isMoving && !(t.stage == AT_BLOCK && (t.next >= size || isHalted))); }

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

const char *TAPWhere(void) { return where; }
int TAPPercent(void) { return (tape == NULL || size <= HEADER) ? 0 : (int)((int64_t)((t.stage == AT_BLOCK) ? t.next : t.block) * 100 / size); }

void TAPRewind(void) {
    memset(&t,0,sizeof(t));t.block = t.next = HEADER;t.ended = 2;t.isSilent = true;
    moved = 0;edge = BLANK;level = isHalted = isMoving = false;quiet = QUIET_FRAMES;reads = 0;
}

static const uint8_t start[HEADER] = { 'Z','X','T','a','p','e','!',0x1A,1,20 };

/**
 * @brief      Make a .tap, which is each block's length and then its bytes, into a .tzx.
 *
 * @param      to    Where to, or NULL to only look
 *
 * @return     How long it is, or 0 if it isn't one.
 */
static int _FromTap(const uint8_t *data,int bytes,uint8_t *to) {
    int n = HEADER;
    if (to != NULL) memcpy(to,start,HEADER);
    for (int p = 0;p < bytes;) {
        const int length = (p + 2 <= bytes) ? data[p] | (data[p + 1] << 8) : 0;
        if (length == 0 || p + 2 + length > bytes) return (n > HEADER && p > bytes / 2) ? n : 0;    // (Some have rubbish at the end.)
        if (to != NULL) { to[n] = 0x10;to[n + 1] = PAUSE_MS & 0xFF;to[n + 2] = PAUSE_MS >> 8;memcpy(to + n + 3,data + p,length + 2); }
        n += length + 5;p += length + 2;
    }
    return (n > HEADER) ? n : 0;
}

static bool _IsType(const char *name,const char *is) { const char *type = strrchr(name,'.');return type != NULL && strcasecmp(type,is) == 0; }
static inline int _WordAt(const uint8_t *p) { return p[0] | (p[1] << 8); }
static inline uint32_t _LongAt(const uint8_t *p) { return _WordAt(p) | ((uint32_t)_WordAt(p + 2) << 16); }

#define RUNS_START      (HEADER + 15)                                               // Where a block of runs starts, after its own header

/**
 * @brief      Make a tape of one block of runs, with room for so many bytes of them.
 */
static uint8_t *_StartRuns(int rate,int room) {
    uint8_t *to = FILAllocate(RUNS_START + room);
    if (to == NULL) return NULL;
    memset(to,0,RUNS_START);memcpy(to,start,HEADER);
    to[HEADER] = 0x18;
    for (int i = 0;i < 3;i++) to[HEADER + 7 + i] = rate >> (i * 8);
    to[HEADER + 10] = 1;
    return to;
}
static int _EndRuns(uint8_t *to,int bytes) {
    for (int i = 0;i < 4;i++) to[HEADER + 1 + i] = (uint32_t)(bytes + 10) >> (i * 8);
    return RUNS_START + bytes;
}

/**
 * @brief      A .csw has runs already, which may be packed.
 */
static uint8_t *_FromCSW(const uint8_t *data,int bytes,int *length) {
    if (bytes < 0x20 || memcmp(data,"Compressed Square Wave\x1A",23) != 0) return NULL;
    const bool isNew = data[0x17] >= 2;
    if (isNew && bytes < 0x34) return NULL;
    const int rate = isNew ? (int)_LongAt(data + 0x19) : _WordAt(data + 0x19),kind = data[isNew ? 0x21 : 0x1B];
    const int from = isNew ? 0x34 + data[0x23] : 0x20,left = bytes - from;
    if (rate <= 0 || left <= 0 || kind < 1 || kind > 2) return NULL;
    int room = left;
    if (kind == 2) {                                                                // It says how many runs there are, but not how many bytes
        const uint32_t runs = _LongAt(data + 0x1D);
        room = (runs > MOST_TAPE) ? MOST_TAPE : runs + runs / 4 + 1024;
    }
    uint8_t *to = _StartRuns(rate,room);
    if (to == NULL) return NULL;
    if (kind == 1) memcpy(to + RUNS_START,data + from,left);
    const int got = (kind == 1) ? left : ARCInflate(data + from + 2,left - 2,to + RUNS_START,room);
    if (got <= 0) { free(to);return NULL; }
    *length = _EndRuns(to,got);
    return to;
}

/**
 * @brief      A .wav : how long it is above or below the middle. It has to go a little past it, so a hiss isn't heard.
 */
static uint8_t *_FromWAV(const uint8_t *data,int bytes,int *length) {
    int channels = 0,rate = 0,bits = 0,at = 12;
    if (bytes < 44 || memcmp(data,"RIFF",4) != 0 || memcmp(data + 8,"WAVE",4) != 0) return NULL;
    while (at + 8 <= bytes && memcmp(data + at,"data",4) != 0) {
        if (memcmp(data + at,"fmt ",4) == 0 && at + 24 <= bytes) { channels = data[at + 10];rate = _LongAt(data + at + 12);bits = data[at + 22]; }
        const uint32_t n = _LongAt(data + at + 4);
        if (n > (uint32_t)bytes) return NULL;
        at += 8 + n + (n & 1);
    }
    if (at + 8 > bytes || channels < 1 || rate <= 0 || (bits != 8 && bits != 16)) return NULL;
    const int size = channels * bits / 8,count = (bytes - at - 8) / size,room = count / 2 + 1024;
    const uint8_t *p = data + at + 8 + size - channels * bits / 8;
    uint8_t *to = _StartRuns(rate,room);
    if (to == NULL) return NULL;
    int n = 0,run = 0,isHigh = 0;
    for (int i = 0;i < count && n + 5 < room;i++,p += size) {
        const int v = (bits == 8) ? p[0] - 128 : (int8_t)p[1];
        if (isHigh ? v < -6 : v > 6) {
            isHigh = !isHigh;
            if (run > 0 && run < 256) to[RUNS_START + n++] = run;
            if (run >= 256) { to[RUNS_START + n++] = 0;for (int b = 0;b < 4;b++) to[RUNS_START + n++] = run >> (b * 8); }
            run = 0;
        }
        run++;
    }
    *length = _EndRuns(to,n);
    return to;
}

/**
 * @brief      Put one in. It keeps a copy.
 *
 * @return     false if it isn't one : then what was in is still there.
 */
bool TAPInsertData(const char *name,const uint8_t *data,int bytes) {
    uint8_t *made = NULL;
    int length = 0;
    if (bytes > HEADER && memcmp(data,start,8) == 0) {
        length = bytes;made = FILAllocate(bytes);
        if (made != NULL) memcpy(made,data,bytes);
    } else if (_IsType(name,".csw")) made = _FromCSW(data,bytes,&length);
    else if (_IsType(name,".wav")) made = _FromWAV(data,bytes,&length);
    else if (_IsType(name,".tap")) {
        length = (bytes == 0) ? HEADER : _FromTap(data,bytes,NULL);                 // (Nothing has been recorded on it.)
        made = (length > 0) ? FILAllocate(length) : NULL;
        if (made != NULL) _FromTap(data,bytes,made);
    }
    if (made == NULL) return false;
    free(tape);
    tape = made;size = length;
    snprintf(where,sizeof(where),"%s",name);
    TAPRewind();
    return true;
}

bool TAPInsert(const char *name) {
    char type[FS_MAXFILENAMESIZE+1];
    int bytes = 0;
    FSOBJECTINFO info;
    if (name[0] == '\0') { free(tape);tape = NULL;size = 0;where[0] = '\0';TAPRewind();return true; }
    if (_IsType(name,".tap") && STGIsAvailable() && FSStatus((char *)name,&info) == 0 && info.size == 0) return TAPInsertData(name,NULL,0);
    uint8_t *data = FILRead(name,MOST_WAV,type,&bytes);
    const bool isIn = data != NULL && TAPInsertData(type,data,bytes);
    free(data);
    if (isIn) snprintf(where,sizeof(where),"%s",name);
    return isIn;
}

/**
 * @brief      Make an empty one's file.
 */
bool TAPCreate(const char *name) {
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    return h >= 0 && FSClose(h) >= 0;
}

/**
 * @brief      A block has been recorded. It goes at the end.
 *
 * @param[in]  data  As a .tap has it, with its length
 */
static bool _AddBlock(const uint8_t *data,int length) {
    if (!_IsType(where,".tap")) {
        FSOBJECTINFO info;
        if (!STGIsAvailable() || (FSStatus(SAVED,&info) != 0 && !TAPCreate(SAVED)) || !TAPInsert(SAVED)) return false;
        t.next = size;                                                              // At its end
    }
    uint8_t *longer = FILAllocate(size + length + 3);
    const int32_t h = (longer == NULL) ? -1 : FSOpenMode(where,FSMODE_WRITE | FSMODE_APPEND);
    if (h < 0) { free(longer);return false; }
    const bool ok = FSWrite(h,(void *)data,length) == length;
    memcpy(longer,tape,size);
    longer[size] = 0x10;longer[size + 1] = PAUSE_MS & 0xFF;longer[size + 2] = PAUSE_MS >> 8;
    memcpy(longer + size + 3,data,length);
    free(tape);
    tape = longer;size += length + 3;
    return FSClose(h) >= 0 && ok;
}

void TAPSave(void) { if (isRecording) _EndBlock(); }

/**
 * @brief      Would its first program or code go past a 16K's memory ? Only a header of the ROM's own kind says.
 */
bool TAPNeeds48K(void) {
    for (int p = HEADER,seen = 0;p >= HEADER && p + 24 <= size && seen < 8;p = _After(p),seen++) {
        if (tape[p] != 0x10 || _Word(p + 3) != 19 || tape[p + 5] != 0) continue;
        const int length = _Word(p + 17),from = (tape[p + 6] == 3) ? _Word(p + 19) : 23755;
        if (from + length > 0x7F00) return true;
    }
    return false;
}

/**
 * @brief      Is the first thing on it code ? LOAD "" would look for a program, and go past it.
 */
bool TAPIsCode(void) {
    for (int p = HEADER,seen = 0;p >= HEADER && p + 24 <= size && seen < 8;p = _After(p),seen++) {
        if (tape[p] == 0x10 && _Word(p + 3) == 19 && tape[p + 5] == 0) return tape[p + 6] == 3;
    }
    return false;
}

/**
 * @brief      Is it a program that was saved with no line to start at ? LOAD leaves it for somebody to type RUN.
 */
bool TAPNeedsRun(void) {
    for (int p = HEADER,seen = 0;p >= HEADER && p + 24 <= size && seen < 8;p = _After(p),seen++) {
        if (tape[p] == 0x10 && _Word(p + 3) == 19 && tape[p + 5] == 0) return tape[p + 6] == 0 && _Word(p + 19) >= 0x8000;
    }
    return false;
}
