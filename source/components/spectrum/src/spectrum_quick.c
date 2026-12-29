// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_quick.c
//      Purpose :   Tapes, without waiting for them.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program that loads waits for the level to change, nearly all of the time. When it has read the level the Z80 stops, just after
//      its IN, and this looks at what it is doing :
//
//      The ROM's LD-BYTES, wherever it was called from, is looking for a leader : the tape goes on to the end of the next one, and it is
//      as if it had heard all of it. At the start of a byte of the block, all of them but the last are put into memory, or
//      compared with it. The ROM itself does the first byte, the last, the check byte, and anything that doesn't match, so what it
//      leaves in the registers, and what it does if something is wrong, are its own. The tape is then where it would have been. The
//      Z80 and the tape both wait for the odd part of a frame, so that the next interrupt comes at the same place in the program too.
//
//      Any other loop that only counts and reads the level, whoever wrote it and wherever it is : it is followed once, to see what it
//      does and how long it takes. Then it is as if it had gone round until the level changes. The counter, R and the time,
//      with the ULA's waits, are what they would have been, so a loader can't tell.
//

#include "common_module.h"
#include "spectrum_module.h"
#include "spectrum_local.h"

#define WORTHWHILE      (100)                                                       // T-states until it changes
#define MOST_REFUSED    (8)                                                         // Times in a frame that it isn't something known
#define MOST_STEPS      (32)                                                        // Instructions in a loop
#define MOST_PARTS      (96)

#define LD_BYTES        (0x0556)                                                    // In the 48K's ROM, where it starts,
#define LD_BYTES_END    (0x0605)                                                    // and ends
#define LD_BYTES_HASH   (0x3128CFE0)
#define LD_START_EDGE   (0x056F)                                                    // After its call for the first half wave
#define LD_LEADER       (0x0580)
#define LD_BIT_EDGE     (0x05CD)                                                    // After the call for a bit,
#define LD_EDGE_HALF    (0x05E6)                                                    // and half way through that
#define LD_SAMPLED      (0x05F3)                                                    // It has just read the level.
#define LEADER_COUNT    (0xFA)                                                      // It counts pairs of half waves up to 256.

static const uint8_t *known = NULL;                                                 // The ROM that was looked at, and if it is that one
static bool isKnown48 = false;
static int refused = 0;
static int waits = 0;                                                               // T-states until it goes on

void QCKReset(void) { known = NULL;waits = 0; }
int KEEPINRAM(QCKWaits)(void) { const int time = waits;waits = 0;return time; }
void KEEPINRAM(QCKNewFrame)(void) { refused = 0; }
bool KEEPINRAM(QCKIsWanted)(int time) { return refused < MOST_REFUSED && TAPEdge() - time > WORTHWHILE; }

static inline uint8_t _Read(uint16_t a) { return zxRead[a / ZX_BANK][a % ZX_BANK]; }
static uint16_t _ReadWord(uint16_t a) { return _Read(a) | (_Read(a + 1) << 8); }

// *******************************************************************************************
//
//                                      The ROM's loader
//
// *******************************************************************************************

static bool _Is48ROM(void) {
    if (known == zxRead[0]) return isKnown48;
    uint32_t hash = 0x811C9DC5;
    for (int a = LD_BYTES;a < LD_BYTES_END;a++) hash = (hash ^ _Read(a)) * 0x01000193;
    known = zxRead[0];isKnown48 = hash == LD_BYTES_HASH;
    if (zx.ram <= known && known < zx.ram + ZX_BANKS * ZX_BANK) known = NULL;       // (RAM can change.)
    return isKnown48;
}

/**
 * @brief      It is looking for a leader. Make it as if it has nearly come to the end of one.
 */
static bool _Leader(int time) {
    if (!TAPSkipToLeader()) return false;
    const bool level = TAPRead(0xFF,time) > 0;
    if (((z80.bc.b.l & 0x20) != 0) != level) z80.bc.b.l ^= 0xFF;                    // C is the level, and the border, which change together.
    z80.hl.w = LEADER_COUNT << 8;
    z80.sp.w += 2;z80.pc = LD_LEADER;
    return true;
}

/**
 * @brief      It has started a byte. Do this one, and those after, as far as the last.
 */
static bool _Bytes(int time) {
    const int sp = z80.sp.w,wanted = z80.de.w - 1;
    const bool isLoad = (z80.af_.b.l & 1) != 0,isPastFlag = (z80.af_.b.l & 0x40) != 0;
    int count,done = 0;
    const uint8_t *from = TAPBytes(&count);
    if (from == NULL || !isPastFlag || z80.de.w < 2) return false;
    if (count > wanted) count = wanted;
    const uint16_t returns[2] = { _ReadWord(sp),_ReadWord(sp + 2) };
    VIDScreenTo(time);
    for (;done < count;done++,z80.ix.w++) {
        if (isLoad) ZXPoke(z80.ix.w,from[done]); else if (ZXPeek(z80.ix.w) != from[done]) break;
        z80.hl.b.h ^= from[done];
    }
    if (done <= 0) return false;
    z80.de.w -= done;
    if (!isLoad) { z80.af_.b.h = 0;z80.af_.b.l = 0x44; }                            // They were the same.
    for (int i = 0;i < 4;i++) ZXPoke(sp + i,returns[i / 2] >> ((i & 1) * 8));       // (It may have loaded over the stack : its calls are made again.)
    TAPSkipBytes(done);
    return true;
}

// *******************************************************************************************
//
//                                      Any other loop
//
// *******************************************************************************************

typedef struct {
    int length;
    bool waits;                                                                     // The ULA may hold up the start of it
} PART;

typedef struct {
    uint8_t r[8];                                                                   // B C D E H L, nothing, A
    bool isCarry,isZero;
    int used;                                                                       // Registers that matter, a bit for each
    int fetches;                                                                    // How much R changes
    int parts;
    PART part[MOST_PARTS];
} LOOP;

static void KEEPINRAM(_Add)(LOOP *l,int length,bool waits) {
    if (!waits && l->parts > 0) { l->part[l->parts - 1].length += length;return; }
    l->part[l->parts].length = length;l->part[l->parts++].waits = waits;
}

static void KEEPINRAM(_AddIdle)(LOOP *l,uint16_t address,int length) {              // The Z80 is busy
    if (!zxIsContended[address / ZX_BANK] || (zx.type->has & HAS_PLUS3)) { _Add(l,length,false);return; }
    for (int i = 0;i < length;i++) _Add(l,1,true);
}

static uint8_t KEEPINRAM(_Fetch)(LOOP *l,uint16_t a,int length) { _Add(l,length,zxIsContended[a / ZX_BANK]);return _Read(a); }

/**
 * @brief      Follow what it does after an IN, as far as that again.
 *
 * @return     false if it doesn't get there, or if it does anything but count and look at the level.
 */
static bool KEEPINRAM(_Follow)(LOOP *l,const uint16_t start) {
    uint16_t pc = start + 2;
    uint8_t *a = &l->r[7];
    for (int step = 0;step < MOST_STEPS && l->parts < MOST_PARTS - 16;step++) {
        if (pc == start) return true;
        const uint8_t op = _Fetch(l,pc++,4);
        const int to = (op >> 3) & 7,from = op & 7;
        l->fetches++;
        const bool holds = (((op >> 4) & 1) ? l->isCarry : l->isZero) == ((op >> 3) & 1); // NZ, Z, NC or C, in some of them
        switch (op) {
            case 0x00: continue;
            case 0x07: l->isCarry = *a >> 7;*a = (*a << 1) | l->isCarry;continue;
            case 0x0F: l->isCarry = *a & 1;*a = (*a >> 1) | (l->isCarry << 7);continue;
            case 0x17: { const bool c = l->isCarry;l->isCarry = *a >> 7;*a = (*a << 1) | c;continue; }
            case 0x1F: { const bool c = l->isCarry;l->isCarry = *a & 1;*a = (*a >> 1) | (c << 7);continue; }
            case 0x2F: *a ^= 0xFF;continue;
            case 0x37: l->isCarry = true;continue;
            case 0x3F: l->isCarry = !l->isCarry;continue;
            case 0x18: case 0x20: case 0x28: case 0x30: case 0x38: {                // JR
                const int8_t by = _Fetch(l,pc++,3);
                if (op == 0x18 || (((op & 0x10) ? l->isCarry : l->isZero) == ((op >> 3) & 1))) { _AddIdle(l,pc - 1,5);pc += by; }
                continue;
            }
            case 0xC3: case 0xC2: case 0xCA: case 0xD2: case 0xDA: {                // JP
                const uint8_t low = _Fetch(l,pc,3);
                const uint16_t where = low | (_Fetch(l,pc + 1,3) << 8);
                pc = (op == 0xC3 || holds) ? where : pc + 2;
                continue;
            }
            case 0xC0: case 0xC8: case 0xD0: case 0xD8:                             // RET, if it doesn't
                if (holds) return false;
                _AddIdle(l,(z80.i << 8) | (z80.r & 0x7F),1);
                continue;
            case 0xCB: {                                                            // BIT
                const uint8_t bit = _Fetch(l,pc++,4);
                if (bit < 0x40 || bit > 0x7F || (bit & 7) == 6) return false;
                l->fetches++;l->used |= 1 << (bit & 7);
                l->isZero = (l->r[bit & 7] & (1 << ((bit >> 3) & 7))) == 0;
                continue;
            }
        }
        if (op < 0x40) {
            if (to == 6) return false;
            if (from == 4) { l->isZero = ++l->r[to] == 0;continue; }                // INC
            if (from == 5) { l->isZero = --l->r[to] == 0;continue; }                // DEC
            if (from != 6) return false;
            l->r[to] = _Fetch(l,pc++,3);                                            // LD, with a number
            continue;
        }
        const bool isNumber = op >= 0xC0;
        if (isNumber ? from != 6 : from == 6) return false;
        if (op < 0x80 && to == 6) return false;
        const uint8_t d = isNumber ? _Fetch(l,pc++,3) : l->r[from];
        if (!isNumber) l->used |= 1 << from;
        if (op < 0x80) { l->r[to] = d;continue; }                                   // LD
        if (to < 4) return false;
        if (to == 7) { l->isCarry = *a < d;l->isZero = *a == d;continue; }          // CP
        *a = (to == 4) ? *a & d : (to == 5) ? *a ^ d : *a | d;                      // AND, XOR and OR
        l->isCarry = false;l->isZero = *a == 0;
    }
    return false;
}

/**
 * @brief      Go round it until the level is about to change, or there is no more time, or its counter has nearly finished.
 */
static int KEEPINRAM(_Loop)(int time,const int limit) {
    static LOOP l;
    const uint16_t start = z80.pc - 2;
    uint8_t was[8] = { z80.bc.b.h,z80.bc.b.l,z80.de.b.h,z80.de.b.l,z80.hl.b.h,z80.hl.b.l,0,z80.af.b.h };
    if (_Read(start) != 0xDB || (_Read(start + 1) & 1) != 0 || (z80.irq && z80.iff1)) return -1;
    l.used = l.fetches = l.parts = 0;
    l.isCarry = z80.af.b.l & 1;l.isZero = (z80.af.b.l & 0x40) != 0;
    for (int i = 0;i < 8;i++) l.r[i] = was[i];
    const bool wasCarry = l.isCarry,wasZero = l.isZero;
    if (!_Follow(&l,start) || l.isCarry != wasCarry || l.isZero != wasZero) return -1;
    int counter = -1,most = 0x10000;
    for (int i = 0;i < 6;i++) {
        const uint8_t by = l.r[i] - was[i];
        if (by == 0) continue;
        if (counter >= 0 || (by != 1 && by != 0xFF) || (l.used & (1 << i))) return -1;
        counter = i;most = ((by == 1) ? 256 - was[i] : was[i] ? was[i] : 256) - 2;
    }
    const uint16_t port = (l.r[7] << 8) | _Read(start + 1);
    const int change = TAPEdge(),by = (counter >= 0) ? l.r[counter] - was[counter] : 0;
    const bool isSlow = zxIsContended[start / ZX_BANK] || zxIsContended[(uint16_t)(start + 1) / ZX_BANK];
    int times = 0;
    _Add(&l,4,isSlow);_Add(&l,3,isSlow);
    for (;times < most;times++) {
        int t = time;
        for (int i = 0;i < l.parts;i++) { if (l.part[i].waits) t += ZXWait(t);t += l.part[i].length; }
        t = ZXPortTime(t,port);
        if (t >= change || t + 1 >= limit) break;
        time = t + 1;
    }
    if (times == 0) return time;
    uint8_t *const registers[6] = { &z80.bc.b.h,&z80.bc.b.l,&z80.de.b.h,&z80.de.b.l,&z80.hl.b.h,&z80.hl.b.l };
    if (counter >= 0) *registers[counter] += by * times;
    z80.r += (l.fetches + 1) * times;
    TAPPassed(times,counter >= 0,time - 1);
    return time;
}

int KEEPINRAM(QCKPassOver)(int time,int limit,bool isExact) {
    if (z80.pc == LD_SAMPLED && _Is48ROM()) {
        const uint16_t caller = _ReadWord(z80.sp.w);
        const bool isDone = (caller == LD_START_EDGE && _Leader(time)) ||
                            (caller == LD_EDGE_HALF && z80.hl.b.l == 1 && _ReadWord(z80.sp.w + 2) == LD_BIT_EDGE && _Bytes(time));
        waits += TAPHoldBack(zx.frame);
        if (isDone || waits > 0) return time;                                       // (Only silence may have gone.)
    }
    const int after = isExact ? _Loop(time,limit) : -1;
    if (after < 0) { refused++;return time; }
    return after;
}
