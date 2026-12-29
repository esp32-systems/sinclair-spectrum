// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_disk.c
//      Purpose :   The disks in the +3's drives.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A disk is all in memory, and is saved a second after it was last used if it has been written to.
//

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "spectrum_module.h"

#define MOST_DATA       (1024 * 1024)
#define SAVE_AFTER      (zx.type->clock)
#define NEW_TRACKS      (40)
#define NEW_SECTORS     (9)
#define SECTOR          (512)
#define PART            (256)                                                       // The file's header, and each track's
#define NEW_TRACK       (PART + NEW_SECTORS * SECTOR)

static char where[ZX_DRIVES][FS_MAXFILENAMESIZE+1];
static int64_t lastUsed = 0;

const char *DSKWhere(int drive) { return where[drive]; }
bool DSKIsBusy(void) { return FDCIsBusy(&zx.fdc); }

static void _Save(int drive) {
    FDCDISK *d = &zx.fdc.disk[drive];
    if (d->image == NULL || !d->isChanged) return;
    d->isChanged = false;
    if (FILIsZip(where[drive])) { LOG("%s can't be written to",where[drive]);return; }
    int32_t h = STGIsAvailable() ? FSOpenMode(where[drive],FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0 && FSWrite(h,d->image,d->size) == d->size;
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    if (!ok) { LOG("Can't write to %s",where[drive]);d->isProtected = true; }
}

void DSKSave(void) { for (int i = 0;i < ZX_DRIVES;i++) _Save(i); }

/**
 * @brief      Put one in. It keeps a copy of the data. A disk from a .zip can't be written to.
 */
bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size) {
    uint8_t *image = NULL;
    _Save(drive);
    uint8_t *old = zx.fdc.disk[drive].image;
    if (name[0] != '\0') {
        image = (size > 0 && size <= MOST_DATA) ? FILAllocate(size) : NULL;
        if (image == NULL) return false;
        memcpy(image,data,size);
    }
    if (!FDCSetDisk(&zx.fdc,drive,image,image == NULL ? 0 : size)) { free(image);return false; }
    free(old);
    snprintf(where[drive],sizeof(where[drive]),"%s",name);
    if (FILIsZip(name)) zx.fdc.disk[drive].isProtected = true;
    return true;
}

bool DSKInsert(int drive,const char *name) {
    char type[FS_MAXFILENAMESIZE+1];
    int size = 0;
    if (name[0] == '\0') return DSKInsertData(drive,"",NULL,0);
    uint8_t *data = FILRead(name,MOST_DATA,type,&size);
    const bool isIn = data != NULL && DSKInsertData(drive,name,data,size);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) zx.fdc.disk[drive].isProtected = true;
    return isIn;
}

/**
 * @brief      Make an empty disk's file, as FORMAT "a:" does : 173K. (With nothing in its first sector, it is an ordinary +3 one.)
 */
bool DSKCreate(const char *name) {
    static const uint8_t order[NEW_SECTORS] = { 1,6,2,7,3,8,4,9,5 };
    uint8_t *track = malloc(NEW_TRACK);
    int32_t h = (STGIsAvailable() && track != NULL) ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    if (h < 0) { free(track);return false; }
    memset(track,0,PART);
    strcpy((char *)track,"MV - CPCEMU Disk-File\r\nDisk-Info\r\n");
    track[0x30] = NEW_TRACKS;track[0x31] = 1;track[0x32] = NEW_TRACK & 0xFF;track[0x33] = NEW_TRACK >> 8;
    bool ok = FSWrite(h,track,PART) == PART;
    for (int t = 0;t < NEW_TRACKS && ok;t++) {
        memset(track,0,PART);
        memset(track + PART,0xE5,NEW_SECTORS * SECTOR);
        strcpy((char *)track,"Track-Info\r\n");
        track[0x10] = t;track[0x14] = 2;track[0x15] = NEW_SECTORS;track[0x16] = 0x4E;track[0x17] = 0xE5;
        for (int i = 0;i < NEW_SECTORS;i++) {
            uint8_t *s = track + 0x18 + i * 8;
            s[0] = t;s[2] = order[i];s[3] = 2;
        }
        ok = FSWrite(h,track,NEW_TRACK) == NEW_TRACK;
    }
    free(track);
    return FSClose(h) >= 0 && ok;
}

void DSKReset(void) { DSKSave();FDCReset(&zx.fdc); }

void DSKUpdate(void) {
    if (FDCIsBusy(&zx.fdc)) { lastUsed = ZXNow();return; }
    if (lastUsed == 0 || ZXNow() - lastUsed < SAVE_AFTER) return;
    lastUsed = 0;
    DSKSave();
}
