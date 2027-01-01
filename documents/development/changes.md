# Changes

Version 1.0 is the first release.

## 1st January 2027 : version 1.2

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.1

- **On the SD card, everything but the ROMs is in `/software/sinclair-spectrum`**, which was `/sinclair-spectrum`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/sinclair-spectrum`.
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.0

The first that works : the 16K, 48K, 128K, +2, +2A and +3, each with its own timing, with tapes, snapshots, disks, sound, joysticks, the mouse and the printer. The ROMs are built in.

- **A quick tap of Scroll Lock always stops it for the debugger.** It looked at the key only about every 0.65 seconds, so a tap was seen only if the key happened to be down then. Now each press is counted as the keyboard says it. So are the debugger's own keys. Print Screen, Ctrl-Escape and Ctrl-F12 were always right.
- **The picture is drawn in three buffers in turn** on the board, so a frame is never seen half drawn.
- "Display", in the board's menu, makes it 50Hz or 60Hz. 60Hz is usual, and 50Hz has to be kept with RETURN within 15 seconds. (Both are from the C64's.)
- With "Fast", tapes and disks don't wait. The ROM's own blocks go straight into the memory, and any other loader that counts, protected or not, has its waiting passed over, with the time it would have taken kept. "Real" is as it was.
- After "Fast" has gone past part of a tape, interrupts come at the same place in the program as they do with "Real". Phantis was reset without this : its loader is spoilt by an interrupt at the wrong moment. (On a real Spectrum it depends on when PLAY is pressed.)
- The last half wave of a tape now ends, and the level after silence is low. About 14 Speedlock tapes, and Dark Star, didn't load without this.
- A disk's weak sector, which should never read the same twice, doesn't, though its file has only one copy of it. The +3 disks with Speedlock needed this : Batman, Robocop, Typhoon, Mercenary and others.
- When a deleted sector is read as an ordinary one, and its data has an error, the disk controller now says both. It only said the error. No game was seen to need it : 25 disks that have such sectors look as they did.
- A disk that asks for drive 2 gets drive 0, as on the real ones, which have only one of the two lines. Chase H.Q. and Operation Thunderbolt needed it.
- A tape whose program was saved with no line to start at is told to `RUN`, on every model, when it is started from the menu, by `-load` or by `control.py`. It used to stop at "0 OK, 0:1", as LOAD leaves it. Robospy, Tanx and Dodgems are like this.
- A tape that begins with code is started with `LOAD ""CODE`. Many of the first games, for a 16K, are like this : Frenzy, 3D Tanx, Caterpilla.
- A `.z80` from a Scorpion, which has the banks' numbers without the usual 3 added, can be used.
- The tape goes on through a silence if the program is busy, and not looking at the keyboard.
