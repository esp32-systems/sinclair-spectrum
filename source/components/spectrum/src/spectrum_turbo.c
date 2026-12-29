// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_turbo.c
//      Purpose :   The Z80 again, for turbo : nothing holds it up.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      On the board it is in flash, read through the cache : there isn't the internal RAM for both. The other one has to be on time.
//

#include "common_module.h"
#include "spectrum_module.h"
#include "spectrum_local.h"

static inline void _WriteMemory(uint16_t a,uint8_t d) {
    const int page = a / ZX_BANK,offset = a % ZX_BANK;
    if (zxIsShown[page] && offset < ZX_PICTURE) VIDScreenTo(ZXTime());
    zxWrite[page][offset] = d;
}

#define Z80_READ(a)         (zxRead[(uint16_t)(a) / ZX_BANK][(a) % ZX_BANK])
#define Z80_WRITE(a,d)      _WriteMemory(a,d)
#define Z80_FETCH(a)        Z80_READ(a)
#define Z80_IN(p)           ZXIn(p)
#define Z80_OUT(p,d)        ZXOut(p,d)
#define Z80_ACKNOWLEDGE()   (0xFF)
#define Z80_NAME            ZXTurboExecute
#include "z80_execute.h"
