// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      play.c
//      Purpose :   Gets into a game by itself, and shows that the player answers.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      play <file> <model> <pictures> [seconds] [other tapes or disks ...]
//
//      The machine's own parts are linked in, without a window or any time, so a state can be copied with fork(). In each state
//      every key and joystick direction is held down, from the same moment, and what is seen is compared with what is seen if
//      nothing is. If two of them make different things move, and go on moving for as long as they are held, it is taken to be play.
//      If not, each is only tapped, and each new picture there is after that is another state to look at.
//
//      It writes four pictures side by side, all but the first of the same moment : before, nothing held, one held, the other held.
//      With PLAY_MANY=4 it goes on until it has 4 that aren't alike, and the others are <pictures>_2.ppm and so on.
//      PLAY_START has steps to take first, if it can't find the way in by itself : see _Begin().
//      With PLAY_KEYS=o/p as well it doesn't look for itself : it takes the steps, holds just those two, and also writes <pictures>_film.ppm,
//      which has the picture after each step. PLAY_HOLD is how many frames they are held for,
//      and z+x, in place of a key, is the two by turns, for running and the like. =n\\n types that, for an adventure.
//      Cells that differ from "nothing held" are marked on their left edge. Somebody has to look at them : a menu can look like play.
//
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <semaphore.h>
#include <time.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "common_module.h"
#include "spectrum_module.h"
#include "input.h"
#include "keyboard_module.h"
#include "hid_module.h"
#include "display_module.h"
#include "storage_module.h"

#define NODES           (260)
#define SCREEN          (6912)
#define PIXELS          (6144)
#define TIMES           (4)
#define DEPTH           (14)
#define HOLD            (12)                                                        // Frames between each look at it
#define TAP             (7)
#define LONGER          (30)                                                        // If a tap did nothing : some only look between the notes of a tune
#define SETTLE          (45)
#define PLAYS           (300)                                                       // This sure
#define MOST_FINDS      (8)
#define LOADING         (9000)                                                      // The most frames a part takes to load

typedef struct { const char *name;int usb,joy; } INPUT;                             // joy is as JOYSet has it
static const INPUT inputs[] = {
    { "space",0x2C },{ "enter",0x28 },{ "JOYFIRE",0,16 },{ "JOYLEFT",0,4 },{ "JOYRIGHT",0,8 },{ "JOYUP",0,1 },{ "JOYDOWN",0,2 },
    { "1",0x1E },{ "2",0x1F },{ "3",0x20 },{ "4",0x21 },{ "5",0x22 },{ "6",0x23 },{ "7",0x24 },{ "8",0x25 },{ "9",0x26 },{ "0",0x27 },
    { "o",0x12 },{ "p",0x13 },{ "q",0x14 },{ "a",0x04 },{ "z",0x1D },{ "x",0x1B },{ "m",0x10 },{ "n",0x11 },{ "s",0x16 },{ "y",0x1C },
    { "k",0x0E },{ "j",0x0D },{ "l",0x0F },{ "i",0x0C },{ "u",0x18 },{ "h",0x0B },{ "g",0x0A },{ "f",0x09 },{ "d",0x07 },{ "c",0x06 },
    { "v",0x19 },{ "b",0x05 },{ "e",0x08 },{ "r",0x15 },{ "t",0x17 },{ "w",0x1A },{ "caps",0xE1 },{ "symbol",0xE0 }
};
#define INPUTS          ((int)(sizeof(inputs) / sizeof(inputs[0])))
static const char *typed[] = { "1\n","n\n","y\n","a\n" };                           // For INPUT in BASIC
#define TYPED           (4)
#define WAITED          (INPUTS + TYPED)                                            // Only wait
#define CHANGED         (WAITED + 1)                                                // Rewind the tape, or put the next in
#define NOTHING         (CHANGED + 1)                                               // What there is at that moment if no key is pressed
#define ACTIONS         (NOTHING + 1)

typedef struct {
    sem_t go;
    int state;                                                                      // 0 not used, 1 waiting, 2 looked at
    int depth,pid;
    double worth;
    uint8_t path[DEPTH + 1];
    uint8_t screen[SCREEN];
} NODE;

typedef struct {
    sem_t done;
    int count;
    int best;                                                                       // How sure it is that it is play
    char what[400];
    uint8_t probes[INPUTS + 1][TIMES][SCREEN];
    uint8_t tapped[INPUTS][SCREEN];                                                 // If it is let go of again
    uint8_t after[ACTIONS][SCREEN];
    char text[ACTIONS][VID_ROWS][VID_COLUMNS + 1];
    uint8_t later[SCREEN];                                                          // As NOTHING, when it was tried twice
    bool isLonger[ACTIONS];
    int found;                                                                      // Those that look like play, and each unlike the others
    uint8_t finds[MOST_FINDS][SCREEN];
    NODE nodes[NODES];
} SHARED;

static SHARED *shared;
static const char *pictures;
static char **others;static int otherCount = 0,nextOther = 0;
static int me = 0,many = 1;

// *******************************************************************************************
//                          What the emulator needs from elsewhere
// *******************************************************************************************

static uint64_t clockNow = 0;
uint64_t COMClockMicroseconds(void) { return clockNow += 20000; }
bool MENKey(uint8_t code) { return false; }
void KBDSetKeyHandler(KBDKEYHANDLER handler) {}
HIDGAMEPAD *HIDReadGamepad(uint32_t player) { return NULL; }
void HIDGetMouseStatus(int32_t *x,int32_t *y,int32_t *buttons) { *buttons = 0; }
int32_t HIDGetMouseWheel(void) { return 0; }
bool HIDGetMouseMovement(int32_t *x,int32_t *y) { return false; }
bool DSPGetSync(uint64_t *at,uint32_t *period) { return false; }
int DSPStartFrame(void) { return 0; }
void DSPShowFrame(void) { }
bool DSPIsWaiting(void) { return false; }
uint8_t *DSPRowBuffer(void) { return NULL; }
void DSPRowOutput(uint8_t *row,int x,int width,int y,int rows) {}
void DSPRowOutputSpans(uint8_t *row,const uint16_t *spans,int count,int y,int rows) {}
bool STGIsAvailable(void) { return false; }
void STGLoading(void) {}
int32_t FSRead(int32_t handle,void *data,uint32_t size) { return -1; }
int32_t FSWrite(int32_t handle,void *data,uint32_t size) { return -1; }
int32_t FSClose(int32_t handle) { return -1; }
int32_t FSOpenMode(char *name,int mode) { return -1; }
int32_t FSSize(int32_t handle) { return -1; }
int32_t FSStatus(char *name,FSOBJECTINFO *info) { return -1; }

static void _Frame(void) { INPUpdate();ZXRunFrame(false);INPFrame(); }
static void _Run(int frames) { while (frames-- > 0) _Frame(); }
static bool _IsLoading(void) { return DSKIsBusy() || TAPIsMoving(); }

static int longest = 45000,wanted = 1200;                                           // The first part takes longer, and some count for a while in the middle
static void _Load(void) {                                                           // Until it has been quiet for a time
    int quiet = 0;
    for (int i = 0;i < longest && quiet < wanted;i++) { _Frame();quiet = _IsLoading() ? 0 : quiet + 1; }
}
static void _Hold(int n,bool isDown) {
    if (inputs[n].usb != 0) KEYChanged(inputs[n].usb,isDown); else JOYSet(isDown ? inputs[n].joy : 0);
}
static uint8_t *_Read(const char *file,int *size);
static void _Change(void) {                                                         // The next side, or the tape again, and press SPACE
    int size;
    if (nextOther < otherCount) {
        uint8_t *d = _Read(others[nextOther++],&size);
        if (!TAPInsertData(others[nextOther - 1],d,size)) DSKInsertData(0,others[nextOther - 1],d,size);
    } else TAPRewind();
    _Hold(0,true);_Run(TAP);_Hold(0,false);
}
static uint8_t *_Read(const char *file,int *size) {
    FILE *f = fopen(file,"rb");
    uint8_t *data = malloc(32 << 20);
    *size = (f == NULL) ? 0 : (int)fread(data,1,32 << 20,f);
    if (f != NULL) fclose(f);
    return data;
}

// *******************************************************************************************
//                                          Pictures
// *******************************************************************************************

static int _Address(int y) { return ((y & 0xC0) << 5) | ((y & 7) << 8) | ((y & 0x38) << 2); }

static int _CellsDiffer(const uint8_t *a,const uint8_t *b,bool pixelsOnly) {
    int n = 0;
    for (int row = 0;row < 24;row++) for (int x = 0;x < 32;x++) {
        bool is = !pixelsOnly && ((a[PIXELS + row * 32 + x] ^ b[PIXELS + row * 32 + x])) != 0;
        for (int y = 0;y < 8 && !is;y++) is = a[_Address(row * 8 + y) + x] != b[_Address(row * 8 + y) + x];
        n += is;
    }
    return n;
}

static void _Draw(FILE *f,int y,const uint8_t *s,const uint8_t *marks) {
    for (int x = 0;x < 256;x++) {
        const int c = (y >> 3) * 32 + (x >> 3),attribute = s[PIXELS + c];
        const bool on = s[_Address(y) + (x >> 3)] & (0x80 >> (x & 7));
        int colour = on ? attribute & 7 : (attribute >> 3) & 7;
        const int level = (attribute & 0x40) ? 255 : 205;
        bool marked = false;
        if (marks != NULL && (x & 7) == 0) {
            marked = ((s[PIXELS + c] ^ marks[PIXELS + c]) & 0x7F) != 0;
            for (int i = 0;i < 8;i++) marked |= s[_Address((y & ~7) + i) + (x >> 3)] != marks[_Address((y & ~7) + i) + (x >> 3)];
        }
        fputc(marked ? 255 : (colour & 2) ? level : 0,f);fputc(marked ? 128 : (colour & 4) ? level : 0,f);fputc(marked ? 0 : (colour & 1) ? level : 0,f);
    }
}
static void _Save(const char *name,const uint8_t *a,const uint8_t *b,const uint8_t *c,const uint8_t *d) {
    FILE *f = fopen(name,"wb");
    if (f == NULL) return;
    fprintf(f,"P6\n%d 192\n255\n",4 * 256);
    for (int y = 0;y < 192;y++) { _Draw(f,y,a,NULL);_Draw(f,y,b,NULL);_Draw(f,y,c,b);_Draw(f,y,d,b); }
    fclose(f);
}
static void _Film(const uint8_t *screens,int count,const char *name) {               // Six across, at half the size
    FILE *f = fopen(name,"wb");
    if (f == NULL) return;
    const int rows = (count + 5) / 6;
    fprintf(f,"P6\n%d %d\n255\n",6 * 256,rows * 200);
    for (int y = 0;y < rows * 200;y++) for (int x = 0;x < 6;x++) {
        const int n = y / 200 * 6 + x;
        static const uint8_t grey[256 * 3] = { 90 };
        if (n < count && y % 200 < 192) _Draw(f,y % 200,screens + n * SCREEN,NULL); else fwrite(grey,1,sizeof(grey),f);
    }
    fclose(f);
}
static void _Path(char *to,const NODE *n) {
    *to = '\0';
    for (int i = 0;i < n->depth;i++) {
        const int a = n->path[i];
        strcat(to,(i == 0) ? "" : ",");
        strcat(to,(a < INPUTS) ? inputs[a].name : (a < WAITED) ? "type" : (a == WAITED) ? "wait" : "tape");
    }
}

// *******************************************************************************************
//                                          Is it play ?
// *******************************************************************************************

static uint8_t now[SCREEN];
static bool answered[INPUTS];                                                       // It did something, in the state that this is

/**
 * @brief      Hold each down, and compare. Two that answer in different ways, for as long as they are held, are what is wanted.
 */
static int _Probe(void) {
    for (int n = 0;n <= INPUTS;n++) {
        const int pid = fork();
        if (pid == 0) {
            if (n < INPUTS) _Hold(n,true);
            for (int t = 0;t < TIMES;t++) { _Run(HOLD);memcpy(shared->probes[n][t],zx.screen,SCREEN); }
            _exit(0);
        }
        while (wait(NULL) > 0) {}
    }
    const int none = INPUTS;
    int answers = 0,score[INPUTS];
    for (int n = 0;n < INPUTS;n++) {
        answered[n] = memcmp(shared->probes[n],shared->probes[none],TIMES * SCREEN) != 0;
        if (answered[n] && fork() == 0) {
            _Hold(n,true);_Run(TAP);_Hold(n,false);_Run(TIMES * HOLD - TAP);
            memcpy(shared->tapped[n],zx.screen,SCREEN);
            _exit(0);
        }
        while (wait(NULL) > 0) {}
    }
    for (int n = 0;n < INPUTS;n++) {
        score[n] = 0;
        int moves = 0,most = 0;
        for (int t = 1;t < TIMES;t++) {                                             // It is different from nothing, and in a different way each time
            const int cells = _CellsDiffer(shared->probes[n][t],shared->probes[none][t],true);
            if (cells > most) most = cells;
            if (cells == 0) { moves = -9;break; }
            uint8_t change[SCREEN],was[SCREEN];
            for (int i = 0;i < SCREEN;i++) { change[i] = shared->probes[n][t][i] ^ shared->probes[none][t][i];was[i] = shared->probes[n][t - 1][i] ^ shared->probes[none][t - 1][i]; }
            if (memcmp(change,was,PIXELS) != 0 && memcmp(shared->probes[n][t],shared->probes[n][t - 1],PIXELS) != 0) moves++;
        }
        const int start = _CellsDiffer(shared->probes[n][0],shared->probes[none][0],true);
        if (moves < 2) continue;
        answers++;
        if (_CellsDiffer(shared->tapped[n],shared->probes[n][TIMES - 1],true) == 0) continue; // It only needed a tap : a menu, or keys being chosen
        score[n] = (memcmp(shared->tapped[n],shared->probes[none][TIMES - 1],PIXELS) == 0 ? 30 : 60) + (most < 60 ? 60 : most < 250 ? 30 : 0) + (start < 40 ? 30 : 0);
    }
    int best = 0,first = -1,second = -1;
    for (int a = 0;a < INPUTS;a++) for (int b = a + 1;b < INPUTS && score[a] != 0;b++) {
        if (score[b] == 0) continue;
        bool differ = true;
        for (int t = 1;t < TIMES;t++) differ = differ && _CellsDiffer(shared->probes[a][t],shared->probes[b][t],true) != 0;
        if (!differ) continue;
        int sum = score[a] + score[b];
        static const char *pairs[] = { "JOYLEFT/JOYRIGHT","o/p","6/7","5/8","z/x","1/2","JOYUP/JOYDOWN","q/a","n/m","9/8","k/l","4/3" };
        char pair[40];
        snprintf(pair,sizeof(pair),"%s/%s",inputs[a].name,inputs[b].name);
        for (unsigned i = 0;i < sizeof(pairs) / sizeof(pairs[0]);i++) if (strcmp(pair,pairs[i]) == 0) sum += (i < 5) ? 60 : 30;
        if (sum > best) { best = sum;first = a;second = b; }
    }
    if (best == 0) return 0;
    int kinds = 0;                                                                  // Each letter that is typed looks different
    for (int a = 0;a < INPUTS;a++) {
        bool isNew = memcmp(shared->probes[a][TIMES - 1],shared->probes[none][TIMES - 1],PIXELS) != 0;
        for (int b = 0;b < a && isNew;b++) isNew = memcmp(shared->probes[a][TIMES - 1],shared->probes[b][TIMES - 1],PIXELS) != 0;
        kinds += isNew;
    }
    if (kinds > 16) best = 40;
    if (many > 1 && best >= PLAYS) {                                                // Another that looks like it, if it isn't like those before
        for (int i = 0;i < shared->found;i++) if (_CellsDiffer(now,shared->finds[i],false) < 200) return best;
        if (shared->found == many) return best;
        char path[200],name[300];
        _Path(path,&shared->nodes[me]);
        memcpy(shared->finds[shared->found++],now,SCREEN);
        if (shared->found > 1) snprintf(name,sizeof(name),"%s_%d.ppm",pictures,shared->found); else snprintf(name,sizeof(name),"%s.ppm",pictures);
        _Save(name,now,shared->probes[none][TIMES - 1],shared->probes[first][TIMES - 1],shared->probes[second][TIMES - 1]);
        if (shared->found > 1) return best;
    }
    if (best > shared->best) {
        char path[200],name[300];
        shared->best = best;
        _Path(path,&shared->nodes[me]);
        snprintf(shared->what,sizeof(shared->what),"%d\t%s\t%s/%s\t%d",best,path,inputs[first].name,inputs[second].name,kinds);
        snprintf(name,sizeof(name),"%s.ppm",pictures);
        if (shared->found < 2) _Save(name,now,shared->probes[none][TIMES - 1],shared->probes[first][TIMES - 1],shared->probes[second][TIMES - 1]);
    }
    return best;
}

// *******************************************************************************************
//                                      What to try next
// *******************************************************************************************

static bool _Says(int n,const char *word) {
    for (int row = 0;row < VID_ROWS;row++) if (strcasestr(shared->text[n][row],word) != NULL) return true;
    return false;
}

/**
 * @brief      A menu may say which key starts it, or which is the joystick's : "5 START GAME", "K = Kempston".
 */
static double _Hint(int action) {
    static const struct { const char *word;double worth; } words[] = { { "start",5 },{ "play",4 },{ "begin",4 },{ "kempston",3 },{ "sinclair",1.5 },{ "continue",3 },{ "press",0 },
        { "redefine",-3 },{ "define",-2 },{ "load",-3 },{ "save",-3 },{ "instruct",-1.5 },{ "quit",-4 },{ "demo",-3 },{ "score",-1 } };
    const char *key = (action < INPUTS) ? inputs[action].name : "";
    double worth = 0;
    for (int row = 0;row < VID_ROWS && key[0] != '\0';row++) {
        const char *line = shared->text[NOTHING][row];
        for (unsigned i = 0;i < sizeof(words) / sizeof(words[0]);i++) {
            if (strcasestr(line,words[i].word) == NULL) continue;
            for (const char *p = strcasestr(line,key);p != NULL;p = strcasestr(p + 1,key)) {
                const char before = (p == line) ? ' ' : p[-1],after = p[strlen(key)];
                #define LETTER(c) (((c) | 32) >= 'a' && ((c) | 32) <= 'z')
                if (!LETTER(before) && !LETTER(after) && (key[1] != '\0' || !(before >= '0' && before <= '9'))) { worth += words[i].worth;break; }
            }
        }
    }
    return worth;
}

/**
 * @brief      Tap each. Those that lead to a picture which hasn't been seen are kept, waiting to be gone on with.
 *
 * @param[in]  all   And those that did nothing at once, for longer : it may take a while to start
 */
static void _Expand(bool all) {
    NODE *from = &shared->nodes[me];
    if (from->depth >= DEPTH) return;
    int fds[ACTIONS],pids[ACTIONS],starts[2],any = 0;
    for (int n = 0;n < INPUTS && !all;n++) any += answered[n];
    int added = 0;
    for (int n = ACTIONS - 1;n >= 0;n--) {                                          // (NOTHING is first.)
        pids[n] = 0;
        const bool isUsual = from->depth < 2 && (n < 3 || (n >= 7 && n < 17) || inputs[n < INPUTS ? n : 0].usb == 0x16);
        if (n < INPUTS && any > 0 && !answered[n] && !isUsual) continue;
        if (pipe(starts) != 0) return;
        const int pid = fork();
        if (pid == 0) {
            close(starts[1]);
            for (int i = n + 1;i < ACTIONS;i++) if (pids[i] != 0) close(fds[i]);
            if (n < INPUTS) { _Hold(n,true);_Run(TAP);_Hold(n,false); }
            else if (n < WAITED) { KEYType(typed[n - INPUTS]);_Run(30); }
            else if (n == WAITED) for (int i = 0;i < 15 && (i < 2 || _CellsDiffer(zx.screen,shared->after[NOTHING],false) < ((i < 8) ? 100 : 1));i++) _Run(100);
            else if (n == NOTHING) _Run(TAP);
            else _Change();
            _Run(all ? SETTLE * 4 : SETTLE);
            shared->isLonger[n] = n < INPUTS && memcmp(zx.screen,shared->after[NOTHING],SCREEN) == 0;
            if (shared->isLonger[n]) { _Hold(n,true);_Run(LONGER);_Hold(n,false);_Run(SETTLE); }
            if (n < INPUTS && isUsual && _CellsDiffer(zx.screen,shared->after[NOTHING],false) < 40) // It may finish what it is showing first (Road Runner)
                for (int i = 0;i < 8 && !_IsLoading() && _CellsDiffer(zx.screen,shared->after[NOTHING],false) < 100;i++) _Run(100);
            if (_IsLoading()) _Load();
            memcpy(shared->after[n],zx.screen,SCREEN);
            for (int row = 0;row < VID_ROWS;row++) VIDText(row,shared->text[n][row]);
            if (n == NOTHING) { _Run(LONGER + SETTLE);memcpy(shared->later,zx.screen,SCREEN); }
            sem_post(&shared->done);
            int slot = -1;
            if (read(starts[0],&slot,sizeof(slot)) != sizeof(slot)) _exit(0);
            close(starts[0]);
            me = slot;
            shared->nodes[me].pid = getpid();
            memcpy(now,zx.screen,SCREEN);
            while (sem_wait(&shared->nodes[me].go) != 0) {}
            return;                                                                 // It is the one that is gone on with
        }
        close(starts[0]);fds[n] = starts[1];pids[n] = pid;
        while (sem_wait(&shared->done) != 0) {}
    }
    for (int n = 0;n < ACTIONS;n++) {
        if (pids[n] == 0) continue;
        const uint8_t *s = shared->after[n];
        bool isNew = shared->count < NODES && n != NOTHING;
        bool again = false;
        double worth = -from->depth * 0.7 + _Hint(n) - n * 0.02;
        for (int i = 0;i < shared->count && isNew;i++) {
            const int cells = _CellsDiffer(s,shared->nodes[i].screen,false);
            if (cells <= ((shared->nodes[i].depth == from->depth + 1) ? 6 : 0)) isNew = false;
            if (cells < 25 && shared->nodes[i].depth <= from->depth) again = true;  // Back where it was
        }
        if (n == WAITED && any == 0 && shared->count < NODES && (from->depth < 2 || from->path[from->depth - 2] != WAITED)) isNew = true; // It may not listen yet : during a tune, say
        const int moved = _CellsDiffer(s,shared->isLonger[n] ? shared->later : shared->after[NOTHING],false);             // Did the key do anything ?
        if (n < WAITED) worth += (moved > 200) ? 2 : (moved > 20) ? 1 : (moved == 0) ? -4 : 0;
        else worth -= (n == WAITED) ? 0.5 : 3;
        if (n >= INPUTS && n < WAITED) worth -= 1.5;
        if (again) worth -= 1.5;
        for (int i = 0;i < from->depth;i++) if (from->path[i] == n) worth -= 0.6;   // (Keys that are being chosen have to be different.)
        if (_Says(n,"BREAK") || _Says(n,"1982 Sinclair") || _Says(n,"Nonsense") || _Says(n,"STOP statement") || _Says(n,"0 OK")) worth -= 6;
        if (_Says(n,"tape") && _Says(n,"rewind") && n != CHANGED) worth += 0.5;
        int slot = -1;
        if (isNew && (moved != 0 || n >= WAITED)) {
            slot = shared->count++;
            NODE *to = &shared->nodes[slot];
            sem_init(&to->go,1,0);
            to->depth = from->depth + 1;memcpy(to->path,from->path,DEPTH);to->path[from->depth] = n;
            to->worth = worth;memcpy(to->screen,s,SCREEN);
            to->state = 1;added += n < WAITED;
            if (write(fds[n],&slot,sizeof(slot)) != sizeof(slot)) to->state = 2;
        }
        close(fds[n]);
        if (slot < 0) waitpid(pids[n],NULL,0);
    }
    if (added == 0 && any > 0) _Expand(true);
}

/**
 * @brief      What a person found that it needs first, in PLAY_START, with commas between : names of keys as above, with :30 after it to
 *             hold it for 30 frames, w200 for so many frames, "load" to wait until it has loaded, "tape" for the next side, and =text to
 *             type.
 */
#define MOST_STEPS      (60)
static void _Type(const char *text) {                                                // With \\n for ENTER
    char typed[200];
    int n = 0;
    while (*text != '\0' && n < 199) if (text[0] == '\\' && text[1] == 'n') { typed[n++] = '\n';text += 2; } else typed[n++] = *text++;
    typed[n] = '\0';
    KEYType(typed);
}
static uint8_t film[MOST_STEPS][SCREEN];
static int steps = 0;
static void _Begin(char *from) {
    memcpy(film[steps++],zx.screen,SCREEN);
    for (char *s = strtok(from,",");s != NULL;s = strtok(NULL,",")) {
        if (s[0] == 'w' && s[1] >= '0' && s[1] <= '9') _Run(atoi(s + 1));
        else if (s[0] == '=') { _Type(s + 1);_Run(100);if (_IsLoading()) _Load(); }
        else if (strcmp(s,"load") == 0) _Load();
        else if (strcmp(s,"tape") == 0) { _Change();_Load(); }
        else {
            char *colon = strchr(s,':');
            const int frames = (colon != NULL) ? atoi(colon + 1) : TAP;
            if (colon != NULL) *colon = '\0';
            int n = 0;
            while (n < INPUTS && strcmp(s,inputs[n].name) != 0) n++;
            if (n == INPUTS) { fprintf(stderr,"no key %s\n",s);continue; }
            _Hold(n,true);_Run(frames);_Hold(n,false);_Run(SETTLE);if (_IsLoading()) _Load();
        }
        if (steps < MOST_STEPS) memcpy(film[steps++],zx.screen,SCREEN);
    }
}

/**
 * @brief      Hold only these two, which are known to be the game's.
 */
static void _TheseKeys(char *keys) {
    char name[300];
    const int frames = getenv("PLAY_HOLD") ? atoi(getenv("PLAY_HOLD")) : TIMES * HOLD;
    char *names[2] = { strtok(keys,"/"),strtok(NULL,"/") };
    snprintf(name,sizeof(name),"%s_film.ppm",pictures);_Film(film[0],steps,name);
    memcpy(now,zx.screen,SCREEN);
    for (int k = 0;k < 3;k++) {
        if (fork() == 0) {
            int first = -1,second = -1;
            char *plus = (k > 0 && names[k - 1] != NULL) ? strchr(names[k - 1],'+') : NULL;
            if (plus != NULL) *plus++ = '\0';
            for (int n = 0;n < INPUTS && k > 0 && names[k - 1] != NULL;n++) {
                if (strcmp(names[k - 1],inputs[n].name) == 0) first = n;
                if (plus != NULL && strcmp(plus,inputs[n].name) == 0) second = n;
            }
            if (k > 0 && names[k - 1] != NULL && names[k - 1][0] == '=') _Type(names[k - 1] + 1);
            if (first >= 0) _Hold(first,true);
            for (int i = 0;i < frames;i++) {
                if (second >= 0 && i % 5 == 4) { const int up = (i / 5 & 1) ? second : first;_Hold(up,false);_Hold(first + second - up,true); }
                _Run(1);
            }
            memcpy(shared->probes[k][0],zx.screen,SCREEN);
            _exit(0);
        }
        while (wait(NULL) > 0) {}
    }
    snprintf(name,sizeof(name),"%s.ppm",pictures);
    _Save(name,now,shared->probes[0][0],shared->probes[1][0],shared->probes[2][0]);
    printf("300\t%s\t%s/%s\t%d/%d\t0\t0\n",getenv("PLAY_START"),names[0],names[1] ? names[1] : "-",
        _CellsDiffer(shared->probes[1][0],shared->probes[0][0],true),_CellsDiffer(shared->probes[2][0],shared->probes[0][0],true));
}

int main(int argc,char *argv[]) {
    if (argc < 4) return 1;
    pictures = argv[3];
    if (getenv("PLAY_MANY")) many = atoi(getenv("PLAY_MANY"));
    if (many > MOST_FINDS) many = MOST_FINDS;
    const double most = (argc > 4) ? atof(argv[4]) : 20;
    if (argc > 5) { others = argv + 5;otherCount = argc - 5; }
    shared = mmap(NULL,sizeof(SHARED),PROT_READ | PROT_WRITE,MAP_SHARED | MAP_ANONYMOUS,-1,0);
    sem_init(&shared->done,1,0);
    int model = MODEL_48K,size = 0;
    for (int i = 0;i < ZX_MODELS;i++) if (strcmp(argv[2],MODOption(i)) == 0) model = i;
    VIDInitialise();AUDInitialise(48000);
    if (getenv("PLAY_ISSUE2")) ZXSetIssue2(true);
    ZXSetModel(model);
    if (!ZXInitialise()) return 1;
    ZXSetFastLoad(true);
    uint8_t *data = _Read(argv[1],&size);
    if (!INPStart(argv[1],data,size)) { printf("0\t-\tcan't be loaded\t0\n");return 0; }
    free(data);
    _Run(300);
    _Load();
    if (getenv("PLAY_LOG")) fprintf(stderr,"loaded at %u, tape %d%%, model %d\n",zx.frames,TAPPercent(),ZXGetModel());
    longest = LOADING;wanted = 50;
    char start[1000] = "";
    if (getenv("PLAY_START")) { snprintf(start,sizeof(start),"%s",getenv("PLAY_START"));_Begin(start); }
    if (getenv("PLAY_KEYS")) { _TheseKeys(getenv("PLAY_KEYS"));return 0; }
    memcpy(now,zx.screen,SCREEN);memcpy(shared->nodes[0].screen,now,SCREEN);
    shared->count = 1;shared->nodes[0].state = 1;
    sem_init(&shared->nodes[0].go,1,0);
    signal(SIGCHLD,SIG_DFL);
    fflush(stdout);
    setpgid(0,0);
    sem_t *finished = mmap(NULL,sizeof(sem_t),PROT_READ | PROT_WRITE,MAP_SHARED | MAP_ANONYMOUS,-1,0);
    sem_init(finished,1,0);
    const int first = fork();
    if (first == 0) {                                                               // Every state is a process, and waits here, or in _Expand().
        while (sem_wait(&shared->nodes[0].go) != 0) {}
        for (;;) {
            const int i = me;
            if (_Probe() < PLAYS || many > 1) _Expand(false);
            if (me == i) { sem_post(finished);for (;;) pause(); }                   // (A new one comes back from _Expand() too, when its turn comes.)
        }
    }
    struct timespec began,t;
    clock_gettime(CLOCK_MONOTONIC,&began);
    int looked = 0;
    for (;;) {
        clock_gettime(CLOCK_MONOTONIC,&t);
        const double taken = t.tv_sec - began.tv_sec + (t.tv_nsec - began.tv_nsec) / 1e9;
        int best = -1;
        for (int i = 0;i < shared->count;i++) if (shared->nodes[i].state == 1 && (best < 0 || shared->nodes[i].worth > shared->nodes[best].worth)) best = i;
        if (best < 0 || taken > most || ((many > 1) ? shared->found == many : shared->best >= PLAYS)) break;                      // (Two that begin small, and a pair that would go together.)
        shared->nodes[best].state = 2;
        sem_post(&shared->nodes[best].go);
        struct timespec limit;
        clock_gettime(CLOCK_REALTIME,&limit);limit.tv_sec += 30;
        if (sem_timedwait(finished,&limit) != 0) break;
        looked++;if (getenv("PLAY_LOG")) { char path[200];_Path(path,&shared->nodes[best]);fprintf(stderr,"%d %.1f [%s] best %d count %d\n",best,shared->nodes[best].worth,path,shared->best,shared->count); }
    }
    if (shared->best == 0) {
        char name[300];
        snprintf(name,sizeof(name),"%s.ppm",pictures);
        #define SEEN(i) shared->nodes[(i) < shared->count ? (i) : 0].screen
        _Save(name,SEEN(0),SEEN(1),SEEN(2),SEEN(3));
        snprintf(shared->what,sizeof(shared->what),"0\t-\t-\t0");
    }
    clock_gettime(CLOCK_MONOTONIC,&t);
    printf("%s\t%d\t%.1f\n",shared->what,looked,t.tv_sec - began.tv_sec + (t.tv_nsec - began.tv_nsec) / 1e9);
    fflush(stdout);
    signal(SIGTERM,SIG_IGN);kill(0,SIGTERM);                                        // The rest, which are waiting
    return 0;
}
