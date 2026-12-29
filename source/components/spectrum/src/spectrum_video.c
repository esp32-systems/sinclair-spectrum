// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      spectrum_video.c
//      Purpose :   The picture : what the ULA reads, and when, and drawing it.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The ULA reads the picture 16 pixels at a time, two bytes of dots and their two of colours, and then leaves the memory alone for
//      4 T-states. Games change the colours between two lines, or in the middle of one. So before the Z80 writes to the picture, what
//      the ULA has read by now is copied, and before the border changes, so is that. (It changes 8 pixels at a time.)
//
//      When the frame has ended the lines that are different from the last one's go in a queue, for a task on core 1. The PC does it at
//      once. (The queue is from sam-coupe's sam_video.c.) There are three frame buffers, so the task keeps the newest of each line, and
//      which each buffer has. At the end of a frame it draws those that the buffer hasn't got, and has it shown.
//
//      The display has 352 of a line's pixels, 48 of them border on each side, and 240 lines, all three times the size.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "spectrum_module.h"
#include "spectrum_local.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define SCALE           (3)
#define DOT             (SCALE * DSP_BYTES_PER_PIXEL)                               // Bytes across the display
#define LEFT            ((DSP_WIDTH - VID_CELLS * 8 * SCALE) / 2 * DSP_BYTES_PER_PIXEL)
#define PICTURE_LINES   (192)
#define TOP             ((VID_LINES - PICTURE_LINES) / 2)                           // Border above the picture,
#define SIDE            ((VID_CELLS - VID_COLUMNS) / 2)                             // and beside it, in cells
#define CELL_TIME       (4)
#define GROUP_TIME      (8)                                                         // Two of them are read at once,
#define GROUP_DONE      (6)                                                         // in this long, and until the Z80's write is there
#define SHAPES          (32)                                                        // Pairs of colours that are kept, as dots
#define FLASH_FRAMES    (16)

typedef struct {
    uint8_t line;
    uint8_t dots[VID_CELLS],colours[VID_CELLS];                                     // Ink, and paper x 16
} ZXLINE;

static bool isDrawn = false;                                                        // This frame is
static volatile bool redraw = true;                                                 // All of it
static uint8_t (*dots)[VID_COLUMNS],(*attributes)[VID_COLUMNS];                     // What the ULA has read
static uint8_t (*border)[VID_CELLS];                                                // and what the border was
static ZXLINE *seen;                                                                // What was last queued
static int row = 0,column = 0,nextFetch = 0;                                        // Where the ULA is up to, and when it next reads
static int borderRow = 0,borderColumn = 0;                                          // and the border
static uint32_t flashes = 0;
static struct { int colours;uint8_t dots[16][DOT * 4]; } kept[SHAPES];

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
}

// *******************************************************************************************
//
//                                     What the ULA reads
//
// *******************************************************************************************

#define ADDRESS(y)      ((((y) & 0xC0) << 5) | (((y) & 7) << 8) | (((y) & 0x38) << 2))
#define COLOURS(y)      (0x1800 + ((y) >> 3) * VID_COLUMNS)

/**
 * @brief      Copy some of a line.
 */
static inline void _Fetch(int y,int from,int count) {
    memcpy(dots[y] + from,zx.screen + ADDRESS(y) + from,count);
    memcpy(attributes[y] + from,zx.screen + COLOURS(y) + from,count);
}

void KEEPINRAM(VIDScreenTo)(int time) {
    if (time < nextFetch || row >= PICTURE_LINES || !isDrawn) return;
    const int since = time - zx.type->fetch - GROUP_DONE;
    const int nowRow = since / zx.type->line,groups = since % zx.type->line / GROUP_TIME + 1;
    const int nowColumn = (groups * 2 > VID_COLUMNS) ? VID_COLUMNS : groups * 2;
    while (row < nowRow && row < PICTURE_LINES) { _Fetch(row,column,VID_COLUMNS - column);row++;column = 0; }
    if (row < PICTURE_LINES && nowColumn > column) { _Fetch(row,column,nowColumn - column);column = nowColumn; }
    if (column == VID_COLUMNS) { row++;column = 0; }
    nextFetch = zx.type->fetch + GROUP_DONE + row * zx.type->line + column / 2 * GROUP_TIME;
}

/**
 * @brief      The colour changes at the start of a cell.
 */
void KEEPINRAM(VIDBorderTo)(int time) {
    if (!isDrawn) return;
    const int since = time - (zx.type->border - TOP * zx.type->line - SIDE * CELL_TIME);
    if (since <= 0) return;
    const int nowRow = since / zx.type->line,cell = since % zx.type->line / CELL_TIME,nowColumn = (cell > VID_CELLS) ? VID_CELLS : cell;
    const int colour = zx.pFE & 7;
    while (borderRow < nowRow && borderRow < VID_LINES) { memset(border[borderRow] + borderColumn,colour,VID_CELLS - borderColumn);borderRow++;borderColumn = 0; }
    if (borderRow < VID_LINES && nowColumn > borderColumn) { memset(border[borderRow] + borderColumn,colour,nowColumn - borderColumn);borderColumn = nowColumn; }
}

/**
 * @brief      What is on the ULA's bus.
 */
int KEEPINRAM(VIDFetched)(int time) {
    const int since = time - zx.type->fetch,y = since / zx.type->line,x = since % zx.type->line;
    if (since < 0 || y >= PICTURE_LINES || x >= VID_COLUMNS * CELL_TIME || (x & 7) >= 4) return -1;
    const int c = x / GROUP_TIME * 2 + ((x >> 1) & 1);
    return zx.screen[((x & 1) ? COLOURS(y) : ADDRESS(y)) + c];
}

// *******************************************************************************************
//
//                                          A line
//
// *******************************************************************************************

/**
 * @return     Four dots of each value, in these colours
 */
static uint8_t (*KEEPINRAM(_Shapes)(int colours))[DOT * 4] {
    const int n = (colours ^ (colours >> 4) ^ (colours >> 3 & 16)) & (SHAPES - 1);
    if (kept[n].colours == colours) return kept[n].dots;
    kept[n].colours = colours;
    for (int bits = 0;bits < 16;bits++) {
        uint8_t *p = kept[n].dots[bits];
        for (int i = 0;i < 4 * SCALE;i++) {
            const int c = (bits & (8 >> (i / SCALE))) ? colours & 15 : colours >> 4;
            const int level = (c & 8) ? 0xFF : 0xD7;
            *p++ = (c & 1) ? level : 0;*p++ = (c & 4) ? level : 0;*p++ = (c & 2) ? level : 0; // Blue, green, red
        }
    }
    return kept[n].dots;
}

static void KEEPINRAM(_Draw)(const ZXLINE *l) {
    uint8_t *buffer = DSPRowBuffer(),*to = buffer + LEFT;
    for (int x = 0;x < VID_CELLS;x++,to += DOT * 8) {
        uint8_t (*shapes)[DOT * 4] = _Shapes(l->colours[x]);
        memcpy(to,shapes[l->dots[x] >> 4],DOT * 4);memcpy(to + DOT * 4,shapes[l->dots[x] & 15],DOT * 4);
    }
    DSPRowOutput(buffer,LEFT,to - buffer - LEFT,l->line * SCALE,SCALE);
}

#define THE_END         (0xFF)                                                      // As a line : the frame has been queued

static ZXLINE *newest;                                                              // Of each line,
static uint32_t changes[VID_LINES];                                                 // how often it has changed,
static uint32_t has[DSP_BUFFERS][VID_LINES];                                        // and what that was when it was drawn in each

static void KEEPINRAM(_Do)(const ZXLINE *l) {
    if (l->line != THE_END) { memcpy(&newest[l->line],l,sizeof(ZXLINE));changes[l->line]++;return; }
    uint32_t *drawn = has[DSPStartFrame()];
    for (int y = 0;y < VID_LINES;y++) if (drawn[y] != changes[y]) { _Draw(&newest[y]);drawn[y] = changes[y]; }
    DSPShowFrame();
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
static ZXLINE *_NextJob(void) { static ZXLINE job;return &job; }
static void _SendJob(const ZXLINE *l) { _Do(l); }
static void _Wake(void) { }
bool VIDReady(void) { return true; }
void VIDFlush(void) { }

#else

#define JOBS            (512)                                                       // More than a frame, and a power of 2
#define MOST_LEFT       (32)                                                        // Of the last frame, for another to be drawn
#define WAKE_AT         (8)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static ZXLINE *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

/**
 * @return     Room for a line, once there is some
 */
static ZXLINE *KEEPINRAM(_NextJob)(void) {
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    return &jobs[added % JOBS];
}

static void KEEPINRAM(_SendJob)(const ZXLINE *l) {
    SET(added,added + 1);
    if (added - GET(taken) >= WAKE_AT) _Wake();
}

bool KEEPINRAM(VIDReady)(void) { return added - GET(taken) < MOST_LEFT && !DSPIsWaiting(); }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (GET(taken) != added) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(ZXLINE));
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

// *******************************************************************************************
//
//                                          A frame
//
// *******************************************************************************************

bool VIDInitialise(void) {
    dots = _Allocate(PICTURE_LINES * VID_COLUMNS);attributes = _Allocate(PICTURE_LINES * VID_COLUMNS);
    border = _Allocate(VID_LINES * VID_CELLS);seen = _Allocate(VID_LINES * sizeof(ZXLINE));newest = _Allocate(VID_LINES * sizeof(ZXLINE));
    for (int i = 0;i < SHAPES;i++) kept[i].colours = -1;
    return dots != NULL && attributes != NULL && border != NULL && seen != NULL && newest != NULL && _QueueInitialise();
}

void VIDRedraw(void) { redraw = true; }

void KEEPINRAM(VIDStartFrame)(bool draw) {
    isDrawn = draw;
    row = column = borderRow = borderColumn = 0;
    nextFetch = zx.type->fetch + GROUP_DONE;
    flashes++;
}

/**
 * @brief      Queue the lines that have changed.
 */
void KEEPINRAM(VIDEndFrame)(void) {
    static uint8_t swapped[256],plain[256];                                         // An attribute's ink and paper, when it is flashing and not
    if (!isDrawn) return;
    if (plain[0xFF] == 0) for (int i = 0;i < 256;i++) {
        const int bright = (i & 0x40) ? 8 : 0,ink = (i & 7) | bright,paper = ((i >> 3) & 7) | bright;
        plain[i] = ink | (paper << 4);swapped[i] = (i & 0x80) ? paper | (ink << 4) : plain[i];
    }
    VIDScreenTo(zx.frame + zx.type->line);VIDBorderTo(zx.frame + zx.type->line);
    const uint8_t *colours = (flashes & FLASH_FRAMES) ? swapped : plain;
    const bool all = redraw;
    redraw = false;
    for (int y = 0;y < VID_LINES;y++) {
        ZXLINE *l = _NextJob();
        const int py = y - TOP;
        l->line = y;
        memset(l->dots,0,VID_CELLS);
        for (int x = 0;x < VID_CELLS;x++) l->colours[x] = border[y][x] << 4;
        if (py >= 0 && py < PICTURE_LINES) {
            memcpy(l->dots + SIDE,dots[py],VID_COLUMNS);
            for (int x = 0;x < VID_COLUMNS;x++) l->colours[SIDE + x] = colours[attributes[py][x]];
        }
        if (!all && memcmp(l,&seen[y],sizeof(ZXLINE)) == 0) continue;
        memcpy(&seen[y],l,sizeof(ZXLINE));
        _SendJob(l);
    }
    ZXLINE *end = _NextJob();
    end->line = THE_END;
    _SendJob(end);
    _Wake();
}

/**
 * @brief      What a row says, as well as it can be read : in the letters that BASIC is using, or in reverse, or the ROM's.
 */
void VIDText(int line,char *text) {
    const uint8_t *rom = MODROM("48.rom") + 0x3D00 - ' ' * 8;
    const uint16_t chars = ZXPeek(23606) | (ZXPeek(23607) << 8);
    for (int x = 0;x < VID_COLUMNS;x++) {
        uint8_t cell[8];
        for (int i = 0;i < 8;i++) cell[i] = zx.screen[ADDRESS(line * 8 + i) + x];
        text[x] = '.';
        for (int c = 0x20;c < 0x80 && text[x] == '.';c++) for (int set = 0;set < 2;set++) {
            bool same = true,opposite = true;
            for (int i = 0;i < 8;i++) {
                const uint8_t is = set ? ZXPeek(chars + c * 8 + i) : rom[c * 8 + i];
                same &= is == cell[i];opposite &= is == (cell[i] ^ 0xFF);
            }
            if (same || opposite) { text[x] = (c == 0x60) ? '#' : (c == 0x7F) ? '@' : c;break; } // The pound and copyright signs
        }
    }
    text[VID_COLUMNS] = '\0';
}
