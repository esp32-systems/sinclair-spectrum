# The tests

| | Against | |
| --- | --- | --- |
| `make -C source/shared/parts/z80-spectrum/test test` | Itself | 35840 instructions, by both of the Z80s : the same time, registers, memory and ports. 1 second |
| `make -C source/shared/parts/z80-spectrum/test zex ZEX=<file> JOBS=4` | ZEXDOC or ZEXALL, which you need | 67 tests. 10 seconds |
| `make -C source/shared/parts/z80-spectrum/test events FUSE=<directory>` | Fuse's `tests.in`, which you need | When each access is. The differences are explained in `../components/z80.md` |
| `make -C source/shared/parts/upd765/test test` | Worked out | The disk controller |
| `python3 source/tests/machine/machine.py` | Worked out | BASIC on each, every key, the joystick, pitches, stereo, the printer, the menu's Calculator, RAM disks on the 128K and +2, and that a tap of the debugger's or the menu's keys that is shorter than a frame works, and one held for 3 seconds does one thing. 60 seconds |
| `python3 source/tests/timing/timing.py [-mame <ROMs>] [model]` | `expected.txt`, or MAME | How long 33 things take at each of 24 T-states, and the floating bus. 5 seconds, or 40 with MAME |
| `python3 source/tests/screen/screen.py -mame <ROMs>` | MAME | The picture, with the border and attributes changed as they are drawn. 10 seconds |
| `python3 source/tests/tape/tape.py [-real] [model]` | Worked out | 23 tapes : each kind of file and block, one that begins with code, one whose program needs RUN, a loader of a tape's own, tapes that end with their last bit, the tape's speed and which way up it is, and that interrupts come at the same place with "Fast" as with "Real". 3 seconds |
| `python3 source/tests/snapshot/snapshot.py` | Worked out | 18 snapshots, two of them in a `.zip`. 5 seconds |
| `python3 source/tests/disk/disk.py [-real]` | The +3's ROM | FORMAT, SAVE, CAT, COPY, LOAD, both kinds of `.dsk`, starting from one, and the RAM modes. 5 seconds |
| `python3 source/tests/games/games.py <list> <directory> <pictures>` | Looking at them | Your own games, many at once, with their pictures put on sheets. Its heading has the list's layout. 100 tapes take about 25 seconds |
| `make -C source/tests/games`, then `build/play <file> <model> <picture>` | Looking at them | Gets into a game by itself : it tries every key from the same moment, and goes on from each new picture. It then shows what happens with nothing held, and with two different keys held. The keys can be given instead, for a game that it can't get into, or an Issue 2 chosen, with `PLAY_ISSUE2=1`. Its heading has the rest. Up to 25 seconds a game |

`timing.py` and `screen.py` want MAME's ROMs in directories called `spectrum`, `spec128`, `specpls2` and `specpls3`, with its names. They are the ones in `roms`, but the +3's are joined in pairs.

`python3 source/tests/board.py <directory>` makes tapes and a disk for trying it on the board.

A run that ends by itself, and leaves a picture to look at :

```
build/spectrum -headless -speed 0 -model 48k -frames 300 -type 'p6*7\n' -screenshot out.ppm
```
