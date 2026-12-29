# Where it has got to

**It works on the PC, on Linux and Windows, and on the board, where only menus and speeds have been looked at** (29th December 2026). It isn't on GitHub, as the owner hasn't asked for that.

For whoever picks this up. Read it first, then `plans.md`, and `../todo.md` for what is left.

- `../validation.md` has what was tried and what was seen. `hardware.md` has how the machines work, and where each fact is from. `tests.md` has the tests : run them after changing anything.
- The ROMs are in `roms`, built in by `spectrum_roms.c`.
- `disks/board` has things to try on the board. Git ignores `disks`. `source/tests/board.py` makes those that are our own, and the rest are games that their authors give away : `sources.md`.

## What is easily broken

- **Time.** `at` is the T-state in the frame at which the Z80's present run began, and `z80.elapsed` how far into it this port or write is. `ZXTime()` is the two together. Everything that the ULA does is worked out from that.
- **There are two Z80s, made from one header.** `spectrum_machine.c` has the one with contention, in internal RAM. `spectrum_turbo.c` has the one without, in flash. The board has not enough internal RAM for both, and only just enough for the first : in it, each kind of memory access is a function, not inline. If the board's build stops with "discards section .iram1", something has grown.
- `z80_execute.h` can only be included once in a file.
- `z80_main.h` and its fellows are made by `source/scripts/z80gen.py`. Change that, not them.
- **Reading a port like `7FFD` on a 128K writes to it.** A test that reads one by accident locks the paging.
- **The 128K's editor loses keys** after ENTER, and after the first key when a message is showing, as it draws the screen again. Typing by itself waits for that.
- A tape moves only while something listens. `_Listen()` and `TAPFrame()` in `spectrum_tape.c` decide that.
- **"Fast" isn't only running flat out.** `spectrum_quick.c` passes over a loader's waiting. If a tape loads with "Real" and not with "Fast", the fault is there.
- The last frame of `control.py run` is always drawn, so a picture after it is of now.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **No ROMs but these, and no games, in the repository.**
