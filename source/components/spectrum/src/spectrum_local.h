// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_local.h
//      Purpose :   What the two copies of the Z80 share.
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

uint8_t ZXIn(uint16_t port);
