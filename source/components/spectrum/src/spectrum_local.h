// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_local.h
//      Purpose :   What the two copies of the Z80, and spectrum_quick.c, share.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define ZX_PICTURE      (0x1B00)                                                    // Bytes, in its bank

extern uint8_t *zxRead[4],*zxWrite[4];                                              // The four pages
extern bool zxIsShown[4];                                                           // This one is the picture's

extern bool zxIsContended[4];                                                       // The ULA may hold up the Z80 in this one

uint8_t ZXIn(uint16_t port);
int ZXWait(int time);                                                               // How long the ULA holds up memory, at that time in the frame
int ZXPortTime(int time,uint16_t port);                                             // When a port is read, if using it starts at that time
//      spectrum_quick.c
void QCKReset(void);
void QCKNewFrame(void);
bool QCKIsWanted(int time);                                                         // The tape has just been read : is it worth looking at what does ?
int QCKWaits(void);                                                                 // T-states that the Z80 waits, after a skip. Then there are none
int QCKPassOver(int time,int limit,bool isExact);                                   // Pass over waiting for it, but not past the limit. The time it is then
