// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_snapshot.c
//      Purpose :   Snapshots : .sna, .z80 and .szx files.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//          .sna        The 48K's is 27 bytes of registers and its RAM, with PC on the stack. The 128K's has PC, port 7FFD and the other
//                      banks after that
//          .z80        Three versions. The first is of a 48K. The others have a longer header, and then blocks, each a bank. Bytes that
//                      are repeated are packed : ED ED, how many, and which
//          .szx        Blocks with names, which may be packed as a .zip's files are
//
//      The machine is reset, as the right model, before one is loaded.
//

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "common_module.h"
#include "archive_module.h"
#include "spectrum_module.h"

#define SNA_48K         (27 + 3 * ZX_BANK)
#define SNA_128K        (SNA_48K + 4 + 5 * ZX_BANK)

typedef enum { NOT_ONE,SNA,Z80_FILE,SZX } KIND;

static inline int _Word(const uint8_t *p) { return p[0] | (p[1] << 8); }
static inline uint32_t _Long(const uint8_t *p) { return _Word(p) | ((uint32_t)_Word(p + 2) << 16); }

static KIND _Kind(const char *name) {
    static const char *types[] = { ".sna",".z80",".szx" };
    const char *type = strrchr(name,'.');
    for (int i = 0;i < 3 && type != NULL;i++) if (strcasecmp(type,types[i]) == 0) return SNA + i;
    return NOT_ONE;
}

bool SNAIsSnapshot(const char *name) { return _Kind(name) != NOT_ONE; }

// *******************************************************************************************
//
//                                     Which model it is of
//
// *******************************************************************************************

/**
 * @brief      The number that a .z80 has for the model means something else in version 3. Those that this hasn't got are the nearest.
 */
static int _ModelZ80(const uint8_t *d,int size) {
    if (size < 30) return -1;
    if (_Word(d + 6) != 0) return MODEL_48K;                                        // (PC : 0 if the header is longer)
    if (size < 55) return -1;
    const int hardware = d[34];
    const bool isVersion2 = _Word(d + 30) == 23,isOther = (d[37] & 0x80) != 0;      // Then a 48K is a 16K, a 128K a +2, and a +3 a +2A
    if (hardware <= (isVersion2 ? 2 : 3)) return (hardware == 2) ? -1 : isOther ? MODEL_16K : MODEL_48K; // (2 is a SAM Ram.)
    switch (hardware) {
        case 7: case 8:     return isOther ? MODEL_PLUS2A : MODEL_PLUS3;
        case 12:            return MODEL_PLUS2;
        case 13:            return MODEL_PLUS2A;
        case 14: case 15: case 128: return -1;                                      // Timex
        default:            return isOther ? MODEL_PLUS2 : MODEL_128K;
    }
}

int SNAModel(const char *name,const uint8_t *data,int size) {
    static const int8_t szx[] = { MODEL_16K,MODEL_48K,MODEL_128K,MODEL_PLUS2,MODEL_PLUS2A,MODEL_PLUS3,MODEL_PLUS3 };
    switch (_Kind(name)) {
        case SNA:       return (size == SNA_48K) ? MODEL_48K : (size == SNA_128K || size == SNA_128K + ZX_BANK) ? MODEL_128K : -1;
        case Z80_FILE:  return _ModelZ80(data,size);
        case SZX:       return (size > 8 && memcmp(data,"ZXST",4) == 0 && data[6] < sizeof(szx)) ? szx[data[6]] : -1;
        default:        return -1;
    }
}

// *******************************************************************************************
//
//                                          .sna
//
// *******************************************************************************************

static void _SetAF(Z80PAIR *p,uint8_t a,uint8_t f) { p->b.h = a;p->b.l = f; }

static bool _LoadSNA(const uint8_t *d,int size) {
    z80.i = d[0];
    Z80PAIR *pairs[] = { &z80.hl_,&z80.de_,&z80.bc_,&z80.af_,&z80.hl,&z80.de,&z80.bc,&z80.iy,&z80.ix };
    for (int i = 0;i < 9;i++) pairs[i]->w = _Word(d + 1 + i * 2);
    z80.iff1 = z80.iff2 = (d[19] & 4) != 0;
    z80.r = d[20] & 0x7F;z80.r7 = d[20] & 0x80;
    z80.af.w = _Word(d + 21);z80.sp.w = _Word(d + 23);z80.im = d[25] & 3;
    ZXOut(0xFE,d[26] & 7);
    memcpy(zx.ram + 5 * ZX_BANK,d + 27,ZX_BANK);memcpy(zx.ram + 2 * ZX_BANK,d + 27 + ZX_BANK,ZX_BANK);
    if (size == SNA_48K) {
        memcpy(zx.ram,d + 27 + 2 * ZX_BANK,ZX_BANK);
        z80.pc = ZXPeek(z80.sp.w) | (ZXPeek(z80.sp.w + 1) << 8);z80.sp.w += 2;
        return true;
    }
    const uint8_t *more = d + SNA_48K;
    const int bank = more[2] & 7;
    z80.pc = _Word(more);
    memcpy(zx.ram + bank * ZX_BANK,d + 27 + 2 * ZX_BANK,ZX_BANK);
    more += 4;
    for (int i = 0;i < ZX_BANKS && more + ZX_BANK <= d + size;i++) if (i != 2 && i != 5 && i != bank) { memcpy(zx.ram + i * ZX_BANK,more,ZX_BANK);more += ZX_BANK; }
    ZXPage(d[SNA_48K + 2],0);
    return true;
}

// *******************************************************************************************
//
//                                          .z80
//
// *******************************************************************************************

static void _Unpack(const uint8_t *from,const uint8_t *end,uint8_t *to,int size) {
    const uint8_t *last = to + size;
    while (from < end && to < last) {
        if (from + 3 < end && from[0] == 0xED && from[1] == 0xED) {
            for (int n = from[2];n > 0 && to < last;n--) *to++ = from[3];
            from += 4;
        } else *to++ = *from++;
    }
}

static bool _HasPage(const uint8_t *d,int size,int page) {
    for (int at = 32 + _Word(d + 30);at + 3 <= size;at += 3 + ((_Word(d + at) == 0xFFFF) ? ZX_BANK : _Word(d + at))) if (d[at + 2] == page) return true;
    return false;
}

static bool _LoadZ80(const uint8_t *d,int size) {
    const uint8_t *end = d + size;
    const int flags = (d[12] == 0xFF) ? 1 : d[12];
    _SetAF(&z80.af,d[0],d[1]);
    z80.bc.w = _Word(d + 2);z80.hl.w = _Word(d + 4);z80.pc = _Word(d + 6);z80.sp.w = _Word(d + 8);
    z80.i = d[10];z80.r = d[11] & 0x7F;z80.r7 = (flags & 1) << 7;
    z80.de.w = _Word(d + 13);z80.bc_.w = _Word(d + 15);z80.de_.w = _Word(d + 17);z80.hl_.w = _Word(d + 19);
    _SetAF(&z80.af_,d[21],d[22]);
    z80.iy.w = _Word(d + 23);z80.ix.w = _Word(d + 25);
    z80.iff1 = d[27] != 0;z80.iff2 = d[28] != 0;z80.im = d[29] & 3;
    ZXOut(0xFE,(flags >> 1) & 7);
    if (z80.pc != 0) {                                                              // Version 1 : 48K in one piece
        uint8_t *all = calloc(3,ZX_BANK);
        static const uint8_t banks[3] = { 5,2,0 };
        if (all == NULL) return false;
        if (flags & 0x20) _Unpack(d + 30,end,all,3 * ZX_BANK); else memcpy(all,d + 30,(size - 30 < 3 * ZX_BANK) ? size - 30 : 3 * ZX_BANK);
        for (int i = 0;i < 3;i++) memcpy(zx.ram + banks[i] * ZX_BANK,all + i * ZX_BANK,ZX_BANK);
        free(all);
        return true;
    }
    const int longer = _Word(d + 30),has = zx.type->has;
    const int first = (d[34] == 10 && _HasPage(d,size,0)) ? 0 : 3;                  // A Scorpion's may have the banks' own numbers.
    z80.pc = _Word(d + 32);
    for (const uint8_t *p = d + 32 + longer;p + 3 <= end;) {
        const int length = _Word(p),page = p[2],stored = (length == 0xFFFF) ? ZX_BANK : length;
        static const int8_t banks48[12] = { -1,-1,-1,-1,2,0,-1,-1,5,-1,-1,-1 };
        const int bank = (page >= 12) ? -1 : (has & HAS_128) ? page - first : banks48[page];
        p += 3;
        if (p + stored > end) return false;
        if (bank >= 0 && bank < ZX_BANKS) {
            if (length == 0xFFFF) memcpy(zx.ram + bank * ZX_BANK,p,ZX_BANK); else _Unpack(p,p + stored,zx.ram + bank * ZX_BANK,ZX_BANK);
        }
        p += stored;
    }
    if (has & HAS_128) {
        for (int i = 0;i < 16;i++) { AUDSelect(i);AUDWrite(d[39 + i],0); }
        AUDSelect(d[38]);
        ZXPage(d[35],(longer >= 55 && size > 86) ? d[86] : 0);
    }
    return true;
}

// *******************************************************************************************
//
//                                          .szx
//
// *******************************************************************************************

static bool _LoadSZX(const uint8_t *d,int size) {
    int port7FFD = 0,port1FFD = 0,time = 0;
    bool hasRegisters = false;
    for (int at = 8;at + 8 <= size;) {
        const uint8_t *p = d + at + 8;
        const int length = (int)(_Long(d + at + 4) & 0x7FFFFFFF);
        if (length > size - at - 8) return false;
        if (memcmp(d + at,"Z80R",4) == 0 && length >= 37) {
            Z80PAIR *pairs[] = { &z80.af,&z80.bc,&z80.de,&z80.hl,&z80.af_,&z80.bc_,&z80.de_,&z80.hl_,&z80.ix,&z80.iy,&z80.sp };
            for (int i = 0;i < 11;i++) pairs[i]->w = _Word(p + i * 2);
            z80.pc = _Word(p + 22);z80.i = p[24];z80.r = p[25] & 0x7F;z80.r7 = p[25] & 0x80;
            z80.iff1 = p[26] != 0;z80.iff2 = p[27] != 0;z80.im = p[28] & 3;
            time = _Long(p + 29);
            z80.eiDelay = (p[34] & 1) != 0;                                        // (If it had halted, PC is still at the HALT.)
            z80.wz.w = _Word(p + 35);
            hasRegisters = true;
        }
        if (memcmp(d + at,"SPCR",4) == 0 && length >= 4) { ZXOut(0xFE,(p[3] & 0xF8) | (p[0] & 7));port7FFD = p[1];port1FFD = p[2]; }
        if (memcmp(d + at,"AY\0\0",4) == 0 && length >= 18 && (zx.type->has & HAS_128)) {
            for (int i = 0;i < 16;i++) { AUDSelect(i);AUDWrite(p[2 + i],0); }
            AUDSelect(p[1]);
        }
        if (memcmp(d + at,"RAMP",4) == 0 && length >= 3 && p[2] < ZX_BANKS) {
            uint8_t *to = zx.ram + p[2] * ZX_BANK;
            if (_Word(p) & 1) { if (length < 5 || ARCInflate(p + 5,length - 5,to,ZX_BANK) != ZX_BANK) return false; } // (After zlib's two bytes)
            else if (length >= 3 + ZX_BANK) memcpy(to,p + 3,ZX_BANK); else return false;
        }
        at += 8 + length;
    }
    ZXPage(port7FFD,port1FFD);
    ZXSetFrameTime(time);
    return hasRegisters;
}

bool SNALoadData(const char *name,const uint8_t *data,int size) {
    const KIND kind = _Kind(name);
    if (SNAModel(name,data,size) < 0) return false;
    return (kind == SNA) ? _LoadSNA(data,size) : (kind == Z80_FILE) ? _LoadZ80(data,size) : _LoadSZX(data,size);
}
