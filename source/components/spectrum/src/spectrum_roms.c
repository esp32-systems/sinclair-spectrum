// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_roms.c
//      Purpose :   The models, and their ROMs.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The ROMs are Amstrad's, who let emulators have copies of them : see NOTICE. They are built in, exactly as they are in roms.
//      One on the storage, with the same name, is used instead.
//

#include <stdlib.h>
#include <string.h>
#include "spectrum_module.h"

#ifdef _WIN32
#define SECTION         ".section .rdata,\"dr\"\n"
#else
#define SECTION         ".section .rodata\n"
#endif
#define BUILT_IN(name,file) \
    __asm__(SECTION ".balign 16\n.global " #name "\n" #name ":\n.incbin \"" ROM_DIRECTORY "/" file "\"\n.text\n"); \
    extern const uint8_t name[ZX_BANK];

BUILT_IN(zxROM48,"48.rom")
BUILT_IN(zxROM128a,"128-0.rom")
BUILT_IN(zxROM128b,"128-1.rom")
BUILT_IN(zxROMPlus2a,"plus2-0.rom")
BUILT_IN(zxROMPlus2b,"plus2-1.rom")
BUILT_IN(zxROMPlus3a,"plus3-0.rom")
BUILT_IN(zxROMPlus3b,"plus3-1.rom")
BUILT_IN(zxROMPlus3c,"plus3-2.rom")
BUILT_IN(zxROMPlus3d,"plus3-3.rom")

ROMFILE zxROMs[] = {
    { "48.rom",ZX_BANK,true },{ "128-0.rom",ZX_BANK,true },{ "128-1.rom",ZX_BANK,true },{ "plus2-0.rom",ZX_BANK,true },
    { "plus2-1.rom",ZX_BANK,true },{ "plus3-0.rom",ZX_BANK,true },{ "plus3-1.rom",ZX_BANK,true },{ "plus3-2.rom",ZX_BANK,true },
    { "plus3-3.rom",ZX_BANK,true },{ NULL }
};
static const uint8_t *const builtIn[] = {                                           // In the same order
    zxROM48,zxROM128a,zxROM128b,zxROMPlus2a,zxROMPlus2b,zxROMPlus3a,zxROMPlus3b,zxROMPlus3c,zxROMPlus3d
};

const uint8_t *MODROM(const char *name) {
    for (int i = 0;zxROMs[i].name != NULL && name != NULL;i++)
        if (strcmp(zxROMs[i].name,name) == 0) return (zxROMs[i].data != NULL) ? zxROMs[i].data : builtIn[i];
    return NULL;
}

#define ULA         { 6,5,4,3,2,1,0,0 }                                             // How long until it can be used
#define GATE_ARRAY  { 1,0,7,6,5,4,3,2 }
#define FAST        (3546900)

static const ZXTYPE types[ZX_MODELS] = {
    { "16K","16k",0,1,3500000,224,312,32,14335,ULA,14338,14336,{ "48.rom" } },
    { "48K","48k",0,3,3500000,224,312,32,14335,ULA,14338,14336,{ "48.rom" } },
    { "128K","128k",HAS_128,8,FAST,228,311,36,14361,ULA,14364,14362,{ "128-0.rom","128-1.rom" } },
    { "+2","plus2",HAS_128,8,FAST,228,311,36,14361,ULA,14364,14362,{ "plus2-0.rom","plus2-1.rom" } },
    { "+2A","plus2a",HAS_128 | HAS_PLUS3,8,FAST,228,311,32,14365,GATE_ARRAY,14367,14365,
                                                                { "plus3-0.rom","plus3-1.rom","plus3-2.rom","plus3-3.rom" } },
    { "+3","plus3",HAS_128 | HAS_PLUS3 | HAS_DISKS,8,FAST,228,311,32,14365,GATE_ARRAY,14367,14365,
                                                                { "plus3-0.rom","plus3-1.rom","plus3-2.rom","plus3-3.rom" } }
};

const ZXTYPE *MODType(int model) { return &types[model]; }
const char *MODName(int model) { return types[model].name; }
const char *MODOption(int model) { return types[model].option; }
bool MODHas(int model,int what) { return (types[model].has & what) != 0; }
