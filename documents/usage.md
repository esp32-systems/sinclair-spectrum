# Using it

It is a ZX Spectrum. It has its ROMs, and starts by itself.

## The models

| `-model` | | |
| --- | --- | --- |
| `16k` | 16K | The first |
| `48k` | 48K. It is this unless you choose another | A Spectrum+ is the same, in another case |
| `128k` | 128K, the one with a heat sink | A menu, more memory, and a sound chip |
| `plus2` | +2, the grey one | The same machine, with a tape recorder in it |
| `plus2a` | +2A, the black one | A new circuit, that times things differently |
| `plus3` | +3 | A +2A with disks |

A tape, snapshot or disk changes the model only if it has to : a snapshot goes to the model that it was made on, a disk to the +3, and a tape for more than 16K takes a 16K to a 48K. A tape for the 128K isn't noticed : choose the 128K first.

## On a PC

```
make -C source/spectrum emulator
build/spectrum -load game.tap
build/spectrum -model 128k -load game.tzx
```

It needs a C compiler, CMake and SDL3. `build/spectrum --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-load <file>` | A tape (`.tap`, `.tzx`, `.csw`, `.wav`), a snapshot (`.sna`, `.z80`, `.szx`) or a disk (`.dsk`) from the PC, or a `.zip` with one in it. It is started too |
| `-tape <path>` | A tape on the storage. It isn't started |
| `-0` `-1` `<path>` | A disk in the +3's drive A or B, on the storage |
| `-model <name>` | See above |
| `-issue <n>` | 2 or 3 : the 48K's circuit board. A few early games need 2 |
| `-joystick <name>` | `none`, `kempston`, `"sinclair 1"`, `"sinclair 2"` or `cursor` |
| `-stereo <name>` | The sound chip's : `mono`, `abc` or `acb` |
| `-real` | Tapes and disks take as long as they did |
| `-turbo` | The Z80 as fast as it will go |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when it has started. `\n` is ENTER, `\u` `\d` `\l` `\r` the arrows, `\b` BREAK, and `\p` waits a second |
| `-typeat <n>` | Type it at that frame |
| `-frames <n>` | Run for so long, then close, with any of the next four |
| `-screenshot` `-text` `-dump` `-samples` `<file>` | Save the picture, the characters on the screen, the memory, or the sound |
| `-debug` | Start in the debugger |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

On a 16K or 48K a key is a whole word at the start of a line : `-type 'p6*7\n'` is `PRINT 6*7`, and `j""\n` is `LOAD ""`.

## Keys

| | |
| --- | --- |
| Shift | CAPS SHIFT |
| Ctrl | SYMBOL SHIFT |
| The arrows, Backspace, Escape | The arrows, DELETE, BREAK |
| Caps Lock, Tab, `` ` `` | CAPS LOCK, EXTEND, EDIT |
| `, . ; ' / - =` | Those signs, and the ones above them with Shift |
| The numeric pad | A joystick : 8 4 6 2, and 0 or `.` to fire |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo |
| Ctrl-Escape | Restart, as if it was turned off and on |

Two USB gamepads are two joysticks. The first is a Kempston and the second a Sinclair 1, unless the menu changes them. Menu on a gamepad is ENTER, and View is SPACE. A USB mouse is a Kempston mouse.

## Tapes

"Start a tape, snapshot or disk" in the menu does it all. By hand, put a tape in with "Tape", then type `LOAD ""` and ENTER, or choose Tape Loader on a later model. One that begins with code needs `LOAD ""CODE`, and one whose program was saved with no line to start at needs `RUN` afterwards : the menu does both. There is no need to press play : the tape moves while a program listens to it, and stops when it doesn't.

With "Tapes and disks" at "Fast", everything runs flat out while a tape moves, and the waiting is passed over. At "Real" it takes as long as it did, with its sound and stripes. Loaders of a game's own work both ways.

`SAVE` puts what is saved at the end of the tape that is in, if it is a `.tap`, or in `saved.tap`. "(make an empty one here)", for the tape in the menu, makes a new one.

## Disks

`.dsk` files of either kind, standard or extended, in the +3's two drives. What is written is saved about a second after the last of it. "(make an empty one here)" makes one that is formatted. A disk in a `.zip` can't be written to.

In +3 BASIC, `CAT`, `LOAD "name"`, `SAVE "name"`, `FORMAT "a:"` and `COPY` use them. `LOAD "t:"` goes back to tapes, and `m:` is a disk in the memory. "Loader" in the +3's own menu starts what is in drive A.

## The menu

What you choose is kept in `spectrum.cfg`, which on the board is in `/software/sinclair-spectrum` on the SD card. The model changes at the next restart.

- **Reset button** : the later models had one.
- **48K's circuit board** : an issue 2's tape socket is heard a little differently, and a few early games look at it. If a game from 1983 or so takes no notice of its keys, try Issue 2 : Jaws Revenge needs it.
- **Display** (the board) : 50Hz or 60Hz, for the monitor. RETURN twice restarts the board with the other. If it is 50Hz, press RETURN when you see it. If you don't, it goes back to 60Hz after 15 seconds.
- **Z80** : "Turbo" gives the processor all the time there is. The picture stays as it was.
- **AY's stereo** : a real one was mono. ABC and ACB are how it was usually changed.

## The printer

On a +2A or +3, what `LPRINT` and `LLIST` print is added to `printer.txt` on the storage (on the board, in `/software/sinclair-spectrum`).

## The debugger

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F5, Escape | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F3, then F4 and F6 | The memory is a bank of the RAM, and the one before or after |
| F1 | The reset button |
| 0-9, A-F | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

T is the T-state in the frame, LN the line, 7FF and 1FF what was last written to `7FFD` and `1FFD`, LK if they are locked, and TP how far the tape has got.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. `control.md` has it all.

```
control.py try game.tap       send it, and start it
control.py type 'p6*7\n'      type
control.py shot               save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
