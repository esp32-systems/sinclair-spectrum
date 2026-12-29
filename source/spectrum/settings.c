// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      settings.c
//      Purpose :   The settings, and keeping them in a file on the storage.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file is spectrum.cfg : a line for each, its name and value. A line that isn't known, or a value that
//      can't be, is ignored. It is written when the menu closes, if something was changed. The command
//      line's options are used after it is read. (From the BBC emulator's settings.c.)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "input.h"
#include "spectrum_module.h"
#include "sound_module.h"
#include "display_module.h"
#include "storage_module.h"

#ifdef RUNTIME
#define DIRECTORY       "/"
#define FILE_NAME       "/spectrum.cfg"
#else
#define DIRECTORY       "/sinclair-spectrum"
#define FILE_NAME       "/sinclair-spectrum/spectrum.cfg"                                        // The rest of the card is for other things.
#endif
#define FILE_SIZE       (2048)                                                      // The most that is read
#define USUAL_VOLUME    (70)

static int volume = USUAL_VOLUME;

int SETGetVolume(void) { return volume; }
void SETSetVolume(int percent) { volume = percent;SNDSetVolume(percent); }

static int _GetTurbo(void) { return ZXGetTurbo(); }
static void _SetTurbo(int n) { ZXSetTurbo(n != 0); }
static int _GetFast(void) { return ZXGetFastLoad(); }
static void _SetFast(int n) { ZXSetFastLoad(n != 0); }
static int _GetIssue2(void) { return ZXGetIssue2(); }
static void _SetIssue2(int n) { ZXSetIssue2(n != 0); }
static int _GetMouse(void) { return MOUIsThere(); }
static void _SetMouse(int n) { MOUSet(n != 0); }
static int _GetStick1(void) { return JOYGetType(0); }
static void _SetStick1(int n) { JOYSetType(0,n); }
static int _GetStick2(void) { return JOYGetType(1); }
static void _SetStick2(int n) { JOYSetType(1,n); }

//
//      The board's display, 50Hz or 60Hz. It is needed before the rest, and a monitor may not show 50Hz. So that is
//      tried : the file says 60 again as soon as it has started, until someone who can see it says to keep it. (From
//      the C64 emulator's settings.c.)
//
static int display = 60;
static bool trying = false,tryNext = false;

int SETGetDisplay(void) { return display; }
void SETSetDisplay(int hertz) { display = hertz; }
bool SETIsTrying(void) { return trying; }
void SETKeepDisplay(void) { trying = false;display = DSPGetRefresh(); }
bool SETTryDisplay(void) {                                                          // From the next start
    display = 110 - DSPGetRefresh();tryNext = display == 50;
    const bool ok = SETSave();
    tryNext = false;
    if (!ok) display = DSPGetRefresh();
    return ok;
}

static const struct {
    const char *name;
    int low,high;                                                                   // What it can be
    int (*get)(void);
    void (*set)(int value);
} settings[] = {
    { "model",0,ZX_MODELS - 1,ZXGetModel,ZXSetModel },                              // In spectrum_module.h's order
    { "display",50,60,SETGetDisplay,SETSetDisplay },
    { "issue2",0,1,_GetIssue2,_SetIssue2 },
    { "fast",0,1,_GetFast,_SetFast },
    { "turbo",0,1,_GetTurbo,_SetTurbo },
    { "joystick1",0,JOY_TYPES - 1,_GetStick1,_SetStick1 },                          // The same
    { "joystick2",0,JOY_TYPES - 1,_GetStick2,_SetStick2 },
    { "mouse",0,1,_GetMouse,_SetMouse },
    { "stereo",0,STEREOS - 1,AUDGetStereo,AUDSetStereo },
    { "volume",0,100,SETGetVolume,SETSetVolume }
};

#define SETTINGS        ((int)(sizeof(settings) / sizeof(settings[0])))

/**
 * @brief      Read only what the display is to be, before it is started.
 */
void SETReadDisplay(void) {
    char data[FILE_SIZE+1];
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    const int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    DSPSetRefresh((strstr(data,"display 50") != NULL) ? 50 : 60);
    trying = strstr(data,"trydisplay 1") != NULL && DSPGetRefresh() == 50;
}

/**
 * @brief      Read the settings, if there are any. The storage must have been started.
 */
void SETLoad(void) {
    char data[FILE_SIZE+1];
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
        char *value = strchr(line,' ');
        if (value == NULL) continue;
        *value++ = '\0';
        const int number = atoi(value);
        const int drive = (strncmp(line,"drive",5) == 0) ? line[5] - '0' : -1;
        if (drive >= 0 && drive < ZX_DRIVES && !DSKInsert(drive,value)) LOG("There is no %s",value);
        if (strcmp(line,"tape") == 0 && !TAPInsert(value)) LOG("There is no %s",value);
        for (int i = 0;i < SETTINGS;i++)
            if (strcmp(line,settings[i].name) == 0 && number >= settings[i].low && number <= settings[i].high) settings[i].set(number);
    }
    if (trying) { display = 60;SETSave(); }
}

/**
 * @brief      Write the settings.
 *
 * @return     false if they can't be.
 */
bool SETSave(void) {
    char data[FILE_SIZE];
    int size = 0;
    for (int i = 0;i < SETTINGS;i++) size += snprintf(data + size,sizeof(data) - size,"%s %d\n",settings[i].name,settings[i].get());
    for (int i = 0;i < ZX_DRIVES;i++)
        if (DSKWhere(i)[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"drive%d %s\n",i,DSKWhere(i));
    if (TAPWhere()[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"tape %s\n",TAPWhere());
    if (tryNext) size += snprintf(data + size,sizeof(data) - size,"trydisplay 1\n");
    if (size >= (int)sizeof(data)) return false;
    if (STGIsAvailable()) FSCreateDirectory(DIRECTORY);                             // A new card hasn't got it.
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0) return false;
    bool ok = FSWrite(h,data,size) == size;
    return FSClose(h) >= 0 && ok;
}
